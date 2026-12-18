#pragma once

#include "AudioEngine.h"
#include <optional>

namespace wwd
{
/** The arrangement's grid (docs/systems/editing.md, 7.5): what moves, trims, the loop band, drops and pastes snap to.
    Saved with the song as our property `grid` on the Edit ("auto", "bar", "1/16", "1/8t", "1/8.", "1/5", "5 per beat", with
    "off " before it while Snap is off). Snapping works in beats, so it follows the tempo. */
struct Grid
{
    enum class Value { autoZoom, bar, half, quarter, eighth, sixteenth, thirtySecond, sixtyFourth, custom };
    Value value = Value::autoZoom;   // DRAFT default
    enum class Feel { straight, triplets, dotted } feel = Feel::straight;
    bool snap = true;                // off: nothing snaps and no lines show; the value stays (Quantize uses it)

    /** A custom grid: a note value (`amount` in beats: 1/5 is 0.8), or so many steps to a beat or a bar. */
    struct Division
    {
        enum class Per { noteValue, beat, bar } per = Per::noteValue;
        double amount = 0.8;
        bool operator== (const Division&) const = default;
    } custom;

    bool operator== (const Grid&) const = default;
};

Grid gridOf (const te::Edit&);
/** Not undoable: like the loop, it's how you work, not what the song plays. */
void setGrid (te::Edit&, Grid);

/** For the grid button: "Auto", "Off", "Bar", "1/16", "1/8T", "1/8.", "Auto T", "1/5", "5 per beat" (DRAFT). */
juce::String gridName (Grid);
/** A typed grid: one from the list ("1/8T", "bar", "auto"), else a custom one: any note value ("1/5": five to a 4/4 bar),
    "5 per beat", "5 per bar". Nothing for text that's no grid, or one finer than a 1/128 or longer than 16 beats. */
std::optional<Grid> parseGrid (const juce::String&);

/** The step in beats at `time` (0: Snap is off). Auto picks the finest note value whose step is at least `minPixels` wide at
    `pixelsPerSecond`, from 1/32 through 1/2, then bars. */
double gridBeats (Grid, const te::TempoSequence&, te::TimePosition time, double pixelsPerSecond, int minPixels);

/** `time` moved to the nearest grid line (unchanged when Snap is off). Steps count from the start of the bar `time`
    is in, and steps of a bar or more are whole bars, so the grid follows time-signature changes (timeline.md). */
te::TimePosition snapToGrid (te::TimePosition time, Grid, const te::TempoSequence&, double pixelsPerSecond, int minPixels);

/** The same rule in song beats, for any view that works in beats (the Notes panel, quantize): `beat` to the nearest
    line of `step` beats counted from its bar's start (or, with `floor`, the line at or before it). */
double snapBeat (const te::TempoSequence&, double beat, double step, bool floor = false);

/** The lines of `step` beats inside each bar from `from` to `to` (song beats), counted from each bar's start; bar lines
    themselves not included (views draw those in their own colour). */
std::vector<double> gridLinesInBars (const te::TempoSequence&, double from, double to, double step);
} // namespace wwd
