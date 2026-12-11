#pragma once

#include "AudioEngine.h"
#include "Clips.h"
#include "Sampler.h"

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

    /** The beats the clip shows, unrepeated: outside them (or outside the loop, when it loops) the roll is dimmed. */
    virtual juce::Range<double> range() const = 0;
    /** The loop, in the same beats, when the clip loops (clips.md); empty otherwise. */
    virtual juce::Range<double> loop() const { return {}; }
    virtual void setLoop (juce::Range<double>) {}
    /** Where beat 0 is on the song's timeline, in beats (for the ruler and the grid). */
    virtual double songOffset() const = 0;
    /** Every note is this long and starts on a multiple of it (beat rows); 0: free. */
    virtual double fixedLength() const { return 0.0; }
    /** The lowest and highest pitch a note can have. */
    virtual juce::Range<int> pitches() const { return { 0, 128 }; }
    /** A name for each row instead of a pitch (a beat pattern's rows); empty: rows are pitches, drawn as a keyboard. */
    virtual juce::String laneName (int) const { return {}; }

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
    juce::Range<double> loop() const override;
    void setLoop (juce::Range<double>) override;
    double songOffset() const override;
    void audition (int pitch, int velocity) override;
    juce::String name() const override { return clip->getName(); }
    te::Edit& edit() const override { return clip->edit; }
    te::AudioTrack* track() const override;

private:
    te::MidiClip::Ptr clip;
    te::MidiNote* find (NoteId) const;
};

/** A beat pattern as notes (8.3, after the playtest): one lane per row, named after it, the first row on top, each on-step
    a note one 16th long with its velocity. Ids are row x 16 + step. Edits write back into the pattern, so the Beat view
    and every clip of that pattern follow; a step's Pitch and chance travel with it (Pitch is edited in the Beat view). */
class PatternNotes final : public NoteSource
{
public:
    /** `clip`: the pattern clip it's seen through (its start is where the pattern's beat 0 sits, for the ruler), or none:
        bar 1. */
    PatternNotes (te::AudioTrack&, int patternId, te::Clip* clip = nullptr);

    int getPatternId() const { return pattern; }
    /** The lane a row is drawn on, and back (-1 / nullptr outside). */
    int laneOf (int row) const;
    SamplerPlugin* rowAt (int lane) const;

    std::vector<Note> notes() const override;
    NoteId add (Note) override;
    std::vector<NoteId> change (const std::vector<Note>&) override;
    void remove (const std::vector<NoteId>&) override;
    juce::Range<double> range() const override;
    double songOffset() const override;
    double fixedLength() const override;
    juce::Range<int> pitches() const override;
    juce::String laneName (int lane) const override;
    void audition (int lane, int velocity) override;
    juce::String name() const override;
    te::Edit& edit() const override { return beatTrack->edit; }
    te::AudioTrack* track() const override { return beatTrack.get(); }

private:
    te::AudioTrack::Ptr beatTrack;
    int pattern;
    te::Clip::Ptr clip;

    juce::ValueTree patternTree() const;
    struct Carried { int pitch, chance; };
    void set (const Note&, Carried);
};

/** Notes moved by `beats` and `semitones`, kept inside the source's pitches and never before beat 0. */
std::vector<Note> moved (const std::vector<Note>&, double beats, int semitones, juce::Range<int> pitches);

/** Velocities changed by `delta`, each kept to 1-127. */
std::vector<Note> withVelocityDelta (const std::vector<Note>&, int delta);

/** Pitch name, Middle C (MIDI 60) = C4, as the Sampler's Root key names it. */
juce::String pitchName (int pitch);
bool isBlackKey (int pitch);

//==============================================================================
// Quantize, scales and the song's piano-roll settings (8.2)

/** Starts moved toward the nearest grid line by `amount` (0-1), lines counted from the song's beat 0 (`songOffset` is
    where the notes' beat 0 is); lengths kept, never before beat 0. */
std::vector<Note> quantized (const std::vector<Note>&, double gridBeats, double songOffset, double amount);

/** The scales the panel highlights (DRAFT list): names, and which of the 12 notes from the root are in each. */
struct Scale { const char* name; std::array<bool, 12> in; };
const std::vector<Scale>& scales();
/** `scale` indexes scales(); -1: no scale (nothing is in it). */
bool inScale (int pitch, int root, int scale);

/** The song's piano-roll settings, our properties on the Edit: not undoable, like the grid (they're how you work). */
struct NotesSettings
{
    double quantizeAmount = 1.0;   // DRAFT
    bool quantizeInput = false;    // DRAFT
    int scaleRoot = 0;             // C
    int scale = -1;                // none
    bool ghosts = true;            // DRAFT

    bool operator== (const NotesSettings&) const = default;
};
NotesSettings notesSettingsOf (const te::Edit&);
void setNotesSettings (te::Edit&, const NotesSettings&);

/** Tracktion's record quantisation type for a grid step: 0.25 beats (a 1/16) is "1/4 beat"; the finest type no longer
    than the step, at most "1 beat". */
juce::String recordQuantisationType (double gridBeats);
/** The step Quantize uses outside the Notes panel (the arrangement's Q, recording): the song's grid at `time`, 1/16 when
    it's Auto or Off (the panel judges Auto at its own zoom). */
double quantizeBeats (const te::Edit&, te::TimePosition time);
/** Quantizes every note of the MIDI clips (pattern clips skipped) by the song's amount, at quantizeBeats. One undo step. */
void quantizeClips (te::Edit&, const juce::Array<te::Clip*>&);
/** Sets every MIDI input's record quantisation from the song's settings, before Record. */
void applyInputQuantize (te::Edit&, double gridBeats);
} // namespace wwd
