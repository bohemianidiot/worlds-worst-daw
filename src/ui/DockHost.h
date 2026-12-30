#pragma once

#include "Panel.h"
#include "Workspace.h"
#include "theme/RenderCaches.h"

namespace wwd
{
class PopOutWindow;

/** The main window's docking area, between the menu bar and the status strip (docs/systems/docking.md "Panels and
    the host"). It lays out a Layout: the docked tree with its dividers, the floats above it and the pop-out windows.
    It owns no panel: a registry maps ids to the Panels the app and the song own, and a layout naming an id with no
    panel (a song's, between songs; one from another version) leaves it out. Every change the user makes goes through
    one Layout operation and is reported through onLayoutChanged. */
class DockHost final : public juce::Component,
                       public GlassUnder,
                       private Panel::Listener,
                       private juce::Timer
{
public:
    DockHost();
    ~DockHost() override;

    /** The panel for `id`, or nullptr while there is none. `measured` gives a size its content sets (0: none). */
    void setPanel (const juce::String& id, Panel*, std::function<juce::Point<int>()> measured = {});
    Panel* panelFor (const juce::String& id) const;

    /** A whole new layout (switching workspace, reset): not reported as a change. */
    void setLayout (Layout);
    const Layout& getLayout() const { return layout; }
    /** After every change to the layout made here, by the user or by the calls below. */
    std::function<void()> onLayoutChanged;
    /** The user closed a panel (its ✕ or the panel menu). */
    std::function<void (const juce::String&)> onClosedByUser;
    /** A panel's size when it opens with no place to go back to: floating (0: half the area), or its width or height along
        an edge (0: as every panel there). */
    std::function<juce::Point<int> (const juce::String&)> floatSize;
    /** Before a closed panel opens: the layout, with a place for one that never had any (Workspaces::withHome). */
    std::function<Layout (const Layout&, const juce::String&)> withHome;
    /** Panels Esc closes when they're the front float (docking.md: Settings, Routing). */
    std::set<juce::String> closeOnEscape;
    /** Esc goes here first, from any window: true if it was used. */
    std::function<bool()> onEscape;
    /** Panels that only float or pop out (docking.md: Settings): dragging them shows no zones, and nothing joins them. */
    std::set<juce::String> floatOnly;
    /** The keys pop-out windows pass on to the app's commands. */
    juce::KeyListener* shortcuts = nullptr;
    juce::KeyListener* computerKeyboard = nullptr;   // asked before them
    /** Esc: cancels a drag, else puts a maximised panel back. The main window and pop-outs listen through it. */
    juce::KeyListener& escapeKey() { return escape; }

    /** Opens `id`, or brings it forward: selects its tab, expands it, raises its float or window. With no place to
        go back to it floats centred, or docks along `edge` when one is given. */
    void showPanel (const juce::String& id, std::optional<DockSide> edge = std::nullopt);
    void closePanel (const juce::String& id);
    void popOut (const juce::String& id);
    /** Every float back inside the docking area and every pop-out wholly on a display, those on none centred on the
        main window's (View ▸ Bring all panels on screen). */
    void bringAllOnScreen();
    void toggleCollapsed (const juce::String& id);
    /** A layout the app worked out from this one (the editor area following, Show editor): kept, as the user's changes are. */
    void changeTo (Layout l) { change (std::move (l)); }
    /** The panel fills the whole docking area, or goes back (docking.md "Collapse and maximise"). The layout
        doesn't change. */
    void toggleMaximised (const juce::String& id);
    juce::String getMaximised() const { return maximised; }
    /** How wide a gap between panels catches the pointer while a header is dragged (DRAFT: a row); the window's edge
        bands are half as deep. */
    int dropMargin() const;

    bool isOpen (const juce::String& id) const { return layout.contains (id); }
    /** Open, the shown tab of its group, and not collapsed. */
    bool isShowing (const juce::String& id) const;

    /** The panel last clicked: the keys and the Edit actions go to it (actions.md). */
    juce::String getFocused() const { return focused; }
    /** Gives an open panel focus, as a click on it would. */
    void focus (const juce::String& id);

    /** Lays everything out again (a measured size changed). */
    void relayout();

    /** Glass on a float shows the docked panels under it, blurred (docking.md "Glass over the docked panels"),
        refreshed up to 30 times a second (DRAFT) while one shows. If making that view costs more than its share of
        the frame budget it stops, and glass shows the background as elsewhere: this says whether it has. */
    bool glassFellBack() const { return glassFallback; }
    double glassCostMs() const { return renderMs; }   // what one view of the docked panels costs, on average
    const juce::Image* glassUnder (const juce::Component&, float blur, float saturate, float& pixelsPerPx,
                                   juce::Point<float>& topLeft) override;

    void resized() override { relayout(); }
    void lookAndFeelChanged() override { relayout(); }

private:
    struct Entry
    {
        juce::String id;
        Panel* panel = nullptr;
        std::function<juce::Point<int>()> measured;
    };
    std::vector<Entry> entries;
    Layout layout;
    /** The docked layer under the glass floats, blurred, per blur level (× 100): see glassUnder. */
    struct Under
    {
        juce::Image image;
        float pixelsPerPx = 1.0f;
        juce::Rectangle<int> area;   // what it covers, in this component
    };
    std::map<std::pair<int, int>, Under> unders;   // by (blur, saturate) × 100
    bool glassShown = false, glassFallback = false;
    double renderMs = 0.0;   // a running average of what one view costs
    int renders = 0;
    void timerCallback() override;   // a fresh view for the glass, while it shows
    juce::String focused, maximised;
    Arrangement arrangement;   // the docked tree's, as last laid out

    /** A header drag (docking.md "Dragging and docking"): what moves, and where it would land. A whole float or
        pop-out moves with the pointer (`moving`); anything else lands on release. */
    struct Drag
    {
        juce::StringArray ids;
        Layout start;                // to put back on Esc
        bool moving = false;
        juce::Point<int> grab, size; // the pointer within the panel; the panel's size where it lands floating
        bool cancelled = false;
        bool docking = true;         // zones show; a moving float or pop-out shows them only while Ctrl is held
        struct Drop
        {
            juce::Rectangle<int> zone;                  // where it would land (empty: it stays where it was moved)
            std::optional<juce::Rectangle<int>> over;   // the panel whose box shows
            std::optional<Layout> result;               // nothing: refused
            DockSide side = DockSide::centre;           // the box zone (or edge band) it's in
            bool edge = false;                          // an edge band of the window
            bool centreOnly = false;                    // a float's box offers only its centre
            juce::String label;                         // where it lands, in words, by the pointer
        };
        std::optional<Drop> drop;
    };
    std::optional<Drag> drag;
    std::optional<Drag::Drop> dropAt (juce::Point<int>, const Drag&) const;
    juce::String nameOf (const juce::String& id) const;   // a panel's title, or its component name (Transport has no header)
    void moveWithPointer (const juce::String& id, juce::Point<int> screen, bool snap);
    void endDrag (bool cancelled);
    bool fits (const Layout&) const;   // no panel below its minimum, nothing squeezed that wasn't
    class Overlay;
    std::unique_ptr<Overlay> overlay;

    struct Escape final : juce::KeyListener
    {
        explicit Escape (DockHost& h) : host (h) {}
        bool keyPressed (const juce::KeyPress&, juce::Component*) override;
        DockHost& host;
    } escape { *this };

    class DividerHandle;
    std::vector<std::unique_ptr<DividerHandle>> handles;
    class FloatBorder;
    std::vector<std::unique_ptr<FloatBorder>> borders;               // resize edges, one per float
    class FloatShadow;
    std::vector<std::unique_ptr<FloatShadow>> shadows;               // just under each float, over what's under it
    std::map<juce::String, std::unique_ptr<PopOutWindow>> windows;   // pop-outs, by their group's first id
    PopOutWindow* windowOf (const juce::String& id) const;
    /** Where a pop-out saved at `bounds` goes on today's displays (docking.md "Lost windows come back"). */
    juce::Rectangle<int> onDisplays (juce::Rectangle<int> bounds) const;
    /** A change from inside a pop-out window's own mouse handler: made once that has returned, as it may close the
        window. */
    void changeSoon (Layout);
    /** A float's own bounds (not its collapsed ones). */
    juce::Rectangle<int> floatBounds (const juce::String& id) const;
    std::map<Panel*, juce::StringArray> tabIds;                      // the ids behind each shown panel's tabs

    juce::String innerLayoutOf (const juce::String& id) const;   // how the workspace has a panel's own parts
    const Entry* entryFor (const juce::String& id) const;
    juce::String idOf (const Panel&) const;
    PanelInfo infoFor (const juce::String& id) const;
    void change (Layout);
    Layout floatingOnly (Layout) const;   // any float-only panel that would be docked, floated centred instead   // the user's (or the app's) change: lay out, report
    juce::Rectangle<int> centredFloat (const juce::String& id) const;
    void syncWindows();
    /** `shown`'s header in `group`: its tabs (the group's panels that exist), and focus. */
    Panel::Header headerFor (const LayoutNode& group, const juce::String& shown, bool collapsed, bool sideways);

    // Panel::Listener
    void headerControl (Panel&, Control) override;
    void tabClicked (Panel&, int tab) override;
    void headerDoubleClicked (Panel&) override;
    void headerDragged (Panel&, int, const juce::MouseEvent&) override;
    void headerReleased (Panel&, const juce::MouseEvent&) override;
    void showMenu (const juce::String& id);

    /** The panel last clicked anywhere in the app is the focused one. */
    struct FocusWatcher final : juce::MouseListener
    {
        explicit FocusWatcher (DockHost& h) : host (h) {}
        void mouseDown (const juce::MouseEvent&) override;
        DockHost& host;
    } focusWatcher { *this };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DockHost)
};
} // namespace wwd
