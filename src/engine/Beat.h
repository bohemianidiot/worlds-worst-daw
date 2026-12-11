#pragma once

#include "Sampler.h"

namespace wwd
{
/** Beats are MIDI (docs/systems/beat.md "Beats as MIDI (9.0b)"): a beat track is a MIDI track marked beat="1" whose
    instruments are its rows, Samplers that each answer one note; its clips are ordinary MIDI clips whose notes are
    the rows' steps. No UI here, so every edit is tested without a window. Each edit joins the caller's undo step. */

bool isBeatTrack (te::Track&);

/** Appends "Beat N" (lowest unused N), armed on the first MIDI input, with 4 empty rows (36-39) and no clip (the
    first step clicked in the Beat view makes one). */
te::AudioTrack* addBeatTrack (te::Edit&);

//==============================================================================
// Rows

/** The first row's note: 36 (C2), where drum pads and drum racks start; each row above is one semitone higher. */
constexpr int firstRowNote = 36;
constexpr int maxRows = 16;

/** The rows, lowest note first (the Beat view draws them the other way up, as the piano roll does). */
juce::Array<SamplerPlugin*> rowsOf (te::Track&);
/** The row answering `note` (nullptr: none). */
SamplerPlugin* rowFor (te::Track&, int note);

/** A row's name wherever it's shown: its sample's name, "Empty", or what's wrong with a missing sample. */
juce::String rowName (SamplerPlugin&);

/** Adds an empty row on `note`, or with none the next note above the highest row (nullptr at 16 rows, past 127, or
    when the note is taken). */
SamplerPlugin* addRow (te::Track&, int note = -1);
/** Removes the row and every note it plays from the track's clips. */
void removeRow (SamplerPlugin&);
/** Moves a row to place `index` (lowest first). The rows keep the notes they had between them, renumbered in their
    new order; each row's steps go with it in every clip on the track. */
void moveRow (SamplerPlugin&, int index);
/** Gives a row another note; a row already on it swaps with this one. Steps go with their rows. */
void setRowNote (SamplerPlugin&, int note);

/** Audio files dropped on a beat track: onto a row, the first replaces its sample and the rest become new rows above
    it; with no row, one new row per file at the top. Stops at 16 rows. Returns the first problem in plain words, or
    empty. */
juce::String dropSamples (te::Track&, const juce::Array<juce::File>&, SamplerPlugin* onto);

/** Rows for notes the track's clips play that have none (a MIDI file dropped, a clip pasted or moved onto the track),
    empty, up to 16 rows. */
void addRowsForNotes (te::Track&);

/** The row the device panel shows (its note; not undoable, a view setting). */
int selectedRow (te::Track&);
void setSelectedRow (te::Track&, int note);

//==============================================================================
// Steps: a beat clip's notes seen as 16th-note steps

constexpr double stepBeats = 0.25;

/** How many steps the Beat view shows: the loop's 16ths, or the clip's with Loop off. */
int stepsOf (const te::MidiClip&);
/** The content beat of step 0: the loop's start, or where the clip starts showing its content. */
double firstStepBeat (const te::MidiClip&);

/** The first note of `note` starting inside step `step` (nullptr: the step is off). */
te::MidiNote* stepNote (te::MidiClip&, int note, int step);
bool isStepOn (te::MidiClip&, int note, int step);
/** On: a note one 16th long, velocity 100. Off: every note of `note` starting in the step goes. */
void setStepOn (te::MidiClip&, int note, int step, bool on);
/** Every note of `note` in the clip goes (Delete in the Beat view: the selected row's steps, actions.md). */
void clearRow (te::MidiClip&, int note);

/** The step under `time` while a clip plays (repeats of a loop count from its start), or -1 outside it. */
int stepAt (te::MidiClip&, te::TimePosition);

/** The Beat view's Length: the loop's length (or the clip's, with Loop off), in bars. */
double lengthInBars (te::MidiClip&);
void setLengthInBars (te::MidiClip&, int bars);

//==============================================================================
// Per-note values (any MIDI note carries them; the Beat view edits them), clip swing and chance

enum class StepValue { velocity, pitch, chance };
struct StepValueRange { int min, max, defaultValue; };
StepValueRange rangeOf (StepValue);

int getValue (const te::MidiNote&, StepValue);
void setValue (te::MidiNote&, StepValue, int, juce::UndoManager*);

/** Swing, 0-100%: notes starting on an off 16th are late, up to a triplet feel at 100%. */
float getSwing (const te::Clip&);
void setSwing (te::Clip&, float percent);
/** Where a note starting at `beat` (a clip's content beats) plays with the clip's swing. */
double swung (double beat, float swingPercent);

/** The seed chance rolls from (the same every play). */
juce::int64 chanceSeed (const te::Clip&);
/** Picks a new seed: the clip's chance notes roll differently. */
void newChanceRoll (te::Clip&);
/** Whether any note in the clip has a chance under 100%. */
bool usesChance (te::MidiClip&);

/** 0-99, the same for the same seed, note and beat (a loop's repeats have their own beats, so each rolls once). */
int chanceRoll (juce::int64 seed, double beat, int note);

/** Restarts playback when a clip's swing or chance seed changes, undo and redo included: Tracktion rebuilds a clip's
    playback only for its own properties. Lives as long as the Edit's state. */
class BeatPropertyWatcher final : private juce::ValueTree::Listener
{
public:
    explicit BeatPropertyWatcher (te::Edit&);
    ~BeatPropertyWatcher() override;

private:
    te::Edit& edit;
    juce::ValueTree state;
    void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override;
};

//==============================================================================
/** Songs from before 9.0b, on open: each pattern clip becomes a MIDI clip of its pattern's notes, looping its 16 steps,
    rows on 36 upward in chain order, and the pattern player goes. The player's state was set aside before the song
    loaded (setAsideOldPatterns), since its device no longer exists. */
void setAsideOldPatterns (juce::ValueTree& songState);
void migrateBeats (te::Edit&);
} // namespace wwd
