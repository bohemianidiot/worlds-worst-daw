#include "Beat.h"
#include "RowChannels.h"
#include "Racks.h"
#include "MidiEffects.h"
#include "Clips.h"
#include "Controllers.h"
#include "Devices.h"
#include "Groove.h"
#include "Mixer.h"
#include "NoteDrives.h"
#include "NoteLayers.h"
#include "NoteLines.h"
#include "Song.h"
#include <functional>
#include <map>
#include <set>

namespace wwd
{
namespace
{
// Our properties (docs/systems/beat.md): on a NOTE, on a MIDICLIP, on a beat TRACK.
const juce::Identifier pitchID ("pitch"), chanceID ("chance"), releaseID ("release"), chanceSeedID ("chanceSeed"),
    selectedRowID ("selectedRow");

// Songs from before 9.0b (setAsideOldPatterns, migrateBeats).
const juce::Identifier stepsPerBeatID ("wwdStepsPerBeat"), notesTreeID ("NOTES"), oldPatternsID ("WWD_OLD_PATTERNS"), patternTreeID ("PATTERN"), rowTreeID ("ROW"), idID ("id"),
    nameID ("name"), samplerID ("sampler"), onID ("on"), patternID ("pattern"), velocityID ("velocity"), swingID ("swing");
constexpr int oldPatternSteps = 16;
constexpr double oldStepBeats = 0.25;

constexpr double tolerance = 1.0e-6;   // beats

juce::UndoManager& undoOf (te::Edit& edit) { return edit.getUndoManager(); }
} // namespace

juce::Array<te::MidiClip*> midiClipsOf (te::Track& track)
{
    juce::Array<te::MidiClip*> clips;
    if (auto* clipTrack = dynamic_cast<te::ClipTrack*> (&track))
        for (auto* clip : clipTrack->getClips())
            if (auto* midi = dynamic_cast<te::MidiClip*> (clip))
                clips.add (midi);
    if (auto* audio = dynamic_cast<te::AudioTrack*> (&track))
        for (auto* slot : audio->getClipSlotList().getClipSlots())
            if (auto* midi = dynamic_cast<te::MidiClip*> (slot->getClip()))
                clips.add (midi);
    return clips;
}

namespace
{
/** The notes of a clip's variations that aren't playing (each a NOTE, the last first, so one can be taken away). */
void forEachStoredNote (te::MidiClip& clip, const std::function<void (juce::ValueTree parent, juce::ValueTree note)>& fn)
{
    for (const auto& variation : clip.state.getChildWithName ("WWDVARIATIONS"))
    {
        auto notes = variation.getChildWithName (notesTreeID);
        for (int i = notes.getNumChildren(); --i >= 0;)
            if (notes.getChild (i).hasType (te::IDs::NOTE))
                fn (notes, notes.getChild (i));
    }
}

/** Gives rows new notes and rewrites every MIDI clip on the track to match (`moves`: old note -> new note, all at
    once, so rows may swap). The selected row follows its row. */
void renumber (te::Track& track, const std::map<int, int>& moves)
{
    auto* um = &undoOf (track.edit);
    for (auto* clip : midiClipsOf (track))
    {
        for (auto* note : clip->getSequence().getNotes())
            if (const auto to = moves.find (note->getNoteNumber()); to != moves.end())
                note->setNoteNumber (to->second, um);
        forEachStoredNote (*clip, [&] (juce::ValueTree, juce::ValueTree note)
        {
            if (const auto to = moves.find ((int) note[te::IDs::p]); to != moves.end())
                note.setProperty (te::IDs::p, to->second, um);
        });
        updateNotes (*clip);
    }

    const auto rows = rowsOf (track);   // read before any row changes note
    for (auto* row : rows)
        if (const auto to = moves.find (row->getRowNote()); to != moves.end())
            row->setRowNote (to->second);

    if (const auto to = moves.find ((int) track.state.getProperty (selectedRowID, -1)); to != moves.end())
        track.state.setProperty (selectedRowID, to->second, nullptr);
}

/** The beats one bar lasts where a clip starts (4 in 4/4). */
double barBeatsOf (te::Clip& clip)
{
    const auto& sig = clip.edit.tempoSequence.getTimeSigAt (clip.getPosition().getStart());
    return sig.numerator * 4.0 / sig.denominator;
}

/** A well-mixed 64-bit hash (splitmix64), for chance rolls that are the same every play. */
juce::uint64 mix (juce::uint64 x)
{
    x += 0x9e3779b97f4a7c15ull;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ull;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebull;
    return x ^ (x >> 31);
}
} // namespace

//==============================================================================
bool isBeatTrack (te::Track& track)
{
    return kindOf (track) == TrackKind::beat;
}

te::AudioTrack* addBeatTrack (te::Edit& edit)
{
    edit.ensureNumberOfAudioTracks (te::getAudioTracks (edit).size() + 1);
    auto* track = te::getAudioTracks (edit).getLast();

    juce::StringArray names;
    for (auto* other : te::getAudioTracks (edit))
        names.add (other->getName());
    int n = 1;
    while (names.contains ("Beat " + juce::String (n)))
        ++n;
    track->setName ("Beat " + juce::String (n));
    setKind (*track, TrackKind::beat);

    for (int i = 0; i < 4; ++i)
        addRow (*track);

    connectKeys (*track);
    ensureTrackColours (edit);
    return track;
}

//==============================================================================
juce::Array<SamplerPlugin*> rowsOf (te::Track& track)
{
    juce::Array<SamplerPlugin*> rows;
    if (isBeatTrack (track))
        for (auto* plugin : track.pluginList)
            if (auto* sampler = dynamic_cast<SamplerPlugin*> (plugin); sampler != nullptr && sampler->getRowNote() >= 0)
                rows.add (sampler);
    std::stable_sort (rows.begin(), rows.end(), [] (auto* a, auto* b) { return a->getRowNote() < b->getRowNote(); });
    return rows;
}

SamplerPlugin* rowFor (te::Track& track, int note)
{
    for (auto* row : rowsOf (track))
        if (row->getRowNote() == note)
            return row;
    return nullptr;
}

juce::String rowName (SamplerPlugin& sampler)
{
    switch (sampler.getStatus())
    {
        case SamplerPlugin::Status::empty:   return "Empty";
        case SamplerPlugin::Status::missing: return sampler.getReadout().text;
        case SamplerPlugin::Status::loading:
        case SamplerPlugin::Status::ready:   break;
    }
    return sampler.getSampleName();
}

SamplerPlugin* addRow (te::Track& track, int note, te::Plugin::Ptr from)
{
    const auto rows = rowsOf (track);
    if (note < 0)
        note = rows.isEmpty() ? firstRowNote : rows.getLast()->getRowNote() + 1;
    if (! isBeatTrack (track) || rows.size() >= maxRows || note > 127 || rowFor (track, note) != nullptr)
        return nullptr;

    auto plugin = from != nullptr ? from : track.edit.getPluginCache().createNewPlugin (SamplerPlugin::xmlTypeName, {});
    setRole (*plugin, PluginRole::device);
    auto* sampler = dynamic_cast<SamplerPlugin*> (plugin.get());
    sampler->setRowNote (note);

    // In the chain after any MIDI effects and the other rows, before any effects.
    int at = 0;
    while (at < track.pluginList.size() && isMidiEffect (*track.pluginList[at]))
        ++at;
    for (auto* row : rows)
        at = std::max (at, track.pluginList.indexOf (row) + 1);
    {
        const KeepRowChannels keep (track);
        track.pluginList.insertPlugin (plugin, at, nullptr);
    }
    joinRackAround (*plugin);
    return sampler;
}

void removeRow (SamplerPlugin& sampler)
{
    auto* track = sampler.getOwnerTrack();
    if (track == nullptr)
        return;

    const auto note = sampler.getRowNote();
    for (auto* clip : midiClipsOf (*track))
    {
        auto& sequence = clip->getSequence();
        for (int i = sequence.getNotes().size(); --i >= 0;)
            if (auto* n = sequence.getNotes()[i]; n->getNoteNumber() == note)
                sequence.removeNote (*n, &undoOf (track->edit));
        forEachStoredNote (*clip, [&] (juce::ValueTree notes, juce::ValueTree n)
        {
            if ((int) n[te::IDs::p] == note)
                notes.removeChild (n, &undoOf (track->edit));
        });
        updateNotes (*clip);
    }

    removeRowChannel (sampler);
    sampler.deleteFromParent();   // the selected row falls back to the lowest by itself (selectedRow)
}

void moveRow (SamplerPlugin& sampler, int index)
{
    auto* track = sampler.getOwnerTrack();
    if (track == nullptr)
        return;

    auto rows = rowsOf (*track);
    const auto from = rows.indexOf (&sampler);
    index = juce::jlimit (0, rows.size() - 1, index);
    if (from < 0 || from == index)
        return;

    std::vector<int> notes;
    for (auto* row : rows)
        notes.push_back (row->getRowNote());
    rows.move (from, index);

    std::map<int, int> moves;
    for (int i = 0; i < rows.size(); ++i)
        if (rows[i]->getRowNote() != notes[(size_t) i])
            moves[rows[i]->getRowNote()] = notes[(size_t) i];
    renumber (*track, moves);
}

void setRowNote (SamplerPlugin& sampler, int note)
{
    auto* track = sampler.getOwnerTrack();
    const auto old = sampler.getRowNote();
    if (track == nullptr || note == old || ! juce::isPositiveAndBelow (note, 128))
        return;

    std::map<int, int> moves { { old, note } };
    if (rowFor (*track, note) != nullptr)
        moves[note] = old;   // the row already there swaps places
    renumber (*track, moves);
}

juce::String dropSamples (te::Track& track, const juce::Array<juce::File>& files, SamplerPlugin* onto)
{
    return dropOnRows (track, files.size(), [&] (int i) { return RowSound { importSample (track.edit, files[i]), files[i].getFileNameWithoutExtension(), {} }; }, onto);
}

juce::String dropOnRows (te::Track& track, int count, const std::function<RowSound (int)>& soundAt, SamplerPlugin* onto)
{
    juce::String problem;
    SamplerPlugin* previous = nullptr;   // the row the last file went to: the next one goes above it
    for (int i = 0; i < count; ++i)
    {
        const auto replacing = previous == nullptr && onto != nullptr;
        if (! replacing && rowsOf (track).size() >= maxRows)   // before copying the file, so none is left unused
            return problem.isEmpty() ? "A beat track holds up to " + juce::String (maxRows) + " rows." : problem;

        const auto sound = soundAt (i);
        if (sound.sample.error.isNotEmpty())
        {
            problem = problem.isEmpty() ? sound.sample.error : problem;
            continue;
        }

        auto* row = replacing ? onto : addRow (track);
        if (row == nullptr)
            return "There's no free note above the top row.";
        if (! replacing && onto != nullptr)   // the rest go just above the row dropped on, in order
            moveRow (*row, rowsOf (track).indexOf (previous) + 1);
        row->setSample (sound.sample.path, sound.name);
        if (sound.shape != nullptr)
            sound.shape (*row);
        previous = row;
    }
    return problem;
}

void addRowsForNotes (te::Track& track)
{
    std::set<int> missing;
    for (auto* clip : midiClipsOf (track))
        for (auto* note : clip->getSequence().getNotes())
            if (rowFor (track, note->getNoteNumber()) == nullptr)
                missing.insert (note->getNoteNumber());
    for (auto* clip : midiClipsOf (track))
        forEachStoredNote (*clip, [&] (juce::ValueTree, juce::ValueTree note)
        {
            if (rowFor (track, (int) note[te::IDs::p]) == nullptr)
                missing.insert ((int) note[te::IDs::p]);
        });
    for (auto note : missing)
        addRow (track, note);
}

int selectedRow (te::Track& track)
{
    const int note = track.state.getProperty (selectedRowID, -1);
    if (rowFor (track, note) != nullptr)
        return note;
    const auto rows = rowsOf (track);
    return rows.isEmpty() ? -1 : rows.getFirst()->getRowNote();
}

void setSelectedRow (te::Track& track, int note)
{
    track.state.setProperty (selectedRowID, note, nullptr);
}

//==============================================================================
int stepsPerBeat (const te::MidiClip& clip)
{
    const int own = clip.state.getProperty (stepsPerBeatID, 4);
    return std::any_of (stepSizes.begin(), stepSizes.end(), [&] (auto& s) { return s.perBeat == own; }) ? own : 4;
}

void setStepsPerBeat (te::MidiClip& clip, int perBeat)
{
    if (perBeat == 4)
        clip.state.removeProperty (stepsPerBeatID, &undoOf (clip.edit));
    else
        clip.state.setProperty (stepsPerBeatID, perBeat, &undoOf (clip.edit));
}

double stepBeats (const te::MidiClip& clip) { return 1.0 / stepsPerBeat (clip); }

int stepsOf (const te::MidiClip& clip)
{
    const auto beats = loops (clip) ? loopBeats (clip).getLength() : extentBeats (const_cast<te::MidiClip&> (clip)).getLength();
    return std::max (1, (int) std::ceil (beats / stepBeats (clip) - tolerance));
}

double firstStepBeat (const te::MidiClip& clip)
{
    return loops (clip) ? loopBeats (clip).getStart() : extentBeats (const_cast<te::MidiClip&> (clip)).getStart();
}

te::MidiNote* stepNote (te::MidiClip& clip, int note, int step)
{
    const auto size = stepBeats (clip);
    const auto from = firstStepBeat (clip) + step * size;
    for (auto* n : clip.getSequence().getNotes())
    {
        const auto start = n->getStartBeat().inBeats();
        if (n->getNoteNumber() == note && start >= from - tolerance && start < from + size - tolerance)
            return n;
    }
    return nullptr;
}

bool isStepOn (te::MidiClip& clip, int note, int step)
{
    return stepNote (clip, note, step) != nullptr;
}

void setStepOn (te::MidiClip& clip, int note, int step, bool on)
{
    auto* um = &undoOf (clip.edit);
    if (on)
    {
        if (! isStepOn (clip, note, step))
            clip.getSequence().addNote (note, te::BeatPosition::fromBeats (firstStepBeat (clip) + step * stepBeats (clip)),
                                        te::BeatDuration::fromBeats (stepBeats (clip)), 100, 0, um);
        return;
    }
    while (auto* n = stepNote (clip, note, step))
        clip.getSequence().removeNote (*n, um);
    updateNotes (clip);
}

void fillRow (te::MidiClip& clip, int note, int every)
{
    for (int step = 0; step < stepsOf (clip); ++step)
        setStepOn (clip, note, step, step % every == 0);
}

void clearRow (te::MidiClip& clip, int note)
{
    auto& sequence = clip.getSequence();
    for (auto* n : juce::Array<te::MidiNote*> (sequence.getNotes()))
        if (n->getNoteNumber() == note)
            sequence.removeNote (*n, &undoOf (clip.edit));
    updateNotes (clip);
}

int stepAt (te::MidiClip& clip, te::TimePosition time)
{
    if (! clip.getEditTimeRange().contains (time))
        return -1;

    auto beat = clip.edit.tempoSequence.toBeats (time).inBeats() - contentOffsetBeats (clip);
    if (loops (clip))
    {
        const auto loop = loopBeats (clip);
        beat = loop.getStart() + std::fmod (std::fmod (beat - loop.getStart(), loop.getLength()) + loop.getLength(), loop.getLength());
    }
    const auto step = (int) std::floor ((beat - firstStepBeat (clip)) / stepBeats (clip) + tolerance);
    return juce::isPositiveAndBelow (step, stepsOf (clip)) ? step : -1;
}

double lengthInBars (te::MidiClip& clip)
{
    return stepsOf (clip) * stepBeats (clip) / barBeatsOf (clip);
}

namespace
{
void setLengthInBeats (te::MidiClip& clip, double beats)
{
    if (loops (clip))
    {
        const auto loop = loopBeats (clip);
        setLoopBeats (clip, { loop.getStart(), loop.getStart() + beats });
        return;
    }
    auto& tempo = clip.edit.tempoSequence;
    const auto start = clip.getPosition().getStart();
    clip.setEnd (tempo.toTime (tempo.toBeats (start) + te::BeatDuration::fromBeats (beats)), true);
}

// A clip's variations: a WWDVARIATIONS child with one VARIATION for each that isn't playing.
const juce::Identifier variationsID ("WWDVARIATIONS"), variationTreeID ("VARIATION"), variationID ("wwdVariation"), whichID ("which"),
    startID ("loopStart"), lengthID ("loopLength"), noteLayersTreeID ("WWDLAYERS");

juce::ValueTree variationTree (const te::MidiClip& clip, int which) { return clip.state.getChildWithName (variationsID).getChildWithProperty (whichID, which); }

/** Replaces `into`'s child of the type with a copy of `from`'s (none: takes it away). */
void copyChild (const juce::ValueTree& from, juce::ValueTree into, const juce::Identifier& type, juce::UndoManager* um)
{
    if (const auto old = into.getChildWithName (type); old.isValid())
        into.removeChild (old, um);
    if (const auto child = from.getChildWithName (type); child.isValid())
        into.addChild (child.createCopy(), -1, um);
}
} // namespace

void setLengthInBars (te::MidiClip& clip, int bars) { setLengthInBeats (clip, bars * barBeatsOf (clip)); }
void setLengthInSteps (te::MidiClip& clip, int steps) { setLengthInBeats (clip, juce::jlimit (1, mostSteps, steps) * stepBeats (clip)); }

int variationOf (const te::MidiClip& clip) { return juce::jlimit (0, maxVariations - 1, (int) clip.state.getProperty (variationID, 0)); }
bool hasVariation (const te::MidiClip& clip, int which) { return which == variationOf (clip) || variationTree (clip, which).isValid(); }
bool hasVariations (const te::MidiClip& clip) { return clip.state.getChildWithName (variationsID).getNumChildren() > 0; }

void showVariation (te::MidiClip& clip, int which)
{
    const auto now = variationOf (clip);
    if (which == now || ! juce::isPositiveAndBelow (which, maxVariations))
        return;
    auto* um = &undoOf (clip.edit);
    auto all = clip.state.getOrCreateChildWithName (variationsID, um);

    // The one playing is put away...
    juce::ValueTree kept (variationTreeID);
    kept.setProperty (whichID, now, nullptr);
    if (loops (clip))
    {
        kept.setProperty (startID, loopBeats (clip).getStart(), nullptr);
        kept.setProperty (lengthID, loopBeats (clip).getLength(), nullptr);
    }
    if (clip.state.hasProperty (stepsPerBeatID))
        kept.setProperty (stepsPerBeatID, clip.state[stepsPerBeatID], nullptr);
    juce::ValueTree notes (notesTreeID);
    for (const auto& child : clip.getSequence().state)
        notes.appendChild (child.createCopy(), nullptr);
    kept.appendChild (notes, nullptr);
    copyChild (clip.state, kept, noteLayersTreeID, nullptr);
    all.appendChild (kept, um);

    // ...and the other comes out, if there is one: a new one starts as this one.
    if (auto next = variationTree (clip, which); next.isValid())
    {
        auto sequence = clip.getSequence().state;
        sequence.removeAllChildren (um);
        for (const auto& child : next.getChildWithName (notesTreeID))
            sequence.appendChild (child.createCopy(), um);
        copyChild (next, clip.state, noteLayersTreeID, um);
        if (loops (clip) && next.hasProperty (lengthID))
            setLoopBeats (clip, { (double) next[startID], (double) next[startID] + (double) next[lengthID] });
        setStepsPerBeat (clip, next.getProperty (stepsPerBeatID, 4));
        all.removeChild (next, um);
    }
    clip.state.setProperty (variationID, which, um);
    clip.changed();
}

juce::String variationName (const te::Clip& clip)
{
    const auto* midi = dynamic_cast<const te::MidiClip*> (&clip);
    return midi != nullptr && hasVariations (*midi) ? "  " + juce::String::charToString ((juce::juce_wchar) ('A' + variationOf (*midi))) : juce::String();
}

void removeVariation (te::MidiClip& clip, int which)
{
    if (auto tree = variationTree (clip, which); tree.isValid())
        clip.state.getChildWithName (variationsID).removeChild (tree, &undoOf (clip.edit));
}

//==============================================================================
StepValueRange rangeOf (StepValue value)
{
    switch (value)
    {
        case StepValue::velocity: return { 1, 127, 100 };
        case StepValue::pitch:    return { -24, 24, 0 };
        case StepValue::chance:   return { 0, 100, 100 };
        case StepValue::release:  return { 1, 127, 64 };   // MIDI's "no release velocity" (midi-tools.md, DRAFT)
    }
    return {};
}

int getValue (const te::MidiNote& note, StepValue value)
{
    const auto range = rangeOf (value);
    switch (value)
    {
        case StepValue::velocity: return note.getVelocity();
        case StepValue::pitch:    return juce::jlimit (range.min, range.max, (int) note.state.getProperty (pitchID, range.defaultValue));
        case StepValue::chance:   return juce::jlimit (range.min, range.max, (int) note.state.getProperty (chanceID, range.defaultValue));
        case StepValue::release:  return juce::jlimit (range.min, range.max, (int) note.state.getProperty (releaseID, range.defaultValue));
    }
    return 0;
}

void setValue (te::MidiNote& note, StepValue value, int newValue, juce::UndoManager* um)
{
    const auto range = rangeOf (value);
    newValue = juce::jlimit (range.min, range.max, newValue);
    switch (value)
    {
        case StepValue::velocity: note.setVelocity (newValue, um); return;
        case StepValue::pitch:    break;
        case StepValue::chance:   break;
        case StepValue::release:  break;
    }
    const auto& id = value == StepValue::pitch ? pitchID : value == StepValue::chance ? chanceID : releaseID;
    if (newValue == range.defaultValue)
        note.state.removeProperty (id, um);
    else
        note.state.setProperty (id, newValue, um);
}

juce::int64 chanceSeed (const te::Clip& clip)
{
    return clip.state[chanceSeedID].toString().getLargeIntValue();
}

void newChanceRoll (te::Clip& clip)
{
    clip.state.setProperty (chanceSeedID, juce::String (juce::Random::getSystemRandom().nextInt64()), &undoOf (clip.edit));
    clip.changed();   // the arrangement redraws; BeatPropertyWatcher restarts playback
}

BeatPropertyWatcher::BeatPropertyWatcher (te::Edit& e) : edit (e), state (e.state)
{
    state.addListener (this);
}

BeatPropertyWatcher::~BeatPropertyWatcher()
{
    state.removeListener (this);
}

void BeatPropertyWatcher::valueTreePropertyChanged (juce::ValueTree& tree, const juce::Identifier& id)
{
    if ((isGrooveProperty (id) || isEarlyNotesProperty (id) || isOwnTimeProperty (id) || isLaneOptionsProperty (id) || id == chanceSeedID) && te::Clip::isClipState (tree))
        edit.restartPlayback();
    else if (isGrooveTree (tree) || isDrivenTree (tree) || (isNoteLinesProperty (id) && tree.hasType (te::IDs::PLUGIN)))
        edit.restartPlayback();
}

void BeatPropertyWatcher::valueTreeChildAdded (juce::ValueTree&, juce::ValueTree& child)
{
    if (! drivingSources (child).empty())   // a drive, or what holds some: the last one goes with its list, and undo brings that back
        edit.restartPlayback();
}

void BeatPropertyWatcher::valueTreeChildRemoved (juce::ValueTree&, juce::ValueTree& child, int)
{
    if (! drivingSources (child).empty())
        edit.restartPlayback();
}

void BeatPropertyWatcher::valueTreeChildOrderChanged (juce::ValueTree& parent, int, int)
{
    if (std::any_of (parent.begin(), parent.end(), [] (const auto& child) { return isDrivenTree (child); }))   // an adjustment moved past another
        edit.restartPlayback();
}

bool usesChance (te::MidiClip& clip)
{
    for (auto* note : clip.getSequence().getNotes())
        if (getValue (*note, StepValue::chance) < 100)
            return true;
    return false;
}

int chanceRoll (juce::int64 seed, double beat, int note)
{
    const auto at = (juce::uint64) juce::roundToInt (beat * 960.0);   // ticks, so the float beat rolls the same every time
    return (int) (mix (mix (mix ((juce::uint64) seed) ^ at) ^ (juce::uint64) note) % 100);
}

//==============================================================================
void setAsideOldPatterns (juce::ValueTree& songState)
{
    std::function<void (juce::ValueTree)> visit = [&] (juce::ValueTree tree)
    {
        for (auto child : tree)
            visit (child);

        auto player = tree.getChildWithProperty (te::IDs::type, "wwdPatternPlayer");
        if (! tree.hasType (te::IDs::TRACK) || ! player.isValid())
            return;

        // Rows: the Samplers after the player, in chain order, on notes 36 upward.
        int k = 0;
        for (auto child : tree)
        {
            if (child.hasType (te::IDs::PLUGIN) && child[te::IDs::type].toString() == SamplerPlugin::xmlTypeName)
            {
                child.removeProperty ("channel", nullptr);
                child.setProperty ("rowNote", firstRowNote + k++, nullptr);
            }
        }
        tree.removeChild (player, nullptr);
        juce::ValueTree old (oldPatternsID);
        old.appendChild (player, nullptr);
        tree.appendChild (old, nullptr);
    };
    visit (songState);
}

void migrateBeats (te::Edit& edit)
{
    for (auto* track : te::getAudioTracks (edit))
    {
        const auto old = track->state.getChildWithName (oldPatternsID);
        if (! old.isValid())
            continue;

        const auto player = old.getChild (0);
        std::map<juce::String, int> rowNotes;   // by the old row Sampler's item ID
        for (auto* row : rowsOf (*track))
            rowNotes[row->itemID.toString()] = row->getRowNote();

        auto& tempo = edit.tempoSequence;
        for (auto* clip : midiClipsOf (*track))
        {
            const auto pattern = player.getChildWithProperty (idID, clip->state[patternID]);
            if (! clip->state.hasProperty (patternID))
                continue;

            for (const auto& row : pattern)
            {
                const auto note = rowNotes.find (row[samplerID].toString());
                if (! row.hasType (rowTreeID) || note == rowNotes.end())
                    continue;

                const auto on = row[onID].toString();
                const auto valuesOf = [&] (const juce::Identifier& id, StepValue value)
                {
                    std::vector<int> values ((size_t) oldPatternSteps, rangeOf (value).defaultValue);
                    const auto tokens = juce::StringArray::fromTokens (row[id].toString(), ",", {});
                    for (int i = 0; i < std::min (oldPatternSteps, tokens.size()); ++i)
                        values[(size_t) i] = tokens[i].getIntValue();
                    return values;
                };
                const auto velocity = valuesOf (velocityID, StepValue::velocity), pitch = valuesOf (pitchID, StepValue::pitch),
                           chance = valuesOf (chanceID, StepValue::chance);

                for (int step = 0; step < std::min (oldPatternSteps, on.length()); ++step)
                {
                    if (on[step] != '1')
                        continue;
                    auto* n = clip->getSequence().addNote (note->second, te::BeatPosition::fromBeats (step * oldStepBeats),
                                                           te::BeatDuration::fromBeats (oldStepBeats), velocity[(size_t) step], 0, nullptr);
                    setValue (*n, StepValue::pitch, pitch[(size_t) step], nullptr);
                    setValue (*n, StepValue::chance, chance[(size_t) step], nullptr);
                }
            }

            // Loop on over the 16 steps, the clip's offset kept (inside one loop: the old steps repeated the same way).
            const auto start = clip->getPosition().getStart();
            const auto loopLength = oldPatternSteps * oldStepBeats;
            const auto offsetBeats = std::fmod ((tempo.toBeats (start) - tempo.toBeats (start - clip->getPosition().getOffset())).inBeats(), loopLength);
            clip->setLoopRangeBeats ({ te::BeatPosition(), te::BeatPosition::fromBeats (loopLength) });
            clip->setOffset (start - tempo.toTime (tempo.toBeats (start) - te::BeatDuration::fromBeats (offsetBeats)));
            clip->state.setProperty (swingID, pattern[swingID], nullptr);   // migrateSwing makes it a groove
            clip->setName (pattern[nameID].toString());
            clip->state.removeProperty (patternID, nullptr);
        }
        track->state.removeChild (old, nullptr);
    }
}
} // namespace wwd
