#pragma once

#include "Panel.h"

namespace wwd
{
/** The main window's arrangement of panels (theme-adoption.md "The main window is a small layout tree"): splits, as
    rows or columns, of panels named by id. 11.3 makes it editable and saves it; here it's data that's laid out. */
struct Workspace
{
    enum class Kind { row, column, panel };
    Kind kind = Kind::panel;
    juce::String panel;                // a panel's id ("browser"), for Kind::panel
    std::vector<Workspace> children;   // a split's, in order

    /** Today's arrangement: the menu bar and transport across the top, the browser beside the view, the device panel
        below them and the status strip at the bottom. */
    static Workspace standard();
};

/** Lays `tree` out in `area` with `gap` between panels. `find` gives a panel by id, or nullptr for one that takes no
    room (hidden, or in a window of its own); `sizeOf` gives a panel's size along its split, or 0 to share what's left.
    Each panel learns which of its sides border another panel, for dividers while docked. */
void layOut (const Workspace& tree, juce::Rectangle<int> area, int gap,
             const std::function<Panel* (const juce::String&)>& find,
             const std::function<int (const juce::String&)>& sizeOf);
} // namespace wwd
