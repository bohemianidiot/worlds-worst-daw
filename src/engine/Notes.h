#pragma once

#include "AudioEngine.h"

namespace wwd
{
/** The piano roll's model (docs/systems/notes.md): notes in beats from the start of what's edited, whatever holds
    them (a MIDI clip, or a beat row's steps in 8.3). No UI here, so every edit is tested without a window. */

using NoteId = std::int64_t;

struct Note
{
    NoteId id = 0;
    double start = 0.0, length = 0.0;   // beats
    int pitch = 60, velocity = 100;

    bool operator== (const Note&) const = default;
};

/** Something the piano roll edits. Each edit joins the caller's undo step. */
class NoteSource
{
public:
    virtual ~NoteSource() = default;

    virtual std::vector<Note> notes() const = 0;
    virtual NoteId add (Note) = 0;
    /** Sets each note to its new value, all at once (so notes moved onto each other's places don't clash halfway);
        returns their ids afterwards, in the same order. */
    virtual std::vector<NoteId> change (const std::vector<Note>&) = 0;
    virtual void remove (const std::vector<NoteId>&) = 0;

    /** The beats that play: outside them the roll is dimmed. */
    virtual juce::Range<double> range() const = 0;
    /** Where beat 0 is on the song's timeline, in beats (for the ruler and the grid). */
    virtual double songOffset() const = 0;
    /** Every note is this long and starts on a multiple of it (beat rows); 0: free. */
    virtual double fixedLength() const { return 0.0; }
    /** The lowest and highest pitch a note can have. */
    virtual juce::Range<int> pitches() const { return { 0, 128 }; }

    /** Plays a note now on what this source plays through (the keyboard strip, a placed note). Message thread. */
    virtual void audition (int pitch, int velocity) = 0;

    virtual juce::String name() const = 0;
    virtual te::Edit& edit() const = 0;
    /** The track it plays on (ghost notes and the keyboard's root key look at it). */
    virtual te::AudioTrack* track() const = 0;
};

/** A MIDI clip's notes, in content beats, so a trimmed clip's notes stay where they are. */
class ClipNotes final : public NoteSource
{
public:
    explicit ClipNotes (te::MidiClip&);

    te::MidiClip& getClip() const { return *clip; }

    std::vector<Note> notes() const override;
    NoteId add (Note) override;
    std::vector<NoteId> change (const std::vector<Note>&) override;
    void remove (const std::vector<NoteId>&) override;
    juce::Range<double> range() const override;
    double songOffset() const override;
    void audition (int pitch, int velocity) override;
    juce::String name() const override { return clip->getName(); }
    te::Edit& edit() const override { return clip->edit; }
    te::AudioTrack* track() const override;

private:
    te::MidiClip::Ptr clip;
    te::MidiNote* find (NoteId) const;
};

/** Notes moved by `beats` and `semitones`, kept inside the source's pitches and never before beat 0. */
std::vector<Note> moved (const std::vector<Note>&, double beats, int semitones, juce::Range<int> pitches);

/** Velocities changed by `delta`, each kept to 1-127. */
std::vector<Note> withVelocityDelta (const std::vector<Note>&, int delta);

/** Pitch name, Middle C (MIDI 60) = C4, as the Sampler's Root key names it. */
juce::String pitchName (int pitch);
bool isBlackKey (int pitch);
} // namespace wwd
