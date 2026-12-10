#include "Notes.h"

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
} // namespace wwd
