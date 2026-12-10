#include "DockHost.h"
#include "PopOutWindow.h"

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

/** A float's edges and corners: drag to resize it, never below its panel's minimum or outside the area. */
class DockHost::FloatBorder final : public juce::ResizableBorderComponent,
                                    private juce::ComponentBoundsConstrainer
{
public:
    explicit FloatBorder (DockHost& h) : ResizableBorderComponent (this, this), host (h) {}

    void set (const juce::String& panelId, Panel& panel, int thickness)
    {
        id = panelId;
        setBorderThickness (juce::BorderSize<int> (thickness));
        setMinimumSize (panel.minimumSize().x, panel.minimumSize().y);
        setBounds (panel.getBounds());
    }

private:
    DockHost& host;
    juce::String id;

    // It lies over the float with the float's bounds and is given itself to resize: this takes the bounds it would
    // set and makes them the float's, which lays it out again.
    void applyBoundsToComponent (juce::Component&, juce::Rectangle<int> bounds) override
    {
        const auto area = host.getLocalBounds();
        bounds = bounds.getIntersection (area);
        bounds.setSize (std::max (bounds.getWidth(), getMinimumWidth()), std::max (bounds.getHeight(), getMinimumHeight()));
        host.change (host.layout.moveFloat (id, bounds.constrainedWithin (area)));
    }
};

/** Over everything while a header is dragged: the window's four edge tiles, the compass of the panel under the
    pointer and, filled, where the panel would land; grey where it can't (DRAFT look). */
class DockHost::Overlay final : public juce::Component
{
public:
    explicit Overlay (DockHost& h) : host (h) { setInterceptsMouseClicks (false, false); }

    void paint (juce::Graphics& g) override
    {
        if (! host.drag.has_value() || host.drag->cancelled)
            return;
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto line = (float) std::max (1, t.line);
        // DRAFT look: tiles outlined in accent, the one under the pointer full strength; the landing place washed in
        // accent (grey where refused), its outline twice the line.
        constexpr float wash = 0.25f, tiles = 0.6f, outline = 2.0f;
        const auto none = Drag::Drop {};
        const auto& d = host.drag->drop.has_value() ? *host.drag->drop : none;
        const auto tile = [&] (DockSide side, juce::Rectangle<int> r, bool edge)
        {
            const auto lit = ! d.zone.isEmpty() && side == d.side && edge == d.target.isEmpty();
            g.setColour (t.roles.accent.withAlpha (lit ? 1.0f : tiles));
            g.drawRect (r.toFloat().reduced (2.0f * line), outline * line);
        };
        for (const auto& [side, r] : edgeTilesOf (getLocalBounds(), host.compassTile()))
            tile (side, r, true);
        if (d.over.has_value())
            for (const auto& [side, r] : compassOf (*d.over, host.compassTile()))
                if (side == DockSide::centre || ! d.centreOnly)
                    tile (side, r, false);
        const auto colour = d.result.has_value() ? t.roles.accent : t.roles.textDisabled;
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
    // Its own size if it has one (Settings, Routing), else half the docking area (DRAFT); at least its minimum, at
    // most the area.
    const auto minimum = panelFor (id) != nullptr ? panelFor (id)->minimumSize() : juce::Point<int>();
    auto size = floatSize != nullptr ? floatSize (id) : juce::Point<int>();
    if (size.x <= 0 || size.y <= 0)
        size = { getWidth() / 2, getHeight() / 2 };
    return getLocalBounds().withSizeKeepingCentre (std::min (getWidth(), std::max (minimum.x, size.x)), std::min (getHeight(), std::max (minimum.y, size.y)));
}

void DockHost::showPanel (const juce::String& id, std::optional<DockSide> edge)
{
    const auto place = layout.lastPlace.find (id);
    const auto hasPlace = place != layout.lastPlace.end() && layout.where (place->second.beside) == Layout::Where::docked;
    if (! layout.contains (id) && edge.has_value() && ! hasPlace)
        change (*layout.dock ({ id }, {}, *edge));
    else
        change (layout.reopen (id, centredFloat (id)));
    if (layout.where (id) == Layout::Where::floating)
        change (layout.raise (id));   // above the other floats
    if (auto* window = windowOf (id))
        window->toFront (true);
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

void DockHost::bringAllOnScreen()
{
    auto l = layout;
    for (const auto& f : layout.floats)
        l = l.moveFloat (f.node.panels[0], f.bounds.constrainedWithin (getLocalBounds()));
    for (const auto& p : layout.popOuts)
    {
        const auto placed = onDisplays (p.bounds);
        const auto* on = juce::Desktop::getInstance().getDisplays().getDisplayForRect (placed);
        l = l.movePopOut (p.node.panels[0], on != nullptr ? placed.constrainedWithin (on->userArea) : placed);
    }
    change (std::move (l));
}

juce::Rectangle<int> DockHost::onDisplays (juce::Rectangle<int> bounds) const
{
    const auto& displays = juce::Desktop::getInstance().getDisplays();
    juce::Array<juce::Rectangle<int>> areas;
    for (const auto& d : displays.displays)
        areas.add (d.userArea);
    const auto* main = displays.getDisplayForRect (getScreenBounds());
    return placeOnDisplays (bounds, areas, main != nullptr ? main->userArea : getScreenBounds());
}

void DockHost::changeSoon (Layout l)
{
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<DockHost> (this), l = std::move (l)]
    {
        if (safe != nullptr)
            safe->change (l);
    });
}

juce::Rectangle<int> DockHost::floatBounds (const juce::String& id) const
{
    for (const auto& f : layout.floats)
        if (f.node.panels.contains (id))
            return f.bounds;
    return {};
}

PopOutWindow* DockHost::windowOf (const juce::String& id) const
{
    if (layout.where (id) != Layout::Where::poppedOut)
        return nullptr;
    const auto w = windows.find (layout.groupOf (id)->panels[0]);
    return w != windows.end() ? w->second.get() : nullptr;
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

const juce::Image* DockHost::glassUnder (const juce::Component& c, float blur, float saturate, float& pixelsPerPx, juce::Point<float>& topLeft)
{
    // Only a float sees the docked panels: find the panel `c` is in, a child of this.
    const auto* panel = &c;
    while (panel != nullptr && panel->getParentComponent() != this)
        panel = panel->getParentComponent();
    const auto* p = dynamic_cast<const Panel*> (panel);
    if (glassFallback || p == nullptr || layout.where (idOf (*p)) != Layout::Where::floating || maximised.isNotEmpty())
        return nullptr;
    glassShown = true;
    if (! isTimerRunning())
        startTimerHz (30);   // DRAFT: refresh rate of what the glass sees

    auto& under = unders[{ juce::roundToInt (blur * 100), juce::roundToInt (saturate * 100) }];
    if (! under.image.isValid() || ! under.area.contains (panel->getBounds().getIntersection (getLocalBounds())))   // or the float moved off it
    {
        // Under every float, the docked panels on their slice of the background, at the blur's resolution (no detail
        // finer than its sigma survives: about three pixels per sigma, as the background's glass levels).
        const auto started = juce::Time::getMillisecondCounterHiRes();
        juce::Rectangle<int> area;
        for (const auto& f : layout.floats)
            for (const auto& id : f.node.panels)
                if (auto* fp = panelFor (id); fp != nullptr && fp->isVisible() && fp->getParentComponent() == this)
                    area = area.getUnion (fp->getBounds());
        area = area.getIntersection (getLocalBounds());
        const auto* peer = getPeer();
        const auto physical = (peer != nullptr ? (float) peer->getPlatformScaleFactor() : 1.0f) * juce::Desktop::getInstance().getGlobalScaleFactor();
        const auto sigma = blur / 2;
        under.pixelsPerPx = std::min (physical, 3.0f / std::max (1.0f, sigma));
        under.area = area;
        juce::Image image (juce::Image::ARGB, std::max (1, juce::roundToInt ((float) area.getWidth() * under.pixelsPerPx)),
                           std::max (1, juce::roundToInt ((float) area.getHeight() * under.pixelsPerPx)), true, juce::SoftwareImageType());
        {
            juce::Graphics g (image);
            g.addTransform (juce::AffineTransform::translation ((float) -area.getX(), (float) -area.getY()).scaled (under.pixelsPerPx));
            // The background as the window's glass already sees it (its blurred level: painting the background
            // itself here would make it render the whole field again at this scale), else its colour.
            const auto at = getTopLevelComponent()->getLocalPoint (this, juce::Point<int>()).toFloat();
            float levelPx = 1.0f;
            juce::Point<float> levelAt;
            if (auto* backdrop = Backdrop::of (this); backdrop != nullptr && backdrop->glass (blur, saturate, levelPx, levelAt) != nullptr)
            {
                juce::Graphics::ScopedSaveState state (g);
                g.setOpacity (1.0f);
                g.drawImageTransformed (*backdrop->glass (blur, saturate, levelPx, levelAt),
                                        juce::AffineTransform::scale (1.0f / levelPx).translated (levelAt - at));
            }
            else
                g.fillAll (Backdrop::behind (*this, area.getCentre().toFloat(), ThemeLookAndFeel::theme (*this)));
            for (const auto& group : arrangement.groups)
                if (auto* dp = panelFor (group.shown); dp != nullptr && dp->isVisible() && dp->getBounds().intersects (area))
                {
                    juce::Graphics::ScopedSaveState state (g);
                    g.addTransform (juce::AffineTransform::translation (dp->getPosition().toFloat()));
                    dp->paintEntireComponent (g, false);
                }
        }
        RenderCaches::saturate (image, saturate);
        RenderCaches::blur (image, sigma * under.pixelsPerPx);
        under.image = juce::NativeImageType().convert (image);
        // DRAFT budget: half of the 4 ms a playing frame may take (theme-engine.md); past it, judged over a few views
        // (the first is cold: empty caches), the glass falls back.
        renderMs = 0.8 * renderMs + 0.2 * (juce::Time::getMillisecondCounterHiRes() - started);
        if (++renders >= 10 && renderMs > 2.0)
        {
            glassFallback = true;
            unders.clear();
            stopTimer();
            return nullptr;
        }
    }
    pixelsPerPx = under.pixelsPerPx;
    topLeft = getTopLevelComponent()->getLocalPoint (this, under.area.getPosition()).toFloat();
    return &under.image;
}

void DockHost::timerCallback()
{
    // The glass asked for a view since the last tick: make it afresh (what's under may have moved), and let the
    // floats paint again with it.
    if (! std::exchange (glassShown, false))
        return stopTimer();
    unders.clear();
    for (const auto& f : layout.floats)
        for (const auto& id : f.node.panels)
            if (auto* p = panelFor (id); p != nullptr && p->isVisible())
                p->repaint();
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

    // Floats, back to front, kept inside the area, each with its resize edges just above it.
    size_t border = 0;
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
        auto* panel = panelFor (shown);
        place (f.node, shown, bounds.constrainedWithin (area), collapsed, false, {});
        panel->toFront (false);
        if (collapsed)
            continue;
        if (border == borders.size())
            addChildComponent (*borders.emplace_back (std::make_unique<FloatBorder> (*this)));
        borders[border]->set (shown, *panel, std::max (1, t.size.edgeGrab / 2));
        borders[border]->setVisible (true);
        borders[border++]->toFront (false);
    }
    for (; border < borders.size(); ++border)
        borders[border]->setVisible (false);   // spare ones only hide: one may be in the middle of its own drag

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
    std::vector<std::pair<juce::String, juce::Rectangle<int>>> actual;   // where windows really went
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
            window = std::make_unique<PopOutWindow> (*panel, onDisplays (p.bounds), std::initializer_list<juce::KeyListener*> { shortcuts, &escape });
            window->onClose = [this, key] { changeSoon (layout.dockBack (key)); };
            window->onMoved = [this, key] (juce::Rectangle<int> bounds)
            {
                layout = layout.movePopOut (key, bounds);
                if (onLayoutChanged != nullptr)
                    onLayoutChanged();
            };
        }
        else if (window->getBounds() != p.bounds)
            window->place (p.bounds);   // the layout moved it (Esc after a drag, Bring all panels on screen)
        if (window->getBounds() != p.bounds)
            actual.emplace_back (key, window->getBounds());   // recovered on screen, or rounded at this scaling
        panel->setHeader (headerFor (p.node, shown, layout.collapsed.count (shown) > 0, false));
    }
    for (auto it = windows.begin(); it != windows.end();)
        it = wanted.count (it->first) > 0 && it->second != nullptr ? std::next (it) : windows.erase (it);
    for (const auto& [key, bounds] : actual)   // so the next layout pass leaves them there
        layout = layout.movePopOut (key, bounds);
}

void DockHost::headerControl (Panel& panel, Control control)
{
    const auto id = idOf (panel);
    if (control == Control::collapse)
        toggleCollapsed (id);
    else if (control == Control::menu)
        showMenu (id);
    else if (layout.where (id) == Layout::Where::poppedOut)
        changeSoon (layout.dockBack (id));   // a pop-out's ✕ docks it back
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
        if (windowOf (it->second[tab]) != nullptr)
            changeSoon (layout.select (it->second[tab]));   // the window shows another panel: it's made anew
        else
            change (layout.select (it->second[tab]));
    }
}

void DockHost::headerDoubleClicked (Panel& panel)
{
    toggleCollapsed (idOf (panel));
}

void DockHost::headerDragged (Panel& panel, int tab, const juce::MouseEvent& e)
{
    const auto id = idOf (panel);
    if (! drag.has_value())
    {
        const auto* group = layout.groupOf (id);
        if (group == nullptr)
            return;
        maximised.clear();   // a drag works on the whole layout
        const auto it = tabIds.find (&panel);
        const auto ids = tab >= 0 && it != tabIds.end() && tab < it->second.size() ? juce::StringArray { it->second[tab] } : group->panels;
        const auto where = layout.where (id);
        drag = Drag { ids, layout, (where == Layout::Where::floating || where == Layout::Where::poppedOut) && ids == group->panels };
        // Floating from the dock: the panel's size, at most half the area (DRAFT), never under its minimum.
        const auto minimum = panel.minimumSize();
        const auto own = where == Layout::Where::floating ? floatBounds (id) : panel.getBounds();   // not its collapsed bounds
        drag->size = drag->moving ? juce::Point<int> (own.getWidth(), own.getHeight())
                                  : juce::Point<int> (std::max (minimum.x, std::min (panel.getWidth(), getWidth() / 2)),
                                                      std::max (minimum.y, std::min (panel.getHeight(), getHeight() / 2)));
        drag->grab = { drag->moving || e.getMouseDownX() < drag->size.x ? e.getMouseDownX() : drag->size.x / 2, e.getMouseDownY() };
        overlay->setVisible (true);
    }
    if (drag->cancelled)
        return;
    const auto screen = e.getScreenPosition();
    if (drag->moving)
        moveWithPointer (id, screen, ! e.mods.isAltDown());
    drag->drop = dropAt (getLocalPoint (nullptr, screen), *drag);
    // A moving pop-out goes see-through over the main window, so the zones under it show (DRAFT).
    if (auto* window = windowOf (id); window != nullptr && drag->moving)
        window->setAlpha (getScreenBounds().contains (screen) ? 0.5f : 1.0f);
    overlay->repaint();
}

void DockHost::moveWithPointer (const juce::String& id, juce::Point<int> screen, bool snap)
{
    auto* panel = panelFor (id);
    const auto topLeft = screen - drag->grab;
    if (auto* window = windowOf (id))
    {
        window->setTopLeftPosition (window->getPosition() + (topLeft - panel->getScreenPosition()));
        return;
    }
    // A float, snapped to the area's edges and the other panels' within 8 px (DRAFT); Alt stops it.
    constexpr int snapDistance = 8;
    auto bounds = floatBounds (id).withPosition (getLocalPoint (nullptr, topLeft));
    if (snap)
    {
        std::vector<juce::Rectangle<int>> others;
        for (const auto& g : arrangement.groups)
            others.push_back (g.bounds);
        for (const auto& f : layout.floats)
            if (! f.node.panels.contains (id))
                if (auto* p = panelFor (f.node.panels[f.node.selected]); p != nullptr && p->isVisible())
                    others.push_back (p->getBounds());
        bounds = snapped (bounds, getLocalBounds(), others, snapDistance);
    }
    change (layout.moveFloat (id, bounds.constrainedWithin (getLocalBounds())));
}

void DockHost::headerReleased (Panel& panel, const juce::MouseEvent&)
{
    if (! drag.has_value())
        return;
    auto done = *drag;
    endDrag (false);
    if (done.cancelled || ! done.drop.has_value() || ! done.drop->result.has_value())
        return;
    if (windowOf (idOf (panel)) == nullptr)
        return change (std::move (*done.drop->result));
    changeSoon (std::move (*done.drop->result));
}

void DockHost::endDrag (bool cancelled)
{
    if (! drag.has_value())
        return;
    for (const auto& id : drag->ids)
        if (auto* window = windowOf (id))
            window->setAlpha (1.0f);
    overlay->setVisible (false);
    if (! cancelled)
        return drag.reset();
    drag->cancelled = true;   // the mouse is still down: the drag ends on release
    if (drag->moving)
    {
        auto start = drag->start;
        drag->moving = false;
        change (std::move (start));
    }
}

bool DockHost::fits (const Layout& l) const
{
    if (! l.docked.has_value())
        return true;
    const auto a = arrange (*l.docked, getLocalBounds(), ThemeLookAndFeel::theme (*this).gap, l.collapsed,
                            [this] (const juce::String& id) { return infoFor (id); });
    return a.fits && a.squeezed.size() <= arrangement.squeezed.size();
}

std::optional<DockHost::Drag::Drop> DockHost::dropAt (juce::Point<int> p, const Drag& drag) const
{
    const auto area = getLocalBounds();
    const auto& ids = drag.ids;
    const auto finish = [&] (Drag::Drop d)
    {
        d.result = layout.dock (ids, d.target, d.side);
        if (d.result.has_value() && ! fits (*d.result))
            d.result.reset();
        return d;
    };
    // Anywhere else: what isn't moving floats there (or pops out, outside the window); what is moving stays where
    // it was moved to.
    const auto elsewhere = [&] (std::optional<juce::Rectangle<int>> over, bool centreOnly) -> std::optional<Drag::Drop>
    {
        if (drag.moving && area.contains (p))
            return Drag::Drop { {}, DockSide::centre, over, {}, std::nullopt, centreOnly };
        if (drag.moving && layout.where (ids[0]) == Layout::Where::poppedOut)
            return std::nullopt;
        const juce::Rectangle<int> bounds (p - drag.grab, p - drag.grab + drag.size);
        if (! area.contains (p))
            return Drag::Drop { {}, DockSide::centre, std::nullopt, {}, layout.popOut (ids, localAreaToGlobal (bounds)) };
        const auto floating = bounds.constrainedWithin (area);
        auto result = std::make_optional (layout.floatAt (ids, floating));
        if (! fits (*result))
            result.reset();
        return Drag::Drop { {}, DockSide::centre, over, floating, std::move (result), centreOnly };
    };
    if (! area.contains (p))
        return elsewhere (std::nullopt, false);

    // The window's edge tiles dock full-length along that edge.
    const auto tile = compassTile();
    const auto wide = std::min (area.getWidth() / 2, edgeDockWidth), deep = std::min (area.getHeight() / 2, edgeDockHeight);
    if (const auto edge = edgeTileAt (area, tile, p))
        return finish ({ {}, *edge, std::nullopt,
                         *edge == DockSide::left ? area.withWidth (wide) : *edge == DockSide::right ? area.withLeft (area.getRight() - wide)
                         : *edge == DockSide::top ? area.withHeight (deep) : area.withTop (area.getBottom() - deep) });

    // A panel's compass, under the pointer: a float's offers only its centre (join as a tab). Over the dragged
    // panel's own group, the other tabs stand in for it (a tab splits off beside its siblings); a group being
    // dragged whole is passed over.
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
                const auto other = target (it->node);
                if (other.isEmpty())
                    break;
                const auto r = panel->getBounds();
                if (compassAt (r, tile, p) != DockSide::centre)
                    return elsewhere (r, true);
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
            return elsewhere (r, false);
        const auto landing = *side == DockSide::left ? r.withWidth (r.getWidth() / 2) : *side == DockSide::right ? r.withLeft (r.getCentreX())
                           : *side == DockSide::top ? r.withHeight (r.getHeight() / 2) : *side == DockSide::bottom ? r.withTop (r.getCentreY()) : r;
        return finish ({ other, *side, r, landing });
    }
    return elsewhere (std::nullopt, false);
}

bool DockHost::Escape::keyPressed (const juce::KeyPress& key, juce::Component* from)
{
    if (key != juce::KeyPress::escapeKey)
        return false;
    if (host.drag.has_value() && ! host.drag->cancelled)
    {
        host.endDrag (true);
        return true;
    }
    if (host.maximised.isNotEmpty())
    {
        host.toggleMaximised (host.maximised);
        return true;
    }
    // `from` is the window that heard Esc: a pop-out holding Settings or Routing closes it; the main window closes
    // its front float when that's one of them.
    if (auto* window = dynamic_cast<juce::ResizableWindow*> (from); window != nullptr && window != host.getTopLevelComponent())
    {
        if (auto* panel = dynamic_cast<Panel*> (window->getContentComponent()))
            if (const auto id = host.idOf (*panel); host.closeOnEscape.count (id) > 0)
            {
                host.closePanel (id);
                return true;
            }
        return false;
    }
    if (const auto& floats = host.layout.floats; ! floats.empty())
        if (const auto id = floats.back().node.panels[floats.back().node.selected]; host.closeOnEscape.count (id) > 0)
        {
            host.closePanel (id);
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
            const auto id = host.idOf (*panel);
            if (id.isEmpty())
                return;
            // Clicking a float brings it to the front.
            if (const auto& floats = host.layout.floats; ! floats.empty() && ! floats.back().node.panels.contains (id)
                                                         && host.layout.where (id) == Layout::Where::floating)
            {
                host.focused = id;
                return host.change (host.layout.raise (id));
            }
            if (id != host.focused)
            {
                host.focused = id;
                host.relayout();
            }
            return;
        }
}
} // namespace wwd
