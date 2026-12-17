#pragma once

#include "theme/Elements.h"

namespace wwd
{
/** One tier the style editor can edit (theme-engine.md "Style tab"), widest first: everything, a panel, a kind of
    surface (a material role), a part. */
struct StyleTier
{
    enum class Kind { everything, panel, material, part } kind = Kind::everything;
    Zone zone = Zone::window;
    MaterialRole role = MaterialRole::panel;   // for a material
    juce::String part;                        // for a part ("clip")
    juce::String label;                       // "Everything", "Mixer", "Strip", "Clip"
    juce::Component::SafePointer<juce::Component> component;   // what's outlined while you hover the tier
};

/** The tiers under a right-click and the one picked. */
struct StyleTarget
{
    std::vector<StyleTier> tiers;
    size_t selected = 0;
};

/** For a component that draws several elements itself (the arrangement draws clips, tracks and the playhead): the
    element under a point of it, by registry name, or nullptr. */
class DrawsElements
{
public:
    virtual ~DrawsElements() = default;
    virtual const char* elementAt (juce::Point<int>) const = 0;
};

namespace styleMenu
{
    /** The tiers under `where` in `clicked`, widest first, with the innermost picked. */
    StyleTarget tiersAt (juce::Component& clicked, juce::Point<int> where);

    /** Shows a right-click menu with the Style items added (theme-engine.md "Style tab"): one item for the
        most specific thing under the mouse (the Style tab's tiers choose a wider group). */
    void show (juce::PopupMenu);

    /** Where the Style items go: the main window opens Settings › Appearance › Style at the tier. */
    inline std::function<void (const StyleTarget&)> open;

    /** From now on, a right-click on anything that opens no menu of its own opens the Style items alone (outside text
        fields and plugin windows). Call once, after `open` is set. */
    void installFallback();
} // namespace styleMenu
} // namespace wwd
