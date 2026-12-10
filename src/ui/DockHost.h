#pragma once

#include "Panel.h"
#include "Workspace.h"

namespace wwd
{
class ViewWindow;

/** The main window's docking area, between the menu bar and the status strip (docs/systems/docking.md "Panels and
    the host"). It lays out a Layout: the docked tree with its dividers, the floats above it and the pop-out windows.
    It owns no panel: a registry maps ids to the Panels the app and the song own, and a layout naming an id with no
    panel (a song's, between songs; one from another version) leaves it out. Every change the user makes goes through
    one Layout operation and is reported through onLayoutChanged. */
class DockHost final : public juce::Component,
                       private Panel::Listener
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
    /** The keys pop-out windows pass on to the app's commands. */
    juce::KeyListener* shortcuts = nullptr;

    /** Opens `id`, or brings it forward: selects its tab, expands it, raises its float or window. With no place to
        go back to it floats centred, or docks along `edge` when one is given. */
    void showPanel (const juce::String& id, std::optional<DockSide> edge = std::nullopt);
    void closePanel (const juce::String& id);
    void popOut (const juce::String& id);
    void toggleCollapsed (const juce::String& id);

    bool isOpen (const juce::String& id) const { return layout.contains (id); }
    /** Open, the shown tab of its group, and not collapsed. */
    bool isShowing (const juce::String& id) const;

    /** The panel last clicked. */
    juce::String getFocused() const { return focused; }

    /** Lays everything out again (a measured size changed). */
    void relayout();

    void resized() override { relayout(); }
    void paint (juce::Graphics&) override;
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
    juce::String focused;
    Arrangement arrangement;   // the docked tree's, as last laid out

    class DividerHandle;
    std::vector<std::unique_ptr<DividerHandle>> handles;
    std::map<juce::String, std::unique_ptr<ViewWindow>> windows;   // pop-outs, by their group's first id
    std::map<Panel*, juce::StringArray> tabIds;                      // the ids behind each shown panel's tabs

    const Entry* entryFor (const juce::String& id) const;
    juce::String idOf (const Panel&) const;
    PanelInfo infoFor (const juce::String& id) const;
    void change (Layout);   // the user's (or the app's) change: lay out, report
    juce::Rectangle<int> centredFloat (const juce::String& id) const;
    void syncWindows();
    /** `shown`'s header in `group`: its tabs (the group's panels that exist), and focus. */
    Panel::Header headerFor (const LayoutNode& group, const juce::String& shown, bool collapsed, bool sideways);

    // Panel::Listener
    void headerControl (Panel&, Control) override;
    void tabClicked (Panel&, int tab) override;
    void headerDoubleClicked (Panel&) override;
    void headerDragged (Panel&, int, const juce::MouseEvent&) override {}
    void headerReleased (Panel&, const juce::MouseEvent&) override {}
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
