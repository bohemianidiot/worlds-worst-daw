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

/** Over everything while a header is dragged: the five zones of the panel under the pointer (or the window's edge
    zone) and, filled, where the panel would land; grey where it can't (DRAFT look). */
class DockHost::Overlay final : public juce::Component
{
public:
    explicit Overlay (DockHost& h) : host (h) { setInterceptsMouseClicks (false, false); }

    void paint (juce::Graphics& g) override
    {
        if (! host.drag.has_value() || host.drag->cancelled || ! host.drag->drop.has_value())
            return;
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto& d = *host.drag->drop;
        const auto line = (float) std::max (1, t.line);
        // DRAFT look: the landing place washed in accent (grey where refused), its outline twice the line.
        constexpr float wash = 0.25f, tiles = 0.6f, outline = 2.0f;
        const auto colour = d.result.has_value() ? t.roles.accent : t.roles.textDisabled;
        if (d.over.has_value())
            for (const auto& [side, tile] : compassOf (*d.over, host.compassTile()))
            {
                if (side != DockSide::centre && d.centreOnly)
                    continue;
                g.setColour (t.roles.accent.withAlpha (! d.zone.isEmpty() && side == d.side ? 1.0f : tiles));
                g.drawRect (tile.toFloat().reduced (2.0f * line), outline * line);
            }
        if (d.zone.isEmpty())
            return;
        g.setColour (colour.withAlpha (wash));
        g.fillRect (d.zone);
        g.setColour (colour);
        g.drawRect (d.zone.toFloat(), outline * line);
    }

private:
    DockHost& host;
};

DockHost::DockHost() : overlay (std::make_unique<Overlay> (*this))
{
    addChildComponent (*overlay);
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
    if (panel == nullptr && maximised == id)
        maximised.clear();
    if (panel == nullptr && drag.has_value() && drag->ids.contains (id))
    {
        drag.reset();   // its panel went (the song closed) mid-drag
        overlay->setVisible (false);
    }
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
    maximised.clear();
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
    if (maximised == id)
        maximised.clear();
    change (layout.close (id));
}

void DockHost::popOut (const juce::String& id)
{
    auto* panel = panelFor (id);
    if (panel == nullptr || ! layout.contains (id) || layout.where (id) == Layout::Where::poppedOut)
        return;
    if (maximised == id)
        maximised.clear();
    auto bounds = panel->isShowing() ? panel->getScreenBounds() : getScreenBounds().withSizeKeepingCentre (getWidth() / 2, getHeight() / 2);
    change (layout.popOut ({ id }, bounds));
}

void DockHost::toggleCollapsed (const juce::String& id)
{
    change (layout.collapse (id, layout.collapsed.count (id) == 0));
}

void DockHost::toggleMaximised (const juce::String& id)
{
    const auto where = layout.where (id);
    maximised = maximised.isEmpty() && panelFor (id) != nullptr && (where == Layout::Where::docked || where == Layout::Where::floating) ? id : juce::String();
    relayout();
}

int DockHost::compassTile() const
{
    return ThemeLookAndFeel::theme (*this).size.row * 2;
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

    // Maximised: that panel over the whole area, nothing else showing. The layout stays as it is under it.
    if (auto* big = panelFor (maximised); big != nullptr && big->getParentComponent() == this)
    {
        for (auto* child : getChildren())
            if (child != big && child != overlay.get())
                child->setVisible (false);
        big->setDividers ({});
        big->setBounds (area);
        big->setVisible (true);
        big->toFront (false);
    }
    overlay->setBounds (area);
    overlay->toFront (false);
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
            window->addKeyListener (&escape);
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
    {
        maximised.clear();   // a maximised panel puts its group back when another tab is picked
        change (layout.select (it->second[tab]));
    }
}

void DockHost::headerDoubleClicked (Panel& panel)
{
    toggleCollapsed (idOf (panel));
}

void DockHost::headerDragged (Panel& panel, int tab, const juce::MouseEvent& e)
{
    if (! drag.has_value())
    {
        const auto id = idOf (panel);
        const auto* group = layout.groupOf (id);
        if (group == nullptr)
            return;
        maximised.clear();   // a drag works on the whole layout
        const auto it = tabIds.find (&panel);
        drag = Drag { tab >= 0 && it != tabIds.end() && tab < it->second.size() ? juce::StringArray { it->second[tab] } : group->panels };
        overlay->setVisible (true);
    }
    if (drag->cancelled)
        return;
    drag->drop = dropAt (getLocalPoint (nullptr, e.getScreenPosition()), drag->ids);
    overlay->repaint();
}

void DockHost::headerReleased (Panel&, const juce::MouseEvent&)
{
    if (! drag.has_value())
        return;
    auto done = std::move (*drag);
    drag.reset();
    overlay->setVisible (false);
    if (! done.cancelled && done.drop.has_value() && done.drop->result.has_value())
        change (std::move (*done.drop->result));
}

bool DockHost::fits (const Layout& l) const
{
    if (! l.docked.has_value())
        return true;
    const auto a = arrange (*l.docked, getLocalBounds(), ThemeLookAndFeel::theme (*this).gap, l.collapsed,
                            [this] (const juce::String& id) { return infoFor (id); });
    return a.fits && a.squeezed.size() <= arrangement.squeezed.size();
}

std::optional<DockHost::Drag::Drop> DockHost::dropAt (juce::Point<int> p, const juce::StringArray& ids) const
{
    const auto area = getLocalBounds();
    if (! area.contains (p))
        return std::nullopt;
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto finish = [&] (Drag::Drop d)
    {
        d.result = layout.dock (ids, d.target, d.side);
        if (d.result.has_value() && ! fits (*d.result))
            d.result.reset();
        return d;
    };

    // The window's outer edges: a band a row deep (DRAFT) docks full-length along that edge.
    const auto band = t.size.row;
    const auto wide = std::min (area.getWidth() / 2, edgeDockWidth), deep = std::min (area.getHeight() / 2, edgeDockHeight);
    if (p.x < area.getX() + band)
        return finish ({ {}, DockSide::left, std::nullopt, area.withWidth (wide) });
    if (p.x >= area.getRight() - band)
        return finish ({ {}, DockSide::right, std::nullopt, area.withLeft (area.getRight() - wide) });
    if (p.y < area.getY() + band)
        return finish ({ {}, DockSide::top, std::nullopt, area.withHeight (deep) });
    if (p.y >= area.getBottom() - band)
        return finish ({ {}, DockSide::bottom, std::nullopt, area.withTop (area.getBottom() - deep) });

    // A panel's compass, under the pointer: a float's offers only its centre (join as a tab). Over the dragged
    // panel's own group, the other tabs stand in for it (a tab splits off beside its siblings).
    const auto tile = compassTile();
    const auto target = [&] (const LayoutNode& group) -> juce::String
    {
        for (const auto& id : group.panels)
            if (! ids.contains (id) && panelFor (id) != nullptr)
                return id;
        return {};
    };
    for (auto it = layout.floats.rbegin(); it != layout.floats.rend(); ++it)
        for (const auto& id : it->node.panels)
            if (auto* panel = panelFor (id); panel != nullptr && panel->isVisible() && panel->getBounds().contains (p))
            {
                const auto r = panel->getBounds();
                const auto other = target (it->node);
                if (other.isEmpty() || compassAt (r, tile, p) != DockSide::centre)
                    return Drag::Drop { {}, DockSide::centre, r, {}, std::nullopt, true };   // the compass shows; no zone
                auto d = finish ({ other, DockSide::centre, r, r });
                d.centreOnly = true;
                return d;
            }

    for (const auto& g : arrangement.groups)
    {
        const auto r = g.bounds;
        if (! r.contains (p))
            continue;
        const auto side = compassAt (r, tile, p);
        const auto other = target (*layout.groupOf (g.shown));
        if (! side.has_value() || other.isEmpty())
            return Drag::Drop { {}, DockSide::centre, r, {}, std::nullopt };   // the compass shows; no zone
        const auto landing = *side == DockSide::left ? r.withWidth (r.getWidth() / 2) : *side == DockSide::right ? r.withLeft (r.getCentreX())
                           : *side == DockSide::top ? r.withHeight (r.getHeight() / 2) : *side == DockSide::bottom ? r.withTop (r.getCentreY()) : r;
        return finish ({ other, *side, r, landing });
    }
    return std::nullopt;
}

bool DockHost::Escape::keyPressed (const juce::KeyPress& key, juce::Component*)
{
    if (key != juce::KeyPress::escapeKey)
        return false;
    if (host.drag.has_value() && ! host.drag->cancelled)
    {
        host.drag->cancelled = true;
        host.overlay->setVisible (false);
        return true;
    }
    if (host.maximised.isNotEmpty())
    {
        host.toggleMaximised (host.maximised);
        return true;
    }
    return false;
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
    menu.addItem (maximised == id ? "Restore" : "Maximise", where != Layout::Where::poppedOut, false, [this, id] { toggleMaximised (id); });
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
