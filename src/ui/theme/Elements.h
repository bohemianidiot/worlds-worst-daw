#pragma once

#include "Theme.h"

namespace wwd
{
/** The element registry (theme-engine.md "Where this goes", point 1): every thing the app draws, once, by name, with
    its zone, its material role or part, and what it paints. The Style tab's tiers, theme files' `elements.<name>`
    keys and the docs all read this list, so a thing is styleable because it's here. */
struct ElementInfo
{
    const char* name;      // "mixer/strip/meter"
    const char* label;     // "Meter"
    Zone zone;
    std::optional<MaterialRole> role;
    const char* part;      // a `parts` key ("meter"), or nullptr for a surface
    const char* outputs;   // what it paints: "fill, outline, text", "lines", ...
};

const std::vector<ElementInfo>& allElements();
const ElementInfo* findElement (const juce::String& name);

/** Tags a component as an element. Generic widgets (buttons, fields, knobs, switches) needn't be tagged: they're
    `<zone>/button` and so on, from their type and their zone. */
void tagElement (juce::Component&, const char* name);

/** The element a component is, tagged or by its type; nullptr for plain layout components. */
const ElementInfo* elementOf (const juce::Component&);

/** The zone a component sits in: the nearest ancestor (or itself) set with ThemeLookAndFeel::setZone. */
Zone zoneOf (const juce::Component&);

/** The zone a component is the root of, if it is one. */
std::optional<Zone> zoneRootOf (const juce::Component&);

/** Marks a component as the root of a zone (ThemeLookAndFeel::setZone does this and sets the zone's LookAndFeel). */
void markZone (juce::Component&, Zone);

/** For a component that draws several elements itself (the arrangement draws clips, tracks and the playhead): the
    element under a point of it, by registry name, or nullptr. */
class DrawsElements
{
public:
    virtual ~DrawsElements() = default;
    virtual const char* elementAt (juce::Point<int>) const = 0;
};
} // namespace wwd
