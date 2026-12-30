#include "DockHost.h"
#include "DragFeel.h"
#include "InnerDock.h"
#include "theme/ThemeText.h"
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
        host.change (host.layout.move (id, bounds.constrainedWithin (area)));
    }
};

/** A float's drop shadow, over the docked panels and the floats behind it (the host's own paint is under them). */
class DockHost::FloatShadow final : public juce::Component
{
public:
    FloatShadow() { setInterceptsMouseClicks (false, false); }

    void set (Panel& p)
    {
        panel = &p;
        setBounds (p.getBounds().expanded (floatShadowReach (ThemeLookAndFeel::theme (p))));
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        if (panel != nullptr)   // in the panel's zone theme, the corners its own
            paintFloatShadow (g, *this, ThemeLookAndFeel::theme (*panel), (panel->getBounds() - getPosition()).toFloat());
    }

private:
    juce::Component::SafePointer<Panel> panel;
};

/** Over everything while a header is dragged: the window's edge bands, the box of the panel under the pointer split
    into its five zones and, filled, where the panel would land; grey where it can't; and by the pointer, where it
    lands in words, or how to dock a moving float (DRAFT look). */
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
        const auto area = getLocalBounds().toFloat();
        // Words by the pointer: where it lands, or how to dock a float.
        const auto say = [&] (const juce::String& text, juce::Colour edge) { paintDragWords (g, t, text, getMouseXYRelative().toFloat(), area, edge); };
        if (! host.drag->docking)
        {
            const auto& ids = host.drag->ids;
            if (host.drag->moving && host.layout.where (host.drag->ids[0]) == Layout::Where::floating && std::none_of (ids.begin(), ids.end(), [this] (const juce::String& i) { return host.floatOnly.count (i) > 0; }))
                say ("Hold " + commandKey() + " to dock", t.roles.edge);
            return;
        }
        // DRAFT look: zones outlined in accent, faint; the one under the pointer filled; the landing place washed in
        // accent (grey where refused), outlined twice the line.
        const auto& look = t.partsOf ("window/drop").drop;
        const auto accent = look.colour.value_or (t.roles.accent);
        const auto none = Drag::Drop {};
        const auto& d = host.drag->drop.has_value() ? *host.drag->drop : none;
        const auto colour = d.result.has_value() ? accent : t.roles.textDisabled;

        // The edge bands, faint along the window's edges.
        const auto band = (float) host.dropMargin() / 2.0f;
        g.setColour (accent.withAlpha (look.faint));
        for (auto r : { area.withWidth (band), area.withLeft (area.getRight() - band), area.withHeight (band), area.withTop (area.getBottom() - band) })
            g.drawRect (r.reduced (line), line);

        // The box: a centre and four sides cut by its diagonals.
        if (d.over.has_value())
        {
            const auto box = dropBoxOf (*d.over).toFloat();
            const auto c = dropCentreOf (dropBoxOf (*d.over)).toFloat();
            const auto quad = [] (juce::Point<float> a, juce::Point<float> b, juce::Point<float> e, juce::Point<float> f)
            {
                juce::Path p;
                p.startNewSubPath (a); p.lineTo (b); p.lineTo (e); p.lineTo (f); p.closeSubPath();
                return p;
            };
            const std::pair<DockSide, juce::Path> zones[] {
                { DockSide::left, quad (box.getTopLeft(), c.getTopLeft(), c.getBottomLeft(), box.getBottomLeft()) },
                { DockSide::right, quad (box.getTopRight(), c.getTopRight(), c.getBottomRight(), box.getBottomRight()) },
                { DockSide::top, quad (box.getTopLeft(), box.getTopRight(), c.getTopRight(), c.getTopLeft()) },
                { DockSide::bottom, quad (box.getBottomLeft(), box.getBottomRight(), c.getBottomRight(), c.getBottomLeft()) },
            };
            const auto under = ! d.zone.isEmpty() && ! d.edge;
            for (const auto& [side, shape] : zones)
                if (! d.centreOnly)
                {
                    if (under && side == d.side)
                    {
                        g.setColour (colour.withAlpha (look.lit));
                        g.fillPath (shape);
                    }
                    g.setColour (accent.withAlpha (look.faint));
                    g.strokePath (shape, juce::PathStrokeType (line));
                }
            if (under && d.side == DockSide::centre)
            {
                g.setColour (colour.withAlpha (look.lit));
                g.fillRect (c);
            }
            g.setColour (accent.withAlpha (look.faint));
            g.drawRect (c, line);
        }

        if (! d.zone.isEmpty())
            paintLanding (g, t, d.zone, colour);

        if (d.label.isNotEmpty())
            say (d.label + (d.result.has_value() ? juce::String() : juce::String (" (can't go here)")), colour);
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
    const auto inside = [] (Panel* p) { return p != nullptr ? dynamic_cast<InnerLayoutOwner*> (&p->getContent()) : nullptr; };
    if (it->panel != nullptr && it->panel != panel)
    {
        it->panel->setListener (nullptr);
        if (auto* parts = inside (it->panel))
            parts->onInnerLayoutChanged = nullptr;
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
    if (auto* parts = inside (panel))   // its own parts: where this workspace has them, and kept as the user moves them
    {
        parts->setInnerLayout (innerLayoutOf (id));
        parts->onInnerLayoutChanged = [this, id, parts]
        {
            if (const auto now = parts->innerLayout(); now.isEmpty())
                layout.inner.erase (id);
            else
                layout.inner[id] = now;
            if (onLayoutChanged != nullptr)
                onLayoutChanged();
        };
    }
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

Layout DockHost::floatingOnly (Layout l) const
{
    for (const auto& id : floatOnly)
        if (l.where (id) == Layout::Where::docked)   // reopened at a place it once had, or an older layout
            l = l.floatAt ({ id }, centredFloat (id));
    return l;
}

void DockHost::setLayout (Layout l)
{
    maximised.clear();
    layout = floatingOnly (std::move (l));
    for (const auto& e : entries)
        if (auto* parts = e.panel != nullptr ? dynamic_cast<InnerLayoutOwner*> (&e.panel->getContent()) : nullptr)
            parts->setInnerLayout (innerLayoutOf (e.id));
    relayout();
}

juce::String DockHost::innerLayoutOf (const juce::String& id) const
{
    const auto it = layout.inner.find (id);
    return it != layout.inner.end() ? it->second : juce::String();
}

void DockHost::change (Layout l)
{
    l = floatingOnly (std::move (l));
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
    if (withHome != nullptr)
        layout = withHome (layout, id);
    const auto place = layout.lastPlace.find (id);
    const auto hasPlace = place != layout.lastPlace.end() && layout.where (place->second.beside) == Layout::Where::docked;
    if (! layout.contains (id) && edge.has_value() && ! hasPlace)
    {
        const auto own = floatSize != nullptr ? floatSize (id) : juce::Point<int>();
        change (*layout.dock ({ id }, {}, *edge, *edge == DockSide::left || *edge == DockSide::right ? own.x : own.y));
    }
    else
        change (layout.reopen (id, centredFloat (id)));
    if (arrangement.squeezed.count (id) > 0)   // no room for it docked: it was asked for, so it floats over the rest
    {
        auto bounds = centredFloat (id);
        if (edge == DockSide::left || edge == DockSide::right)
            bounds.setX (*edge == DockSide::left ? 0 : getWidth() - bounds.getWidth());
        change (layout.floatAt ({ id }, bounds));
    }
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
        l = l.move (f.node.panels[0], f.bounds.constrainedWithin (getLocalBounds()));
    for (const auto& p : layout.popOuts)
    {
        const auto placed = onDisplays (p.bounds);
        const auto* on = juce::Desktop::getInstance().getDisplays().getDisplayForRect (placed);
        l = l.move (p.node.panels[0], on != nullptr ? placed.constrainedWithin (on->userArea) : placed);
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

int DockHost::dropMargin() const
{
    return ThemeLookAndFeel::theme (*this).size.row;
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
        startTimerHz (15);   // DRAFT: refresh rate of what the glass sees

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
                           std::max (1, juce::roundToInt ((float) area.getHeight() * under.pixelsPerPx)), true, juce::NativeImageType());   // where the panels' pictures are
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
                    dp->paintLast (g);
                }
        }
        image = juce::SoftwareImageType().convert (image);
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
                repaint (p->getBounds());   // its surface alone: what's on it is a picture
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
                            std::vector<Side> dividers, bool floating = false)
    {
        auto* panel = panelFor (shown);
        const auto header = headerFor (group, shown, collapsed, sideways);
        if (panel->getParentComponent() != this)
            addChildComponent (panel);
        panel->setHeader (header);
        panel->setDividers (std::move (dividers));
        panel->setFloating (floating);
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

    // Floats, back to front, kept inside the area, each with its shadow just under it and its resize edges just above.
    size_t border = 0, shadow = 0;
    std::vector<juce::Component*> aboveMaximised;   // the other floats stay over a maximised panel (Settings, say), back to front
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
        place (f.node, shown, bounds.constrainedWithin (area), collapsed, false, {}, true);
        if (shadow == shadows.size())
            addChildComponent (*shadows.emplace_back (std::make_unique<FloatShadow>()));
        shadows[shadow]->set (*panel);
        shadows[shadow]->setVisible (true);
        shadows[shadow]->toFront (false);
        panel->toFront (false);
        const auto over = ! f.node.panels.contains (maximised);
        if (over)
            aboveMaximised.insert (aboveMaximised.end(), { shadows[shadow].get(), panel });
        ++shadow;
        if (collapsed)
            continue;
        if (border == borders.size())
            addChildComponent (*borders.emplace_back (std::make_unique<FloatBorder> (*this)));
        borders[border]->set (shown, *panel, std::max (1, t.size.edgeGrab / 2));
        borders[border]->setVisible (true);
        borders[border]->toFront (false);
        if (over)
            aboveMaximised.push_back (borders[border].get());
        ++border;
    }
    for (; border < borders.size(); ++border)
        borders[border]->setVisible (false);   // spare ones only hide: one may be in the middle of its own drag
    for (; shadow < shadows.size(); ++shadow)
        shadows[shadow]->setVisible (false);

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

    // Maximised: that panel over the whole area, nothing else docked showing; the other floats stay above it. The
    // layout stays as it is under it.
    if (auto* big = panelFor (maximised); big != nullptr && big->getParentComponent() == this)
    {
        for (auto* child : getChildren())
            if (child != big && child != overlay.get() && std::find (aboveMaximised.begin(), aboveMaximised.end(), child) == aboveMaximised.end())
                child->setVisible (false);
        big->setHeader (headerFor (*layout.groupOf (maximised), maximised, false, false));   // open, though it's folded in its place
        big->setDividers ({});
        big->setFloating (false);
        big->setBounds (area);
        big->setVisible (true);
        big->toFront (false);
        for (auto* c : aboveMaximised)
            c->toFront (false);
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
            window = std::make_unique<PopOutWindow> (*panel, onDisplays (p.bounds), std::initializer_list<juce::KeyListener*> { shortcuts, &escape, computerKeyboard });
            window->onClose = [this, key] { changeSoon (floatOnly.count (key) > 0 ? layout.close (key) : layout.dockBack (key)); };
            window->onMoved = [this, key] (juce::Rectangle<int> bounds)
            {
                layout = layout.move (key, bounds);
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
        layout = layout.move (key, bounds);
}

void DockHost::headerControl (Panel& panel, Control control)
{
    const auto id = idOf (panel);
    if (control == Control::pin)
    {
        if (auto* own = dynamic_cast<PanelMenu*> (&panel.getContent()))
            own->setHeld (! own->heldOn().value_or (false));
    }
    else if (control == Control::properties)
    {
        if (auto* own = dynamic_cast<PanelMenu*> (&panel.getContent()))
            own->showProperties (! own->propertiesShown());
        panel.repaint();
    }
    else if (control == Control::collapse)
        toggleCollapsed (id);
    else if (control == Control::menu)
        showMenu (id);
    else if (layout.where (id) == Layout::Where::poppedOut && floatOnly.count (id) == 0)
        changeSoon (layout.dockBack (id));   // a pop-out's ✕ docks it back
    else if (layout.where (id) == Layout::Where::poppedOut)
        changeSoon (layout.close (id));      // Settings has nowhere to dock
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
        focused = it->second[tab];   // the picked tab is what Tab maximises (the click itself landed on the old one)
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
    // A float or pop-out moves freely; Ctrl shows the zones to dock it (DRAFT). Settings never docks.
    drag->docking = (! drag->moving || e.mods.isCommandDown())   // Ctrl, Cmd on macOS
                    && std::none_of (drag->ids.begin(), drag->ids.end(), [this] (const juce::String& i) { return floatOnly.count (i) > 0; });
    if (drag->moving)
        moveWithPointer (id, screen, ! e.mods.isAltDown());
    drag->drop = dropAt (getLocalPoint (nullptr, screen), *drag);
    // A pop-out being docked goes see-through over the main window, so the zones under it show (DRAFT).
    if (auto* window = windowOf (id); window != nullptr && drag->moving)
        window->setAlpha (drag->docking && getScreenBounds().contains (screen) ? 0.5f : 1.0f);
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
    change (layout.move (id, bounds.constrainedWithin (getLocalBounds())));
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

std::optional<DockHost::Drag::Drop> DockHost::dropAt (juce::Point<int> p, const Drag& dragged) const
{
    const auto area = getLocalBounds();
    const auto& ids = dragged.ids;
    const auto fitting = [&] (std::optional<Layout> l) { return l.has_value() && fits (*l) ? l : std::nullopt; };
    // Anywhere else: what isn't moving floats there (or pops out, outside the window); what is moving stays where
    // it was moved to.
    const auto elsewhere = [&] (std::optional<juce::Rectangle<int>> over, bool centreOnly = false) -> std::optional<Drag::Drop>
    {
        if (dragged.moving && area.contains (p))
            return Drag::Drop { {}, over, std::nullopt, DockSide::centre, false, centreOnly, {} };
        if (dragged.moving && layout.where (ids[0]) == Layout::Where::poppedOut)
            return std::nullopt;
        const juce::Rectangle<int> bounds (p - dragged.grab, p - dragged.grab + dragged.size);
        if (! area.contains (p))
            return Drag::Drop { {}, std::nullopt, layout.popOut (ids, localAreaToGlobal (bounds)) };
        const auto floating = bounds.constrainedWithin (area);
        return Drag::Drop { floating, over, fitting (layout.floatAt (ids, floating)), DockSide::centre, false, centreOnly, "Float" };
    };
    if (! area.contains (p) || ! dragged.docking)
        return elsewhere (std::nullopt);

    // The window's edge bands dock full-length along that edge.
    const auto margin = dropMargin();
    if (const auto edge = edgeBandAt (area, margin / 2, p))
    {
        const auto wide = std::min (area.getWidth() / 2, edgeDockWidth), deep = std::min (area.getHeight() / 2, edgeDockHeight);
        return Drag::Drop { *edge == DockSide::left ? area.withWidth (wide) : *edge == DockSide::right ? area.withLeft (area.getRight() - wide)
                            : *edge == DockSide::top ? area.withHeight (deep) : area.withTop (area.getBottom() - deep),
                            std::nullopt, fitting (layout.dock (ids, {}, *edge)), *edge, true, false,
                            "Along the window's " + juce::String (*edge == DockSide::left ? "left" : *edge == DockSide::right ? "right" : *edge == DockSide::top ? "top" : "bottom") + " edge" };
    }

    // Whether what's dragged can be a tab: a panel with no header (Transport) would hide its group's tab strip.
    const auto takesTabs = [&]
    {
        return std::all_of (ids.begin(), ids.end(), [this] (const juce::String& id) { return panelFor (id) == nullptr || panelFor (id)->getTitle().isNotEmpty(); });
    };
    // What a group offers as a target: a panel in it that isn't moving and takes tabs (a bar has no header to show
    // them; Settings stands alone).
    const auto target = [&] (const LayoutNode& group) -> juce::String
    {
        for (const auto& id : group.panels)
            if (auto* panel = panelFor (id); panel != nullptr && ! ids.contains (id) && panel->getTitle().isNotEmpty() && floatOnly.count (id) == 0)
                return id;
        return {};
    };

    // A float under the pointer (not the one being dragged): its box's centre adds a tab; the rest of it is just
    // where the dragged panel floats.
    for (auto it = layout.floats.rbegin(); it != layout.floats.rend(); ++it)
    {
        if (std::all_of (it->node.panels.begin(), it->node.panels.end(), [&] (const juce::String& id) { return ids.contains (id); }))
            continue;
        const auto shown = std::find_if (it->node.panels.begin(), it->node.panels.end(), [this] (const juce::String& id)
        {
            auto* panel = panelFor (id);
            return panel != nullptr && panel->isVisible() && panel->getParentComponent() == this;
        });
        if (shown == it->node.panels.end() || ! panelFor (*shown)->getBounds().contains (p))
            continue;
        const auto other = target (it->node);
        const auto r = panelFor (*shown)->getBounds();
        if (other.isEmpty() || dropZoneAt (r, p) != DockSide::centre)
            return elsewhere (other.isEmpty() ? std::nullopt : std::make_optional (r), true);
        return Drag::Drop { r, r, takesTabs() ? fitting (layout.dock (ids, other, DockSide::centre)) : std::nullopt, DockSide::centre, false, true,
                            "Tab with " + nameOf (other) };
    }

    // The gap between two docked panels (beside the transport too): the dragged one goes between them.
    for (const auto& gap : arrangement.gaps)
    {
        const auto band = gap.row ? gap.rect.withSizeKeepingCentre (std::max (margin, gap.rect.getWidth()), gap.rect.getHeight())
                                  : gap.rect.withSizeKeepingCentre (gap.rect.getWidth(), std::max (margin, gap.rect.getHeight()));
        if (! band.contains (p))
            continue;
        const auto line = gap.row ? gap.rect.withSizeKeepingCentre (std::max (margin / 4, gap.rect.getWidth()), gap.rect.getHeight())
                                  : gap.rect.withSizeKeepingCentre (gap.rect.getWidth(), std::max (margin / 4, gap.rect.getHeight()));
        const auto [before, after] = gapNeighbours (*layout.docked, gap, ids);
        if (before.isEmpty() || after.isEmpty())
            return Drag::Drop { line };   // beside where it already is: refused
        return Drag::Drop { line, std::nullopt, fitting (layout.dockBetween (ids, before, after)), DockSide::centre, false, false,
                            "Between " + nameOf (before) + " and " + nameOf (after) };
    }

    // A docked panel's box: its centre adds a tab, its sides dock beside it, its margin floats.
    for (const auto& g : arrangement.groups)
    {
        const auto r = g.bounds;
        if (! r.contains (p))
            continue;
        const auto other = target (*layout.groupOf (g.shown));
        const auto side = other.isEmpty() ? std::nullopt : dropZoneAt (r, p);
        if (! side.has_value())
            return elsewhere (other.isEmpty() ? std::nullopt : std::make_optional (r));
        const auto landing = *side == DockSide::left ? r.withWidth (r.getWidth() / 2) : *side == DockSide::right ? r.withLeft (r.getCentreX())
                           : *side == DockSide::top ? r.withHeight (r.getHeight() / 2) : *side == DockSide::bottom ? r.withTop (r.getCentreY()) : r;
        const auto refused = *side == DockSide::centre && ! takesTabs();
        const juce::String where = *side == DockSide::centre ? "Tab with " : *side == DockSide::left ? "Left of " : *side == DockSide::right ? "Right of "
                                 : *side == DockSide::top ? "Above " : "Below ";
        return Drag::Drop { landing, r, refused ? std::nullopt : fitting (layout.dock (ids, other, *side)), *side, false, false, where + nameOf (other) };
    }
    return elsewhere (std::nullopt);
}

juce::String DockHost::nameOf (const juce::String& id) const
{
    const auto* panel = panelFor (id);
    return panel == nullptr ? id : panel->getTitle().isNotEmpty() ? panel->getTitle() : panel->getName();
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
    if (host.onEscape != nullptr && host.onEscape())
        return true;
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
    if (auto* panel = panelFor (id))   // the content's own menu first (what its right-click on empty space holds), then the panel's
        if (auto* own = dynamic_cast<PanelMenu*> (&panel->getContent()))
        {
            own->addPanelMenu (menu);
            menu.addSeparator();
        }
    const auto where = layout.where (id);
    const auto collapsed = layout.collapsed.count (id) > 0;
    menu.addItem ("Pop out to window", where != Layout::Where::poppedOut, false, [this, id] { popOut (id); });
    if ((where == Layout::Where::floating || where == Layout::Where::poppedOut) && floatOnly.count (id) == 0)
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

void DockHost::focus (const juce::String& id)
{
    if (! isOpen (id) || id == focused)
        return;
    focused = id;
    relayout();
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
