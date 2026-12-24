#pragma once

#include <juce_core/juce_core.h>
#include <optional>

namespace wwd
{
/** What a length is measured against where it's used: the grid's step and the tempo there, and the length of the note
    it's about. */
struct TimeScale { double gridStep = 0.25, beatsPerSecond = 2.0, noteLength = 1.0; };

enum class TimeUnit { noteValue, milliseconds, gridSteps, percentOfNote };

/** A length with its unit (properties-portal.md "Units"): a note value (the amount in beats, so it follows the tempo),
    milliseconds (the same time at any tempo), grid steps (as wide as the grid is) or a percentage of a note's length. The
    amount is kept as entered. */
struct TimeValue
{
    double amount = 1.0;
    TimeUnit unit = TimeUnit::noteValue;

    double toBeats (TimeScale) const;
    /** The same length in another unit, at this tempo and grid (the unit switch). */
    TimeValue in (TimeUnit, TimeScale) const;
    /** "1/16", "1/8T", "20 ms", "2 grid steps", "50%". */
    juce::String text() const;
    /** The same without its unit, for a field that shows the unit beside it ("20"; a note value stays "1/16"). */
    juce::String number() const;
    /** A typed length: a note value ("1/16", "1/8T", "1/8."), "20 ms", "2 steps", "50%", or a bare number, read in `unit` (a bare
        number of note values is in beats). */
    static std::optional<TimeValue> parse (const juce::String&, TimeUnit unit);

    /** As saved: "0.25 beats", "20 ms", "2 steps", "50 %". */
    juce::String toString() const;
    static std::optional<TimeValue> fromString (const juce::String&);

    bool operator== (const TimeValue&) const = default;
};

/** How far a length goes, in one of the units it can be in. */
struct TimeTravel { TimeUnit unit; double min, max; };

/** A length in beats as a note value: "1/16", "1/8T", "3/16", "1/5", or "0.3 beats" when it's none. */
juce::String noteValueText (double beats);
/** "1/16", "1/8T", "1/8." (dotted) in beats: 1/4 is one beat. */
std::optional<double> parseNoteValue (const juce::String&);
} // namespace wwd
