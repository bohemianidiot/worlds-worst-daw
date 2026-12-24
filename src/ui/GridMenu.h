#pragma once

#include "PortalRows.h"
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
    if (grid.value == Grid::Value::custom)   // typed in Properties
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

/** The same as rows of Properties, for any window that snaps to it. Not an undo step: it's how you work. */
inline std::vector<PortalRow> gridRows (const juce::String& prefix, te::Edit& edit, std::function<void()> changed)
{
    const auto setTo = [&edit, changed] (std::function<void (Grid&)> change)
    {
        auto g = gridOf (edit);
        change (g);
        setGrid (edit, g);
        changed();
    };
    const auto isCustom = [&edit] { return gridOf (edit).value == Grid::Value::custom; };
    juce::StringArray names;
    for (int v = 0; v < (int) Grid::Value::custom; ++v)
        names.add (gridName ({ (Grid::Value) v }));
    names.add ("Custom");
    return {
        choiceRow (prefix + ".grid", "Grid", "What notes and clips snap to, here and in every window. Auto follows the zoom; Custom takes any division you type",
                   names, [&edit] { return (int) gridOf (edit).value; }, [setTo] (int i) { setTo ([i] (Grid& g) { g.value = (Grid::Value) i; }); }),
        when (fieldRow (prefix + ".gridCustom", "Division", "Any division: a note value like 1/5 or 1/7 (five or seven to a bar of 4/4), 3 per beat, 5 per bar",
                        [&edit] { auto g = gridOf (edit); g.snap = true; return gridName (g); },
                        [setTo] (const juce::String& typed)
                        {
                            if (auto g = parseGrid (typed))
                                setTo ([&g] (Grid& now) { g->snap = now.snap; now = *g; });
                        }), isCustom),
        when (beside (choiceRow (prefix + ".gridFeel", "Feel", "Straight steps, triplets (three in the time of two) or dotted ones (half as long again)", { "Straight", "Triplets", "Dotted" },
                                 [&edit] { return (int) gridOf (edit).feel; }, [setTo] (int i) { setTo ([i] (Grid& g) { g.feel = (Grid::Feel) i; }); }), prefix + ".grid"),
              [isCustom] { return ! isCustom(); }, 0),
        toggleRow (prefix + ".snap", "Snap", "Notes and clips land on the grid; off, anywhere (Alt frees a single drag)",
                   [&edit] { return gridOf (edit).snap; }, [setTo] (bool on) { setTo ([on] (Grid& g) { g.snap = on; }); }),
    };
}
} // namespace wwd
