#include "PortalRows.h"
#include "engine/Notes.h"

namespace wwd
{
PortalRow rowOf (PortalRow::Kind kind, const juce::String& id, const juce::String& label, const juce::String& tip)
{
    PortalRow row;
    row.kind = kind;
    row.id = id;
    row.label = label;
    row.tip = tip;
    return row;
}

PortalRow toggleRow (const juce::String& id, const juce::String& label, const juce::String& tip, std::function<bool()> get, std::function<void (bool)> set)
{
    auto row = rowOf (PortalRow::Kind::toggle, id, label, tip);
    row.get = [get = std::move (get)] { return get() ? 1.0 : 0.0; };
    row.set = [set = std::move (set)] (double v) { set (v > 0.5); };
    return row;
}

PortalRow choiceRow (const juce::String& id, const juce::String& label, const juce::String& tip, juce::StringArray options,
                     std::function<int()> get, std::function<void (int)> set)
{
    auto row = rowOf (PortalRow::Kind::choice, id, label, tip);
    row.options = [options = std::move (options)] { return options; };
    row.get = [get = std::move (get)] { return (double) get(); };
    row.set = [set = std::move (set)] (double v) { set (juce::roundToInt (v)); };
    return row;
}

PortalRow iconRow (const juce::String& id, const juce::String& label, const juce::String& tip, juce::StringArray names, std::function<Icon (int)> icon,
                   std::function<int()> get, std::function<void (int)> set)
{
    auto row = choiceRow (id, label, tip, std::move (names), std::move (get), std::move (set));
    row.kind = PortalRow::Kind::icons;
    row.icon = std::move (icon);
    return row;
}

PortalRow withTips (PortalRow row, juce::StringArray tips)
{
    row.iconTips = std::move (tips);
    return row;
}

PortalRow asNumber (PortalRow row)
{
    row.kind = PortalRow::Kind::number;
    return row;
}

PortalRow settingRow (AppPropertyStorage* storage, const SettingInfo& s, const juce::String& id)
{
    using Kind = SettingInfo::Kind;
    auto row = rowOf (s.kind == Kind::toggle ? PortalRow::Kind::toggle : s.kind == Kind::list ? PortalRow::Kind::choice : PortalRow::Kind::number,
                      id, s.shortName != nullptr ? s.shortName : s.name, s.help);
    juce::StringArray names;
    for (const auto& c : s.choices)
        names.add (juce::String::fromUTF8 (c.name));
    row.options = [names] { return names; };
    row.min = s.min;
    row.max = s.max;
    row.step = s.step;
    row.neutral = s.usual;
    row.text = [&s] (double v) { return s.text (v); };
    row.get = [storage, &s] { return storage != nullptr ? storage->value (s) : s.usual; };
    row.set = [storage, &s] (double v) { if (storage != nullptr) storage->setValue (s, v); };
    return row;
}

juce::String automaticAtZero (double v) { return v > 0.0 ? juce::String (juce::roundToInt (v)) + " px" : juce::String ("Automatic"); }

PortalRow percentRow (const juce::String& id, const juce::String& label, const juce::String& tip, double highest, double neutral,
                      std::function<double()> get, std::function<void (double)> set)
{
    auto row = rowOf (PortalRow::Kind::slider, id, label, tip);
    row.max = highest;
    row.neutral = neutral;
    row.text = [] (double v) { return juce::String (juce::roundToInt (v)) + "%"; };
    row.get = std::move (get);
    row.set = std::move (set);
    return row;
}

PortalRow pitchRow (const juce::String& id, const juce::String& label, const juce::String& tip, int neutral,
                    std::function<int()> get, std::function<void (int)> set)
{
    auto row = rowOf (PortalRow::Kind::number, id, label, tip + ". Click the note to type one, like F#3");
    row.max = 127.0;
    row.neutral = neutral;
    row.text = [] (double v) { return pitchName (juce::roundToInt (v)); };
    row.parse = [] (const juce::String& typed) -> std::optional<double>
    {
        const auto pitch = parsePitch (typed);
        return pitch ? std::optional<double> (*pitch) : std::nullopt;
    };
    row.get = [get = std::move (get)] { return (double) get(); };
    row.set = [set = std::move (set)] (double v) { set (juce::roundToInt (v)); };
    return row;
}

PortalRow fieldRow (const juce::String& id, const juce::String& label, const juce::String& tip, std::function<juce::String()> get, std::function<void (const juce::String&)> set)
{
    auto row = rowOf (PortalRow::Kind::field, id, label, tip);
    row.fieldText = std::move (get);
    row.setFieldText = std::move (set);
    return row;
}

//==============================================================================
namespace
{
/** The shortest length a halving slider names; below it the slider runs evenly down to 0. */
double finest (TimeUnit unit) { return unit == TimeUnit::gridSteps ? 0.25 : 1.0 / 32.0; }   // a quarter of a step; a 1/128
bool halves (TimeUnit unit)   { return unit == TimeUnit::noteValue || unit == TimeUnit::gridSteps; }
constexpr double longestTyped = 64.0;      // beats or grid steps: 16 bars of 4/4
constexpr double longestTypedMs = 10000.0;

const char* unitName (TimeUnit unit)
{
    switch (unit)
    {
        case TimeUnit::milliseconds:  return "ms";
        case TimeUnit::gridSteps:     return "grid";
        case TimeUnit::percentOfNote: return "%";
        case TimeUnit::noteValue:     break;
    }
    return "note";
}
} // namespace

double timeToSlider (TimeValue v)
{
    if (! halves (v.unit))
        return v.amount;
    const auto x = std::abs (v.amount) / finest (v.unit);
    return std::copysign (x <= 1.0 ? x : std::log2 (x) + 1.0, v.amount);
}

TimeValue timeFromSlider (double position, TimeUnit unit)
{
    if (! halves (unit))
        return { position, unit };
    const auto p = std::abs (position);
    return { std::copysign ((p <= 1.0 ? p : std::pow (2.0, p - 1.0)) * finest (unit), position), unit };
}

juce::String eitherWay (TimeValue v) { return juce::String::fromUTF8 ("\xc2\xb1") + v.text(); }

PortalRow timeRow (const juce::String& id, const juce::String& label, const juce::String& tip, std::function<TimeValue()> get, std::function<void (TimeValue)> set,
                   std::vector<TimeTravel> travels, std::function<TimeScale()> scale, const juce::String& zero, std::function<juce::String (TimeValue)> format)
{
    auto row = rowOf (PortalRow::Kind::slider, id, label, tip + ". Click the number to type any length, like 1/16, 1/8T or 20 ms");
    for (const auto& t : travels)
        row.units.push_back ({ unitName (t.unit), timeToSlider ({ t.min, t.unit }), timeToSlider ({ t.max, t.unit }), 1.0 });
    const auto below = travels.front().min < 0.0, none = travels.front().min <= 0.0;
    const auto kept = [below, none] (TimeValue v)   // what a typed or dragged length is held to
    {
        const auto most = halves (v.unit) ? longestTyped : longestTypedMs;
        const auto least = below ? -most : none ? 0.0 : halves (v.unit) ? finest (v.unit) / 8.0 : 1.0;
        return TimeValue { juce::jlimit (least, most, v.amount), v.unit };
    };
    const auto indexOf = [travels] (TimeUnit unit)
    {
        for (size_t i = 0; i < travels.size(); ++i)
            if (travels[i].unit == unit)
                return (int) i;
        return -1;
    };
    row.lowest = -longestTypedMs;   // `kept` says which
    row.highest = longestTypedMs;
    row.get = [get] { return timeToSlider (get()); };
    row.set = [get, set, kept] (double v) { set (kept (timeFromSlider (v, get().unit))); };
    row.unit = [get, indexOf] { return std::max (0, indexOf (get().unit)); };
    row.setUnit = [get, set, travels, scale] (int i) { set (get().in (travels[(size_t) i].unit, scale())); };
    row.text = [get, zero, format] (double v)
    {
        const auto value = timeFromSlider (v, get().unit);
        return std::abs (value.amount) < 1.0e-9 && zero.isNotEmpty() ? zero : format != nullptr ? format (value) : value.number();
    };
    // Typed: "20 ms" over a note value switches the row to ms; a unit the row lacks is worked out in the one it has.
    const auto read = [get, below, none, zero] (const juce::String& typed) -> std::optional<TimeValue>
    {
        auto t = typed.trim().toLowerCase().trimCharactersAtStart (juce::String::fromUTF8 ("\xc2\xb1+ "));
        if (none && (t == zero.toLowerCase() || t == "0" || t == "off" || t == "none"))
            return TimeValue { 0.0, get().unit };
        const auto minus = below && (t.startsWithChar ('-') || t.startsWith ("gap"));
        auto v = TimeValue::parse (t.trimCharactersAtStart ("-gapoverl "), get().unit);
        if (v && minus)
            v->amount = -v->amount;
        return v && (none || v->amount > 0.0) ? v : std::nullopt;
    };
    row.typedUnit = [read, indexOf] (const juce::String& typed) -> std::optional<int>
    {
        const auto v = read (typed);
        return v && indexOf (v->unit) >= 0 ? std::optional<int> (indexOf (v->unit)) : std::nullopt;
    };
    row.parse = [get, read, scale] (const juce::String& typed) -> std::optional<double>
    {
        const auto v = read (typed);
        return v ? std::optional<double> (timeToSlider (v->in (get().unit, scale()))) : std::nullopt;
    };
    return row;
}

int ScaleList::itemOf (int scale) const
{
    const auto at = std::find (order.begin(), order.end(), scale);
    return at == order.end() ? -1 : (int) (at - order.begin());
}

ScaleList scaleList()
{
    ScaleList list;
    for (const auto modal : { false, true })   // the modes in a list of their own
    {
        if (modal)
            list.names.add (">>Modal scales");
        for (int i = 0; i < (int) scales().size(); ++i)
            if (scales()[(size_t) i].modal == modal)
            {
                list.names.add (scales()[(size_t) i].name);
                list.order.push_back (i);
            }
    }
    return list;
}

PortalRow beside (PortalRow row, const juce::String& previousId)
{
    row.pairWith = previousId;
    return row;
}

PortalRow when (PortalRow row, std::function<bool()> shown, int indent)
{
    row.shown = std::move (shown);
    row.indent = indent;
    return row;
}
} // namespace wwd
