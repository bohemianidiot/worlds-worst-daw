#include "DockHost.h"
#include "ViewWindow.h"

namespace wwd
{
/** The grab strip over the space between two docked panels: drag to resize them, double-click for their base sizes. */
class DockHost::DividerHandle final : public juce::Component
{
public:
    explicit DividerHandle (DockHost& h) : host (h) { setRepaintsOnMouseActivity (false); }

    void set (const Arrangement::Divider& d)
    {
        divider = d;
        setMouseCursor (d.row ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::UpDownResizeCursor);
    }

    void mouseDown (const juce::MouseEvent&) override { start = host.layout; startDivider = divider; }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        const auto delta = startDivider.row ? e.getDistanceFromDragStartX() : e.getDistanceFromDragStartY();
        auto candidate = start.resize (startDivider.path, startDivider.index, delta, startDivider.extents);
        // Stops where a panel would go below its minimum.
        const auto a = arrange (*candidate.docked, host.getLocalBounds(), ThemeLookAndFeel::theme (host).gap, candidate.collapsed,
                                [this] (const juce::String& id) { return host.infoFor (id); });
        if (a.fits && a.squeezed.size() <= host.arrangement.squeezed.size())
            host.change (std::move (candidate));
    }

    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        host.change (host.layout.restoreSizes (divider.path, divider.index, divider.extents));
    }

private:
    DockHost& host;
    Arrangement::Divider divider, startDivider;
    Layout start;
};

DockHost::DockHost()
{
    juce::Desktop::getInstance().addGlobalMouseListener (&focusWatcher);
}

DockHost::~DockHost()
{
    juce::Desktop::getInstance().removeGlobalMouseListener (&focusWatcher);
    windows.clear();
    for (auto& e : entries)
        if (e.panel != nullptr)
            e.panel->setListener (nullptr);
}

void DockHost::setPanel (const juce::String& id, Panel* panel, std::function<juce::Point<int>()> measured)
{
    auto it = std::find_if (entries.begin(), entries.end(), [&] (const auto& e) { return e.id == id; });
    if (it == entries.end())
        it = entries.insert (entries.end(), { id, nullptr, {} });
    if (it->panel != nullptr && it->panel != panel)
    {
        it->panel->setListener (nullptr);
        if (it->panel->getParentComponent() == this)
            removeChildComponent (it->panel);
    }
    tabIds.erase (it->panel);
    if (panel == nullptr && focused == id)
        focused.clear();
    it->panel = panel;
    it->measured = std::move (measured);
    if (panel != nullptr)
        panel->setListener (this);
    relayout();
}

const DockHost::Entry* DockHost::entryFor (const juce::String& id) const
{
    const auto it = std::find_if (entries.begin(), entries.end(), [&] (const auto& e) { return e.id == id; });
    return it != entries.end() ? &*it : nullptr;
}

Panel* DockHost::panelFor (const juce::String& id) const
{
    const auto* e = entryFor (id);
    return e != nullptr ? e->panel : nullptr;
}

juce::String DockHost::idOf (const Panel& p) const
{
    for (const auto& e : entries)
        if (e.panel == &p)
            return e.id;
    return {};
}

PanelInfo DockHost::infoFor (const juce::String& id) const
{
    PanelInfo info;
    const auto* e = entryFor (id);
    if (e == nullptr || e->panel == nullptr)
        return info;
    info.known = true;
    info.minimum = e->panel->minimumSize();
    info.collapsedDepth = e->panel->collapsedDepth();
    if (e->measured != nullptr)
    {
        const auto m = e->measured();
        info.measuredWidth = m.x;
        info.measuredHeight = m.y;
    }
    return info;
}

void DockHost::setLayout (Layout l)
{
    layout = std::move (l);
    relayout();
}

void DockHost::change (Layout l)
{
    if (l == layout)
        return;
    layout = std::move (l);
    relayout();
    if (onLayoutChanged != nullptr)
        onLayoutChanged();
}

bool DockHost::isShowing (const juce::String& id) const
{
    const auto* group = layout.groupOf (id);
    if (group == nullptr || layout.collapsed.count (id) > 0 || panelFor (id) == nullptr)
        return false;
    // The shown tab: the selected one if it has a panel, else the first that has.
    if (panelFor (group->panels[group->selected]) != nullptr)
        return group->panels[group->selected] == id;
    for (const auto& p : group->panels)
        if (panelFor (p) != nullptr)
            return p == id;
    return false;
}

juce::Rectangle<int> DockHost::centredFloat (const juce::String& id) const
{
    // DRAFT: half the docking area, at least the panel's minimum.
    const auto minimum = panelFor (id) != nullptr ? panelFor (id)->minimumSize() : juce::Point<int>();
    return getLocalBounds().withSizeKeepingCentre (std::max (minimum.x, getWidth() / 2), std::max (minimum.y, getHeight() / 2));
}

void DockHost::showPanel (const juce::String& id, std::optional<DockSide> edge)
{
    const auto place = layout.lastPlace.find (id);
    const auto hasPlace = place != layout.lastPlace.end() && layout.where (place->second.beside) == Layout::Where::docked;
    if (! layout.contains (id) && edge.has_value() && ! hasPlace)
        change (*layout.dock ({ id }, {}, *edge));
    else
        change (layout.reopen (id, centredFloat (id)));
    if (layout.where (id) == Layout::Where::poppedOut)
        if (const auto w = windows.find (layout.groupOf (id)->panels[0]); w != windows.end())
            w->second->toFront (true);
}

void DockHost::closePanel (const juce::String& id)
{
    if (focused == id)
        focused.clear();
    change (layout.close (id));
}

void DockHost::popOut (const juce::String& id)
{
    auto* panel = panelFor (id);
    if (panel == nullptr || ! layout.contains (id) || layout.where (id) == Layout::Where::poppedOut)
        return;
    auto bounds = panel->isShowing() ? panel->getScreenBounds() : getScreenBounds().withSizeKeepingCentre (getWidth() / 2, getHeight() / 2);
    change (layout.popOut ({ id }, bounds));
}

void DockHost::toggleCollapsed (const juce::String& id)
{
    change (layout.collapse (id, layout.collapsed.count (id) == 0));
}

void DockHost::paint (juce::Graphics& g)
{
    paintOutsideLayers (g, *this);   // floating panels' shadows and glows
}

void DockHost::relayout()
{
    syncWindows();
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto area = getLocalBounds();
    const auto info = [this] (const juce::String& id) { return infoFor (id); };

    std::set<Panel*> placed;
    // One panel per group shows, with the group's tabs in its header.
    const auto place = [&] (const LayoutNode& group, const juce::String& shown, juce::Rectangle<int> bounds, bool collapsed, bool sideways,
                            std::vector<Side> dividers)
    {
        auto* panel = panelFor (shown);
        const auto header = headerFor (group, shown, collapsed, sideways);
        if (panel->getParentComponent() != this)
            addChildComponent (panel);
        panel->setHeader (header);
        panel->setDividers (std::move (dividers));
        panel->setBounds (bounds);
        panel->setVisible (true);
        placed.insert (panel);
    };

    arrangement = {};
    if (layout.docked.has_value())
    {
        arrangement = arrange (*layout.docked, area, t.gap, layout.collapsed, info);
        for (const auto& g : arrangement.groups)
            place (*layout.groupOf (g.shown), g.shown, g.bounds, g.collapsed, g.sideways, g.dividers);
    }

    // The dividers' grab strips, over the docked panels and under the floats. Spare ones only hide: one may be in
    // the middle of its own drag.
    while (handles.size() < arrangement.dividers.size())
        addChildComponent (*handles.emplace_back (std::make_unique<DividerHandle> (*this)));
    for (size_t i = arrangement.dividers.size(); i < handles.size(); ++i)
        handles[i]->setVisible (false);
    for (size_t i = 0; i < arrangement.dividers.size(); ++i)
    {
        const auto& d = arrangement.dividers[i];
        const auto grab = std::max (t.size.edgeGrab, d.row ? d.gap.getWidth() : d.gap.getHeight());
        handles[i]->set (d);
        handles[i]->setBounds (d.row ? d.gap.withSizeKeepingCentre (grab, d.gap.getHeight()) : d.gap.withSizeKeepingCentre (d.gap.getWidth(), grab));
        handles[i]->setVisible (true);
        handles[i]->toFront (false);
    }

    // Floats, back to front, kept inside the area.
    for (const auto& f : layout.floats)
    {
        const auto shown = [&]
        {
            const auto selected = f.node.panels[f.node.selected];
            if (panelFor (selected) != nullptr)
                return selected;
            for (const auto& p : f.node.panels)
                if (panelFor (p) != nullptr)
                    return p;
            return juce::String();
        }();
        if (shown.isEmpty())
            continue;
        const auto collapsed = layout.collapsed.count (shown) > 0;
        auto bounds = f.bounds.withSize (std::min (f.bounds.getWidth(), area.getWidth()), std::min (f.bounds.getHeight(), area.getHeight()));
        if (collapsed)
            bounds.setHeight (panelFor (shown)->collapsedDepth());
        place (f.node, shown, bounds.constrainedWithin (area), collapsed, false, {});
        panelFor (shown)->toFront (false);
    }

    // Pop-outs: their windows hold them.
    for (const auto& p : layout.popOuts)
        for (const auto& id : p.node.panels)
            if (auto* panel = panelFor (id); panel != nullptr && panel->getParentComponent() != this)
                placed.insert (panel);

    // Everything else is closed, or a hidden tab.
    for (const auto& e : entries)
        if (e.panel != nullptr && placed.count (e.panel) == 0)
        {
            if (e.panel->getParentComponent() == nullptr)
                addChildComponent (e.panel);
            e.panel->setVisible (false);
        }
    repaint();
}

Panel::Header DockHost::headerFor (const LayoutNode& group, const juce::String& shown, bool collapsed, bool sideways)
{
    juce::StringArray ids, titles;
    for (const auto& id : group.panels)
        if (auto* p = panelFor (id))
        {
            ids.add (id);
            titles.add (p->getTitle());
        }
    tabIds[panelFor (shown)] = ids;
    return { ids.size() > 1 ? titles : juce::StringArray(), ids.indexOf (shown), collapsed, sideways, shown == focused };
}

void DockHost::syncWindows()
{
    std::set<juce::String> wanted;
    for (const auto& p : layout.popOuts)
    {
        juce::String shown;
        for (const auto& id : p.node.panels)
            if (panelFor (id) != nullptr && (shown.isEmpty() || id == p.node.panels[p.node.selected]))
                shown = id;
        const auto key = p.node.panels[0];
        auto* panel = panelFor (shown);
        if (panel == nullptr)
            continue;
        wanted.insert (key);
        auto& window = windows[key];
        if (window != nullptr && window->getContentComponent() != panel)
            window.reset();   // another tab shows now
        if (window == nullptr)
        {
            juce::Array<juce::Rectangle<int>> displays;
            for (const auto& d : juce::Desktop::getInstance().getDisplays().displays)
                displays.add (d.userArea);
            const auto* main = juce::Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds());
            const auto bounds = placeOnDisplays (p.bounds, displays, main != nullptr ? main->userArea : getScreenBounds());
            window = std::make_unique<ViewWindow> (*panel, bounds, shortcuts);
            window->onClose = [safe = juce::Component::SafePointer<DockHost> (this), key]
            {
                // Not from inside the window's own button handler: dock once it has returned.
                juce::MessageManager::callAsync ([safe, key] { if (safe != nullptr) safe->change (safe->layout.dockBack (key)); });
            };
            window->onMoved = [this, key] (juce::Rectangle<int> bounds)
            {
                layout = layout.movePopOut (key, bounds);
                if (onLayoutChanged != nullptr)
                    onLayoutChanged();
            };
        }
        panel->setHeader (headerFor (p.node, shown, layout.collapsed.count (shown) > 0, false));
    }
    for (auto it = windows.begin(); it != windows.end();)
        it = wanted.count (it->first) > 0 && it->second != nullptr ? std::next (it) : windows.erase (it);
}

void DockHost::headerControl (Panel& panel, Control control)
{
    const auto id = idOf (panel);
    if (control == Control::collapse)
        toggleCollapsed (id);
    else if (control == Control::menu)
        showMenu (id);
    else if (layout.where (id) == Layout::Where::poppedOut)
        change (layout.dockBack (id));   // a pop-out's ✕ docks it back
    else
    {
        closePanel (id);
        if (onClosedByUser != nullptr)
            onClosedByUser (id);
    }
}

void DockHost::tabClicked (Panel& panel, int tab)
{
    if (const auto it = tabIds.find (&panel); it != tabIds.end() && tab < it->second.size())
        change (layout.select (it->second[tab]));
}

void DockHost::headerDoubleClicked (Panel& panel)
{
    toggleCollapsed (idOf (panel));
}

void DockHost::showMenu (const juce::String& id)
{
    juce::PopupMenu menu;
    const auto where = layout.where (id);
    const auto collapsed = layout.collapsed.count (id) > 0;
    menu.addItem ("Pop out to window", where != Layout::Where::poppedOut, false, [this, id] { popOut (id); });
    if (where == Layout::Where::floating || where == Layout::Where::poppedOut)
        menu.addItem ("Dock back", [this, id] { change (layout.dockBack (id)); });
    menu.addItem (collapsed ? "Expand" : "Collapse", [this, id] { toggleCollapsed (id); });
    menu.addItem ("Close", [this, id]
    {
        closePanel (id);
        if (onClosedByUser != nullptr)
            onClosedByUser (id);
    });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (panelFor (id)).withMousePosition());
}

void DockHost::FocusWatcher::mouseDown (const juce::MouseEvent& e)
{
    for (auto* c = e.eventComponent; c != nullptr; c = c->getParentComponent())
        if (auto* panel = dynamic_cast<Panel*> (c))
        {
            if (const auto id = host.idOf (*panel); id.isNotEmpty() && id != host.focused)
            {
                host.focused = id;
                host.relayout();
            }
            return;
        }
}
} // namespace wwd
