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
        menu.addItem (name, true, grid.value == value, [e, value, grid] { setGrid (*e, { value, grid.triplets }); });
    };
    item ("Auto (follows zoom)", Grid::Value::autoZoom);
    item ("Bar", Grid::Value::bar);
    item ("1/2", Grid::Value::half);
    item ("1/4", Grid::Value::quarter);
    item ("1/8", Grid::Value::eighth);
    item ("1/16", Grid::Value::sixteenth);
    item ("1/32", Grid::Value::thirtySecond);
    menu.addSeparator();
    menu.addItem ("Triplets", grid.value != Grid::Value::off, grid.triplets, [e, grid] { setGrid (*e, { grid.value, ! grid.triplets }); });
    menu.addSeparator();
    item ("Off", Grid::Value::off);
    return menu;
}
} // namespace wwd
