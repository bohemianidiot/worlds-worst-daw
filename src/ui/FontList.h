#pragma once

#include "theme/ThemeManager.h"

namespace wwd
{
/** Every font there is, each name drawn in itself (graphics.md "Fonts"), in a popover beside `anchor`: a search, the
    ones that come with the app, the files you loaded, then this computer's others, and a button to load a file. Picking
    one leaves it open, so you can try the next; all of it is one step for Undo. `none`: a first row that picks nothing
    of its own ("Same as the font"), or "". */
void openFontList (ThemeManager&, juce::Component& anchor, const juce::String& current, const juce::String& none,
                   std::function<void (const juce::String&)> onPick);
} // namespace wwd
