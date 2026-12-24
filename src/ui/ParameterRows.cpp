#include "ParameterRows.h"
#include "Knob.h"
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
    row.openMenu = [of] (juce::PopupMenu extra) { if (auto* p = of()) showParameterMenu (*p, std::move (extra)); };
    return row;
}
} // namespace

std::optional<double> parseParameter (te::AutomatableParameter& p, const juce::String& typed)
{
    const auto number = typed.trim();
    if (! number.containsAnyOf ("0123456789"))
        return std::nullopt;
    return p.valueRange.convertTo0to1 (p.valueRange.getRange().clipValue (number.getFloatValue()));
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
