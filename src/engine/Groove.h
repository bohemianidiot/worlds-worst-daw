#pragma once

#include "Notes.h"
#include "TimeValue.h"
#include <array>

namespace wwd
{
/** A clip's groove (docs/systems/midi-tools.md "Groove"): swing you can shape. A template says, for each step of a grid
    over one 4/4 bar, how late the step plays and how its velocity changes; a clip plays its notes through one, by an
    amount, without changing them (Live's Groove Pool). Replaces the clip's swing (beat.md 9.0b). No UI here. */
struct Groove
{
    juce::String name;
    int stepsPerBeat = 4;              // 4: 1/16 steps; 2: 1/8
    std::vector<double> late, velocity; // per step over one bar: beats late at 100%, velocity change at 100%

    int steps() const { return stepsPerBeat * 4; }
    bool operator== (const Groove&) const = default;
};

/** The grids a groove can sit on, in steps per beat, as Base lists them (1/8, 1/16, 1/8T, 1/16T); 0: the template's own. */
inline constexpr std::array grooveBases { 0, 2, 4, 3, 6 };

/** What a clip plays through: a template by name (empty: none) and its amounts. Our properties on the clip; a name
    the song has no groove for (a clip pasted from another song) reads as none. */
struct GrooveSettings
{
    juce::String name;
    float amount = 0.0f;      // 0-100%: scales the template's timing
    float velocity = 0.0f;    // -100-100%: scales its velocity pattern (DRAFT 0)
    TimeValue random { 0.0 }; // up to this much either way, per note (DRAFT 0); at most a beat
    int base = 0;             // the grid the template's steps sit on, one of grooveBases (Live's Base)

    bool isOff() const { return name.isEmpty(); }
    bool operator== (const GrooveSettings&) const = default;
};
GrooveSettings grooveOf (const te::Clip&);
/** Joins the caller's undo step; the arrangement redraws and playback restarts (BeatPropertyWatcher). */
void setGroove (te::Clip&, const GrooveSettings&);
/** `Swing 16 · 55%`, or `No groove`: what the Groove button reads. */
juce::String grooveLabel (const GrooveSettings&);
/** Whether a property of a clip is one of the groove's (playback restarts when one changes). */
bool isGrooveProperty (const juce::Identifier&);
/** Whether a tree is one of the song's grooves (shaping one restarts playback too). */
bool isGrooveTree (const juce::ValueTree&);

/** The built-in templates (DRAFT): Swing 8ths and Swing 16ths, the off step late by a third of a step at 100%. */
const std::vector<Groove>& builtInGrooves();
/** The song's own grooves (extracted from clips), saved in it so both PCs play the same. */
std::vector<Groove> songGrooves (const te::Edit&);
/** A built-in or the song's, by name. */
std::optional<Groove> findGroove (const te::Edit&, const juce::String& name);
/** Adds a groove to the song (one undo step's part), named uniquely; returns the name it got. */
juce::String addGroove (te::Edit&, Groove);
/** Renames a song groove, and every clip playing it follows. False if the name is taken or isn't a song groove. */
bool renameGroove (te::Edit&, const juce::String& from, const juce::String& to);
/** Changes the groove a clip plays, and so every clip on it. A built-in stays as it is: the clip gets a copy of its own
    first, with the amount written into it (and set to 100%), so it sounds the same. Joins the caller's undo step. */
void shapeGroove (te::Clip&, const std::function<void (Groove&)>& change);
/** Swing as a ratio: where the off step sits in its pair (0.5 straight, 2/3 the triplet). Setting it replaces the timing. */
void setSwing (Groove&, double ratio);
/** A groove's swing, or nothing if its timing is another shape. */
std::optional<double> swingOf (const Groove&);

/** Grooves kept for every song: a small file each in the app's settings folder. */
std::vector<Groove> savedGrooves (te::Engine&);
/** Replaces one of that name. False if it couldn't be written. */
bool saveGroove (te::Engine&, const Groove&);
/** Puts its file in the bin. */
void forgetGroove (te::Engine&, const juce::String& name);
/** Puts the clip on a saved groove, adding it to the song unless it's there already. Joins the caller's undo step. */
void useSavedGroove (te::Clip&, const Groove&, GrooveSettings);

/** Removes a song groove; clips playing it go to none. */
void deleteGroove (te::Edit&, const juce::String& name);

/** How a groove moves and shapes notes, pure (tested without a song). Steps are counted in the clip's own beats from
    its content's beat 0 (x/4 only, as the grid is). Between two steps a note is moved in proportion, so the groove
    warps time and never reorders notes. */
class GroovePlay
{
public:
    GroovePlay() = default;
    /** `beatsPerSecondAt` is the tempo at one of the notes' beats, for a Random in milliseconds (none: 120 BPM). */
    GroovePlay (Groove, GrooveSettings, juce::int64 seed, std::function<double (double)> beatsPerSecondAt = {});
    /** The clip's groove, as it plays (none: plays nothing differently). */
    explicit GroovePlay (const te::Clip&);

    /** Plays by these amounts from now on, as a source moves them. */
    void setAmounts (const GrooveSettings& to) { settings = to; }

    bool isActive() const;
    /** After how many beats its template begins again. */
    double cycleBeats() const { return (double) cycle() / stepsPerBeat(); }
    double start (double beat, int pitch) const;
    int velocity (double beat, int pitch, int velocity) const;

private:
    Groove groove;
    GrooveSettings settings;
    juce::int64 seed = 0;
    std::function<double (double)> beatsPerSecondAt;

    juce::int64 cycle() const { return stepsPerBeat() % 3 == 0 ? (juce::int64) stepsPerBeat() * 4 : (juce::int64) groove.steps(); }
    int stepsPerBeat() const { return settings.base > 0 ? settings.base : groove.stepsPerBeat; }
    /** The template's step that plays at the `k`th step from beat 0. */
    size_t stepAt (juce::int64 k) const;
};

/** What a groove takes from a clip. */
enum class GrooveTake { both, timing, velocity };
/** A groove measured from notes against the 1/16 grid: each step's average lateness, and its velocity against the
    notes' average. */
Groove extractGroove (const std::vector<Note>&, const juce::String& name, GrooveTake = GrooveTake::both);

/** Groove from this clip: adds a groove measured from its notes to the song, named after it; returns its name. Joins
    the caller's undo step. */
juce::String extractGroove (te::MidiClip&, GrooveTake = GrooveTake::both);
/** Commit groove: writes what the clip's groove plays into its notes (where sources move it, what it plays in this pass of the
    loop) and sets it to none. Joins the caller's step. */
void commitGroove (te::MidiClip&, int pass = 0);

/** Songs made before 9.4b: a clip's swing becomes Swing 16ths at the same amount. */
void migrateSwing (te::Edit&);
} // namespace wwd
