#include "Grid.h"

namespace wwd
{
namespace
{
const juce::Identifier gridID ("grid");   // our property on the Edit

// name: saved; shown: on the grid button; beats: quarter notes (auto and bar work theirs out).
struct Named { Grid::Value value; const char* name; const char* shown; double beats; };
constexpr Named values[] { { Grid::Value::autoZoom, "auto", "Auto", 0.0 }, { Grid::Value::off, "off", "Off", 0.0 },
                           { Grid::Value::bar, "bar", "Bar", 0.0 }, { Grid::Value::half, "1/2", "1/2", 2.0 },
                           { Grid::Value::quarter, "1/4", "1/4", 1.0 }, { Grid::Value::eighth, "1/8", "1/8", 0.5 },
                           { Grid::Value::sixteenth, "1/16", "1/16", 0.25 }, { Grid::Value::thirtySecond, "1/32", "1/32", 0.125 } };

const Named& named (Grid::Value value)
{
    for (const auto& n : values)
        if (n.value == value)
            return n;
    return values[0];
}

double beatsPerBar (const te::TempoSequence& tempo, te::TimePosition time)
{
    const auto& sig = tempo.getTimeSigAt (time);
    return sig.numerator.get() * 4.0 / sig.denominator.get();
}
} // namespace

Grid gridOf (const te::Edit& edit)
{
    auto text = edit.state[gridID].toString();
    if (text.isEmpty())
        return {};
    Grid grid;
    grid.triplets = text.endsWithChar ('t');
    text = text.trimCharactersAtEnd ("t");
    for (const auto& n : values)
        if (text == n.name)
            grid.value = n.value;
    return grid;
}

void setGrid (te::Edit& edit, Grid grid)
{
    const auto triplets = grid.triplets && grid.value != Grid::Value::off;
    edit.state.setProperty (gridID, juce::String (named (grid.value).name) + (triplets ? "t" : ""), nullptr);
}

juce::String gridName (Grid grid)
{
    const auto shown = juce::String (named (grid.value).shown);
    if (! grid.triplets || grid.value == Grid::Value::off)
        return shown;
    return shown + (named (grid.value).beats > 0.0 ? "T" : " T");   // "1/8T", "Auto T"
}

double gridBeats (Grid grid, const te::TempoSequence& tempo, te::TimePosition time, double pixelsPerSecond, int minPixels)
{
    const auto factor = grid.triplets ? 2.0 / 3.0 : 1.0;
    switch (grid.value)
    {
        case Grid::Value::off:      return 0.0;
        case Grid::Value::bar:      return beatsPerBar (tempo, time) * factor;
        case Grid::Value::autoZoom:
        {
            const auto pixelsPerBeat = tempo.getBeatsPerSecondAt (time) > 0.0 ? pixelsPerSecond / tempo.getBeatsPerSecondAt (time) : 0.0;
            for (auto beats = 0.125; beats <= 2.0; beats *= 2.0)
                if (beats * factor * pixelsPerBeat >= minPixels)
                    return beats * factor;
            auto bars = beatsPerBar (tempo, time);   // coarser than 1/2: a bar, then 2, 4, ... bars
            while (bars * factor * pixelsPerBeat < minPixels && bars < 1024.0)
                bars *= 2.0;
            return bars * factor;
        }
        default:                    return named (grid.value).beats * factor;
    }
}

te::TimePosition snapToGrid (te::TimePosition time, Grid grid, const te::TempoSequence& tempo, double pixelsPerSecond, int minPixels)
{
    const auto step = gridBeats (grid, tempo, time, pixelsPerSecond, minPixels);
    if (step <= 0.0)
        return time;
    return tempo.toTime (te::BeatPosition::fromBeats (snapBeat (tempo, tempo.toBeats (time).inBeats(), step)));
}

double snapBeat (const te::TempoSequence& tempo, double beat, double step, bool floor)
{
    if (step <= 0.0)
        return beat;
    // Steps count from the start of the bar `beat` is in, so a bar of 3/4 doesn't shift the grid after it (9.3).
    auto bar = tempo.toBarsAndBeats (tempo.toTime (te::BeatPosition::fromBeats (beat)));
    const auto perBar = (double) bar.numerator;
    const auto toLine = [floor] (double x) { return floor ? std::floor (x + 1.0e-9) : std::round (x); };
    if (step >= perBar)   // a bar or more: whole bars, in multiples of the step
    {
        const auto bars = std::max (1.0, std::round (step / perBar));
        const auto at = bar.bars + bar.beats.inBeats() / perBar;
        bar.bars = (int) (toLine (at / bars) * bars);
        bar.beats = {};
        return tempo.toBeats (bar).inBeats();
    }

    const auto inBar = bar.beats.inBeats();
    bar.beats = {};
    const auto start = tempo.toBeats (bar).inBeats();
    const auto stepped = std::min (toLine (inBar / step) * step, perBar);
    if (floor)
        return start + stepped;
    // The nearer of the step and the next bar line: a bar needn't hold a whole number of steps (1/2 in 3/4).
    return start + (perBar - inBar < std::abs (stepped - inBar) ? perBar : stepped);
}

std::vector<double> gridLinesInBars (const te::TempoSequence& tempo, double from, double to, double step)
{
    std::vector<double> lines;
    if (step <= 0.0)
        return lines;
    auto bar = tempo.toBarsAndBeats (tempo.toTime (te::BeatPosition::fromBeats (std::max (0.0, from))));
    bar.beats = {};
    for (auto start = tempo.toBeats (bar).inBeats(); start < to; )
    {
        ++bar.bars;
        const auto end = tempo.toBeats (bar).inBeats();
        for (auto beat = start + step; beat < end - 1.0e-6; beat += step)
            if (beat >= from && beat < to)
                lines.push_back (beat);
        start = end;
    }
    return lines;
}

} // namespace wwd
