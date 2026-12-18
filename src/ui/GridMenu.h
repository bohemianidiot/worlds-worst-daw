#pragma once

#include "engine/Grid.h"

namespace wwd
{
/** The song's grid as a menu (docs/systems/editing.md, 7.5): the arrangement's grid button and the Notes panel share it. */
inline juce::PopupMenu gridMenu (te::Edit& edit)
{
    const auto grid = gridOf (edit);
    juce::PopupMenu menu;
    auto* e = &edit;   // the menu closes before the song can
    const auto item = [&] (const juce::String& name, Grid::Value value)
    {
        menu.addItem (name, true, grid.snap && grid.value == value, [e, value, grid] { auto g = grid; g.value = value; g.snap = true; setGrid (*e, g); });
    };
    item ("Auto (follows zoom)", Grid::Value::autoZoom);
    item ("Bar", Grid::Value::bar);
    item ("1/2", Grid::Value::half);
    item ("1/4", Grid::Value::quarter);
    item ("1/8", Grid::Value::eighth);
    item ("1/16", Grid::Value::sixteenth);
    item ("1/32", Grid::Value::thirtySecond);
    item ("1/64", Grid::Value::sixtyFourth);
    if (grid.value == Grid::Value::custom)   // typed in Notes settings
    {
        auto shown = grid;
        shown.snap = true;
        item (gridName (shown) + " (custom)", Grid::Value::custom);
    }
    menu.addSeparator();
    const auto feel = [&] (const juce::String& name, Grid::Feel f)
    {
        menu.addItem (name, grid.value != Grid::Value::custom, grid.value != Grid::Value::custom && grid.feel == f, [e, grid, f]
        {
            auto g = grid;
            g.feel = g.feel == f ? Grid::Feel::straight : f;
            setGrid (*e, g);
        });
    };
    feel ("Triplets", Grid::Feel::triplets);
    feel ("Dotted", Grid::Feel::dotted);
    menu.addSeparator();
    menu.addItem ("Snap to the grid", true, grid.snap, [e, grid] { auto g = grid; g.snap = ! g.snap; setGrid (*e, g); });
    return menu;
}
} // namespace wwd
