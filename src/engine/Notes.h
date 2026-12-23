#pragma once

#include "AudioEngine.h"
#include <set>
#include "Automation.h"
#include "Grid.h"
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
    int chance = 100;        // the percent of plays it sounds (beat.md; any note carries it)
    CurvePoints line;        // its pitch line: beats from its start, semitones (NoteLines.h); empty: none

    bool operator== (const Note&) const = default;
};

NoteId idOf (const te::MidiNote&);
Note noteOf (const te::MidiNote&);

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
    row is a lane named by its note. Notes under adjustment layers (NoteLayers.h) are changed under them: what a note is
    afterwards is what they make of it. */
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

/** The note that runs across `beat` (strictly inside it) whose pitch is nearest `pitch`, or nullptr; the first of equals.
    Split's click needs no aim at a thin note (9.11 f, playtest 3). */
const Note* soundingNearest (const std::vector<Note>&, double beat, int pitch);
/** Every note that runs across `beat` becomes two, meeting there (same pitch and velocity). */
NoteEdit split (const std::vector<Note>&, double beat);
/** Every note becomes pieces `length` beats long from its start, the last what's left (Split's *Cut into pieces*); at most
    `maxPieces` each. */
NoteEdit chop (const std::vector<Note>&, double length);
constexpr int maxPieces = 512;
/** Notes of one pitch that touch or overlap become one, from the first's start to the last end, with its velocity. */
NoteEdit glue (const std::vector<Note>&);
/** A run of notes from `from` to `to`, one per `step`, each `length` long (never longer than a step). At least one. */
std::vector<Note> paint (double from, double to, double step, double length, int pitch, int velocity);

/** Crop to clip (notes.md "Outside the clip"): notes wholly outside `shown` go, and those crossing its edges are cut
    there, so what's left is what plays. */
NoteEdit cropTo (const std::vector<Note>&, juce::Range<double> shown);

/** The time a selection covers (midi-tools.md "One selection", 9.6), in the source's beats: its notes' span out to
    the grid, or a time selection dragged in the ruler (`wholeTime`: every row, and the controller lanes' points). */
struct NoteSpan
{
    double start = 0.0, end = 0.0;
    bool wholeTime = false;

    bool isEmpty() const { return end <= start; }
    double length() const { return end - start; }
    NoteSpan movedBy (double beats) const { return { start + beats, end + beats, wholeTime }; }
    bool operator== (const NoteSpan&) const = default;
};
/** How early a note may start and still be a time selection's: a 1/32 note (DRAFT; Logic's Q-Range, Cubase's catch
    range), so a note played a little early counts as on the beat. */
constexpr double earlyCatch = 1.0 / 8.0;
/** The notes a time selection selects: starting in it, or up to `early` before its start; one starting up to `early`
    before its end is the next span's. */
std::vector<Note> caught (const std::vector<Note>&, const NoteSpan&, double early = earlyCatch);
/** Delete: the selected notes go; a time selection also cuts the other notes running into it at its start. */
NoteEdit deleteSelection (const std::vector<Note>& all, const std::vector<Note>& selected, const NoteSpan&);
/** Copy: the selected notes, cut at the span's end, counted from its start (as the clipboard holds them). */
std::vector<Note> copySpan (const std::vector<Note>& selected, const NoteSpan&);
/** Duplicate: the copy, right after the span. */
NoteEdit duplicateSpan (const std::vector<Note>& selected, const NoteSpan&);
/** Stretch: the selected notes' starts and lengths scaled from `from` to `to`. */
NoteEdit stretchSpan (const std::vector<Note>& selected, const NoteSpan& from, const NoteSpan& to);

//==============================================================================
// Note operations (midi-tools.md 9.4b): pure, each returns the notes changed. The adjustment tabs' are in NoteAdjust.h.

/** Every note `length` beats long. */
std::vector<Note> fixedLength (const std::vector<Note>&, double length);
/** A note running into the next of the same pitch is cut where that one starts (chords untouched); `anyPitch`: into the
    next of any pitch, so one note or chord sounds at a time. */
std::vector<Note> removeOverlaps (const std::vector<Note>&, bool anyPitch = false);
/** All muted, unless all already are: then all play again. */
std::vector<Note> muteToggled (const std::vector<Note>&);

//==============================================================================
// Typed values for a selection (properties-portal.md "What's selected", 9.15)

/** What typed text means for a selection's value: a number or name sets every note to it; a leading + or - moves each
    note by that much (Cubase's info line). `text` is what's left to read (the sign of a "-" kept, a "+" dropped). */
struct TypedChange
{
    bool relative = false;
    juce::String text;
};
TypedChange typedChange (const juce::String&);

/** The values of a note a selection can be typed into. */
enum class NoteValue { pitch, velocity, release, chance };
int valueOf (const Note&, NoteValue);
/** The value every note has, or nothing when they differ (a field then reads "mixed"; none: nothing). */
std::optional<int> shared (const std::vector<Note>&, NoteValue);
/** Every note's value set to `amount`, or moved by it, kept to what's possible (a pitch within `pitches`; moved pitches keep
    their distances, as `moved` does). */
std::vector<Note> withValue (std::vector<Note>, NoteValue, int amount, bool relative, juce::Range<int> pitches = { 0, 128 });
/** Every note starting at `beats`, never before beat 0 (`moved` moves them together). */
std::vector<Note> withStart (std::vector<Note>, double beats);
/** The notes' lengths set to `beats`, or changed by it; never shorter than `least`. */
std::vector<Note> withLength (std::vector<Note>, double beats, bool relative, double least);
/** The notes of `all` with the pitch of any selected note (Select the same pitch), and the others (Invert selection). */
std::set<NoteId> samePitch (const std::vector<Note>& all, const std::set<NoteId>& selected);
std::set<NoteId> inverted (const std::vector<Note>& all, const std::set<NoteId>& selected);

/** Pitch name, Middle C (MIDI 60) = C4, as the Sampler's Root key names it. */
juce::String pitchName (int pitch);
/** A typed pitch: "C4", "F#3", "Bb2" or its number, 0-127. */
std::optional<int> parsePitch (const juce::String&);
bool isBlackKey (int pitch);

//==============================================================================
// Quantize, scales and the song's piano-roll settings (8.2)

/** The scales the panel highlights (DRAFT list): names, and which of the 12 notes from the root are in each. They're saved
    by name and indexed by their place here, so a new one goes at the end; `modal` ones are listed under *Modal* in a chooser. */
struct Scale { const char* name; std::array<bool, 12> in; bool modal = false; };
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
    // While there's a scale (properties-portal.md "The Settings tab"; DRAFT defaults):
    bool highlightScale = true;    // its rows lit
    bool foldToScale = false;      // only its rows show (and any row holding a note)
    bool drawInScale = false;      // a drawn or moved note lands on it
    bool noteNames = false;        // each note's name on it, scale or not
    // Quantize while recording:
    double recordAmount = 1.0;
    std::optional<Grid> recordGrid;                  // none: follow the song's grid
    std::vector<te::EditItemID> otherClipsFrom;      // the tracks picked for other clips' notes (a View setting; the tracks are this song's)

    bool operator== (const NotesSettings&) const = default;
};
NotesSettings notesSettingsOf (const te::Edit&);
void setNotesSettings (te::Edit&, const NotesSettings&);

/** The nearest pitch in the scale (the lower of two as near); `towards` 1 or -1: the first one at or above, or at or
    below. The pitch itself when there's no scale, or none of it within 0-127 that way. */
int fitToScale (int pitch, int root, int scale, int towards = 0);

/** Tracktion's record quantisation type for a grid step: 0.25 beats (a 1/16) is "1/4 beat". The coarsest type that goes
    into the step a whole number of times, so every line of the grid is one it lands on; "(none)" when none does (a
    custom grid like 1/5: Tracktion records only on its own list). */
juce::String recordQuantisationType (double gridBeats);
/** The grid recorded notes land on: the settings' own, or the song's (quantizeBeats). */
double recordQuantizeBeats (const te::Edit&, te::TimePosition time);
/** The step Quantize uses outside the Notes panel (the arrangement's Q, recording): the song's grid at `time`, Snap on or
    off, 1/16 when it's Auto (the panel judges Auto at its own zoom). */
double quantizeBeats (const te::Edit&, te::TimePosition time);
/** Sets every MIDI input's record quantisation from the song's settings, before Record. */
void applyInputQuantize (te::Edit&, te::TimePosition recordFrom);
} // namespace wwd
