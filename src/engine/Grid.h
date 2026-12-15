#pragma once

#include "AudioEngine.h"

namespace wwd
{
/** The arrangement's grid (docs/systems/editing.md, 7.5): what moves, trims, the loop band, drops and pastes snap to.
    Saved with the song as our property `grid` on the Edit ("auto", "off", "bar", "1/16", "1/8t", ...). Snapping works in
    beats, so it follows the tempo. */
struct Grid
{
    enum class Value { autoZoom, off, bar, half, quarter, eighth, sixteenth, thirtySecond };
    Value value = Value::autoZoom;   // DRAFT default
    bool triplets = false;

    bool operator== (const Grid&) const = default;
};

Grid gridOf (const te::Edit&);
/** Not undoable: like the loop, it's how you work, not what the song plays. */
void setGrid (te::Edit&, Grid);

/** For the grid button: "Auto", "Off", "Bar", "1/16", "1/8T", "Auto T" (DRAFT). */
juce::String gridName (Grid);

/** The step in beats at `time` (0: off). Auto picks the finest note value whose step is at least `minPixels` wide at
    `pixelsPerSecond`, from 1/32 through 1/2, then bars. */
double gridBeats (Grid, const te::TempoSequence&, te::TimePosition time, double pixelsPerSecond, int minPixels);

/** `time` moved to the nearest grid line (unchanged when the grid is off). Steps count from the start of the bar `time`
    is in, and steps of a bar or more are whole bars, so the grid follows time-signature changes (timeline.md). */
te::TimePosition snapToGrid (te::TimePosition time, Grid, const te::TempoSequence&, double pixelsPerSecond, int minPixels);

/** The same rule in song beats, for any view that works in beats (the Notes panel, quantize): `beat` to the nearest
    line of `step` beats counted from its bar's start (or, with `floor`, the line at or before it). */
double snapBeat (const te::TempoSequence&, double beat, double step, bool floor = false);

/** The lines of `step` beats inside each bar from `from` to `to` (song beats), counted from each bar's start; bar lines
    themselves not included (views draw those in their own colour). */
std::vector<double> gridLinesInBars (const te::TempoSequence&, double from, double to, double step);
} // namespace wwd
