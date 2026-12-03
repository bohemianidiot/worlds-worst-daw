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
    `pixelsPerSecond`, from 1/32 through 1/2, then bars. Steps count from beat 0, so bar lines after a time-signature
    change (9.3) won't line up yet. */
double gridBeats (Grid, const te::TempoSequence&, te::TimePosition time, double pixelsPerSecond, int minPixels);

/** `time` moved to the nearest grid line (unchanged when the grid is off). */
te::TimePosition snapToGrid (te::TimePosition time, Grid, const te::TempoSequence&, double pixelsPerSecond, int minPixels);
} // namespace wwd
