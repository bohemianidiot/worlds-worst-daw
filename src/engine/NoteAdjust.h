#pragma once

#include "Notes.h"
#include "TimeValue.h"

namespace wwd
{
/** The adjustment tabs' note transforms (properties-portal.md "Adjustment tabs"): pure, each from a set of notes and its
    adjustment's options to the notes changed; NoteLayers.h keeps them on a clip. Options at their defaults change nothing.
    Only Humanize is random: the same for the same seed, and a note's roll depends on neither the amounts nor the other notes. */

/** Where the notes sit in the song: their beat 0 there, and the grid's step, so lengths in milliseconds and grid lines are
    worked out at each note. */
struct NotePlace
{
    const te::TempoSequence& tempo;
    double songOffset = 0.0, gridStep = 0.25;   // beats

    /** A length in beats, measured at `note` (its tempo, the grid, its own length). */
    double beats (const TimeValue&, const Note&) const;
    /** The nearest line of `step` beats to `beat`, counted from its bar's start, never before beat 0; with `swing` (0-1)
        every second line is late, at 1 by a third of a step (the triplet). */
    double nearestLine (double beat, double step, double swing = 0.0) const;
    /** The piece `beat` is in when each bar is cut every `step` beats (0: whole bars). */
    juce::Range<double> piece (double beat, double step) const;
};

/** Notes starting this close together (a 1/128) are one chord; this close to a line (a 1/64), on it. Beats, DRAFT. */
constexpr double chordTogether = 1.0 / 32.0, onTheLine = 1.0 / 16.0;

/** Options for some notes: one set for all of them, or one each (an amount a source moves differs from note to note). What
    concerns them all at once (overlaps, a ramp's shape) is the first's. */
template <typename Options>
class Each
{
public:
    Each (Options all) : list { std::move (all) } {}
    explicit Each (std::vector<Options> each) : list (std::move (each)) {}
    const Options& operator[] (size_t note) const { return list.size() == 1 ? list.front() : list[note]; }
private:
    std::vector<Options> list;
};

struct QuantizeOptions
{
    double starts = 0.0, ends = 0.0;             // 0-1: how far each goes to the grid
    std::optional<Grid> grid;                    // none: the grid in use (NotePlace)
    int tuplet = 1;                              // the grid's step divided into this many
    bool keepLengths = true;                     // ends go with the starts; off, they stay where they are
    double swing = 0.0;                          // 0-1
    TimeValue catchRange { 0.0 };                // only what's this close to a line moves (0: all)
    TimeValue leaveAlone { 0.0 };                // what's already this close stays
    bool grooveOnTop = true;                     // off: the caller takes the clip's groove off (it isn't in the notes)

    bool takesGrooveOff() const { return ! grooveOnTop && starts > 0.0; }   // only when starts go to the grid: ends alone leave the feel
    bool operator== (const QuantizeOptions&) const = default;
};
std::vector<Note> quantized (const std::vector<Note>&, const NotePlace&, const Each<QuantizeOptions>&);

/** Which way a random amount goes: less and more, or one of them (earlier or later, softer or louder, shorter or longer). */
enum class Ways { both, less, more };

struct HumanizeOptions
{
    TimeValue timing { 0.0 };                                // the most each may move
    int velocity = 0;
    TimeValue length { 0.0, TimeUnit::percentOfNote };
    Ways timingWays = Ways::both, velocityWays = Ways::both, lengthWays = Ways::both;
    bool natural = false;                                    // most notes move a little, few a lot
    bool keepChords = true;                                  // notes starting together move together
    bool leaveOnBeat = false;                                // notes on a beat keep their timing
};
/** `keys`: a number for each note that its roll is drawn from, so it stays put as others come and go (none: its place in the list).
    Chords that keep together take their first note's timing. */
std::vector<Note> humanized (const std::vector<Note>&, const NotePlace&, const Each<HumanizeOptions>&, juce::int64 seed, const std::vector<int>& keys = {});

struct VelocityOptions
{
    int add = 0;
    int uniformity = 0;                          // percent toward the average; negative spreads them apart
    std::optional<int> setAll;
    enum class Ramp { off, values, amounts } ramp = Ramp::off;   // across the notes in time: to these velocities, or by them
    int from = 40, to = 100;
    enum class Curve { straight, easeIn, easeOut, s } curve = Curve::straight;
    std::optional<Grid> accentEvery;             // the notes on this grid's lines get accentBy
    int accentBy = 0;
    int lowest = 1, highest = 127;               // last
};
std::vector<Note> withVelocities (const std::vector<Note>&, const NotePlace&, const Each<VelocityOptions>&);

struct LengthOptions
{
    std::optional<TimeValue> setAll;
    double scale = 1.0;
    double legato = 0.0;                         // 0-1: how far each note reaches toward the next start; the last ones stay
    TimeValue gap { 0.0 };                       // legato goes this much past it (negative: stops short); alone, full legato with it
    TimeValue shortest { 0.0 }, longest { 0.0 }; // 0: no limit
    enum class Overlaps { leave, samePitch, anyPitch } overlaps = Overlaps::leave;
    double endsToGrid = 0.0;                     // 0-1: how far each end moves to the grid in use
};
std::vector<Note> withLengths (const std::vector<Note>&, const NotePlace&, const Each<LengthOptions>&);

/** A scale to count or fit in (scale: scales()' index, -1 none). */
struct ScaleChoice { int root = 0, scale = -1; };

struct TransposeOptions
{
    int steps = 0, octaves = 0;
    bool scaleSteps = false;                     // `steps` counts the scale's notes, not semitones
    ScaleChoice scale;
    enum class Outside { leave, nearest, up, down } outside = Outside::leave;   // notes outside the scale, after moving
    std::optional<juce::Range<int>> within;      // lowest and highest note: past them, wrapped by octaves (ends included)
};
std::vector<Note> transposed (const std::vector<Note>&, const Each<TransposeOptions>&);

struct ReverseOptions
{
    enum class What { timingAndPitch, pitches, velocities, lengths } what = What::timingAndPitch;
    enum class Within { selection, bar, beat, each } within = Within::selection;
    TimeValue each { 2.0 };
    bool keepStarts = true;                      // a note lands where a note started; off: mirrored in time, ends become starts
};
std::vector<Note> reversed (const std::vector<Note>&, const NotePlace&, const ReverseOptions&);

struct MirrorOptions
{
    enum class Around { middle, highest, lowest, root, note } around = Around::middle;
    int note = 60;
    bool scaleSteps = false;                     // the mirrored notes stay in the scale
    ScaleChoice scale;
    bool velocity = false;                       // loud becomes soft, around the average
    std::optional<juce::Range<int>> within;
};
std::vector<Note> mirrored (const std::vector<Note>&, const MirrorOptions&);

/** Quantizes every note of the MIDI clips (beat clips too) by the song's *Quantize strength for Q* and the Quantize tab's
    options, on the song's grid (quantizeBeats) unless they name one. One undo step. */
void quantizeClips (te::Edit&, const juce::Array<te::Clip*>&, QuantizeOptions);
} // namespace wwd
