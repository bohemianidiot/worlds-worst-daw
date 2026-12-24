#include "ParameterRows.h"
#include "Knob.h"
#include "MapSpot.h"
#include "PortalRows.h"
#include "engine/Devices.h"

namespace wwd
{
namespace
{
PortalRow through (PortalRow row, ParameterOf of)
{
    const auto gesture = std::make_shared<std::unique_ptr<ParameterGesture>>();
    row.dragStarted = [of, gesture]
    {
        *gesture = nullptr;
        if (auto* p = of())
        {
            *gesture = std::make_unique<ParameterGesture> (*p);
            (*gesture)->begin();
        }
    };
    row.get = [of] { auto* p = of(); return p != nullptr ? (double) baseNormalised (*p) : 0.0; };
    row.set = [gesture] (double v) { if (*gesture != nullptr) (*gesture)->set ((float) v); };
    row.dragEnded = [gesture] { *gesture = nullptr; };   // which ends it
    row.mapSpot = [of]
    {
        return std::make_unique<MapSpot> ([of] { auto* p = of(); return p != nullptr ? &p->getEdit() : nullptr; },
                                          [of] (const ModSource& source) { auto* p = of(); return p != nullptr && canModulate (source, *p); },
                                          [of] (ControlLearn& learn, const ModSource&, bool another) { if (auto* p = of()) learn.choose (*p, another); });
    };
    row.moved = [of]() -> std::optional<PortalRow::Moved>
    {
        auto* p = of();
        const auto moving = p != nullptr ? modulationsOf (*p) : std::vector<Modulation>();
        if (moving.empty())
            return std::nullopt;
        const auto& first = moving.front();
        const auto base = (double) baseNormalised (*p), by = (double) first.amount();
        return PortalRow::Moved { first.source.colour(), first.source.goesBothWays() ? base - by : base, base + by, (double) p->getCurrentNormalisedValue() };
    };
    row.openMenu = [of] (juce::PopupMenu extra) { if (auto* p = of()) showParameterMenu (*p, std::move (extra)); };
    return row;
}

struct Quantity { double number = 0.0; juce::String unit; };

/** "1.20 kHz" as 1.2 and "khz"; "x 2" as 2; "30L" as 30 and "l". Nothing for words, "Off" and note names. */
std::optional<Quantity> quantityOf (const juce::String& text)
{
    const auto t = text.toLowerCase().replaceCharacter (',', '.').trimCharactersAtStart ("x ").trimEnd();
    if (t == "c")   // a pan's middle
        return Quantity {};
    if (! t.trimCharactersAtStart ("+-.").substring (0, 1).containsAnyOf ("0123456789"))
        return std::nullopt;
    const auto number = t.initialSectionContainingOnly ("+-.0123456789");
    return Quantity { number.getDoubleValue(), t.substring (number.length()).trim() };
}

/** In the unit a control's values can be compared in, whichever each is said in. */
double inOneUnit (const Quantity& q)
{
    return q.number * (q.unit.startsWithChar ('k') ? 1000.0 : q.unit == "ms" ? 0.001 : q.unit == "l" ? -1.0 : 1.0);
}
} // namespace

std::optional<double> parseParameter (te::AutomatableParameter& p, const juce::String& typed)
{
    auto wanted = quantityOf (typed);
    if (! wanted)
        return std::nullopt;
    const auto label = p.getLabel();
    const auto said = [&] (double v)
    {
        const auto text = p.valueToString (p.valueRange.convertFrom0to1 ((float) v));
        return quantityOf (label.isEmpty() || text.endsWith (label) ? text : text + " " + label);
    };
    const auto low = said (0.0), high = said (1.0);
    if (! low && ! high)
        return p.valueRange.convertTo0to1 (p.valueRange.getRange().clipValue ((float) wanted->number));
    if (wanted->unit.isEmpty())
        if (const auto now = said (baseNormalised (p)))
            wanted->unit = now->unit;
    const auto to = inOneUnit (*wanted), slack = 1.0e-6 * std::max (1.0e-3, std::abs (to));
    const auto rises = ! low || ! high || inOneUnit (*high) >= inOneUnit (*low);
    const auto way = rises ? 1.0 : -1.0;
    if (low && (to - inOneUnit (*low)) * way <= slack)   // at an end, or past it
        return 0.0;
    if (high && (inOneUnit (*high) - to) * way <= slack)
        return 1.0;
    // Between the last place that says less and the first that says more; "Off" lies past the end it's at.
    const auto boundary = [&] (double limit)
    {
        auto below = 0.0, above = 1.0;
        for (int i = 0; i < 24; ++i)
        {
            const auto middle = (below + above) / 2.0;
            const auto q = said (middle);
            const auto isBelow = q ? (rises ? inOneUnit (*q) < limit : inOneUnit (*q) > limit) : ! low;
            (isBelow ? below : above) = middle;
        }
        return (below + above) / 2.0;
    };
    return (boundary (to - slack) + boundary (to + slack)) / 2.0;
}

PortalRow parameterRow (const juce::String& id, const juce::String& label, const juce::String& tip, ParameterOf of, int steps, double neutral)
{
    auto row = through (rowOf (PortalRow::Kind::number, id, label, tip), of);
    row.step = steps > 0 ? 1.0 / steps : 0.001;
    row.neutral = neutral;
    row.text = [of] (double v) { auto* p = of(); return p != nullptr ? p->valueToString (p->valueRange.convertFrom0to1 ((float) juce::jlimit (0.0, 1.0, v))) : juce::String(); };
    row.parse = [of] (const juce::String& typed) -> std::optional<double>
    {
        auto* p = of();
        return p != nullptr ? parseParameter (*p, typed) : std::nullopt;
    };
    return row;
}

PortalRow parameterChoice (const juce::String& id, const juce::String& label, const juce::String& tip, juce::StringArray names, ParameterOf of)
{
    const auto last = std::max (1, names.size() - 1);
    auto row = through (rowOf (PortalRow::Kind::choice, id, label, tip), of);
    row.options = [names] { return names; };
    row.get = [get = row.get, last] { return std::round (get() * last); };
    row.set = [set = row.set, last] (double v) { set (v / last); };
    return row;
}

PortalRow parameterSwitch (const juce::String& id, const juce::String& label, const juce::String& tip, ParameterOf of)
{
    auto row = through (rowOf (PortalRow::Kind::toggle, id, label, tip), of);
    row.get = [get = row.get] { return get() >= 0.5 ? 1.0 : 0.0; };
    return row;
}
} // namespace wwd
