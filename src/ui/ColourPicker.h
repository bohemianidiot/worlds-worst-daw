#pragma once

#include "theme/ThemeManager.h"

namespace wwd::appearance
{
/** The one colour picker (theme-engine.md "The colour picker and your colour library"), a plain popover beside
    `anchor`: the current colour, its hex (also a palette or role name), opacity, Wheel… for any colour, the theme's
    colours (picking one writes its name, so it follows the theme), the track colours, Recent, Saved and your groups.
    Calls `onPick` with each colour chosen; the colour you end on goes into Recent when it closes. */
void openColourPicker (ThemeManager&, juce::Component& anchor, const juce::var& current,
                       std::function<void (const juce::var&)> onPick);

/** "#RRGGBB", with "AA" when not opaque. */
juce::String hexString (juce::Colour);
} // namespace wwd::appearance
