#pragma once

#include "AudioEngine.h"
#include "Clips.h"
#include "Sampler.h"

namespace wwd
{
/** The piano roll's model (docs/systems/notes.md): notes in beats from the start of what's edited (a MIDI clip; a beat
    clip is one too, beat.md 9.0b). No UI here, so every edit is tested without a window. */

using NoteId = std::int64_t;

struct Note
{
    NoteId id = 0;
    double start = 0.0, length = 0.0;   // beats
    int pitch = 60, velocity = 100;
    int release = 64;        // the note-off's velocity (midi-tools.md; DRAFT 64, MIDI's "none")
    bool muted = false;      // kept but silent (Tracktion's note mute)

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
    /** The lowest and highest pitch a note can have. */
    virtual juce::Range<int> pitches() const { return { 0, 128 }; }
    /** A name for each row instead of a pitch (a beat clip's rows); empty: rows are pitches, drawn as a keyboard. */
    virtual juce::String laneName (int) const { return {}; }

    /** Plays a note now on what this source plays through (the keyboard strip, a placed note). Message thread. */
    virtual void audition (int pitch, int velocity) = 0;

    virtual juce::String name() const = 0;
    virtual te::Edit& edit() const = 0;
    /** The track it plays on (ghost notes and the keyboard's root key look at it). */
    virtual te::AudioTrack* track() const = 0;
};

/** A MIDI clip's notes, in content beats, so a trimmed clip's notes stay where they are. On a beat track its rows are
    named lanes (lowest at the bottom), from the lowest to the highest of the rows and the clip's notes; a note with no
    row is a lane named by its note. */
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
    juce::Range<int> pitches() const override;
    juce::String laneName (int) const override;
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

//==============================================================================
// Tools and ranges (midi-tools.md 9.4a): pure edits, applied as one undo step by the caller.

/** What an edit does to a source's notes. */
struct NoteEdit
{
    std::vector<Note> changed, added;   // added notes' ids are ignored
    std::vector<NoteId> removed;
    bool empty() const { return changed.empty() && added.empty() && removed.empty(); }
};
/** Applies an edit; returns the added notes' ids, in order. */
std::vector<NoteId> apply (NoteSource&, const NoteEdit&);

/** Every note that runs across `beat` becomes two, meeting there (same pitch and velocity). */
NoteEdit split (const std::vector<Note>&, double beat);
/** Notes of one pitch that touch or overlap become one, from the first's start to the last end, with its velocity. */
NoteEdit glue (const std::vector<Note>&);
/** A run of notes from `from` to `to`, one per `step`, each `length` long (never longer than a step). At least one. */
std::vector<Note> paint (double from, double to, double step, double length, int pitch, int velocity);

/** A stretch of time and (unless it covers every row) of pitches: "bars 5-8", not "these notes". Beats are the
    source's. */
struct NoteRange
{
    double start = 0.0, end = 0.0;
    int low = 0, high = 127;   // pitches, both included
    bool allRows = true;

    bool isEmpty() const { return end <= start; }
    double length() const { return end - start; }
    bool coversRow (int pitch) const { return allRows || (pitch >= low && pitch <= high); }
    /** A note starting inside, in its rows: what the range selects. */
    bool holds (const Note& n) const { return coversRow (n.pitch) && n.start >= start - 1.0e-9 && n.start < end - 1.0e-9; }
    NoteRange movedBy (double beats, int semitones) const;
    bool operator== (const NoteRange&) const = default;
};
std::vector<Note> notesIn (const std::vector<Note>&, const NoteRange&);
/** Delete on a range: notes starting inside go, notes running into it are cut at its start. */
NoteEdit cutRange (const std::vector<Note>&, const NoteRange&);
/** Copy on a range: the notes starting inside, cut at its end, from its start (as the clipboard holds them). */
std::vector<Note> copyRange (const std::vector<Note>&, const NoteRange&);
/** Duplicate on a range: its copy, right after it. */
NoteEdit duplicateRange (const std::vector<Note>&, const NoteRange&);
/** The range's notes scaled in time from `from` to `to` (starts and lengths in proportion); others untouched. */
NoteEdit stretchRange (const std::vector<Note>&, const NoteRange& from, const NoteRange& to);

//==============================================================================
// Note operations (midi-tools.md 9.4b): pure, each returns the notes changed.

/** Each note reaches where the next note (any pitch) starts, plus `gap` beats (negative: a gap, positive: an overlap);
    notes starting together all reach the same next start, so chords stay chords. The last keep their lengths. */
std::vector<Note> legato (const std::vector<Note>&, double gap);
/** Every note `length` beats long. */
std::vector<Note> fixedLength (const std::vector<Note>&, double length);
/** A note running into the next of the same pitch is cut where that one starts (chords untouched). */
std::vector<Note> removeOverlaps (const std::vector<Note>&);
/** Ends moved toward the nearest grid line by `amount` (0-1), never shorter than a step; as `quantized` counts lines. */
std::vector<Note> quantizedEnds (const std::vector<Note>&, const te::TempoSequence&, double gridBeats, double songOffset, double amount);
/** Velocities scaled around the notes' average (`scale` percent: under 100 compresses, over expands), then `add`ed;
    1-127. */
std::vector<Note> velocityScaled (const std::vector<Note>&, int add, int scale);
/** Random timing (+- `timing` x a 1/16) and velocity (+- `velocity`), the same for the same seed; never before 0. */
std::vector<Note> humanized (const std::vector<Note>&, double timing, int velocity, juce::int64 seed);
/** All muted, unless all already are: then all play again. */
std::vector<Note> muteToggled (const std::vector<Note>&);

/** Pitch name, Middle C (MIDI 60) = C4, as the Sampler's Root key names it. */
juce::String pitchName (int pitch);
bool isBlackKey (int pitch);

//==============================================================================
// Quantize, scales and the song's piano-roll settings (8.2)

/** Starts moved toward the nearest grid line by `amount` (0-1), lines counted from each bar's start as the song's grid
    is (Grid.h snapBeat; `songOffset` is where the notes' beat 0 is in the song); lengths kept, never before beat 0. */
std::vector<Note> quantized (const std::vector<Note>&, const te::TempoSequence&, double gridBeats, double songOffset, double amount);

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
/** Quantizes every note of the MIDI clips (beat clips too) by the song's amount, at quantizeBeats. One undo step. */
void quantizeClips (te::Edit&, const juce::Array<te::Clip*>&);
/** Sets every MIDI input's record quantisation from the song's settings, before Record. */
void applyInputQuantize (te::Edit&, double gridBeats);
} // namespace wwd
