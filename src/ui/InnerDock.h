#pragma once

#include "Workspace.h"
#include "theme/ThemeLookAndFeel.h"

namespace wwd
{
/** Where a drag would land, washed in `colour` and outlined (docking.md "Dragging and docking", DRAFT look). */
void paintLanding (juce::Graphics&, const Theme&, juce::Rectangle<int> zone, juce::Colour);
/** Words by the pointer while something is dragged: a pill at `at`, kept inside `area` (DRAFT look). */
void paintDragWords (juce::Graphics&, const Theme&, const juce::String& text, juce::Point<float> at, juce::Rectangle<float> area, juce::Colour edge);

/** Docking inside one panel (properties-portal.md "The Notes panel's inner layout"): while a part's grip is dragged, the
    sides it can take are outlined over the panel and the one under the pointer fills; letting go there docks it, anywhere
    else it stays. A part never leaves its panel. The panel lays this over its parts, and hands it the grip's mouse. */
class InnerDock final : public juce::Component
{
public:
    InnerDock();

    struct Place
    {
        DockSide side;
        juce::Rectangle<int> area;   // what the part would take there, in the panel
        juce::String words;          // "Below the notes"
    };
    /** A grip's drag: called on each move, it starts the drag after a few pixels. `places`: the sides it can take (where
        it is now among them), found once as it starts. */
    void drag (const juce::MouseEvent&, const std::function<std::vector<Place>()>& places);
    /** The grip let go: the side under the pointer, if any. */
    std::optional<DockSide> drop();
    void cancel();   // Esc: the rest of the drag does nothing
    bool isDragging() const { return ! places.empty(); }

    /** The place under `p`: the one it's in, or within `reach` of (a tool row is thin). */
    static int placeAt (const std::vector<Place>&, juce::Point<int> p, int reach);

    void paint (juce::Graphics&) override;

private:
    std::vector<Place> places;
    int over = -1;
    juce::Point<int> pointer;
    juce::Time cancelled;   // the press whose drag was cancelled
    juce::Time pressed;
};
} // namespace wwd
