#include "TimeValue.h"
#include <cmath>

namespace wwd
{
namespace
{
bool hasDigits (const juce::String& s) { return s.containsAnyOf ("0123456789"); }
/** Up to three decimals, none when whole. */
juce::String trimmed (double v) { return juce::String (std::round (v * 1000.0) / 1000.0); }
} // namespace

double TimeValue::toBeats (TimeScale scale) const
{
    switch (unit)
    {
        case TimeUnit::milliseconds: return amount / 1000.0 * scale.beatsPerSecond;
        case TimeUnit::gridSteps:    return amount * scale.gridStep;
        case TimeUnit::percentOfNote: return amount / 100.0 * scale.noteLength;
        case TimeUnit::noteValue:    break;
    }
    return amount;
}

TimeValue TimeValue::in (TimeUnit to, TimeScale scale) const
{
    if (to == unit)
        return *this;
    const auto beats = toBeats (scale);
    switch (to)
    {
        case TimeUnit::milliseconds: return { beats / scale.beatsPerSecond * 1000.0, to };
        case TimeUnit::gridSteps:    return { beats / scale.gridStep, to };
        case TimeUnit::percentOfNote: return { beats / scale.noteLength * 100.0, to };
        case TimeUnit::noteValue:    break;
    }
    return { beats, to };
}

juce::String TimeValue::text() const
{
    switch (unit)
    {
        case TimeUnit::milliseconds: return juce::String (amount, amount < 10.0 && amount != std::floor (amount) ? 1 : 0) + " ms";
        case TimeUnit::percentOfNote: return trimmed (amount) + "%";
        case TimeUnit::gridSteps:
            for (int k = 1; k <= 3; ++k)
                if (std::abs (amount * (1 << k) - 1.0) < 1.0e-6)
                    return "1/" + juce::String (1 << k) + " grid step";
            return trimmed (amount) + (std::abs (amount - 1.0) < 1.0e-6 ? " grid step" : " grid steps");
        case TimeUnit::noteValue:    break;
    }
    return noteValueText (amount);
}

juce::String TimeValue::number() const { return unit == TimeUnit::noteValue ? noteValueText (amount) : trimmed (unit == TimeUnit::milliseconds && amount >= 10.0 ? std::round (amount) : amount); }

std::optional<TimeValue> TimeValue::parse (const juce::String& typed, TimeUnit unit)
{
    const auto t = typed.trim().toLowerCase();
    if (! hasDigits (t))
        return std::nullopt;
    if (t.endsWith ("ms"))
        return TimeValue { std::max (0.0, t.getDoubleValue()), TimeUnit::milliseconds };
    if (t.endsWithChar ('%'))
        return TimeValue { std::max (0.0, t.getDoubleValue()), TimeUnit::percentOfNote };
    const auto steps = t.contains ("step");
    const auto fraction = parseNoteValue (t.upToFirstOccurrenceOf (" ", false, false));   // "1/4 grid step": a quarter of one
    if (steps || (unit == TimeUnit::gridSteps && ! fraction))
        return TimeValue { fraction ? *fraction / 4.0 : std::max (0.0, t.getDoubleValue()), TimeUnit::gridSteps };
    if (fraction)
        return TimeValue { *fraction, TimeUnit::noteValue };
    return TimeValue { std::max (0.0, t.getDoubleValue()), t.contains ("beat") ? TimeUnit::noteValue : unit };
}

juce::String TimeValue::toString() const
{
    return juce::String (amount) + (unit == TimeUnit::milliseconds ? " ms" : unit == TimeUnit::gridSteps ? " steps"
                                  : unit == TimeUnit::percentOfNote ? " %" : " beats");
}

std::optional<TimeValue> TimeValue::fromString (const juce::String& s)
{
    return hasDigits (s) ? parse (s, TimeUnit::noteValue) : std::nullopt;
}

juce::String noteValueText (double beats)
{
    const auto whole = beats / 4.0;   // of a whole note
    if (beats > 0.0)
        for (int d = 1; d <= 128; d *= 2)
        {
            if (const auto n = whole * d; std::abs (n - std::round (n)) < 1.0e-6)
                return juce::String (juce::roundToInt (n)) + "/" + juce::String (d);
            if (std::abs (whole * d * 1.5 - 1.0) < 1.0e-6)
                return "1/" + juce::String (d) + "T";
        }
    if (const auto d = 1.0 / whole; beats > 0.0 && d < 64.5 && std::abs (d - std::round (d)) < 1.0e-6)
        return "1/" + juce::String (juce::roundToInt (d));   // "1/5": five to a 4/4 bar
    return trimmed (beats) + " beats";
}

std::optional<double> parseNoteValue (const juce::String& typed)
{
    const auto t = typed.trim().toLowerCase();
    if (! t.containsChar ('/'))
        return std::nullopt;
    const auto n = t.upToFirstOccurrenceOf ("/", false, false).trim().getDoubleValue();
    const auto rest = t.fromFirstOccurrenceOf ("/", false, false).trim();
    const auto d = rest.getDoubleValue();
    if (n <= 0.0 || d <= 0.0)
        return std::nullopt;
    const auto end = rest.trimCharactersAtStart ("0123456789").trim();
    const auto factor = end.startsWithChar ('t') ? 2.0 / 3.0 : end.startsWithChar ('.') || end.startsWithChar ('d') ? 1.5 : 1.0;
    return 4.0 * n / d * factor;
}
} // namespace wwd
