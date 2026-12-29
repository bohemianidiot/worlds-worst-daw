#include "NotesLayout.h"

namespace wwd
{
namespace
{
const std::pair<DockSide, const char*> sideNames[] { { DockSide::left, "left" }, { DockSide::right, "right" }, { DockSide::top, "top" }, { DockSide::bottom, "bottom" } };

juce::String nameOf (DockSide side)
{
    for (const auto& [s, name] : sideNames)
        if (s == side)
            return name;
    return {};
}

juce::Rectangle<int> takeFrom (juce::Rectangle<int>& area, DockSide side, int depth)
{
    switch (side)
    {
        case DockSide::left:   return area.removeFromLeft (depth);
        case DockSide::right:  return area.removeFromRight (depth);
        case DockSide::top:    return area.removeFromTop (depth);
        case DockSide::bottom: return area.removeFromBottom (depth);
        case DockSide::centre: break;
    }
    return {};
}
} // namespace

bool NotesLayout::canTake (Part part, DockSide side)
{
    switch (part)
    {
        case Part::tools:      return side == DockSide::top || side == DockSide::left || side == DockSide::right;
        case Part::lanes:      return side == DockSide::top || side == DockSide::bottom;
        case Part::properties: return side == DockSide::left || side == DockSide::right;
    }
    return false;
}

DockSide NotesLayout::sideOf (Part part) const
{
    return part == Part::tools ? tools : part == Part::lanes ? lanes : properties;
}

void NotesLayout::dock (Part part, DockSide side)
{
    if (canTake (part, side))
        (part == Part::tools ? tools : part == Part::lanes ? lanes : properties) = side;
}

bool NotesLayout::isFolded (Part part) const
{
    return part == Part::tools ? toolsFolded : part == Part::lanes ? lanesFolded : propertiesFolded;
}

void NotesLayout::fold (Part part, bool folded)
{
    (part == Part::tools ? toolsFolded : part == Part::lanes ? lanesFolded : propertiesFolded) = folded;
    (part == Part::tools ? toolsKept : part == Part::lanes ? lanesKept : propertiesKept) = ! folded;
}

NotesLayout NotesLayout::withRoom (juce::Rectangle<int> panel, const std::function<juce::Rectangle<int> (const NotesLayout&)>& mainOf) const
{
    auto l = *this;
    const auto areaOf = [] (juce::Rectangle<int> r) { return (double) r.getWidth() * r.getHeight(); };
    for (const auto& [folded, kept] : { std::pair { &NotesLayout::propertiesFolded, propertiesKept || ! propertiesShown },
                                        { &NotesLayout::lanesFolded, lanesKept }, { &NotesLayout::toolsFolded, toolsKept } })
    {
        if (panel.isEmpty() || areaOf (mainOf (l)) >= mainShare * areaOf (panel))
            break;
        l.*folded = l.*folded || ! kept;
    }
    return l;
}

juce::String NotesLayout::toString (const NotesLayout& usual) const
{
    if (*this == usual)
        return {};
    auto* o = new juce::DynamicObject();
    const juce::var keep (o);
    for (const auto& [key, part] : { std::pair { "tools", Part::tools }, { "lanes", Part::lanes }, { "properties", Part::properties } })
        if (sideOf (part) != usual.sideOf (part))
            o->setProperty (key, nameOf (sideOf (part)));
    for (const auto& [key, value] : { std::pair { "toolsFolded", &NotesLayout::toolsFolded }, { "lanesFolded", &NotesLayout::lanesFolded },
                                      { "propertiesFolded", &NotesLayout::propertiesFolded }, { "propertiesShown", &NotesLayout::propertiesShown },
                                      { "toolsKept", &NotesLayout::toolsKept }, { "lanesKept", &NotesLayout::lanesKept }, { "propertiesKept", &NotesLayout::propertiesKept } })
        if (this->*value != usual.*value)
            o->setProperty (key, this->*value);
    if (laneHeader > 0)
        o->setProperty ("laneHeader", laneHeader);
    if (propertiesWidth > 0)
        o->setProperty ("propertiesWidth", propertiesWidth);
    return juce::JSON::toString (keep, true);
}

NotesLayout NotesLayout::fromString (const juce::String& text, NotesLayout l)
{
    const auto v = juce::JSON::parse (text);
    if (! v.isObject())
        return l;
    for (const auto& [key, part] : { std::pair { "tools", Part::tools }, { "lanes", Part::lanes }, { "properties", Part::properties } })
        for (const auto& [side, name] : sideNames)
            if (v[key].toString() == name)
                l.dock (part, side);
    for (const auto& [key, value] : { std::pair { "toolsFolded", &NotesLayout::toolsFolded }, { "lanesFolded", &NotesLayout::lanesFolded },
                                      { "propertiesFolded", &NotesLayout::propertiesFolded }, { "propertiesShown", &NotesLayout::propertiesShown },
                                      { "toolsKept", &NotesLayout::toolsKept }, { "lanesKept", &NotesLayout::lanesKept }, { "propertiesKept", &NotesLayout::propertiesKept } })
        l.*value = v.getProperty (key, l.*value);
    l.laneHeader = std::max (0, (int) v["laneHeader"]);
    l.propertiesWidth = std::max (0, (int) v["propertiesWidth"]);
    return l;
}

NotesLayout::Areas NotesLayout::areas (juce::Rectangle<int> panel, int toolsDepth, int propertiesWidthNow) const
{
    Areas a;
    if (propertiesShown)
        a.properties = takeFrom (panel, properties, propertiesWidthNow);
    a.tools = takeFrom (panel, tools, toolsDepth);
    a.edit = panel;
    return a;
}

NotesLayout::Body NotesLayout::body (juce::Rectangle<int> underRuler, int depth) const
{
    Body b;
    b.lanes = takeFrom (underRuler, lanes, depth);
    b.notes = underRuler;
    return b;
}
} // namespace wwd
