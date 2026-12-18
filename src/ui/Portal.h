#pragma once

#include "theme/ThemeLookAndFeel.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace wwd
{
class AppPropertyStorage;

/** One row of a Properties panel (properties-portal.md "Rows"): a label at the left, its control at the right. Values
    go through `get` and `set` as numbers: a switch is 0 or 1, a chooser the chosen index, a slider its value. */
struct PortalRow
{
    enum class Kind { toggle, slider, choice, field, buttons, custom };
    juce::String id, label, tip;
    Kind kind = Kind::toggle;
    std::function<double()> get;
    std::function<void (double)> set;
    /** A slider's travel and step, and its neutral (double-click, the tab's reset). Typed values may go past the travel,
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
    std::function<juce::StringArray()> options;                         // a chooser's items
    juce::String unset;                                                 // what a chooser reads when `get` is -1 (selected notes that differ: "mixed")
    struct Button { juce::String name, tip; std::function<void()> click; std::function<bool()> enabled; };
    std::vector<Button> buttons;                                        // `buttons`: side by side, the row's width
    std::function<std::unique_ptr<juce::Component>()> make;             // `custom`: the control (under its label, if any)
    std::function<void (juce::Component&)> update;                      // `custom`: on every refresh
    int customHeight = 0;                                               // 0: a row
    bool beside = false;                                                // `custom`: beside its label, as a chooser is
    std::function<bool()> shown;                                        // empty: always
    std::function<bool()> enabled;                                      // empty: always
    int indent = 0;                                                     // a row's options, under it while it's on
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
};

/** An adjustment tab (properties-portal.md "Adjustment tabs"): its controls, what it acts on, its Apply and Discard. */
struct PortalTab
{
    juce::String id, name;
    std::vector<PortalRow> rows;                // the controls; the buttons rows sit after them
    std::function<juce::String()> actsOn;       // "12 notes", "whole clip"
    std::function<bool()> previewing;           // a preview shows (a dot on a folded title)
    std::function<void()> reset;                // every control back to neutral (after the rows' own neutral is set)
    /** The values a preset keeps, by name, and how they're put back (empty: each row's, in order). */
    std::function<std::map<juce::String, double>()> presetValues;
    std::function<void (const std::map<juce::String, double>&)> applyPreset;
};

/** What a window puts in its Properties panel: three parts in this order, Now, its settings and its adjustments. */
struct PortalDescription
{
    juce::String key;                           // "notes": where its layout is saved (ids here and in rows have no spaces)
    const char* element = nullptr;              // its style, e.g. "arrangement/notes/portal"
    juce::String settingsName;                  // "Notes settings"
    std::vector<PortalBlock> now, settings;
    std::vector<PortalTab> tabs;
    juce::StringArray openByDefault;            // the tabs open at first
};

/** The Properties panel (properties-portal.md, the shell every window repeats): a header with its name, its ... menu and a
    fold mark, then Now, the window's settings and the adjustment tabs in one scrolling column. Tabs fold (several open;
    Ctrl-click opens one alone), reorder by dragging their titles, hide from their right-click, and keep presets and
    slider ranges. Which tabs and rows show, their order, which are open, the presets and ranges are the user's (app
    settings); the window keeps the values, and where the panel sits. Its width drags at its inner edge. */
class Portal final : public juce::Component,
                     public juce::SettableTooltipClient
{
public:
    Portal (PortalDescription, AppPropertyStorage*);
    ~Portal() override;

    /** Reads every value again and shows the blocks and rows that apply now. Cheap enough to call on every change. */
    void refresh();
    /** Opens a tab (showing it if hidden) and scrolls to it; `alone` folds the others. */
    void openTab (const juce::String& id, bool alone = false);
    void foldTab (const juce::String& id);
    bool isTabOpen (const juce::String& id) const;
    bool isTabHidden (const juce::String& id) const;
    void setTabHidden (const juce::String& id, bool);
    juce::StringArray tabOrder() const;
    void moveTab (const juce::String& id, int toIndex);
    /** Scrolls the window's settings into view (the right-click's *Notes settings...*). */
    void showSettings();
    /** A row by id, for the window's own hooks (typing in a test). */
    void setRowValue (const juce::String& id, double);
    void typeInRow (const juce::String& id, const juce::String& text);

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
    /** The width it takes in a window `available` wide: folded, the strip; else its width, between `minWidth` and half. */
    int widthIn (int available) const;

    void paint (juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

    static constexpr int minWidth = 200;   // DRAFT

private:
    class RowView;
    class TabTitle;
    class Column;
    struct Saved;

    PortalDescription description;
    AppPropertyStorage* storage;
    std::unique_ptr<Column> column;
    juce::Viewport viewport;
    juce::TextButton menuButton { "..." };
    juce::OwnedArray<RowView> rows;
    juce::OwnedArray<TabTitle> titles;
    juce::StringArray order, hidden, open, hiddenRows;
    Place place;
    int dragFrom = -1;        // the width when an edge drag began (-1: none)
    bool gripping = false;    // the header was pressed: a drag moves it, a click folds it
    void changePlace (Place);

    void build();
    int layOut (int columnWidth);   // lays the column out; its height
    void save() const;
    void load();
    void showMenu();
    void showTabMenu (const juce::String& id);
    void showRanges (const juce::String& tabId);
    void showPresets (const juce::String& tabId, juce::Component& near);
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
    friend class RowView;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Portal)
};
} // namespace wwd
