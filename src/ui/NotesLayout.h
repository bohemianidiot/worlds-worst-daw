#pragma once

#include "Workspace.h"

namespace wwd
{
/** Where the Notes panel's parts sit inside it (properties-portal.md "The Notes panel's inner layout"): the tool row, the
    lane stack and Properties round the grid, which never moves. Each part has a few sides it can take, so this is a side
    per part, not a tree. Kept with the workspace as compact JSON. */
struct NotesLayout
{
    enum class Part { tools, lanes, properties };

    DockSide tools = DockSide::top;              // top, left or right: a row, or a column
    bool toolsFolded = false;                    // to its grip
    DockSide lanes = DockSide::bottom;           // under the notes, or over them (under the ruler)
    bool lanesFolded = false;                    // every lane to its header
    int laneHeader = 0;                          // how wide the lane headers (and the keys above them) are; 0: the titles fit
    DockSide properties = DockSide::right;       // or left
    bool propertiesShown = true, propertiesFolded = false;
    int propertiesWidth = 0;                     // 0: the theme's
    bool toolsKept = false, lanesKept = false, propertiesKept = false;   // opened by hand: a small panel leaves it open

    bool operator== (const NotesLayout&) const = default;

    static bool canTake (Part, DockSide);
    DockSide sideOf (Part) const;
    void dock (Part, DockSide);                  // a side it can't take changes nothing

    bool isFolded (Part) const;
    /** Folded or opened by hand. What's opened by hand stays open however small the panel. */
    void fold (Part, bool);

    /** The room rule (properties-portal.md "Room"), for every panel: its main thing gets at least this much of it. */
    static constexpr double mainShare = 0.6;
    /** This layout as a panel of this size shows it: while `mainOf` it is too small, Properties fold, then the lanes, then the
        tool row, but not what's kept open by hand. Nothing here changes: with room again, they're back. */
    NotesLayout withRoom (juce::Rectangle<int> panel, const std::function<juce::Rectangle<int> (const NotesLayout&)>& mainOf) const;

    /** What differs from `usual` (how a panel starts out: Properties folded, in most); empty when nothing does. */
    juce::String toString (const NotesLayout& usual) const;
    juce::String toString() const { return toString (NotesLayout()); }
    static NotesLayout fromString (const juce::String&, NotesLayout usual);
    static NotesLayout fromString (const juce::String& text) { return fromString (text, NotesLayout()); }

    /** The panel cut up: Properties down its side, the full height; the tool row inside that; the rest is the edit area
        (ruler, keys, notes and lanes). `toolsDepth` and `propertiesWidthNow` are what those two take as they are now. */
    struct Areas { juce::Rectangle<int> tools, properties, edit; };
    Areas areas (juce::Rectangle<int> panel, int toolsDepth, int propertiesWidthNow) const;
    /** The edit area under its ruler, cut into the lane stack, `depth` tall, and the keys and notes. */
    struct Body { juce::Rectangle<int> lanes, notes; };
    Body body (juce::Rectangle<int> underRuler, int depth) const;
};
} // namespace wwd
