#include "Notes.h"
#include "Beat.h"
#include "Grid.h"

namespace wwd
{
namespace
{
NoteId idOf (const te::MidiNote& n) { return (NoteId) reinterpret_cast<std::intptr_t> (&n); }

Note noteOf (const te::MidiNote& n)
{
    return { idOf (n), n.getStartBeat().inBeats(), n.getLengthBeats().inBeats(), n.getNoteNumber(), n.getVelocity() };
}
} // namespace

ClipNotes::ClipNotes (te::MidiClip& c) : clip (&c) {}

te::MidiNote* ClipNotes::find (NoteId id) const
{
    for (auto* n : clip->getSequence().getNotes())
        if (idOf (*n) == id)
            return n;
    return nullptr;
}

std::vector<Note> ClipNotes::notes() const
{
    std::vector<Note> list;
    for (auto* n : clip->getSequence().getNotes())
        list.push_back (noteOf (*n));
    return list;
}

NoteId ClipNotes::add (Note note)
{
    auto* n = clip->getSequence().addNote (note.pitch, te::BeatPosition::fromBeats (note.start), te::BeatDuration::fromBeats (note.length),
                                          note.velocity, 0, &clip->edit.getUndoManager());
    return n != nullptr ? idOf (*n) : 0;
}

std::vector<NoteId> ClipNotes::change (const std::vector<Note>& changes)
{
    auto* undo = &clip->edit.getUndoManager();
    std::vector<NoteId> ids;
    for (const auto& c : changes)
    {
        ids.push_back (c.id);
        if (auto* n = find (c.id))
        {
            n->setStartAndLength (te::BeatPosition::fromBeats (c.start), te::BeatDuration::fromBeats (c.length), undo);
            n->setNoteNumber (c.pitch, undo);
            n->setVelocity (c.velocity, undo);
        }
    }
    return ids;
}

void ClipNotes::remove (const std::vector<NoteId>& ids)
{
    for (auto id : ids)
        if (auto* n = find (id))
            clip->getSequence().removeNote (*n, &clip->edit.getUndoManager());
}

juce::Range<double> ClipNotes::range() const
{
    const auto position = clip->getPosition();
    return { clip->getContentBeatAtTime (position.getStart()).inBeats(), clip->getContentBeatAtTime (position.getEnd()).inBeats() };
}

double ClipNotes::songOffset() const
{
    return clip->getContentStartBeat().inBeats();
}

te::AudioTrack* ClipNotes::track() const
{
    return dynamic_cast<te::AudioTrack*> (clip->getTrack());
}

void ClipNotes::audition (int pitch, int velocity)
{
    // Tracktion's guide notes: it lets go after 100 ms itself, on the track's own timer.
    if (auto* t = track())
        t->playGuideNote (pitch, te::MidiChannel (1), juce::jlimit (1, 127, velocity), true, true, true);
}

//==============================================================================
PatternNotes::PatternNotes (te::AudioTrack& t, int patternId, te::Clip* c) : beatTrack (&t), pattern (patternId), clip (c) {}

juce::ValueTree PatternNotes::patternTree() const { return findPattern (*beatTrack, pattern); }

double PatternNotes::songOffset() const
{
    return clip != nullptr ? beatTrack->edit.tempoSequence.toBeats (clip->getPosition().getStart()).inBeats() : 0.0;
}

int PatternNotes::laneOf (int row) const
{
    const auto rows = rowsOf (*beatTrack).size();
    return juce::isPositiveAndBelow (row, rows) ? rows - 1 - row : -1;   // the first row on top
}

SamplerPlugin* PatternNotes::rowAt (int lane) const
{
    const auto rows = rowsOf (*beatTrack);
    return rows[rows.size() - 1 - lane];
}

namespace
{
int stepOf (double beats) { return juce::jlimit (0, patternSteps - 1, juce::roundToInt (beats / stepBeats)); }
} // namespace

std::vector<Note> PatternNotes::notes() const
{
    const auto p = patternTree();
    const auto rows = rowsOf (*beatTrack);
    std::vector<Note> list;
    for (int r = 0; r < rows.size(); ++r)
        for (int step = 0; step < patternSteps; ++step)
            if (isStepOn (p, *rows[r], step))
                list.push_back ({ r * patternSteps + step, step * stepBeats, stepBeats, laneOf (r),
                                  getStepValue (p, *rows[r], StepValue::velocity, step) });
    return list;
}

void PatternNotes::set (const Note& n, Carried carried)
{
    auto* row = rowAt (n.pitch);
    if (row == nullptr)
        return;
    auto p = patternTree();
    auto* undo = &beatTrack->edit.getUndoManager();
    const auto step = stepOf (n.start);
    setStepOn (p, *row, step, true, undo);
    setStepValue (p, *row, StepValue::velocity, step, n.velocity, undo);
    setStepValue (p, *row, StepValue::pitch, step, carried.pitch, undo);
    setStepValue (p, *row, StepValue::chance, step, carried.chance, undo);
}

NoteId PatternNotes::add (Note n)
{
    set (n, { rangeOf (StepValue::pitch).defaultValue, rangeOf (StepValue::chance).defaultValue });
    const auto row = rowsOf (*beatTrack).size() - 1 - n.pitch;
    return row * patternSteps + stepOf (n.start);
}

std::vector<NoteId> PatternNotes::change (const std::vector<Note>& changes)
{
    // All the old steps off first, then the new ones on, so notes moved onto each other's steps don't clash halfway.
    // A moved step keeps its Pitch and chance.
    const auto p = patternTree();
    const auto rows = rowsOf (*beatTrack);
    std::vector<Carried> carried;
    std::vector<NoteId> old;
    for (const auto& c : changes)
    {
        auto& row = *rows[(int) (c.id / patternSteps)];   // ids come from this pattern's notes
        const auto step = (int) (c.id % patternSteps);
        carried.push_back ({ getStepValue (p, row, StepValue::pitch, step), getStepValue (p, row, StepValue::chance, step) });
        old.push_back (c.id);
    }
    remove (old);
    std::vector<NoteId> ids;
    for (size_t i = 0; i < changes.size(); ++i)
    {
        set (changes[i], carried[i]);
        ids.push_back ((rows.size() - 1 - changes[i].pitch) * patternSteps + stepOf (changes[i].start));
    }
    return ids;
}

void PatternNotes::remove (const std::vector<NoteId>& ids)
{
    auto p = patternTree();
    const auto rows = rowsOf (*beatTrack);
    for (auto id : ids)
        if (auto* row = rows[(int) (id / patternSteps)])
            setStepOn (p, *row, (int) (id % patternSteps), false, &beatTrack->edit.getUndoManager());
}

juce::Range<double> PatternNotes::range() const { return { 0.0, patternSteps * stepBeats }; }
double PatternNotes::fixedLength() const        { return stepBeats; }
juce::Range<int> PatternNotes::pitches() const  { return { 0, rowsOf (*beatTrack).size() }; }

juce::String PatternNotes::laneName (int lane) const
{
    auto* row = rowAt (lane);   // named as the Beat view names it, with the note it is in a MIDI file
    return row != nullptr ? rowName (*row) + "  " + pitchName (rowNote (laneOf (lane))) : juce::String();   // laneOf is its own inverse
}

void PatternNotes::audition (int lane, int velocity)
{
    const auto row = rowsOf (*beatTrack).size() - 1 - lane;
    if (auto* player = playerOf (*beatTrack); player != nullptr && rowAt (lane) != nullptr)
        player->audition (row + 1, PatternPlayerPlugin::auditionNote, juce::jlimit (1, 127, velocity));
}

juce::String PatternNotes::name() const
{
    return patternName (patternTree());
}

//==============================================================================
std::vector<Note> moved (const std::vector<Note>& notes, double beats, int semitones, juce::Range<int> pitches)
{
    // The group moves as one: never so far that one of them would leave the pitches or start before 0.
    for (const auto& n : notes)
    {
        beats = std::max (beats, -n.start);
        semitones = juce::jlimit (pitches.getStart() - n.pitch, pitches.getEnd() - 1 - n.pitch, semitones);
    }
    auto out = notes;
    for (auto& n : out)
    {
        n.start += beats;
        n.pitch += semitones;
    }
    return out;
}

std::vector<Note> withVelocityDelta (const std::vector<Note>& notes, int delta)
{
    auto out = notes;
    for (auto& n : out)
        n.velocity = juce::jlimit (1, 127, n.velocity + delta);
    return out;
}

juce::String pitchName (int pitch)
{
    return juce::MidiMessage::getMidiNoteName (pitch, true, true, 4);   // as the Sampler's Root key
}

bool isBlackKey (int pitch)
{
    const auto k = ((pitch % 12) + 12) % 12;
    return k == 1 || k == 3 || k == 6 || k == 8 || k == 10;
}

//==============================================================================
std::vector<Note> quantized (const std::vector<Note>& notes, double gridBeats, double songOffset, double amount)
{
    if (gridBeats <= 0.0)
        return notes;
    auto out = notes;
    for (auto& n : out)
    {
        auto line = std::round ((n.start + songOffset) / gridBeats) * gridBeats - songOffset;
        if (line < 0.0)   // the clip starts off the grid: the first line inside it
            line += gridBeats;
        n.start = std::max (0.0, n.start + (line - n.start) * amount);
    }
    return out;
}

const std::vector<Scale>& scales()
{
    const auto of = [] (std::initializer_list<int> steps)
    {
        std::array<bool, 12> in {};
        for (auto s : steps)
            in[(size_t) s] = true;
        return in;
    };
    static const std::vector<Scale> list {
        { "Major", of ({ 0, 2, 4, 5, 7, 9, 11 }) },          { "Minor", of ({ 0, 2, 3, 5, 7, 8, 10 }) },
        { "Harmonic minor", of ({ 0, 2, 3, 5, 7, 8, 11 }) }, { "Dorian", of ({ 0, 2, 3, 5, 7, 9, 10 }) },
        { "Mixolydian", of ({ 0, 2, 4, 5, 7, 9, 10 }) },     { "Major pentatonic", of ({ 0, 2, 4, 7, 9 }) },
        { "Minor pentatonic", of ({ 0, 3, 5, 7, 10 }) },     { "Blues", of ({ 0, 3, 5, 6, 7, 10 }) },
    };
    return list;
}

bool inScale (int pitch, int root, int scale)
{
    if (! juce::isPositiveAndBelow (scale, (int) scales().size()))
        return false;
    return scales()[(size_t) scale].in[(size_t) (((pitch - root) % 12 + 12) % 12)];
}

namespace
{
const juce::Identifier quantizeAmountID ("quantizeAmount"), quantizeInputID ("quantizeInput"), scaleRootID ("scaleRoot"),
                       scaleID ("scale"), ghostsID ("ghosts");
} // namespace

NotesSettings notesSettingsOf (const te::Edit& edit)
{
    const auto& state = edit.state;
    NotesSettings s;
    s.quantizeAmount = juce::jlimit (0.0, 1.0, (double) state.getProperty (quantizeAmountID, s.quantizeAmount));
    s.quantizeInput = state.getProperty (quantizeInputID, s.quantizeInput);
    s.scaleRoot = juce::jlimit (0, 11, (int) state.getProperty (scaleRootID, s.scaleRoot));
    const auto name = state[scaleID].toString();   // saved by name, so the list can grow
    for (size_t i = 0; i < scales().size(); ++i)
        if (name == scales()[i].name)
            s.scale = (int) i;
    s.ghosts = state.getProperty (ghostsID, s.ghosts);
    return s;
}

void setNotesSettings (te::Edit& edit, const NotesSettings& s)
{
    auto& state = edit.state;
    state.setProperty (quantizeAmountID, s.quantizeAmount, nullptr);
    state.setProperty (quantizeInputID, s.quantizeInput, nullptr);
    state.setProperty (scaleRootID, s.scaleRoot, nullptr);
    state.setProperty (scaleID, juce::isPositiveAndBelow (s.scale, (int) scales().size()) ? scales()[(size_t) s.scale].name : "", nullptr);
    state.setProperty (ghostsID, s.ghosts, nullptr);
}

juce::String recordQuantisationType (double gridBeats)
{
    // Tracktion's types are fractions of a beat, finest first after "(none)".
    const auto types = te::QuantisationType::getAvailableQuantiseTypes (false);
    juce::String best = types[1];
    for (int i = 1; i < types.size(); ++i)
    {
        const auto fraction = types[i].upToFirstOccurrenceOf (" ", false, false);
        const auto beats = fraction.containsChar ('/')
            ? fraction.upToFirstOccurrenceOf ("/", false, false).getDoubleValue() / fraction.fromFirstOccurrenceOf ("/", false, false).getDoubleValue()
            : fraction.getDoubleValue();
        if (beats <= gridBeats + 1e-9)
            best = types[i];
    }
    return best;
}

double quantizeBeats (const te::Edit& edit, te::TimePosition time)
{
    const auto grid = gridOf (edit);
    if (grid.value == Grid::Value::autoZoom || grid.value == Grid::Value::off)
        return 0.25;
    return gridBeats (grid, edit.tempoSequence, time, 0.0, 0);
}

void quantizeClips (te::Edit& edit, const juce::Array<te::Clip*>& clips)
{
    const auto amount = notesSettingsOf (edit).quantizeAmount;
    edit.getUndoManager().beginNewTransaction();
    for (auto* c : clips)
        if (auto* midi = dynamic_cast<te::MidiClip*> (c); midi != nullptr && ! isPatternClip (*midi))
        {
            ClipNotes source (*midi);
            source.change (quantized (source.notes(), quantizeBeats (edit, midi->getPosition().getStart()), source.songOffset(), amount));
        }
}

void applyInputQuantize (te::Edit& edit, double gridBeats)
{
    const auto settings = notesSettingsOf (edit);
    for (auto& device : edit.engine.getDeviceManager().getMidiInDevices())
    {
        device->quantisation.setType (settings.quantizeInput ? recordQuantisationType (gridBeats) : "(none)");
        device->quantisation.setProportion ((float) settings.quantizeAmount);
        device->quantisation.setIsQuantisingNoteOffs (false);   // lengths kept, as the panel's Quantize
    }
}
} // namespace wwd
