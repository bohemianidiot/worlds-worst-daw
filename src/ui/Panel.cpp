#include "Panel.h"
#include "PropertiesBeside.h"
#include "theme/RenderCaches.h"
#include "theme/ThemeText.h"

namespace wwd
{
namespace
{
/** A header's type and row height come from the window's theme, not the panel's zone: a group's tabs are one strip,
    whichever panel shows (zones may set their own type). Its spacing and insets stay the zone's, as the panel's own. */
const Theme& headerTheme() { return ThemeLookAndFeel::window().getTheme(); }
} // namespace

void paintGrip (juce::Graphics& g, const Theme& t, juce::Rectangle<float> area, juce::Colour colour)
{
    g.setColour (colour);
    const auto dot = (float) std::max (2, t.space.xxs * 2);
    const auto upright = area.getHeight() >= area.getWidth();
    const auto each = juce::jlimit (0, 2, (int) ((std::max (area.getWidth(), area.getHeight()) - dot) / (dot * 4)));   // either side of the middle: what fits, five at most
    for (int i = -each; i <= each; ++i)
    {
        const auto along = (float) i * dot * 2;
        const auto c = area.getCentre() + (upright ? juce::Point<float> (0.0f, along) : juce::Point<float> (along, 0.0f));
        g.fillEllipse (c.x - dot / 2, c.y - dot / 2, dot, dot);
    }
}

Panel::Panel (Zone z, const juce::String& t, juce::Component& c) : zone (z), title (t), content (c)
{
    addAndMakeVisible (content);
    runToEdge (content);
    ThemeLookAndFeel::setZone (*this, zone);
    picture = new PanelPicture (*this, *this);
    setCachedComponentImage (picture);   // owns it
}

void Panel::setFloating (bool f)
{
    if (std::exchange (floating, f) != f)
        repaint();
}

void Panel::setDividers (std::vector<Side> sides)
{
    if (std::exchange (dividers, std::move (sides)) != dividers)
        repaint();
}

int Panel::insets() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    return containerInset (t, panelMaterial (t, floating));
}

void Panel::setHeader (Header h)
{
    if (std::exchange (header, std::move (h)) == header)
        return;
    resized();
    repaint();
}

void Panel::setListener (Listener* l)
{
    listener = l;
    resized();
    repaint();
}

juce::Rectangle<int> Panel::gripArea() const
{
    if (! hasGrip())
        return {};
    auto inner = getLocalBounds().reduced (insets());
    return header.collapsed ? inner : inner.removeFromLeft (ThemeLookAndFeel::theme (*this).space.m);   // DRAFT width
}

juce::Rectangle<int> Panel::headerArea() const
{
    if (title.isEmpty())
        return {};
    const auto inner = getLocalBounds().reduced (insets());
    if (header.sideways)
        return inner;
    return inner.withHeight (headerTheme().size.row);
}

juce::Rectangle<int> Panel::controlArea (Listener::Control c) const
{
    if (listener == nullptr || title.isEmpty())
        return {};
    auto area = headerArea();
    const auto box = headerTheme().size.row;
    if (header.sideways)
        return c == Listener::Control::collapse ? area.removeFromTop (box) : juce::Rectangle<int>();
    const auto* own = dynamic_cast<const PanelMenu*> (&content);
    for (auto each : { Listener::Control::close, Listener::Control::menu, Listener::Control::collapse, Listener::Control::properties,
                       Listener::Control::pin })
    {
        if ((each == Listener::Control::properties && (own == nullptr || ! own->hasProperties()))
            || (each == Listener::Control::pin && (own == nullptr || ! own->heldOn().has_value())))
            continue;
        const auto r = area.removeFromRight (box);
        if (each == c)
            return r;
    }
    return {};
}

std::optional<Panel::Listener::Control> Panel::controlAt (juce::Point<int> p) const
{
    for (auto c : { Listener::Control::pin, Listener::Control::properties, Listener::Control::collapse, Listener::Control::menu, Listener::Control::close })
        if (controlArea (c).contains (p))
            return c;
    return std::nullopt;
}

std::vector<juce::Rectangle<int>> Panel::tabAreas() const
{
    std::vector<juce::Rectangle<int>> out;
    if (header.tabs.size() < 2 || header.sideways)
        return out;
    const auto& h = headerTheme();
    auto area = headerArea();
    for (const auto& tab : header.tabs)
    {
        out.push_back (area.removeFromLeft (ThemeText::fitWidth (h, TextStyle::button, tab) + 2 * h.space.m));
        area.removeFromLeft (h.space.xs);
    }
    return out;
}

juce::Rectangle<int> Panel::tabArea (int index) const
{
    const auto tabs = tabAreas();
    return index >= 0 && index < (int) tabs.size() ? tabs[(size_t) index] : juce::Rectangle<int>();
}

void paintTabStrip (juce::Graphics& g, const Theme& h, const Theme& fonts, const juce::Component& on, const std::vector<juce::Rectangle<int>>& tabs,
                    const juce::StringArray& labels, int selectedIndex, bool focused, TextStyle style)
{
    if (tabs.empty())
        return;
    const auto& part = h.partsOf ("window/tab").tab;
    const auto& back = h.material (part.back, "window/tab");
    const auto under = shownOver (panelMaterial (h), Backdrop::behind (on, tabs.front().toFloat().getCentre(), h));
    for (int i = 0; i < (int) tabs.size(); ++i)
    {
        const auto area = tabs[(size_t) i].toFloat();
        if (i != selectedIndex)
            g.setColour (textOn (h.roles.textMuted, under));
        else
        {
            PaintContext ctx { h, &on };
            if (! part.outline)
                ctx.outline = juce::Colours::transparentBlack;
            paintMaterial (g, area, back, ctx);
            if (focused && part.focus > 0.0f)
            {
                g.setColour (h.roles.accent);
                g.fillRoundedRectangle (area.withTop (area.getBottom() - part.focus).reduced (std::max ((float) h.space.m, materialRadius (back, area)), 0.0f), part.focus / 2);
            }
            g.setColour (textColour (h, back, h.roles.textPrimary));
        }
        ThemeText::draw (g, fonts, style, labels[i], area, juce::Justification::centred);
    }
}

void Panel::paintTabs (juce::Graphics& g, const std::vector<juce::Rectangle<int>>& tabs) const
{
    paintTabStrip (g, ThemeLookAndFeel::theme (*this), headerTheme(), *this, tabs, header.tabs, header.selected, header.focused, TextStyle::button);
}

const char* Panel::elementAt (juce::Point<int> p) const
{
    return tabAt (p) >= 0 ? "window/tab" : nullptr;
}

int Panel::tabAt (juce::Point<int> p) const
{
    const auto tabs = tabAreas();
    for (size_t i = 0; i < tabs.size(); ++i)
        if (tabs[i].contains (p))
            return (int) i;
    return -1;
}

int Panel::heightFor (int contentHeight) const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    return contentHeight + 2 * insets() + (title.isEmpty() ? 0 : headerTheme().size.row + t.space.xs);
}

int Panel::widthFor (int contentWidth) const
{
    return contentWidth + 2 * insets() + (hasGrip() ? ThemeLookAndFeel::theme (*this).space.m : 0);
}

juce::Point<int> Panel::minimumSize() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto* own = dynamic_cast<const MinimumContent*> (&content);
    const auto least = own != nullptr ? own->minimumContent() : juce::Point<int> (t.size.field, 2 * t.size.row);
    return { widthFor (least.x), heightFor (least.y) };
}

int Panel::collapsedDepth() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    return 2 * insets() + (title.isEmpty() ? t.space.m : headerTheme().size.row);
}

const PanelPostEffect& Panel::postEffect() const
{
    return ThemeLookAndFeel::window().forZone (zone).getPanelEffect();
}

bool Panel::isGlass() const
{
    return ThemeLookAndFeel::theme (*this).material (MaterialRole::panel).fill.kind == Fill::Kind::glass;
}

void Panel::paint (juce::Graphics& g)
{
    if (const auto layers = picture->surfaceToPaint())
        paintSurface (g, *layers);
    paintOnSurface (g);
}

void Panel::paintSurface (juce::Graphics& g, SurfaceLayers layers)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto bounds = getLocalBounds().toFloat();
    paintPanel (g, *this, t, bounds, floating, layers);
    if (layers == SurfaceLayers::glass)
        return;
    for (auto side : dividers)
        paintDivider (g, *this, t, bounds, side);
}

void Panel::paintOnSurface (juce::Graphics& g)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto bounds = getLocalBounds().toFloat();
    paintHeldShadows (g, *this, bounds, materialRadius (panelMaterial (t, floating), bounds));

    if (const auto grip = gripArea(); ! grip.isEmpty())
    {
        paintGrip (g, t, grip.toFloat(), header.focused ? t.roles.accent : t.roles.textFaint);
    }

    const auto area = headerArea();
    if (area.isEmpty())
        return;

    // Title, or the group's tabs; sideways when collapsed in a row.
    const auto& h = headerTheme();
    if (header.sideways)
    {
        g.setColour (t.roles.textPrimary);
        auto text = area.withTrimmedTop (h.size.row + t.space.xs);
        juce::Graphics::ScopedSaveState state (g);
        g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, (float) text.getCentreX(), (float) text.getCentreY()));
        const auto turned = text.toFloat().withSizeKeepingCentre ((float) text.getHeight(), (float) text.getWidth());
        ThemeText::draw (g, h, TextStyle::title, header.tabs.isEmpty() ? title : header.tabs[header.selected], turned, juce::Justification::centredRight);
    }
    else if (const auto tabs = tabAreas(); ! tabs.empty())
    {
        paintTabs (g, tabs);
    }
    else
    {
        g.setColour (t.roles.textPrimary);
        const auto words = area.withTrimmedLeft (wordInset (t, panelMaterial (t, floating)) - insets());
        ThemeText::draw (g, h, TextStyle::title, title, words.toFloat(), juce::Justification::centredLeft);
        if (header.focused)   // the focus line, under the title only
        {
            const auto width = (float) ThemeText::fitWidth (h, TextStyle::title, title);
            g.setColour (t.roles.accent);
            g.fillRect (juce::Rectangle<float> ((float) words.getX(), (float) area.getBottom() - h.partsOf ("window/tab").tab.focus,
                                                width, h.partsOf ("window/tab").tab.focus));
        }
    }

    // The controls, as lines (DRAFT icons until the icon system exists).
    for (auto c : { Listener::Control::pin, Listener::Control::properties, Listener::Control::collapse, Listener::Control::menu, Listener::Control::close })
    {
        const auto box = controlArea (c).toFloat();
        if (box.isEmpty())
            continue;
        g.setColour (hovered == c ? t.roles.textPrimary : t.roles.textMuted);
        const auto r = box.withSizeKeepingCentre (box.getHeight() * 0.36f, box.getHeight() * 0.36f);
        juce::Path p;
        if (c == Listener::Control::pin)   // a pushpin: its head and point, the accent while on (DRAFT)
        {
            const auto* own = dynamic_cast<const PanelMenu*> (&content);
            const auto lit = own != nullptr && own->heldOn().value_or (false);
            g.setColour (lit ? t.roles.accent : hovered == c ? t.roles.textPrimary : t.roles.textMuted);
            const auto head = r.expanded (r.getWidth() * 0.15f).withTrimmedBottom (r.getHeight() * 0.65f).reduced (r.getWidth() * 0.1f, 0.0f);
            g.fillRect (head);
            g.fillRect (juce::Rectangle<float> (r.getCentreX() - (float) std::max (1, t.line), head.getBottom(), 2.0f * (float) std::max (1, t.line),
                                                r.getHeight() * 0.8f));
            g.fillRect (juce::Rectangle<float> (head.getX() - r.getWidth() * 0.15f, head.getBottom(), head.getWidth() + r.getWidth() * 0.3f,
                                                (float) std::max (1, t.line) * 1.5f));
        }
        else if (c == Listener::Control::properties)   // a panel with its right-hand column filled; the accent while Properties shows
        {
            const auto* own = dynamic_cast<const PanelMenu*> (&content);
            const auto lit = own != nullptr && own->propertiesShown();
            const auto stroke = (float) std::max (1, t.line);
            g.setColour (lit ? t.roles.accent : hovered == c ? t.roles.textPrimary : t.roles.textMuted);
            g.drawRect (r.expanded (r.getWidth() * 0.2f), stroke);
            g.fillRect (r.expanded (r.getWidth() * 0.2f).withTrimmedLeft (r.getWidth() * 0.8f));
        }
        else if (c == Listener::Control::collapse)
        {
            if (header.collapsed)   // points the way it opens
                p.addTriangle (r.getX() + r.getWidth() * 0.25f, r.getY(), r.getRight() - r.getWidth() * 0.15f, r.getCentreY(), r.getX() + r.getWidth() * 0.25f, r.getBottom());
            else
                p.addTriangle (r.getX(), r.getY() + r.getHeight() * 0.25f, r.getRight(), r.getY() + r.getHeight() * 0.25f, r.getCentreX(), r.getBottom() - r.getHeight() * 0.15f);
            g.fillPath (p);
        }
        else if (c == Listener::Control::menu)
        {
            const auto d = r.getWidth() / 4.0f;
            for (int i = 0; i < 3; ++i)
                g.fillEllipse (r.getX() + (float) i * (r.getWidth() - d) / 2.0f, r.getCentreY() - d / 2, d, d);
        }
        else
        {
            p.startNewSubPath (r.getTopLeft());
            p.lineTo (r.getBottomRight());
            p.startNewSubPath (r.getTopRight());
            p.lineTo (r.getBottomLeft());
            g.strokePath (p, juce::PathStrokeType ((float) std::max (1, t.line) * 1.5f));
        }
    }
}

void Panel::resized()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    content.setVisible (! header.collapsed);
    auto area = getLocalBounds().reduced (insets());
    if (title.isNotEmpty())
        area.removeFromTop (t.size.row + t.space.xs);
    if (hasGrip())
        area.removeFromLeft (t.space.m);
    if (auto* beside = dynamic_cast<PropertiesBeside*> (&content))
        area = beside->layOutProperties (*this, area, header.collapsed);
    content.setBounds (area);
}

void Panel::mouseDown (const juce::MouseEvent& e)
{
    pressedTab = tabAt (e.getPosition());
    dragging = false;
}

void Panel::mouseDrag (const juce::MouseEvent& e)
{
    if (listener == nullptr || controlAt (e.getMouseDownPosition()))
        return;
    // DRAFT: a drag starts past space.s (6 px in Graphite), so a click never moves anything.
    if (! dragging && e.getDistanceFromDragStart() < ThemeLookAndFeel::theme (*this).space.s)
        return;
    dragging = true;
    listener->headerDragged (*this, header.tabs.size() > 1 ? pressedTab : -1, e);
}

void Panel::mouseUp (const juce::MouseEvent& e)
{
    if (listener == nullptr)
        return;
    if (std::exchange (dragging, false))
        return listener->headerReleased (*this, e);
    if (e.mouseWasDraggedSinceMouseDown() || e.getNumberOfClicks() > 1)
        return;
    if (const auto c = controlAt (e.getPosition()))
        return listener->headerControl (*this, *c);
    if (const auto tab = tabAt (e.getPosition()); tab >= 0)
        return listener->tabClicked (*this, tab);
    if (header.collapsed)   // a click anywhere on a collapsed panel opens it
        listener->headerControl (*this, Listener::Control::collapse);
}

void Panel::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (listener != nullptr && ! controlAt (e.getPosition()) && (headerArea().contains (e.getPosition()) || gripArea().contains (e.getPosition())))
        listener->headerDoubleClicked (*this);
}

void Panel::mouseMove (const juce::MouseEvent& e)
{
    if (const auto c = controlAt (e.getPosition()); c != hovered)
    {
        hovered = c;
        repaint (headerArea());
    }
}

void Panel::mouseExit (const juce::MouseEvent&)
{
    if (std::exchange (hovered, std::nullopt).has_value())
        repaint (headerArea());
}

std::vector<bool> whatFits (const std::vector<std::pair<int, int>>& items, int available, int gap, int more)
{
    std::vector<bool> stays (items.size(), true);
    auto used = -gap;
    for (const auto& [width, leaves] : items)
        used += width + gap;
    if (used <= available)
        return stays;
    for (used += gap + more; used > available;)
    {
        auto next = items.size();
        for (size_t i = 0; i < items.size(); ++i)
            if (stays[i] && items[i].second > 0 && (next == items.size() || items[i].second < items[next].second))
                next = i;
        if (next == items.size())
            break;   // only those that never leave
        stays[next] = false;
        used -= items[next].first + gap;
    }
    return stays;
}

std::vector<int> balancedRows (const std::vector<int>& widths, int available, int gap)
{
    const auto n = (int) widths.size();
    if (n == 0)
        return {};

    // The fewest rows greedy wrapping needs.
    int rows = 1;
    for (int i = 0, x = 0; i < n; ++i)
    {
        const auto w = widths[(size_t) i];
        if (x > 0 && x + gap + w > available)
        {
            ++rows;
            x = 0;
        }
        x += (x > 0 ? gap : 0) + w;
    }

    // As many items in each row as evenly as that many rows allow (earlier rows take the extra one), falling back to
    // one more row while a row is too wide.
    for (;; ++rows)
    {
        std::vector<int> counts;
        bool fits = true;
        for (int r = 0, i = 0; r < rows; ++r)
        {
            const auto count = n / rows + (r < n % rows ? 1 : 0);
            int width = 0;
            for (int k = 0; k < count; ++k)
                width += widths[(size_t) (i + k)] + (k > 0 ? gap : 0);
            fits = fits && (width <= available || count == 1);
            counts.push_back (count);
            i += count;
        }
        if (fits || rows >= n)
            return counts;
    }
}
} // namespace wwd
