#include "Elements.h"

namespace wwd
{
namespace
{
const juce::Identifier elementProperty { "wwdElement" };
const juce::Identifier zoneProperty { "wwdZone" };

struct Generic
{
    const char* suffix;
    const char* label;
    std::optional<MaterialRole> role;
    const char* part;
    const char* outputs;
};

// Widgets every zone has. A knob also carries its value ring (the knobArc part).
const Generic generics[] = {
    { "button", "Button", MaterialRole::raised, nullptr, "fill, outline, text" },
    { "menu", "Drop-down", MaterialRole::raised, nullptr, "fill, outline, text" },
    { "field", "Field", MaterialRole::inset, nullptr, "fill, outline, text" },
    { "knob", "Knob", MaterialRole::knob, "knobArc", "fill, outline, ring" },
    { "slider", "Slider", MaterialRole::inset, nullptr, "fill, outline" },
    { "switch", "Switch", MaterialRole::inset, nullptr, "fill, outline" },
    { "scrollbar", "Scroll bar", std::nullopt, "scrollbar", "bar" },
};

std::vector<ElementInfo> build()
{
    std::vector<ElementInfo> list;
    list.push_back ({ "window", "Window bars", Zone::window, MaterialRole::panel, nullptr, "fill, outline" });
    for (auto zone : themedZones)
    {
        static std::vector<std::unique_ptr<juce::String>> labels;   // ElementInfo holds plain pointers
        labels.push_back (std::make_unique<juce::String> (zoneLabel (zone)));
        list.push_back ({ zoneKey (zone), labels.back()->toRawUTF8(), zone, MaterialRole::panel, nullptr, "fill, outline" });
    }

    // Things with names of their own (DRAFT list; each system adds its own).
    const ElementInfo named[] = {
        { "window/tab", "Panel tab", Zone::window, std::nullopt, "tab", "box, outline, focus line" },
        { "window/float", "Floating panel", Zone::window, std::nullopt, "float", "outline, shadow" },
        { "window/workspace-drawing", "Workspace drawings", Zone::window, MaterialRole::raised, nullptr, "fill, outline" },
        { "window/drop", "Drop places", Zone::window, std::nullopt, "drop", "outlines, fill, landing place" },
        { "window/icon", "Icons", Zone::window, std::nullopt, "icon", "lines, letters, fold marks" },
        { "transport/position", "Position display", Zone::transport, MaterialRole::screen, nullptr, "fill, outline, text" },
        { "browser/guide", "Guide", Zone::browser, MaterialRole::card, nullptr, "fill, outline" },
        { "browser/list", "Sound list", Zone::browser, std::nullopt, "list", "rows, dividers" },
        { "arrangement/track", "Track", Zone::arrangement, std::nullopt, "track", "mark, lane" },
        { "arrangement/header", "Track header", Zone::arrangement, std::nullopt, "header", "fill, divider" },
        { "arrangement/header/meter", "Track header meter", Zone::arrangement, std::nullopt, "meter", "bars" },
        { "arrangement/ruler", "Ruler", Zone::arrangement, std::nullopt, "ruler", "fill, ticks" },
        { "arrangement/clip", "Clip", Zone::arrangement, std::nullopt, "clip", "fill, lines, outline" },
        { "arrangement/grid", "Grid", Zone::arrangement, std::nullopt, "grid", "lines" },
        { "arrangement/playhead", "Playhead", Zone::arrangement, std::nullopt, "playhead", "line" },
        { "arrangement/notes/note", "Note", Zone::arrangement, std::nullopt, "clip", "fill, outline, start" },
        { "arrangement/notes/pitchLine", "Pitch line on a note", Zone::arrangement, std::nullopt, "selection", "colour" },
        { "arrangement/notes/ghost", "Ghost note", Zone::arrangement, std::nullopt, "clip", "fill, outline" },
        { "arrangement/notes/written", "Where a note was written", Zone::arrangement, std::nullopt, "clip", "outline, its strength" },
        { "arrangement/notes/keys", "Keyboard", Zone::arrangement, std::nullopt, "header", "fill, divider" },
        { "arrangement/notes/velocity", "Velocity lane", Zone::arrangement, std::nullopt, "ruler", "fill" },
        { "arrangement/notes/laneData", "Lane data dot", Zone::arrangement, std::nullopt, "selection", "colour" },
        { "arrangement/notes/adjusted", "Notes of an adjustment", Zone::arrangement, std::nullopt, "selection", "outline" },
        { "arrangement/notes/tools", "Notes tools", Zone::arrangement, std::nullopt, "header", "fill, divider, buttons" },
        { "arrangement/notes/portal", "Properties", Zone::arrangement, MaterialRole::card, nullptr, "fill, outline, text" },
        { "arrangement/notes/portal/tab", "Properties tab", Zone::arrangement, std::nullopt, "tab", "text, line under the chosen one" },
        { "arrangement/notes/portal/block", "Properties block title", Zone::arrangement, std::nullopt, "header", "divider" },
        { "arrangement/notes/portal/field", "Properties field", Zone::arrangement, MaterialRole::inset, nullptr, "fill, outline, text" },
        { "arrangement/notes/portal/check", "Properties check box", Zone::arrangement, MaterialRole::inset, nullptr, "fill, outline" },
        { "arrangement/notes/portal/icon", "Properties icon button", Zone::arrangement, MaterialRole::raised, nullptr, "fill, outline, icon" },
        { "arrangement/notes/portal/modulation", "Modulated amount", Zone::arrangement, std::nullopt, "knobArc", "line, dot" },
        { "arrangement/notes/range", "Selection span", Zone::arrangement, std::nullopt, "selection", "zone, outline, stretch handles" },
        { "arrangement/audio/tools", "Audio tools", Zone::arrangement, std::nullopt, "header", "fill, divider, buttons" },
        { "arrangement/audio/sound", "Sound up close", Zone::arrangement, std::nullopt, "clip", "lines" },
        { "arrangement/audio/marker", "Warp marker", Zone::arrangement, std::nullopt, "handle", "diamond, line, glow" },
        { "arrangement/automation", "Automation lane", Zone::arrangement, std::nullopt, "curve", "line, points, fill, glow" },
        { "arrangement/range", "Time range", Zone::arrangement, std::nullopt, "selection", "edges" },
        { "arrangement/take", "Take", Zone::arrangement, std::nullopt, "clip", "fill, lines, outline" },
        { "arrangement/automation/handle", "Bend handle", Zone::arrangement, std::nullopt, "handle", "diamond, glow" },
        { "arrangement/marker", "Marker", Zone::arrangement, std::nullopt, "clip", "fill, outline, text" },
        { "arrangement/section", "Song section", Zone::arrangement, std::nullopt, "clip", "fill, outline, text" },
        { "arrangement/markerLine", "Marker guide line", Zone::arrangement, std::nullopt, "clip", "fill, glow" },
        { "arrangement/sectionShade", "Section shading", Zone::arrangement, std::nullopt, "clip", "fill" },
        { "arrangement/tempo", "Tempo tag", Zone::arrangement, std::nullopt, "clip", "selected" },
        { "arrangement/back", "Back to arrangement", Zone::arrangement, MaterialRole::raised, nullptr, "fill, outline, text" },
        { "arrangement/session/head", "Session column", Zone::arrangement, std::nullopt, "header", "fill, divider" },
        { "arrangement/session/cell", "Cell", Zone::arrangement, std::nullopt, "clip", "fill, lines, outline" },
        { "arrangement/session/empty", "Empty cell", Zone::arrangement, MaterialRole::inset, nullptr, "fill, outline" },
        { "arrangement/session/progress", "Cell progress", Zone::arrangement, std::nullopt, "playhead", "line" },
        { "arrangement/session/recording", "Cell being recorded", Zone::arrangement, MaterialRole::inset, nullptr, "fill, outline" },
        { "arrangement/session/scene", "Scene", Zone::arrangement, MaterialRole::raised, nullptr, "fill, outline, text" },
        { "beat/step", "Step", Zone::beat, std::nullopt, "step", "fill" },
        { "mixer/strip", "Strip", Zone::mixer, MaterialRole::card, nullptr, "fill, outline" },
        { "mixer/strip/insert", "Insert", Zone::mixer, MaterialRole::raised, nullptr, "fill, outline, text" },
        { "mixer/strip/fader", "Fader", Zone::mixer, MaterialRole::raised, nullptr, "fill, outline" },
        { "mixer/strip/meter", "Meter", Zone::mixer, std::nullopt, "meter", "bars, ticks" },
        { "devices/card", "Device", Zone::devices, MaterialRole::card, nullptr, "fill, outline" },
        { "devices/learning", "Learn mode", Zone::devices, std::nullopt, "clip", "fill, outline" },
        { "devices/rack", "Rack", Zone::devices, MaterialRole::panel, nullptr, "fill, outline" },
        { "devices/chain", "Rack's chain", Zone::devices, MaterialRole::panel, nullptr, "fill, outline" },
        { "devices/screen", "Device screen", Zone::devices, MaterialRole::screen, nullptr, "fill, outline, text" },
        { "devices/meter", "Device meter", Zone::devices, std::nullopt, "meter", "bars" },
        { "devices/source", "Modulation source", Zone::devices, MaterialRole::raised, nullptr, "fill, outline, text" },
        { "devices/modulation", "Modulation ring", Zone::devices, std::nullopt, "knobArc", "ring" },
        { "settings/section", "Section", Zone::settings, MaterialRole::card, nullptr, "fill, outline" },
        { "settings/changed", "Changed setting", Zone::settings, std::nullopt, "selection", "bar" },
    };
    list.insert (list.end(), std::begin (named), std::end (named));

    static std::vector<std::unique_ptr<juce::String>> names;
    std::vector<Zone> zones { Zone::window };
    zones.insert (zones.end(), themedZones.begin(), themedZones.end());
    for (auto zone : zones)
        for (const auto& g : generics)
        {
            names.push_back (std::make_unique<juce::String> (juce::String (zone == Zone::window ? "window" : zoneKey (zone)) + "/" + g.suffix));
            list.push_back ({ names.back()->toRawUTF8(), g.label, zone, g.role, g.part, g.outputs });
        }
    return list;
}
} // namespace

const std::vector<ElementInfo>& allElements()
{
    static const auto list = build();
    return list;
}

const ElementInfo* findElement (const juce::String& name)
{
    for (const auto& e : allElements())
        if (name == e.name)
            return &e;
    return nullptr;
}

void tagElement (juce::Component& c, const char* name)
{
    jassert (findElement (name) != nullptr);
    c.getProperties().set (elementProperty, juce::String (name));
}

void markZone (juce::Component& c, Zone z)
{
    c.getProperties().set (zoneProperty, (int) z);
}

std::optional<Zone> zoneRootOf (const juce::Component& c)
{
    if (const auto* z = c.getProperties().getVarPointer (zoneProperty))
        return (Zone) (int) *z;
    return std::nullopt;
}

Zone zoneOf (const juce::Component& c)
{
    for (auto* p = &c; p != nullptr; p = p->getParentComponent())
        if (const auto* z = p->getProperties().getVarPointer (zoneProperty))
            return (Zone) (int) *z;
    return Zone::window;
}

const ElementInfo* elementOf (const juce::Component& c)
{
    if (const auto* tagged = c.getProperties().getVarPointer (elementProperty))
        return findElement (tagged->toString());

    const char* suffix = nullptr;
    if (dynamic_cast<const juce::ComboBox*> (&c) != nullptr)
        suffix = "menu";
    else if (dynamic_cast<const juce::ToggleButton*> (&c) != nullptr)
        suffix = "switch";
    else if (dynamic_cast<const juce::Button*> (&c) != nullptr)
        suffix = "button";
    else if (dynamic_cast<const juce::TextEditor*> (&c) != nullptr)
        suffix = "field";
    else if (dynamic_cast<const juce::ScrollBar*> (&c) != nullptr)
        suffix = "scrollbar";
    else if (auto* slider = dynamic_cast<const juce::Slider*> (&c))
        suffix = slider->isRotary() ? "knob" : slider->isBar() ? "field" : "slider";

    if (suffix == nullptr)
        return nullptr;
    const auto zone = zoneOf (c);
    return findElement (juce::String (zone == Zone::window ? "window" : zoneKey (zone)) + "/" + suffix);
}
} // namespace wwd
