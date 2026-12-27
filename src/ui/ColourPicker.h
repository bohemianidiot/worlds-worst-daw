#pragma once

#include "theme/ThemeManager.h"

namespace wwd
{
/** The one colour picker (theme-engine.md "The colour picker and your colour library"), a plain popover beside
    `anchor`: the current colour, its hex (also a name the theme gives), opacity, Wheel… for any colour, the theme's own
    colours (picking one writes its name, so it follows the theme), the track colours, Recent, Saved and your groups.
    Calls `onPick` with each colour chosen, as the language writes it; the colour you end on goes into Recent when it
    closes. */
void openColourPicker (ThemeManager&, juce::Component& anchor, const juce::String& current,
                       std::function<void (const juce::String&)> onPick);
} // namespace wwd
