#pragma once

#include "PortalIcons.h"
#include "theme/ThemeLookAndFeel.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace wwd
{
class AppPropertyStorage;
class MapSpot;

/** One row of a Properties panel (properties-portal.md "Rows"): a label at the left, its control at the right. Values
    go through `get` and `set` as numbers: a check is 0 or 1 (-1: mixed), a chooser or an icon row the chosen index (-1:
    none, or mixed), a number or a slider its value. A `number` is a small field, typed or dragged on its text; a `slider`
    has a track before that field, for amounts whose point is the sweep. */
struct PortalRow
{
    enum class Kind { toggle, number, slider, choice, icons, field, buttons, custom };
    juce::String id, label, tip;
    Kind kind = Kind::toggle;
    std::function<double()> get;
    std::function<void (double)> set;
    bool isNumeric() const { return kind == Kind::number || kind == Kind::slider; }
    /** A number's or slider's travel and step, and its neutral (a slider's double-click, the right-click's Reset, the adjustment's reset). Typed values may go past the travel,
        as far as `lowest` and `highest` (by default the travel). */
    double min = 0.0, max = 1.0, step = 1.0, neutral = 0.0;
    std::optional<double> lowest, highest;
    std::function<juce::String (double)> text;                          // a slider's value as read (empty: the number)
    std::function<std::optional<double> (const juce::String&)> parse;   // a typed value (empty: the number typed), in the unit it has
    /** A value with two natural units: the button after its number switches between them (`setUnit` keeps the value's
        length). Each has its own travel; values through `get` and `set` are in the current one. */
    struct Unit { juce::String name; double min = 0.0, max = 1.0, step = 1.0; };
    std::vector<Unit> units;
    std::function<int()> unit;
    std::function<void (int)> setUnit;
    std::function<std::optional<int> (const juce::String&)> typedUnit;  // the unit typed text names ("20 ms"): the row switches to it
    std::function<juce::String()> fieldText;                            // a `field`: what it reads; typing replaces it
    std::function<void (const juce::String&)> setFieldText;             // (text that makes no sense changes nothing)
    std::function<void()> dragStarted, dragEnded;                       // round each change (a whole slider drag), for one undo step each
    std::function<void (int)> nudge;                                    // a `field` that also drags: moved by this many steps since the drag began
    int nudgeSteps = 50;                                                // and how many a drag of a number's whole travel makes
    std::function<void (double)> shift;                                 // a number's, for several things at once: each moved by this much from where it was at dragStarted
    std::function<juce::StringArray()> options;                         // a chooser's items ("--Name": a heading among them); an icon row's names
    std::function<Icon (int)> icon;                                     // an icon row's drawings
    juce::StringArray iconTips;                                         // and what each does, for its tooltip (empty: the row's tip)
    std::function<bool()> mixed;                                        // a number's: what it shows differs from thing to thing (reads "mixed")
    juce::String unset;                                                 // what a chooser reads when `get` is -1 (selected notes that differ: "mixed")
    struct Button { juce::String name, tip; std::function<void()> click; std::function<bool()> enabled, shown, on = {}; juce::String icon = {}; std::function<juce::String()> text = {}; };   // `on`: a toggle's, lit; `text`: its name now, if that changes
    std::vector<Button> buttons;                                        // `buttons`: the ones that show, side by side, three to a line
    std::function<std::unique_ptr<juce::Component>()> make;             // `custom`: the control (under its label, if any)
    std::function<void (juce::Component&)> update;                      // `custom`: on every refresh
    int customHeight = 0;                                               // 0: a row
    bool beside = false;                                                // `custom`: beside its label, as a chooser is
    std::function<void (juce::PopupMenu)> openMenu;                     // its right-click, given the row's own items (empty: those alone)
    std::function<bool()> shown;                                        // empty: always
    std::function<bool()> enabled;                                      // empty: always
    /** Sources that move a number (modulation.md): a line in the source's colour (a track colour's index) from the setting to as far
        as it's taken, and where it is now; in the row's values. A slider has it along its track, a number under it. */
    struct Moved { int colour = 0; double from = 0.0, to = 0.0; std::optional<double> now; bool operator== (const Moved&) const = default; };
    std::function<std::optional<Moved>()> moved;
    std::function<std::unique_ptr<MapSpot>()> mapSpot;                  // over the row while Map to... waits for a source it can take
    int swatch = -1;                                                    // a dot in this track colour before its label (a source's own row)
    /** Small toggles after a number's or slider's value: Humanize's less and more. The key of its name turns one while the row has the keys. */
    struct Mark { juce::String name, tip; juce::juce_wchar key = 0; std::function<bool()> get; std::function<void (bool)> set; };
    std::vector<Mark> marks;
    int indent = 0;                                                     // a row's options, under it while it's on
    juce::String pairWith;                                              // the id of the row before it: the two share a line, half a width each (when both show)
    bool more = false;                                                  // rarely changed: under its block's *More*, folded away at first
    bool footer = false;                                                // after the block's *More* (New roll)
};

/** A slider's travel as the user set it (properties-portal.md "Slider ranges"): lowest, highest, step and feel. */
struct SliderRange
{
    double min = 0.0, max = 1.0, step = 1.0;
    bool fine = false;   // Fine near zero: more travel for small amounts
};

/** A labelled block of rows: a Now block (shown while `shown` holds) or a settings group (This clip, This song, View). */
struct PortalBlock
{
    juce::String id;
    std::function<juce::String()> heading;
    std::vector<PortalRow> rows;
    std::function<bool()> shown;
    juce::String tip;                           // its heading's: where a settings group is saved
};

/** An adjustment tab (properties-portal.md "Adjustment tabs"): its controls and what it acts on. A window has one resting tab
    of each kind, listed once it's been added, and lists those at work on something (`placed`) itself. */
struct PortalTab
{
    juce::String id, name;
    juce::String kind;                          // presets, slider ranges, *More* and folds go by it (empty: its id)
    bool placed = false;                        // at work on something: always listed, before the resting ones
    bool covered = false;                       // a resting one that a placed one of its kind stands in for: not listed
    std::vector<PortalRow> rows;                // the controls; the buttons rows sit after them
    std::function<juce::String()> actsOn;       // "12 notes", "whole clip"
    std::function<bool()> isOn;                 // a placed one's eye: whether its effect shows (empty: no eye)
    std::function<void (bool)> setOn;
    std::function<void (bool)> pointedAt;       // the mouse comes onto its title, and leaves it
    std::function<void()> remove;               // a placed one's Remove (empty: it goes from the list, if its kind isn't required)
    std::function<void()> another;              // a covered one's: added again, beside the placed one
    std::vector<PortalRow::Button> menu;        // its own items in its ... menu
    std::function<void()> reset;                // every control back to neutral (after the rows' own neutral is set)
    /** The values a preset keeps, by name, and how they're put back (empty: each row's, in order). */
    std::function<std::map<juce::String, double>()> presetValues;
    std::function<void (const std::map<juce::String, double>&)> applyPreset;
};

/** What a window puts in its Properties panel: two tabs, Tool (Now) and Settings, with its adjustments beneath them. */
struct PortalDescription
{
    juce::String key;                           // "notes": where its layout is saved (ids here and in rows have no spaces)
    const char* element = nullptr;              // its style, e.g. "arrangement/notes/portal"
    std::vector<PortalBlock> now, settings;     // the Tool tab's blocks and the Settings tab's groups
    std::vector<PortalTab> tabs;                // (none: no Adjustments block) the placed ones in order, and a resting one of every kind in the order the Add menu lists them
    juce::StringArray required;                 // the kinds always present (they can't be removed); the others are added
    std::function<void (const juce::String& id, const juce::String& before)> moveTab;   // a placed one dragged to before another (empty: last)
    std::function<void (juce::PopupMenu&)> addToMenu;                                     // the adjustments' header's right-click
};

/** The Properties panel (properties-portal.md "Redesign", the shell every window repeats): a header with its name, its ...
    menu and a fold mark; two tabs, Tool (Now) and Settings, each scrolling on its own; and the window's adjustments locked
    beneath them, in a block of their own that never scrolls away. Adjustments are added from a menu (the required ones are
    always there), arrive open, fold by their title (several open; Ctrl-click opens one alone), reorder by dragging their
    titles, and keep presets and slider ranges. Which are added, their order, which are open, the chosen tab, the presets
    and ranges are the user's (app settings); the window keeps the values, and where the panel sits. Its width drags at its
    inner edge, and the height of the adjustments at their top edge. */
class Portal final : public juce::Component,
                     public juce::SettableTooltipClient,
                     private juce::AsyncUpdater
{
public:
    Portal (PortalDescription, AppPropertyStorage*);
    ~Portal() override;

    /** Reads every value again and shows the blocks and rows that apply now. Cheap enough to call on every change. */
    void refresh();
    /** What changes by itself, on the display's tick: rows light for Map to..., and what moves their numbers. */
    void poll();
    /** The adjustments changed: one that stays (by its id) keeps its controls as they are, a drag or typing in them included. */
    void setTabs (std::vector<PortalTab>);
    /** Opens an adjustment (adding it if none of its kind is listed) and scrolls to it; `alone` folds the others. By its id or its kind. */
    void openTab (const juce::String& id, bool alone = false);
    void foldTab (const juce::String& id);
    bool isTabOpen (const juce::String& id) const;
    /** Whether an adjustment is absent from the list (not added yet, or removed). */
    bool isTabHidden (const juce::String& id) const;
    /** Adds an adjustment at the end of the list, open; beside the one at work, if there is one. */
    void addTab (const juce::String& id);
    /** Takes an adjustment off the list (a required one stays). */
    void removeTab (const juce::String& id);
    /** The listed adjustments' ids: those at work in their order, then the added ones in the user's. */
    juce::StringArray tabOrder() const;
    void moveTab (const juce::String& kind, int toIndex);
    /** The side tab showing: Tool or Settings. */
    enum class Pane { tool, settings };
    Pane side() const;
    void setSide (Pane);
    /** Shows the Settings tab (the right-click's *Notes settings...*). */
    void showSettings();
    /** A row by id, for the window's own hooks (typing in a test). */
    void setRowValue (const juce::String& id, double);
    void typeInRow (const juce::String& id, const juce::String& text);
    /** Where a row is in its column (empty: it isn't showing). */
    juce::Rectangle<int> rowBounds (const juce::String& id) const;
    /** Opens or folds a block's *More* ("tab:quantize"). */
    void openMore (const juce::String& owner, bool open);

    /** A slider's travel as the user set it (in its current unit; none: back to its usual one). */
    void setRange (const juce::String& rowId, std::optional<SliderRange>);
    SliderRange getRange (const juce::String& rowId) const;
    /** A tab's presets: its values by name, saved for you. */
    void savePreset (const juce::String& tabId, const juce::String& name);
    void applyPreset (const juce::String& tabId, const juce::String& name);
    juce::StringArray presetNames (const juce::String& tabId) const;

    /** Where it sits: the side of its window (so which edge sizes it), its width while open (0: the theme's), and whether
        it's folded to a strip with its name sideways. The window's, kept with its inner layout: it's set here, and read
        back after `onPlaceChanged` (the user folded it, dragged its edge, or asked for the other side). */
    struct Place
    {
        bool left = false, folded = false;
        int width = 0;
        bool operator== (const Place&) const = default;
    };
    const Place& getPlace() const { return place; }
    void setPlace (Place);
    std::function<void()> onPlaceChanged;
    /** Its header as a grip, to dock it on the other side: each move of a drag, and the end of one. */
    std::function<void (const juce::MouseEvent&)> onGripDrag;
    std::function<void()> onGripDrop;
    /** The width it takes in a window `available` wide: folded, the strip; else its width, from the theme's least to half. */
    int widthIn (int available) const { return widthIn (available, place.folded); }
    int widthIn (int available, bool folded) const;
    /** Gives the keys to its first row (unfolding it). Tab, Up and Down go from row to row, Left and Right change a value,
        Enter types, opens or presses it, Esc gives the keys back to the window. A click never takes them. */
    void takeKeys();

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    class RowView;
    class TabTitle;
    class Column;
    class MoreToggle;
    class SideTabs;
    struct Saved;
    struct Clicks;
    class FoldKey;

    PortalDescription description;
    AppPropertyStorage* storage;
    std::unique_ptr<Column> column, adjColumn;      // the side tab's rows; the adjustments' titles and rows
    std::unique_ptr<SideTabs> sideTabs;
    std::unique_ptr<Clicks> clicks;
    /** Scrolls by the wheel and its bar; the arrows go on to the panel, which moves between rows. */
    struct Scroller final : juce::Viewport { bool keyPressed (const juce::KeyPress&) override { return false; } };
    Scroller viewport, adjViewport;
    juce::TextButton menuButton { "..." }, addButton { "+ Add adjustment" };
    juce::OwnedArray<RowView> rows;
    juce::OwnedArray<TabTitle> titles;
    juce::OwnedArray<MoreToggle> mores;
    std::vector<std::unique_ptr<juce::Component>> gone;   // of adjustments that went: deleted once the click that did it is over
    std::unique_ptr<FoldKey> foldKey;               // over the adjustments' header, so the keys can reach it
    juce::StringArray order, added, open, hiddenRows, moreOpen;   // adjustments by kind
    Place place;
    Pane sideTab = Pane::tool;
    std::map<Pane, int> scrolled;   // where each side tab was left
    juce::Component* keysAt = nullptr;   // the row, title or button with the keys, when they were taken
    int adjContent = 0;       // the height the adjustments' list needs
    bool adjFolded = false;
    int adjHeight = 0;        // the adjustments' height when the user dragged it (0: as much as they need, from a third to 55% of the panel)
    enum class Press { none, edge, grip, splitter, adjustments };
    Press pressed = Press::none;
    int dragFrom = -1;        // the width (edge) or the adjustments' height (splitter) when a drag began
    void changePlace (Place);

    struct Areas { juce::Rectangle<int> tabs, top, splitter, adjHeader, adjBody; };
    bool hasAdjustments() const;   // the window has some, and they aren't hidden
    Areas areas() const;
    juce::Rectangle<int> bodyArea() const;
    void build();
    void buildRows (const std::vector<PortalRow>&, const juce::String& owner, Column& to);
    void buildTab (const PortalTab&);
    void handleAsyncUpdate() override { gone.clear(); }
    RowView* viewOf (const juce::String& rowId) const;   // the one showing, when several adjustments have it
    juce::StringArray kinds() const;
    juce::String kindOf (const juce::String& id) const;  // a kind is its own
    bool isListed (const PortalTab&) const;
    /** What an owner's *More* is remembered under: an adjustment's by kind. */
    juce::String moreKey (const juce::String& owner) const;
    int layOutTop (int columnWidth);   // the side tab's column; its height
    int layOutAdjustments (int columnWidth);
    void placeRows (const juce::String& owner, bool hideable, int width, int& y);
    /** The side tabs that aren't hidden (the ... menu's Show). */
    std::vector<Pane> panes() const;
    /** A part of this panel's style: `<its element>/<part>`. */
    juce::String style (const char* part) const;
    void tag (juce::Component&, const char* part) const;
    /** The keys: what can have them, from the top down; handing them on, and back to the window. */
    std::vector<juce::Component*> keyStops() const;
    void giveKeys (juce::Component*);
    void leaveKeys();
    /** After a layout: if what had the keys has gone, the nearest stop (it was number `was`) has them. */
    void keepKeys (int was, bool hadFocus);
    void foldAdjustments (bool folded);
    void layOut();
    int minWidth() const;
    void toggle (juce::StringArray&, const juce::String&);
    void save() const;
    void load();
    void showMenu();
    void showAddMenu();
    void showTabMenu (const juce::String& id, juce::Component& near, bool rightClick = false);
    void showRanges (const juce::String& tabId);
    juce::PopupMenu presetMenu (const juce::String& tabId);
    void showRowMenu (RowView&);
    void resetTab (const juce::String& id);
    /** The row's travel: the user's for its current unit, else the row's own (`usual`). */
    SliderRange rangeOf (const PortalRow&) const;
    static SliderRange usualRange (const PortalRow&);
    /** What a row's range is saved under: its id, and its unit's number when it has units. */
    static juce::String rangeKey (const PortalRow&);
    const PortalRow* row (const juce::String& id) const;
    PortalTab* tab (const juce::String& id);
    const PortalTab* tab (const juce::String& id) const;
    std::vector<RowView*> rowsOf (const juce::String& owner) const;
    juce::Rectangle<int> headerArea() const;
    juce::Rectangle<int> edgeArea() const;
    friend class Column;
    friend class TabTitle;
    friend class MoreToggle;
    friend class SideTabs;
    friend struct Clicks;
    friend class FoldKey;
    friend class RowView;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Portal)
};
} // namespace wwd
