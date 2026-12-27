#pragma once

#include "theme/Elements.h"

namespace wwd
{
/** One tier the Look panel can edit (graphics.md), widest first: everything, a panel, a kind of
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

namespace styleMenu
{
    /** The tiers under `where` in `clicked`, widest first, with the innermost picked. */
    StyleTarget tiersAt (juce::Component& clicked, juce::Point<int> where);

    /** Shows a right-click menu with the Style items added (graphics.md "Pick a part"): one item for the
        most specific thing under the mouse (the panel's tiers choose a wider group). */
    void show (juce::PopupMenu);

    /** Where the Style items go. Nobody answers until graphics.md 6.2, and then there are none. */
    inline std::function<void (const StyleTarget&)> open;

    /** From now on, a right-click on anything that opens no menu of its own opens the Style items alone (outside text
        fields and plugin windows). Call once, after `open` is set. */
    void installFallback();
} // namespace styleMenu
} // namespace wwd
