#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "theme/Material.h"
#include <optional>
#include <set>

namespace wwd
{
/** DRAFT: how deep a panel docked along a whole edge of the window starts, in logical px. */
constexpr int edgeDockWidth = 280, edgeDockHeight = 220;

/** Where a panel lands beside another (docs/systems/docking.md): one of its edges, or its centre (as a tab). */
enum class DockSide { left, right, top, bottom, centre };

/** One node of a layout tree (docking.md "The layout tree"): a split, as a row or a column of children, or a tab
    group of panels named by id. A docked panel always sits in a tab group of one or more. Knows no components. */
struct LayoutNode
{
    enum class Kind { row, column, tabs };
    Kind kind = Kind::tabs;
    juce::StringArray panels;          // tabs: panel ids in tab order
    int selected = 0;                  // tabs: the shown one
    std::vector<LayoutNode> children;  // row or column, in order

    // As a child of a split: its extent along the split in logical px. `grow` children share what fixed ones leave,
    // in proportion to their size. `base` is the size it was given (a divider's double-click goes back to it).
    int size = 0, base = 0;
    bool grow = true;

    static LayoutNode tabs (juce::StringArray ids, int size = 0, bool grow = true);
    static LayoutNode split (Kind, std::vector<LayoutNode>, int size = 0, bool grow = true);

    bool isSplit() const { return kind != Kind::tabs; }
    bool operator== (const LayoutNode&) const;
};

/** A panel's or tab group's place outside the docked tree: a float's bounds are in the main window's docking area,
    a pop-out's on screen (logical px either way: no machine names, no paths). */
struct PlacedNode
{
    LayoutNode node;                 // a tab group
    juce::Rectangle<int> bounds;
    bool operator== (const PlacedNode& o) const { return node == o.node && bounds == o.bounds; }
};

/** Where a docked panel was last (docking.md "Per panel"): beside the node `up` levels above `beside`'s group, on
    `side`, at its size then. Dock back and reopening go there. */
struct LastPlace
{
    juce::String beside;
    DockSide side = DockSide::centre;
    int up = 0, size = 0;
    bool grow = true;
    bool operator== (const LastPlace& o) const
    {
        return beside == o.beside && side == o.side && up == o.up && size == o.size && grow == o.grow;
    }
};

/** A whole screen's layout: the docked tree, the floats (back to front), the pop-outs, which panels are collapsed
    and where each closed or moved panel was last docked. Each panel id appears at most once across the three parts.
    Every operation returns the new layout, normalised (no empty splits or groups, no one-child splits); the ones that
    can be refused return nothing. */
struct Layout
{
    std::optional<LayoutNode> docked;
    std::vector<PlacedNode> floats;
    std::vector<PlacedNode> popOuts;
    std::set<juce::String> collapsed;
    std::map<juce::String, LastPlace> lastPlace;
    /** How each panel with parts of its own arranges them inside (InnerLayoutOwner), as compact JSON; a panel at its
        defaults has none. */
    std::map<juce::String, juce::String> inner;

    bool operator== (const Layout&) const;

    enum class Where { closed, docked, floating, poppedOut };
    Where where (const juce::String& id) const;
    bool contains (const juce::String& id) const { return where (id) != Where::closed; }
    /** Every panel id in the layout: docked in tree order, then floats, then pop-outs. */
    juce::StringArray panelIds() const;
    /** The tab group holding `id`, wherever it is. */
    const LayoutNode* groupOf (const juce::String& id) const;

    // Operations. `ids` are moved together as one tab group (a whole group, or one tab of one).
    /** Beside `target`'s group (centre: as a tab of it), or along an outer edge of the window when `target` is empty.
        Refused for an unknown target, centre with no target, or a target among `ids`. `size`: how wide (or tall) along an
        outer edge; 0: as every panel there. */
    std::optional<Layout> dock (const juce::StringArray& ids, const juce::String& target, DockSide, int size = 0) const;
    /** Into the gap between two docked panels: between the two children of their nearest common split that hold
        them (`before` is in the earlier one). Refused when either moves with `ids`, or they aren't both docked. */
    std::optional<Layout> dockBetween (const juce::StringArray& ids, const juce::String& before, const juce::String& after) const;
    Layout floatAt (const juce::StringArray& ids, juce::Rectangle<int> bounds) const;
    Layout popOut (const juce::StringArray& ids, juce::Rectangle<int> bounds) const;
    Layout close (const juce::String& id) const;
    /** Back where it was last docked if that place still exists, else floating at `fallback`. Also Dock back. */
    Layout reopen (const juce::String& id, juce::Rectangle<int> fallback) const;
    /** A float's or pop-out's group back where `id` was last docked; along the bottom when that place is gone. */
    Layout dockBack (const juce::String& id) const;
    Layout collapse (const juce::String& id, bool) const;
    Layout select (const juce::String& id) const;   // makes it the shown tab of its group
    Layout raise (const juce::String& id) const;    // a float to the front
    Layout move (const juce::String& id, juce::Rectangle<int> bounds) const;   // the float or pop-out holding `id`

    /** Moves the divider after child `divider` of the split at `path` by `delta` px. `extents` are the split's
        children's current extents (grow children are re-based on them, so their proportions stay in px). Between a
        fixed and a grow child only the fixed one changes. */
    Layout resize (const std::vector<int>& path, int divider, int delta, const std::vector<int>& extents) const;
    /** A divider's double-click: the two children beside it go back to their base sizes. */
    Layout restoreSizes (const std::vector<int>& path, int divider, const std::vector<int>& extents) const;

    /** Drops repeated ids (the first stays), empty groups and splits, one-child splits, and fixes selections. */
    Layout normalised() const;
};

/** What the arrangement needs to know about a panel. Unknown ids (a panel from another version) take no room. */
struct PanelInfo
{
    bool known = false;
    juce::Point<int> minimum;     // the whole panel's smallest size, header and insets included
    int measuredWidth = 0, measuredHeight = 0;   // a size its content sets along that axis; 0: none
    int collapsedDepth = 0;       // its extent when collapsed: its header
};

/** Where a docked tree's tab groups and dividers go in an area (docking.md "Sizes"). */
struct Arrangement
{
    struct Group
    {
        juce::String shown;              // the group's shown panel
        juce::Rectangle<int> bounds;
        bool collapsed = false, sideways = false;   // sideways: collapsed in a row, a narrow strip
        std::vector<Side> dividers;      // sides it borders a later panel on (each shared edge once)
    };
    struct Divider
    {
        std::vector<int> path;           // the split's path from the root (child indices)
        int index = 0;                   // between child `index` and the next one shown
        bool row = true;                 // the split is a row: the divider is vertical
        juce::Rectangle<int> gap;        // the space between the two children (empty when docked flush)
        std::vector<int> extents;        // every child's extent along the split, 0 for those not shown
    };
    /** Every meeting of two shown children, resizable or not (beside Transport, say): a place to drop a panel. */
    struct Gap
    {
        std::vector<int> path;           // the split's path from the root
        int before = 0, after = 0;       // the two children's indices
        bool row = true;
        juce::Rectangle<int> rect;       // the space between them (empty when docked flush)
    };
    std::vector<Group> groups;
    std::vector<Divider> dividers;
    std::vector<Gap> gaps;
    bool fits = true;                    // every group at least its minimum
    std::set<juce::String> squeezed;     // groups collapsed only because the area is too small
};

/** Lays `tree` out in `area` with `gap` between panels. A collapsed group (in `collapsed`) is its header deep. When the
    area is smaller than the minimums, grow children shrink first, then fixed ones in proportion, then groups collapse
    from the last in tree order. */
Arrangement arrange (const LayoutNode& tree, juce::Rectangle<int> area, int gap, const std::set<juce::String>& collapsed,
                     const std::function<PanelInfo (const juce::String&)>& info);

/** A panel on each side of `gap` in `tree`, neither of them in `except` (the first such of each child); empty
    strings where a side has none. */
std::pair<juce::String, juce::String> gapNeighbours (const LayoutNode& tree, const Arrangement::Gap& gap, const juce::StringArray& except);

/** A panel's drop box while a header is dragged (docking.md "Dragging and docking"): its middle two-thirds each way;
    dropping on the ring around it floats. */
juce::Rectangle<int> dropBoxOf (juce::Rectangle<int> panel);
/** The box's centre: its middle half each way (join as a tab). The rest is split by the box's diagonals into four
    sides (dock beside). */
juce::Rectangle<int> dropCentreOf (juce::Rectangle<int> box);
/** The zone of a panel's box under `p`, if any. */
std::optional<DockSide> dropZoneAt (juce::Rectangle<int> panel, juce::Point<int> p);
/** The docking `area`'s edge bands: `depth` px along each edge, docking full-length there (the nearer edge in a
    corner). */
std::optional<DockSide> edgeBandAt (juce::Rectangle<int> area, int depth, juce::Point<int> p);

/** A float being moved: each of its edges within `distance` of an edge of `area` or of an `others` rectangle lines
    up with it, the nearest along each axis (docking.md "Floating"). */
juce::Rectangle<int> snapped (juce::Rectangle<int> moving, juce::Rectangle<int> area, const std::vector<juce::Rectangle<int>>& others,
                              int distance);

/** A pop-out's saved screen bounds on the displays there are now: as saved while a display holds its top-left and
    centre (the header, its handle, is reachable), else centred in `fallback` (the main window's display), at most as
    large. */
juce::Rectangle<int> placeOnDisplays (juce::Rectangle<int> bounds, const juce::Array<juce::Rectangle<int>>& displays, juce::Rectangle<int> fallback);

namespace layoutFile
{
juce::var toVar (const Layout&);
/** Unknown panel ids stay where they are; a layout with nothing docked comes back empty (the caller opens Arrange's). */
Layout fromVar (const juce::var&);
} // namespace layoutFile

/** A layout preset: the shipped ones are in code, the user's are files (docking.md "Workspaces and presets"). */
struct LayoutPreset
{
    juce::String name;
    Layout layout;                       // a shipped one's: the small screen's
    std::optional<Layout> large;         // a shipped one's: from 1,600 by 880 points up (workspaces.md "What ships")
    juce::String about;                  // a shipped one's line in the + list
    bool isTab = true;                   // a fresh start opens it as a tab
};

/** A window of at least this is a large screen's: under it, either way, the small layouts. */
constexpr int largeWidth = 1600, largeHeight = 880;

/** The shipped presets, in order (DRAFT contents): Arrange, Recording, Beatmaking, Session, Mixing, Mastering, Everything. */
const std::vector<LayoutPreset>& shippedPresets();

/** The editor area (workspaces.md "The editor area follows what you pick"): the group the Devices panel is in, with
    Notes and Audio. `editor` (devices, notes, audio or beat) comes forward in the group that has it, only where that group
    is showing another editor: nothing opens, closes or covers anything else. Unchanged when `on` is false. */
Layout followEditor (const Layout&, const juce::String& editor, bool on);
/** *Show editor*: the editor area folded to its tabs, and back. Nothing when no panel of it is open. */
std::optional<Layout> toggleEditorArea (const Layout&);

/** The workspace tabs and the preset library (docking.md "Workspaces and presets"). Each tab is a live layout whose
    changes stick, kept in `<folder>/workspaces.json`; a missing or unreadable file opens one tab per shipped preset.
    The user's presets are `<folder>/presets/<name>.json`; one named as a shipped preset stands in for it, and shipped
    presets are never written. */
class Workspaces
{
public:
    struct Tab
    {
        juce::String name, preset;   // preset: the one it was made from
        Layout layout;
    };

    /** `folder`: the settings folder's layouts/ folder. `isLarge`: asked when a tab is made or reset, which of a shipped
        preset's two layouts fits the window (never: the small one). */
    explicit Workspaces (juce::File folder, std::function<bool()> isLarge = {});

    const std::vector<Tab>& getTabs() const { return tabs; }
    int getCurrent() const { return current; }
    const Layout& layout() const { return tabs[(size_t) current].layout; }
    /** The current tab's layout changed: it sticks. */
    void setLayout (Layout);

    void switchTo (int index);
    /** A new tab after the others, made from preset `name` and named after it; it becomes current. */
    void openPreset (const juce::String& name);
    /** A copy of tab `index` after the others, current. */
    void duplicate (int index);
    void rename (int index, const juce::String& name);
    /** False for the last tab: there's always one. */
    bool close (int index);
    /** Moves tab `from` to `to` (which sets its Ctrl+N slot); the current tab stays current. */
    void move (int from, int to);
    /** Back to the preset it was made from, floats and pop-outs included; false if that preset is gone. */
    bool reset (int index);
    /** Tab `index` isn't as its preset has it, in either size: panels, places or sizes (which tab of a group shows, what's
        inside a panel and Sounds, which shows by itself, aside). False with its preset gone. */
    bool differsFromPreset (int index) const;
    /** *Save over "Mine"*: the user's preset the tab was made from takes its layout; false for a shipped one. */
    bool saveOver (int index);
    /** The file held tabs from before this set of shipped layouts: say so once (the next save remembers). */
    /** The file with your tabs couldn't be read: it's kept under another name, and the tabs are the app's own. */
    bool wasUnreadable() const { return unreadable; }
    bool hasNewLayouts() const { return newLayouts; }

    /** A panel the current tab has never had gets a place in `layout`: where its preset has it, or else Arrange's, beside
        whichever of its neighbours there is docked here. Unchanged if it has one, or neither has it (Settings). */
    Layout withHome (const Layout& layout, const juce::String& id) const;
    /** The panels tab `index`'s preset has that the tab has never had (docking.md "Notes where notes are written"), in the
        preset's order; and puts them in, touching nothing else. One the user closed isn't among them. */
    juce::StringArray newInPreset (int index) const;
    void addNew (int index);

    /** The presets in list order: the shipped ones (a user preset of the same name standing in), then the user's own
        A to Z. */
    std::vector<LayoutPreset> presets() const;
    std::optional<Layout> preset (const juce::String& name) const;
    static bool isShipped (const juce::String& name);
    bool hasUserPreset (const juce::String& name) const;
    /** Tab `index`'s layout as the user's preset `name`, replacing one of that name; false if it couldn't be written. */
    bool saveAsPreset (const juce::String& name, int index);
    bool renamePreset (const juce::String& from, const juce::String& to);   // the user's only
    bool deletePreset (const juce::String& name);                           // the user's only
    /** Removes the user's presets named as shipped ones. */
    void restoreShipped();

    /** Writes workspaces.json now (temp file and rename); false if it couldn't. */
    bool save() const;

private:
    juce::File folder;
    std::function<bool()> isLarge;
    std::vector<Tab> tabs;
    int current = 0;
    bool newLayouts = false;
    bool unreadable = false, mayWrite = true;   // workspaces.json, as it was at the start
    std::vector<LayoutPreset> user;   // the user's presets, A to Z

    static Layout withHome (Layout, const juce::String& id, const std::optional<Layout>& own);
    juce::String uniqueName (const juce::String& base) const;   // "Mixing", else "Mixing 2", ...
    /** A preset's identity: its file name, as the OS compares it (case aside, characters a file can't hold aside). */
    static juce::String keyOf (const juce::String& name);
    juce::File presetFile (const juce::String& name) const;
    bool writePreset (const juce::String& name, const Layout&) const;
    void addUser (LayoutPreset);   // in A to Z order

    static Layout orArrange (Layout);   // a layout with nothing docked opens Arrange's
};
} // namespace wwd
