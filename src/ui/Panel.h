#pragma once

#include <optional>

#include "Container.h"
#include "PanelPicture.h"
#include "StyleMenu.h"

namespace wwd
{
/** A panel's content that has a menu of its own (9.10 g): what its right-click on empty space holds, shown too by the
    menu button on the panel's header, so nothing lives only in a right-click. */
class PanelMenu
{
public:
    virtual ~PanelMenu() = default;
    virtual void addPanelMenu (juce::PopupMenu&) = 0;
    /** A content with a Properties panel (properties-portal.md) says so: its panel's header then has a Properties button,
        lit while it shows. */
    virtual bool hasProperties() const { return false; }
    virtual bool propertiesShown() const { return false; }
    virtual void showProperties (bool) {}
    /** A content that can stay on what it shows (the Devices panel on a track): its header then has a pin, lit while on. */
    virtual std::optional<bool> heldOn() const { return std::nullopt; }
    virtual void setHeld (bool) {}
};

/** A panel's content that knows the smallest size it still works at (logical px); the docking host never gives it less.
    Without it: a field wide, two rows high. */
class MinimumContent
{
public:
    virtual ~MinimumContent() = default;
    virtual juce::Point<int> minimumContent() const = 0;
};

/** A panel's content with parts of its own that dock inside it (properties-portal.md "The Notes panel's inner layout").
    Where they are is the workspace's: the docking host hands it over, and hears when the user changes it. */
class InnerLayoutOwner
{
public:
    virtual ~InnerLayoutOwner() = default;
    virtual juce::String innerLayout() const = 0;   // compact JSON; empty: the defaults
    virtual void setInnerLayout (const juce::String&) = 0;
    std::function<void()> onInnerLayoutChanged;
};

/** A grip's dots (the transport's, a part's inside a panel), along `area`'s longer side (DRAFT look). */
void paintGrip (juce::Graphics&, const Theme&, juce::Rectangle<float> area, juce::Colour);

/** The edge between two parts of a panel, to drag: laid over it by its owner, which hears where it's dragged to. */
struct PartEdge final : juce::Component
{
    std::function<void (int at)> onDrag;   // in the owner's coordinates: x, or y for parts one above the other
    int from = 0;
    PartEdge() { setStacked (false); }
    void setStacked (bool is)
    {
        stacked = is;
        setMouseCursor (is ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::LeftRightResizeCursor);
    }
    void mouseDown (const juce::MouseEvent&) override { from = stacked ? getY() : getX(); }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        const auto by = e.getEventRelativeTo (getParentComponent()).getOffsetFromDragStart();
        onDrag (from + (stacked ? by.y : by.x));
    }

private:
    bool stacked = false;
};

/** The container for a zone (theme-adoption.md "Panels and layout"): it is the zone's root, paints the zone's panel
    material, keeps its content clear of corners, outlines, bevels and decals, and has a slim header with its name.
    Docked (docking.md "Panels"), the header holds the group's tabs, a collapse chevron, a panel menu and a close
    button, and dragging it moves the panel. A panel without a title (the transport) shows a thin
    grip on its left edge instead. The content never paints the panel. */
class Panel final : public juce::Component,
                    public DrawsElements,
                    private PanelPicture::Drawn
{
public:
    /** `title` empty: no header (the menu bar, the transport and the status strip). */
    Panel (Zone, const juce::String& title, juce::Component& content);

    const juce::String& getTitle() const { return title; }

    /** The panel borders another panel on these sides (set by the layout): a divider shows there while docked. */
    void setDividers (std::vector<Side>);
    /** Floating over the docked panels: it gets an outline (panelMaterial). */
    void setFloating (bool);

    /** What the docking host tells the panel about its place. */
    struct Header
    {
        juce::StringArray tabs;   // the titles of its group, when it has more than one panel
        int selected = 0;
        bool collapsed = false, sideways = false, focused = false;
        bool operator== (const Header& o) const
        {
            return tabs == o.tabs && selected == o.selected && collapsed == o.collapsed && sideways == o.sideways && focused == o.focused;
        }
    };
    void setHeader (Header);
    /** Where tab `index` sits in the header (empty with fewer than two tabs): for the audit's scripted drags. */
    juce::Rectangle<int> tabArea (int index) const;

    /** Hears the header. A drag starts past a few px, so a click never moves anything. */
    struct Listener
    {
        virtual ~Listener() = default;
        enum class Control { pin, properties, collapse, menu, close };
        virtual void headerControl (Panel&, Control) = 0;
        virtual void tabClicked (Panel&, int tab) = 0;
        virtual void headerDoubleClicked (Panel&) = 0;
        /** Each move of a drag from the header: `tab` is the dragged tab, or -1 for the whole group. */
        virtual void headerDragged (Panel&, int tab, const juce::MouseEvent&) = 0;
        virtual void headerReleased (Panel&, const juce::MouseEvent&) = 0;
    };
    /** Set by the docking host: until then the panel has no controls (the menu bar and status strip never get one). */
    void setListener (Listener*);

    /** The panel's height for content of `contentHeight`: insets and header included. */
    int heightFor (int contentHeight) const;
    /** The panel's width for content of `contentWidth`. */
    int widthFor (int contentWidth) const;
    /** Its smallest size: the content's minimum (MinimumContent) plus insets and header. */
    juce::Point<int> minimumSize() const;
    /** How deep it is collapsed: its header (or grip) and insets. */
    int collapsedDepth() const;

    void paint (juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override { resized(); repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    /** What it holds (a view, which may handle actions: actions.md). */
    juce::Component& getContent() const { return content; }
    /** As it was last drawn, at any scale: what floating glass blurs. */
    void paintLast (juce::Graphics& g) { picture->paintLast (g); }

private:
    void paintSurface (juce::Graphics&, SurfaceLayers) override;
    void paintOnSurface (juce::Graphics&);
    const PanelPostEffect& postEffect() const override;
    bool isGlass() const override;

    PanelPicture* picture = nullptr;
    Zone zone;
    juce::String title;
    juce::Component& content;
    std::vector<Side> dividers;
    bool floating = false;
    Header header;
    Listener* listener = nullptr;
    int pressedTab = -1;
    bool dragging = false;
    std::optional<Listener::Control> hovered;

    int insets() const;
    bool hasGrip() const { return title.isEmpty() && listener != nullptr; }
    juce::Rectangle<int> headerArea() const;
    juce::Rectangle<int> gripArea() const;
    juce::Rectangle<int> controlArea (Listener::Control) const;
    std::optional<Listener::Control> controlAt (juce::Point<int>) const;
    std::vector<juce::Rectangle<int>> tabAreas() const;
    int tabAt (juce::Point<int>) const;
    void paintTabs (juce::Graphics&, const std::vector<juce::Rectangle<int>>&) const;
    const char* elementAt (juce::Point<int>) const override;   // a tab: the `tab` style
};

/** A row of tabs in the `tab` style (docking.md "Panel tabs"; the workspace tabs too). A tab is a button on the box line:
    the selected one has a box in the `back` material, with the focus line along its foot when `focused`; the others are
    words alone. */
void paintTabStrip (juce::Graphics&, const Theme&, const Theme& fonts, const juce::Component& on, const std::vector<juce::Rectangle<int>>& tabs,
                    const juce::StringArray& labels, int selected, bool focused, TextStyle);

/** Rows of items `widths` wide (with `gap` between them) wrapped into `available`: as few rows as fit, balanced so no
    row is left with one orphan (7 that fit 6 a row make 4 + 3). Returns how many items each row takes. */
std::vector<int> balancedRows (const std::vector<int>& widths, int available, int gap);

/** One row of items that keep their whole width: which stay when they don't all fit. Each item is its width and when it
    leaves (1 first; 0 never). Once one has left, a button `more` wide has room at the end for the rest. */
std::vector<bool> whatFits (const std::vector<std::pair<int, int>>& items, int available, int gap, int more);
} // namespace wwd
