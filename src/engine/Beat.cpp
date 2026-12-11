#include "Beat.h"
#include "Devices.h"
#include "Mixer.h"
#include "Song.h"

namespace wwd
{
namespace
{
// Our properties and children (docs/systems/beat.md).
const juce::Identifier patternTreeID ("PATTERN"), rowTreeID ("ROW"), idID ("id"), nameID ("name"),
    stepsID ("steps"), swingID ("swing"), samplerID ("sampler"), onID ("on"), selectedRowID ("selectedRow"),
    currentPatternID ("currentPattern"), patternID ("pattern"), chanceSeedID ("chanceSeed");

constexpr double auditionSeconds = 0.25;   // an audition note's length (As played rows)

juce::Identifier valueID (StepValue value)
{
    switch (value)
    {
        case StepValue::velocity: return "velocity";
        case StepValue::pitch:    return "pitch";
        case StepValue::chance:   return "chance";
    }
    return {};
}

juce::String samplerKey (SamplerPlugin& sampler) { return sampler.itemID.toString(); }

juce::ValueTree rowFor (const juce::ValueTree& pattern, SamplerPlugin& sampler)
{
    return pattern.getChildWithProperty (samplerID, samplerKey (sampler));
}

juce::ValueTree rowForEditing (juce::ValueTree pattern, SamplerPlugin& sampler, juce::UndoManager* um)
{
    auto row = rowFor (pattern, sampler);
    if (! row.isValid())
    {
        row = juce::ValueTree (rowTreeID);
        row.setProperty (samplerID, samplerKey (sampler), nullptr);
        pattern.appendChild (row, um);
    }
    return row;
}

/** The row's 16 on/off flags as "0"/"1" characters (a missing or short "on" pads with off). */
juce::String stepsOf (const juce::ValueTree& row)
{
    return row[onID].toString().paddedRight ('0', patternSteps).substring (0, patternSteps);
}

std::vector<int> valuesOf (const juce::ValueTree& row, StepValue value)
{
    std::vector<int> values ((size_t) patternSteps, rangeOf (value).defaultValue);
    const auto tokens = juce::StringArray::fromTokens (row[valueID (value)].toString(), ",", {});
    for (int i = 0; i < std::min (patternSteps, tokens.size()); ++i)
        values[(size_t) i] = juce::jlimit (rangeOf (value).min, rangeOf (value).max, tokens[i].getIntValue());
    return values;
}

/** A well-mixed 64-bit hash (splitmix64), for chance rolls that are the same every play. */
juce::uint64 mix (juce::uint64 x)
{
    x += 0x9e3779b97f4a7c15ull;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ull;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebull;
    return x ^ (x >> 31);
}

int chanceRoll (juce::int64 seed, juce::int64 repeat, juce::uint64 row, int step)   // 0-99
{
    return (int) (mix (mix (mix ((juce::uint64) seed) ^ (juce::uint64) repeat) ^ row ^ ((juce::uint64) step << 48)) % 100);
}

/** Row channels follow chain order: row k listens on channel k + 1. */
void renumberRows (te::Track& track)
{
    const auto rows = rowsOf (track);
    for (int i = 0; i < rows.size(); ++i)
        if (rows[i]->getChannel() != i + 1)
            rows[i]->setChannel (i + 1);
}

/** The lowest "Pattern N" name no pattern on the track has. */
juce::String nextPatternName (te::Track& track)
{
    juce::StringArray names;
    for (const auto& pattern : patternsOf (track))
        names.add (pattern[nameID].toString());
    int n = 1;
    while (names.contains ("Pattern " + juce::String (n)))
        ++n;
    return "Pattern " + juce::String (n);
}
} // namespace

//==============================================================================
const char* PatternPlayerPlugin::xmlTypeName = "wwdPatternPlayer";

PatternPlayerPlugin::PatternPlayerPlugin (te::PluginCreationInfo info) : te::Plugin (info)
{
    keysChannel = (int) state[selectedRowID] + 1;
}

PatternPlayerPlugin::~PatternPlayerPlugin()
{
    notifyListenersOfDeletion();
}

void PatternPlayerPlugin::valueTreePropertyChanged (juce::ValueTree& tree, const juce::Identifier& id)
{
    if (tree == state && id == selectedRowID)
        keysChannel = (int) state[selectedRowID] + 1;
    te::Plugin::valueTreePropertyChanged (tree, id);
}

void PatternPlayerPlugin::rebuildSchedule()
{
    watcher.cancelPendingUpdate();
    if (getOwnerTrack() != nullptr)
        schedule.set (std::make_unique<Schedule> (buildSchedule (*getOwnerTrack())));
}

void PatternPlayerPlugin::audition (int channel, int note, int velocity)
{
    const auto scope = auditionFifo.write (1);
    if (scope.blockSize1 > 0)
        auditions[(size_t) scope.startIndex1] = { channel, note, velocity };
}

void PatternPlayerPlugin::initialise (const te::PluginInitialisationInfo&)
{
    reset();
}

void PatternPlayerPlugin::reset()
{
    wasPlaying = false;
    keyChannels.fill (0);
}

void PatternPlayerPlugin::applyToBuffer (const te::PluginRenderContext& fc)
{
    auto* midi = fc.bufferForMidiMessages;
    if (midi == nullptr)
        return;

    SCOPED_REALTIME_CHECK
    const auto blockSeconds = fc.bufferNumSamples / sampleRate;
    const auto sizeBefore = midi->size();   // adding may grow the engine's MIDI buffer, as its own merges do; it keeps that size

    // The keys play the selected row; a key's note-off goes to the row its note-on went to. (A beat track's clips
    // hold no notes and it doesn't record, so all incoming MIDI is the keys.)
    for (auto& m : *midi)
    {
        if (m.getChannel() <= 0)
            continue;
        auto& keyChannel = keyChannels[(size_t) (m.isNoteOnOrOff() ? m.getNoteNumber() : 0)];
        if (m.isNoteOn())
            keyChannel = keysChannel.load();
        m.setChannel (m.isNoteOff() && keyChannel > 0 ? keyChannel : keysChannel.load());
    }

    // Audition notes start now; their note-offs follow a moment later.
    for (auto& pending : pendingOffs)
    {
        if (pending.secondsLeft < 0.0)
            continue;
        if (pending.secondsLeft < blockSeconds)
        {
            midi->addMidiMessage (juce::MidiMessage::noteOff (pending.channel, pending.note), pending.secondsLeft, {});
            pending.secondsLeft = -1.0;
        }
        else
        {
            pending.secondsLeft -= blockSeconds;
        }
    }

    auditionFifo.read (auditionFifo.getNumReady()).forEach ([&] (int index)
    {
        const auto& a = auditions[(size_t) index];
        midi->addMidiMessage (juce::MidiMessage::noteOn (a.channel, a.note, (juce::uint8) a.velocity), 0.0, {});
        for (auto& pending : pendingOffs)
        {
            if (pending.secondsLeft < 0.0)
            {
                pending = { a.channel, a.note, auditionSeconds };
                break;
            }
        }
    });

    // Stopping or jumping (a seek, or the loop wrapping) silences the rows; playing sends the steps in this block.
    const auto start = fc.editTime.getStart().inSeconds(), end = fc.editTime.getEnd().inSeconds();
    if (wasPlaying && (! fc.isPlaying || std::abs (start - lastEnd) > 1.0e-6))
        midi->isAllNotesOff = true;
    wasPlaying = fc.isPlaying;
    lastEnd = end;

    if (const auto* notes = schedule.acquire(); notes != nullptr && fc.isPlaying)
    {
        auto it = std::lower_bound (notes->begin(), notes->end(), start, [] (const ScheduledNote& n, double t) { return n.time < t; });
        for (; it != notes->end() && it->time < end; ++it)
        {
            const auto m = it->on ? juce::MidiMessage::noteOn (it->channel, it->note, (juce::uint8) it->velocity)
                                  : juce::MidiMessage::noteOff (it->channel, it->note);
            midi->addMidiMessage (m, it->time - start, {});
        }
    }
    schedule.release();

    if (midi->size() != sizeBefore)
        midi->sortByTimestamp();
}

//==============================================================================
bool isBeatTrack (te::Track& track)
{
    return kindOf (track) == TrackKind::beat;
}

PatternPlayerPlugin* playerOf (te::Track& track)
{
    return track.pluginList.getPluginsOfType<PatternPlayerPlugin>().getFirst();
}

juce::Array<SamplerPlugin*> rowsOf (te::Track& track)
{
    juce::Array<SamplerPlugin*> rows;
    if (isBeatTrack (track))
        for (auto* plugin : track.pluginList)
            if (auto* sampler = dynamic_cast<SamplerPlugin*> (plugin))
                rows.add (sampler);
    return rows;
}

void setBeatTracksArmed (te::Edit& edit, bool armed)
{
    for (auto* track : te::getAudioTracks (edit))
        if (isBeatTrack (*track) && isArmed (*track) != armed)
            setArmed (*track, armed);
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

    auto player = edit.getPluginCache().createNewPlugin (PatternPlayerPlugin::xmlTypeName, {});
    setRole (*player, PluginRole::hidden);
    track->pluginList.insertPlugin (player, 0, nullptr);

    addPattern (*track);
    for (int i = 0; i < 4; ++i)
        addRow (*track);

    te::tempo::BarsAndBeats fourBars;
    fourBars.bars = 4;
    addPatternClip (*track, 1, { te::TimePosition(), edit.tempoSequence.toTime (fourBars) });
    connectKeys (*track);
    ensureTrackColours (edit);
    return track;
}

SamplerPlugin* addRow (te::Track& track)
{
    const auto rows = rowsOf (track);
    auto* player = playerOf (track);
    if (rows.size() >= maxRows || player == nullptr)
        return nullptr;

    auto plugin = track.edit.getPluginCache().createNewPlugin (SamplerPlugin::xmlTypeName, {});
    setRole (*plugin, PluginRole::device);
    const auto after = rows.isEmpty() ? static_cast<te::Plugin*> (player) : rows.getLast();
    track.pluginList.insertPlugin (plugin, track.pluginList.indexOf (after) + 1, nullptr);
    renumberRows (track);
    return dynamic_cast<SamplerPlugin*> (plugin.get());
}

juce::String dropSamples (te::Track& track, const juce::Array<juce::File>& files, SamplerPlugin* onto)
{
    juce::String problem;
    SamplerPlugin* previous = nullptr;   // the row the last file went to: the next one goes below it
    for (const auto& file : files)
    {
        const auto replacing = previous == nullptr && onto != nullptr;
        if (! replacing && rowsOf (track).size() >= maxRows)   // before copying the file, so none is left unused
            return problem.isEmpty() ? "A beat track holds up to " + juce::String (maxRows) + " rows." : problem;

        const auto imported = importSample (track.edit, file);
        if (imported.error.isNotEmpty())
        {
            problem = problem.isEmpty() ? imported.error : problem;
            continue;
        }

        auto* row = replacing ? onto : addRow (track);
        if (! replacing && onto != nullptr)   // the rest go below the row dropped on
        {
            const auto rows = rowsOf (track);
            moveRow (*row, rows.indexOf (previous) + 1 - rows.indexOf (row));
        }
        row->setSample (imported.path, file.getFileNameWithoutExtension());
        previous = row;
    }
    return problem;
}

void removeRow (SamplerPlugin& sampler)
{
    auto* track = sampler.getOwnerTrack();
    if (track == nullptr)
        return;

    auto* um = &sampler.edit.getUndoManager();
    for (auto pattern : patternsOf (*track))
        if (auto row = rowFor (pattern, sampler); row.isValid())
            pattern.removeChild (row, um);

    const te::Track::Ptr keep (track);
    sampler.deleteFromParent();
    renumberRows (*track);
    setSelectedRow (*track, std::min (selectedRow (*track), std::max (0, rowsOf (*track).size() - 1)));
}

void moveRow (SamplerPlugin& sampler, int delta)
{
    auto* track = sampler.getOwnerTrack();
    if (track == nullptr)
        return;

    const auto rows = rowsOf (*track);
    const auto from = rows.indexOf (&sampler);
    const auto to = from + delta;
    if (from < 0 || to < 0 || to >= rows.size())
        return;

    auto parent = sampler.state.getParent();
    parent.moveChild (parent.indexOf (sampler.state), parent.indexOf (rows[to]->state), &sampler.edit.getUndoManager());
    renumberRows (*track);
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

int selectedRow (te::Track& track)
{
    auto* player = playerOf (track);
    return player != nullptr ? (int) player->state[selectedRowID] : 0;
}

void setSelectedRow (te::Track& track, int row)
{
    if (auto* player = playerOf (track))
        player->state.setProperty (selectedRowID, row, nullptr);
}

//==============================================================================
juce::Array<juce::ValueTree> patternsOf (te::Track& track)
{
    juce::Array<juce::ValueTree> patterns;
    if (auto* player = playerOf (track))
        for (const auto& child : player->state)
            if (child.hasType (patternTreeID))
                patterns.add (child);
    return patterns;
}

juce::ValueTree findPattern (te::Track& track, int id)
{
    for (const auto& pattern : patternsOf (track))
        if ((int) pattern[idID] == id)
            return pattern;
    return {};
}

juce::ValueTree currentPattern (te::Track& track)
{
    auto* player = playerOf (track);
    if (player == nullptr)
        return {};
    if (auto pattern = findPattern (track, (int) player->state[currentPatternID]); pattern.isValid())
        return pattern;
    return patternsOf (track).getFirst();
}

void setCurrentPattern (te::Track& track, int id)
{
    if (auto* player = playerOf (track))
        player->state.setProperty (currentPatternID, id, nullptr);
}

int addPattern (te::Track& track, const juce::ValueTree& copyOf)
{
    auto* player = playerOf (track);
    if (player == nullptr)
        return 0;

    int id = 1;
    for (const auto& pattern : patternsOf (track))
        id = std::max (id, (int) pattern[idID] + 1);

    auto pattern = copyOf.isValid() ? copyOf.createCopy()
                                    : juce::ValueTree (patternTreeID).setProperty (stepsID, patternSteps, nullptr).setProperty (swingID, 0, nullptr);
    pattern.setProperty (idID, id, nullptr).setProperty (nameID, nextPatternName (track), nullptr);
    player->state.appendChild (pattern, &track.edit.getUndoManager());
    return id;
}

void renamePattern (te::Track& track, int id, const juce::String& name)
{
    if (auto pattern = findPattern (track, id); pattern.isValid())
        pattern.setProperty (nameID, name, &track.edit.getUndoManager());
}

juce::String patternName (const juce::ValueTree& pattern)
{
    return pattern[nameID].toString();
}

int patternId (const juce::ValueTree& pattern)
{
    return (int) pattern[idID];
}

int clipsUsing (te::Track& track, int id)
{
    int count = 0;
    if (auto* clipTrack = dynamic_cast<te::ClipTrack*> (&track))
        for (auto* clip : clipTrack->getClips())
            count += isPatternClip (*clip) && patternIdOf (*clip) == id ? 1 : 0;
    return count;
}

bool deletePattern (te::Track& track, int id)
{
    auto pattern = findPattern (track, id);
    if (! pattern.isValid() || clipsUsing (track, id) > 0 || patternsOf (track).size() < 2)
        return false;
    pattern.getParent().removeChild (pattern, &track.edit.getUndoManager());
    return true;
}

StepValueRange rangeOf (StepValue value)
{
    switch (value)
    {
        case StepValue::velocity: return { 1, 127, 100 };
        case StepValue::pitch:    return { -24, 24, 0 };
        case StepValue::chance:   return { 0, 100, 100 };
    }
    return {};
}

bool isStepOn (const juce::ValueTree& pattern, SamplerPlugin& sampler, int step)
{
    return stepsOf (rowFor (pattern, sampler))[step] == '1';
}

void setStepOn (juce::ValueTree pattern, SamplerPlugin& sampler, int step, bool on, juce::UndoManager* um)
{
    auto row = rowForEditing (pattern, sampler, um);
    const auto steps = stepsOf (row).replaceSection (step, 1, on ? "1" : "0");
    row.setProperty (onID, steps, um);
}

int getStepValue (const juce::ValueTree& pattern, SamplerPlugin& sampler, StepValue value, int step)
{
    return valuesOf (rowFor (pattern, sampler), value)[(size_t) step];
}

void setStepValue (juce::ValueTree pattern, SamplerPlugin& sampler, StepValue value, int step, int newValue, juce::UndoManager* um)
{
    auto row = rowForEditing (pattern, sampler, um);
    auto values = valuesOf (row, value);
    values[(size_t) step] = juce::jlimit (rangeOf (value).min, rangeOf (value).max, newValue);
    juce::StringArray text;
    for (auto v : values)
        text.add (juce::String (v));
    row.setProperty (valueID (value), text.joinIntoString (","), um);
}

float getSwing (const juce::ValueTree& pattern)                                 { return (float) pattern[swingID]; }
void setSwing (juce::ValueTree pattern, float percent, juce::UndoManager* um)   { pattern.setProperty (swingID, juce::jlimit (0.0f, 100.0f, percent), um); }

//==============================================================================
bool isPatternClip (te::Clip& clip)
{
    return dynamic_cast<te::MidiClip*> (&clip) != nullptr && clip.state.hasProperty (patternID);
}

int patternIdOf (te::Clip& clip)
{
    return (int) clip.state[patternID];
}

te::MidiClip* addPatternClip (te::AudioTrack& track, int id, te::TimeRange range)
{
    auto clip = track.insertMIDIClip (patternName (findPattern (track, id)), range, nullptr);
    if (clip != nullptr)
    {
        setClipPattern (*clip, id);
        newChanceRoll (*clip);
    }
    return clip.get();
}

te::TimeRange patternClipRangeAt (te::Edit& edit, te::TimePosition time)
{
    auto& tempo = edit.tempoSequence;
    auto bar = tempo.toBarsAndBeats (te::TimePosition::fromSeconds (std::max (0.0, time.inSeconds())));
    bar.beats = {};
    const auto barStart = tempo.toTime (bar);
    return { barStart, tempo.toTime (tempo.toBeats (barStart) + te::BeatDuration::fromBeats (patternSteps * stepBeats)) };
}

void setClipPattern (te::Clip& clip, int id)
{
    clip.state.setProperty (patternID, id, &clip.edit.getUndoManager());
}

void makeUnique (te::Clip& clip)
{
    if (auto* track = clip.getTrack(); track != nullptr && isPatternClip (clip))
        setClipPattern (clip, addPattern (*track, findPattern (*track, patternIdOf (clip))));
}

void newChanceRoll (te::Clip& clip)
{
    clip.state.setProperty (chanceSeedID, juce::String (juce::Random::getSystemRandom().nextInt64()), &clip.edit.getUndoManager());
}

int stepAt (te::Clip& clip, te::TimePosition time)
{
    if (! clip.getEditTimeRange().contains (time))
        return -1;
    const auto beat = clip.getContentBeatAtTime (time).inBeats();
    const auto k = (juce::int64) std::floor (beat / stepBeats + 1.0e-9);
    return (int) (((k % patternSteps) + patternSteps) % patternSteps);
}

Schedule buildSchedule (te::Track& track)
{
    Schedule notes;
    auto* clipTrack = dynamic_cast<te::ClipTrack*> (&track);
    if (clipTrack == nullptr)
        return notes;

    const auto rows = rowsOf (track);
    for (auto* clip : clipTrack->getClips())
    {
        const auto pattern = isPatternClip (*clip) ? findPattern (track, patternIdOf (*clip)) : juce::ValueTree();
        if (! pattern.isValid())
            continue;

        const auto seed = clip->state[chanceSeedID].toString().getLargeIntValue();
        const auto swingBeats = getSwing (pattern) / 100.0 * stepBeats / 3.0;   // 100%: the second 16th on the triplet
        const auto range = clip->getEditTimeRange();
        const auto firstBeat = clip->getContentBeatAtTime (range.getStart()).inBeats();
        const auto endBeat = clip->getContentBeatAtTime (range.getEnd()).inBeats();
        const auto timeOf = [&] (double beat) { return clip->getTimeOfContentBeat (te::BeatPosition::fromBeats (beat)).inSeconds(); };

        for (int r = 0; r < rows.size(); ++r)
        {
            auto& sampler = *rows[r];
            const auto row = rowFor (pattern, sampler);
            const auto on = stepsOf (row);
            if (! on.containsChar ('1'))
                continue;

            const auto velocity = valuesOf (row, StepValue::velocity), pitch = valuesOf (row, StepValue::pitch),
                       chance = valuesOf (row, StepValue::chance);

            for (auto k = (juce::int64) std::ceil (firstBeat / stepBeats - 1.0e-9); (double) k * stepBeats < endBeat - 1.0e-9; ++k)
            {
                const auto repeat = (k >= 0 ? k : k - patternSteps + 1) / patternSteps;
                const auto step = (int) (k - repeat * patternSteps);
                if (on[step] != '1')
                    continue;
                if (chance[(size_t) step] < 100
                    && chanceRoll (seed, repeat, (juce::uint64) sampler.itemID.getRawID(), step) >= chance[(size_t) step])
                    continue;

                // Odd steps are late by the swing; a note lasts until the next step starts.
                const auto startOf = [&] (juce::int64 i) { return (double) i * stepBeats + (i % 2 != 0 ? swingBeats : 0.0); };
                const auto note = juce::jlimit (0, 127, 60 + pitch[(size_t) step]);
                notes.push_back ({ timeOf (startOf (k)), r + 1, note, velocity[(size_t) step], true });
                notes.push_back ({ timeOf (startOf (k + 1)), r + 1, note, 0, false });
            }
        }
    }

    // By time; at the same time a note-off goes first, so a step right after the same note retriggers it.
    std::sort (notes.begin(), notes.end(), [] (auto& a, auto& b) { return a.time != b.time ? a.time < b.time : ! a.on && b.on; });
    return notes;
}
} // namespace wwd
