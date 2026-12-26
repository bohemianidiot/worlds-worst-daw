#include "Grid.h"
#include "TimeValue.h"
#include <cstring>

namespace wwd
{
namespace
{
const juce::Identifier gridID ("grid");   // our property on the Edit

// name: saved; shown: on the grid button; beats: quarter notes (auto, bar and custom work theirs out).
struct Named { Grid::Value value; const char* name; const char* shown; double beats; };
constexpr Named values[] { { Grid::Value::autoZoom, "auto", "Auto", 0.0 }, { Grid::Value::bar, "bar", "Bar", 0.0 },
                           { Grid::Value::half, "1/2", "1/2", 2.0 }, { Grid::Value::quarter, "1/4", "1/4", 1.0 },
                           { Grid::Value::eighth, "1/8", "1/8", 0.5 }, { Grid::Value::sixteenth, "1/16", "1/16", 0.25 },
                           { Grid::Value::thirtySecond, "1/32", "1/32", 0.125 }, { Grid::Value::sixtyFourth, "1/64", "1/64", 0.0625 } };
constexpr double finest = 1.0 / 32.0, longest = 16.0;   // beats, for a typed grid
constexpr const char* offPrefix = "off";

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
    const auto text = edit.state[gridID].toString();
    const auto off = text.startsWith (offPrefix);
    auto grid = parseGrid (off ? text.substring (3) : text).value_or (Grid());
    grid.snap = ! off;
    return grid;
}

void setGrid (te::Edit& edit, Grid grid)
{
    const auto snap = grid.snap;
    grid.snap = true;
    edit.state.setProperty (gridID, (snap ? juce::String() : juce::String (offPrefix) + " ") + gridName (grid).toLowerCase(), nullptr);
    edit.markAsChanged();   // not an undo step, but saved with the song
}

juce::String gridName (Grid grid)
{
    if (! grid.snap)
        return "Off";
    if (grid.value == Grid::Value::custom)
    {
        if (grid.custom.per == Grid::Division::Per::noteValue)
            return noteValueText (grid.custom.amount);
        return juce::String (grid.custom.amount) + (grid.custom.per == Grid::Division::Per::beat ? " per beat" : " per bar");
    }
    const auto shown = juce::String (named (grid.value).shown) + (named (grid.value).beats > 0.0 ? "" : " ");   // "1/8T", "Auto T"
    switch (grid.feel)
    {
        case Grid::Feel::triplets: return shown + "T";
        case Grid::Feel::dotted:   return shown + ".";
        case Grid::Feel::straight: break;
    }
    return shown.trim();
}

std::optional<Grid> parseGrid (const juce::String& typed)
{
    const auto text = typed.trim().toLowerCase();
    Grid grid;
    for (const auto& n : values)
        if (text.startsWith (n.name))   // "1/16t", "auto t", "bar"
        {
            const auto end = text.substring ((int) std::strlen (n.name)).trim();
            if (end.isNotEmpty() && end != "t" && end != "." && end != "d")
                continue;
            grid.value = n.value;
            grid.feel = end.isEmpty() ? Grid::Feel::straight : end == "t" ? Grid::Feel::triplets : Grid::Feel::dotted;
            return grid;
        }

    grid.value = Grid::Value::custom;
    const auto perBeat = text.endsWith ("beat"), perBar = text.endsWith ("bar");
    if (perBeat || perBar)   // "5 per beat", "5/bar"
    {
        const auto count = text.getDoubleValue();
        grid.custom = { perBeat ? Grid::Division::Per::beat : Grid::Division::Per::bar, count };
        if (count < 1.0 || count > (perBeat ? 1.0 : 4.0) / finest)
            return std::nullopt;
        return grid;
    }
    auto beats = parseNoteValue (text);
    if (! beats && text.endsWith ("beats"))   // a note value too odd for a fraction, as it's shown
        beats = text.getDoubleValue();
    if (! beats || *beats < finest || *beats > longest)
        return std::nullopt;
    if (const auto written = noteValueText (*beats).toLowerCase(); written != text)   // "1/24" is the list's 1/16T
        return parseGrid (written);
    grid.custom = { Grid::Division::Per::noteValue, *beats };
    return grid;
}

double gridBeats (Grid grid, const te::TempoSequence& tempo, te::TimePosition time, double pixelsPerSecond, int minPixels)
{
    if (! grid.snap)
        return 0.0;
    const auto dotted = grid.feel == Grid::Feel::dotted;
    const auto factor = grid.feel == Grid::Feel::triplets ? 2.0 / 3.0 : dotted ? 1.5 : 1.0;
    const auto barFactor = dotted ? 1.0 : factor;   // there's no dotted bar: steps of a bar or more are whole bars
    switch (grid.value)
    {
        case Grid::Value::bar:      return beatsPerBar (tempo, time) * barFactor;
        case Grid::Value::custom:
            switch (grid.custom.per)
            {
                case Grid::Division::Per::beat:      return 1.0 / grid.custom.amount;
                case Grid::Division::Per::bar:       return beatsPerBar (tempo, time) / grid.custom.amount;
                case Grid::Division::Per::noteValue: break;
            }
            return grid.custom.amount;
        case Grid::Value::autoZoom:
        {
            const auto pixelsPerBeat = tempo.getBeatsPerSecondAt (time) > 0.0 ? pixelsPerSecond / tempo.getBeatsPerSecondAt (time) : 0.0;
            // A bar that doesn't halve into 2-beat steps (3/4, 5/4, 7/4) keeps a line a beat until there's only room
            // for the bar lines: a 2-beat line would sit off centre.
            auto bars = beatsPerBar (tempo, time);
            const auto odd = std::fmod (bars, 2.0) > 1.0e-6;
            for (auto beats = 0.125; beats <= (odd ? 1.0 : 2.0); beats *= 2.0)
                if (beats * factor * pixelsPerBeat >= minPixels)
                    return beats * factor;
            const auto each = odd ? 1.0 : barFactor;   // coarser: a bar, then 2, 4, ... bars
            while (bars * each * pixelsPerBeat < minPixels && bars < 1024.0)
                bars *= 2.0;
            return bars * each;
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
