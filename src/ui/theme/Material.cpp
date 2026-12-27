#include "Material.h"
#include "RenderCaches.h"
#include "ThemeLookAndFeel.h"

namespace wwd
{
namespace
{
const juce::Identifier surfaceProperty { "wwdSurface" };   // paints a material across its bounds: a host; its inset
const juce::Identifier radiusProperty { "wwdRadius" }, outlineProperty { "wwdOutline" };   // that surface's own
const juce::Identifier cutsProperty { "wwdCuts" };         // cuts what it holds off at its edges (cutsItsContent)

juce::Colour lift (juce::Colour c, juce::Colour towards, float t)
{
    return c.interpolatedWith (towards.withAlpha (c.getFloatAlpha()), t);
}

/** A decal in a 16-unit box whose corner is at the origin; `stroked` kinds are lines, the rest are filled. */
juce::Path decalShape (const Material::Decals& d, bool& stroked)
{
    juce::Path p;
    stroked = false;
    const auto& k = d.kind;
    if (k == "brackets")      { p.startNewSubPath (0, 12); p.lineTo (0, 0); p.lineTo (12, 0); stroked = true; }
    else if (k == "crosses")  { p.startNewSubPath (1, 5); p.lineTo (9, 5); p.startNewSubPath (5, 1); p.lineTo (5, 9); stroked = true; }
    else if (k == "ticks")    { p.startNewSubPath (0, 8); p.lineTo (8, 0); stroked = true; }
    else if (k == "screws")
    {
        p.addEllipse (1, 1, 14, 14);
        p.startNewSubPath (4, 8);
        p.lineTo (12, 8);
        stroked = true;
    }
    else if (k == "dots")     p.addEllipse (2, 2, 5, 5);
    else if (k == "squares")  p.addRectangle (2, 2, 5, 5);
    else if (k == "diamonds") p.addPolygon ({ 5, 5 }, 4, 4, 0);
    else if (k == "notches")  p.addTriangle (0, 0, 7, 0, 0, 7);
    else if (k == "path")     p = d.path;
    return p;
}

void paintDecals (juce::Graphics& g, juce::Rectangle<float> r, const Material::Decals& d, juce::Colour colour)
{
    bool stroked = false;
    const auto shape = decalShape (d, stroked);
    if (shape.isEmpty())
        return;
    const auto s = d.size / 16.0f;
    const auto i = d.inset;
    const std::pair<juce::Point<float>, juce::Point<float>> corners[] {
        { { r.getX() + i, r.getY() + i }, { s, s } },
        { { r.getRight() - i, r.getY() + i }, { -s, s } },
        { { r.getX() + i, r.getBottom() - i }, { s, -s } },
        { { r.getRight() - i, r.getBottom() - i }, { -s, -s } },
    };
    g.setColour (colour);
    for (const auto& [at, scale] : corners)
    {
        auto p = shape;
        p.applyTransform (juce::AffineTransform::scale (scale.x, scale.y).translated (at));
        if (stroked)
            g.strokePath (p, juce::PathStrokeType (d.width, juce::PathStrokeType::mitered, juce::PathStrokeType::square));
        else
            g.fillPath (p);
    }
}

/** A round control drawn as a stepped circle on 8 × 8 vector cells. Cells facing the light take the inner shading's
    (else the shadow's, else the edge's) light colour, those facing away its dark one. */
void paintPixelShape (juce::Graphics& g, const PixelGrid& grid, juce::Rectangle<float> r, juce::Colour fill,
                      const Material& m, float lightAngle, juce::Colour backdrop)
{
    const auto d = std::min (r.getWidth(), r.getHeight());
    const auto box = juce::Rectangle<float> (d, d).withCentre (r.getCentre());
    const auto cell = d / 8.0f;
    const auto inside = [] (int cx, int cy)
    {
        const auto dx = (float) cx + 0.5f - 4.0f, dy = (float) cy + 0.5f - 4.0f;
        return cx >= 0 && cy >= 0 && cx < 8 && cy < 8 && dx * dx + dy * dy <= 16.5f;
    };
    const auto rad = juce::degreesToRadians (lightAngle);
    const int lx = juce::roundToInt (std::sin (rad)), ly = juce::roundToInt (-std::cos (rad));
    // A drop shadow has no light and dark of its own.
    const auto& depth = m.inner.has_value() ? m.inner
                      : m.shadow.has_value() && m.shadow->kind == Material::Depth::Kind::soft ? m.shadow : std::nullopt;
    std::optional<juce::Colour> lit, shade;
    if (depth.has_value())
    {
        lit = depth->light.at (backdrop);
        shade = depth->dark.at (backdrop);
    }
    else if (m.edge.has_value())
    {
        if (m.edge->top)    lit = m.edge->top->at (backdrop);
        if (m.edge->bottom) shade = m.edge->bottom->at (backdrop);
    }
    for (int cy = 0; cy < 8; ++cy)
        for (int cx = 0; cx < 8; ++cx)
        {
            if (! inside (cx, cy))
                continue;
            auto c = fill;
            if (lit && ! inside (cx + lx, cy + ly))
                c = over (*lit, c).withAlpha (c.getFloatAlpha());
            else if (shade && ! inside (cx - lx, cy - ly))
                c = over (*shade, c).withAlpha (c.getFloatAlpha());
            g.setColour (c);
            g.fillRect (grid.snap ({ box.getX() + (float) cx * cell, box.getY() + (float) cy * cell, cell, cell }));
        }
}

juce::Point<float> towardsLight (float angle)
{
    const auto a = juce::degreesToRadians (angle);
    return { std::sin (a), -std::cos (a) };
}

/** As CSS: the line through the box's centre at `angle`, just long enough that the corners take the end colours. */
std::pair<juce::Point<float>, juce::Point<float>> gradientLine (juce::Rectangle<float> r, float angle)
{
    const auto dir = towardsLight (angle);
    const auto half = (std::abs (r.getWidth() * dir.x) + std::abs (r.getHeight() * dir.y)) / 2;
    return { r.getCentre() - dir * half, r.getCentre() + dir * half };
}

/** A cached blurred mask of the shape (or, `inner`, of the area around it), tinted and moved by `offset`. */
void paintMask (juce::Graphics& g, const PixelGrid& grid, juce::Rectangle<float> r, float radius, float blur, bool inner,
                juce::Point<float> offset, juce::Colour colour)
{
    if (colour.isTransparent())
        return;
    const auto s = grid.scale;
    const auto& m = RenderCaches::mask (juce::roundToInt (r.getWidth() * s), juce::roundToInt (r.getHeight() * s),
                                        radius * s, blur * s, inner, (int) std::ceil (std::max (std::abs (offset.x), std::abs (offset.y)) * s));
    // Whole physical pixels, so the mask is drawn 1:1 and never resampled.
    const auto at = juce::Point<float> (r.getX() + std::round (offset.x * s) / s, r.getY() + std::round (offset.y * s) / s);
    g.setColour (colour);
    g.drawImageTransformed (m.image, juce::AffineTransform::translation ((float) -m.pad.x, (float) -m.pad.y)
                                         .scaled (1.0f / s).translated (at), true);
}

/** What a component that paints a material across its whole bounds needs its parent to paint outside it. */
struct Outside
{
    juce::Component::SafePointer<juce::Component> component;
    std::optional<Material::Depth> shadow;
    std::optional<Material::Glow> glow;
    float radius = 0.0f, lightAngle = 0.0f, opacity = 1.0f;
    juce::Colour backdrop;
    juce::Rectangle<int> area;   // where it was in the window when recorded
    float room = 1000.0f;        // how far out it may reach before something would cut it

    bool same (const Outside& o) const
    {
        return shadow == o.shadow && glow == o.glow && radius == o.radius && opacity == o.opacity && area == o.area && room == o.room
               && lightAngle == o.lightAngle && backdrop == o.backdrop;
    }

    /** How far outside the shape it reaches: a blur is nothing 1.5 times its size out (three box passes). */
    static float reachOf (const Material::Depth& d) { return shadowBlur (d) * 1.5f + d.offset * d.strength; }
    static float reachOf (const Material::Glow& gl) { return glowBlur (gl) * (gl.k > 1.2f ? 2.2f : 1.0f) * 1.5f; }
    static float shadowBlur (const Material::Depth& d) { return d.size * std::min (1.6f, 0.4f + 0.6f * d.strength); }
    static float glowBlur (const Material::Glow& gl)   { return gl.size * std::min (3.0f, 0.5f + gl.k * 0.5f); }
    float reach() const
    {
        return std::min (room, std::max (shadow ? reachOf (*shadow) : 0.0f, glow ? reachOf (*glow) : 0.0f));
    }
    /** What a reach is drawn at, so it has faded to nothing where its room ends. */
    float fit (float wanted) const { return wanted > room ? room / wanted : 1.0f; }
};

std::map<const juce::Component*, Outside>& outsides()
{
    static std::map<const juce::Component*, Outside> map;
    return map;
}

/** Repaints the window around a component's old shadow and glow, and forgets them, when it hides or goes away. */
struct OutsideWatcher final : juce::ComponentListener
{
    static void repaintAround (const Outside& o)
    {
        if (o.component != nullptr)
        {
            // Whoever paints it: the surface round it, else the window.
            auto* window = o.component->getTopLevelComponent();
            auto* host = o.component->getParentComponent();
            while (host != nullptr && host != window && ! host->getProperties().contains (surfaceProperty))
                host = host->getParentComponent();
            if (host != nullptr)
                host->repaint (host->getLocalArea (window, o.area.expanded (juce::roundToInt (std::ceil (o.reach())))));
        }
    }
    void forget (juce::Component& c)
    {
        if (const auto found = outsides().find (&c); found != outsides().end())
        {
            repaintAround (found->second);
            outsides().erase (found);
        }
        c.removeComponentListener (this);
    }
    void componentVisibilityChanged (juce::Component& c) override { if (! c.isShowing()) forget (c); }
    void componentBeingDeleted (juce::Component& c) override      { forget (c); }
};

OutsideWatcher& watcher()
{
    static OutsideWatcher w;
    return w;
}

/** Whether what's in `c` is cut off at its edges: a scrolling view, or one that says so (cutsItsContent). */
bool cuts (const juce::Component& c)
{
    return dynamic_cast<const juce::Viewport*> (&c) != nullptr || c.getProperties().contains (cutsProperty);
}

/** How far a shadow round `c` may reach (graphics.md "Containers", 6): its holder's inset, or between a window's panels
    twice the gap; and never past the edge of what scrolls it. */
float roomRound (const juce::Component& c)
{
    auto room = 1000.0f;
    for (const auto* p = c.getParentComponent(); p != nullptr; p = p->getParentComponent())
    {
        const auto at = p->getLocalArea (&c, c.getLocalBounds());
        const auto* holder = p->getParentComponent();
        const auto scrolled = holder != nullptr && dynamic_cast<const juce::Viewport*> (holder->getParentComponent()) != nullptr;
        if (scrolled || p->getProperties().contains (cutsProperty))
            room = std::min (room, (float) std::max (0, std::min (at.getX(), p->getWidth() - at.getRight())));
        if (scrolled)
            room = std::min (room, (float) std::max (0, std::min (at.getY(), p->getHeight() - at.getBottom())));
        if (const auto* inset = p->getProperties().getVarPointer (surfaceProperty))
            return std::min (room, (float) (double) *inset);
    }
    return std::min (room, 2.0f * (float) ThemeLookAndFeel::window().getTheme().gap);
}

/** The same for something `c` paints in itself: `c`'s own inset where it's a surface. */
float roomIn (const juce::Component& c)
{
    const auto* inset = c.getProperties().getVarPointer (surfaceProperty);
    return inset != nullptr ? (float) (double) *inset : roomRound (c);
}

/** Keeps what `c` needs painted outside it; when that changes (or it moves), the window repaints around the old and
    the new, so the host catches up a frame later. */
void recordOutside (const juce::Component& c, Outside o)
{
    auto& map = outsides();
    const auto found = map.find (&c);
    auto* window = c.getTopLevelComponent();
    o.area = window->getLocalArea (&c, c.getLocalBounds());
    o.room = roomRound (c);
    if (found == map.end() && ! o.shadow.has_value() && ! o.glow.has_value())
        return;
    if (found != map.end() && found->second.same (o))
        return;

    auto& mutableC = const_cast<juce::Component&> (c);
    if (found != map.end())
        OutsideWatcher::repaintAround (found->second);
    if (! o.shadow.has_value() && ! o.glow.has_value())
    {
        map.erase (&c);
        mutableC.removeComponentListener (&watcher());
        return;
    }
    o.component = &mutableC;
    map[&c] = o;
    mutableC.addComponentListener (&watcher());
    OutsideWatcher::repaintAround (o);
}

/** An Outside round `r`, drawn afresh. */
void drawOutside (juce::Graphics& g, const PixelGrid& grid, juce::Rectangle<float> r, const Outside& o)
{
    juce::Path outside;
    outside.addRectangle (r.expanded (o.reach() + 4));
    outside.addRoundedRectangle (r, o.radius);
    outside.setUsingNonZeroWinding (false);
    g.reduceClipRegion (outside);

    const auto u = towardsLight (o.lightAngle);
    const auto colour = [&] (const ThemeColour& c, float k) { return c.at (o.backdrop).withMultipliedAlpha (k * o.opacity); };
    if (o.shadow && o.shadow->strength > 0.0f)
    {
        const auto& d = *o.shadow;
        const auto k = d.strength;
        const auto fit = o.fit (Outside::reachOf (d));
        const auto blur = Outside::shadowBlur (d) * fit;
        const auto off = d.offset * k * fit;
        if (d.kind == Material::Depth::Kind::drop)
            paintMask (g, grid, r, o.radius, blur, false, -u * off, colour (d.colour, std::min (1.5f, k)));
        else if (d.kind == Material::Depth::Kind::soft)
        {
            paintMask (g, grid, r, o.radius, blur, false, u * off, colour (d.light, std::min (1.3f, k)));
            paintMask (g, grid, r, o.radius, blur, false, -u * off, colour (d.dark, std::min (1.5f, k)));
        }
    }
    if (o.glow && o.glow->strength > 0.0f && o.glow->k > 0.0f)
    {
        const auto& gl = *o.glow;
        const auto size = Outside::glowBlur (gl) * o.fit (Outside::reachOf (gl));
        const auto a = std::min (1.0f, gl.strength * gl.k);
        paintMask (g, grid, r, o.radius, size * 0.3f, false, {}, colour (gl.colour, a));
        paintMask (g, grid, r, o.radius, size, false, {}, colour (gl.colour, a * 0.75f));
        if (gl.k > 1.2f)
            paintMask (g, grid, r, o.radius, size * 2.2f, false, {}, colour (gl.colour, a * 0.5f));
    }
}

/** 1. Outer shadow (drop, soft) and glow, outside the shape only: a cached picture of them round a small box, its sides
    stretched to this one's (graphics.md "Cost"). */
void paintOutside (juce::Graphics& g, const PixelGrid& grid, juce::Rectangle<float> r, const Outside& o)
{
    if (o.room < 1.0f || r.isEmpty() || (! o.shadow.has_value() && ! o.glow.has_value()))
        return;
    const auto s = grid.scale;
    const auto w = juce::roundToInt (r.getWidth() * s), h = juce::roundToInt (r.getHeight() * s);
    const auto reach = (int) std::ceil (o.reach() * s) + 2;
    // As much of each side as the corners change: past it, every row (or column) of a side is the same.
    const auto corner = (int) std::ceil (o.radius * s) + 2 * reach;
    RenderCaches::KeyHash key;
    for (const auto v : { s, o.radius, o.lightAngle, o.opacity, o.room })
        key.add (v);
    const auto addColour = [&] (const ThemeColour& c) { key.add (c.at (o.backdrop).getARGB()); };
    if (o.shadow)
    {
        key.add ((juce::uint32) o.shadow->kind);
        for (const auto v : { o.shadow->size, o.shadow->offset, o.shadow->strength })
            key.add (v);
        for (const auto* c : { &o.shadow->colour, &o.shadow->light, &o.shadow->dark })
            addColour (*c);
    }
    key.add (0x51deu);
    if (o.glow)
    {
        for (const auto v : { o.glow->size, o.glow->strength, o.glow->k })
            key.add (v);
        addColour (o.glow->colour);
    }
    RenderCaches::paintFrame (g, { juce::roundToInt ((r.getX() + grid.origin.x) * s), juce::roundToInt ((r.getY() + grid.origin.y) * s), w, h },
                              juce::AffineTransform::scale (1.0f / s).translated (-grid.origin), key.hash, corner, reach, true, [&] (juce::Graphics& to, juce::Rectangle<int> box)
    {
        const PixelGrid own (to, nullptr);
        drawOutside (to, own, box.toFloat() / s, o);
    });
}
} // namespace

PixelGrid::PixelGrid (juce::Graphics& g, const juce::Component* c)
    : scale (g.getInternalContext().getPhysicalPixelScaleFactor()),
      origin (c != nullptr ? c->getTopLevelComponent()->getLocalPoint (c, juce::Point<float>()) : juce::Point<float>())
{
}

juce::Rectangle<float> PixelGrid::snap (juce::Rectangle<float> r) const
{
    return juce::Rectangle<float>::leftTopRightBottom (x (r.getX()), y (r.getY()), x (r.getRight()), y (r.getBottom()));
}

juce::Rectangle<float> PixelGrid::snapInside (juce::Rectangle<float> r) const
{
    const auto in = [this] (float v, float o, bool up) { return (up ? std::ceil ((v + o) * scale - 0.01f) : std::floor ((v + o) * scale + 0.01f)) / scale - o; };
    return juce::Rectangle<float>::leftTopRightBottom (in (r.getX(), origin.x, true), in (r.getY(), origin.y, true),
                                                      in (r.getRight(), origin.x, false), in (r.getBottom(), origin.y, false));
}

float materialRadius (const Material& m, juce::Rectangle<float> box, std::optional<float> radius)
{
    const auto shortSide = std::min (box.getWidth(), box.getHeight());
    const auto r = radius.has_value() ? *radius : m.fullyRound ? (shortSide <= 48.0f ? shortSide / 2 : 16.0f) : m.radius;
    return std::max (0.0f, std::min (r, shortSide / 2));
}

float nest (float holderRadius, float inset)
{
    return holderRadius <= 0.0f ? 0.0f : std::max (3.0f, holderRadius - inset);
}

int containerInset (const Theme& t, const Material& m)
{
    const auto stroke = m.stroke.has_value() ? m.stroke->width : 0.0f;
    const auto radius = m.fullyRound ? 40.0f : m.radius;
    auto inset = std::max ({ (float) t.space.m, 0.29f * std::min (radius, 40.0f) + stroke, m.padding });
    if (m.inner.has_value())
        inset = std::max (inset, m.inner->size);
    if (m.decals.has_value())
        inset = std::max (inset, m.decals->size + m.decals->inset);
    return (int) std::ceil (inset);
}

bool touchesCorner (juce::Rectangle<float> area, juce::Rectangle<float> shape, float radius)
{
    for (const auto x : { shape.getX(), shape.getRight() - radius })
        for (const auto y : { shape.getY(), shape.getBottom() - radius })
            if (area.intersects (juce::Rectangle<float> (x, y, radius, radius)))
                return true;
    return false;
}

std::optional<Surround> surfaceRound (const juce::Component& c)
{
    for (const auto* p = c.getParentComponent(); p != nullptr; p = p->getParentComponent())
        if (const auto& about = p->getProperties(); about.contains (surfaceProperty))
            return Surround { c.getLocalArea (p, p->getLocalBounds()).toFloat(), (float) about[radiusProperty], (float) about[outlineProperty] };
    return {};
}

void cutsItsContent (juce::Component& c) { c.getProperties().set (cutsProperty, true); }

void clipToShape (juce::Graphics& g, juce::Rectangle<float> shape, float radius)
{
    juce::Path p;
    p.addRoundedRectangle (shape, radius);
    g.reduceClipRegion (p);
}

juce::Colour textColour (const Theme& t, const Material& m, juce::Colour fallback)
{
    if (m.text.has_value())
        return lineColour (*m.text, m.fill.main());
    const auto panel = shownOver (t.material (MaterialRole::panel), t.background.base.withAlpha (1.0f));
    const auto seen = shownOver (m, panel);
    // The theme's plain text turns black or white where it must; a colour that says something (record red) keeps its hue.
    return fallback == t.roles.textPrimary ? textOn (fallback, seen) : standOut (fallback, seen, 3.0);
}

void paintMaterial (juce::Graphics& g, juce::Rectangle<float> area, const Material& m, const PaintContext& ctx,
                    std::optional<float> radiusIn)
{
    const auto& t = ctx.theme;
    const PixelGrid grid (g, ctx.component);
    const auto r = grid.snap (area);
    if (r.isEmpty())
        return;

    auto radius = materialRadius (m, r, radiusIn);
    // A pixel material draws anything round (a knob cap) as a stepped circle, whatever its own corner radius.
    const bool pixelCircle = m.pixel && std::abs (r.getWidth() - r.getHeight()) < 1.0f && radius >= r.getWidth() / 2 - 0.5f;

    // The scene: the background under the shape, and where the light comes from (a light point wins).
    auto* scene = Backdrop::of (ctx.component);
    const auto backdrop = ctx.component != nullptr ? Backdrop::behind (*ctx.component, r.getCentre(), t) : t.background.base;   // a menu or a tooltip has none
    const auto lightAngle = scene != nullptr ? scene->lightAngle().value_or (t.lightAngle) : t.lightAngle;
    const auto u = towardsLight (lightAngle);

    const auto colourOf = [&] (const ThemeColour& c)
    {
        auto out = c.at (backdrop);
        if (ctx.hover)
            out = lift (out, t.roles.textPrimary, 0.025f);
        return out.withMultipliedAlpha (m.opacity);
    };

    // 1. Outside the shape: a component painting across its whole bounds hands this to its parent (JUCE clips it to
    //    its bounds); anything smaller paints it here.
    Outside outside { nullptr, m.shadow, m.glow, radius, lightAngle, m.opacity, backdrop };
    const bool wholeComponent = ctx.component != nullptr && r.contains (ctx.component->getLocalBounds().toFloat().reduced (0.5f));
    if (wholeComponent)
    {
        // Marked for good: a component's own surface is what it is, whatever state it paints.
        auto& properties = const_cast<juce::Component*> (ctx.component)->getProperties();
        properties.set (surfaceProperty, containerInset (t, m));
        properties.set (radiusProperty, radius);
        properties.set (outlineProperty, m.stroke.has_value() ? grid.line (m.stroke->width * (float) t.line) : 0.0f);
        recordOutside (*ctx.component, outside);
    }
    else if (m.shadow.has_value() || m.glow.has_value())
    {
        // Drawn here, so the component's own edges are what would cut it.
        if (ctx.component != nullptr)
        {
            const auto all = ctx.component->getLocalBounds().toFloat();
            outside.room = std::max (0.0f, std::min ({ r.getX(), r.getY(), all.getRight() - r.getRight(), all.getBottom() - r.getBottom(), roomIn (*ctx.component) }));
        }
        paintOutside (g, grid, r, outside);
    }

    if (pixelCircle)
    {
        const auto fill = ctx.fill ? colourOf (*ctx.fill)
                        : m.fill.kind == Fill::Kind::mesh  ? colourOf (m.fill.base)
                        : m.fill.kind == Fill::Kind::glass ? colourOf (m.glass.tint)
                        : m.fill.colours.empty()           ? juce::Colours::transparentBlack
                                                           : colourOf (m.fill.colours.front());
        paintPixelShape (g, grid, r, fill, m, lightAngle, backdrop);
        return;
    }

    juce::Path shape;
    shape.addRoundedRectangle (r, radius);

    // Only what lies on the window itself is glass; a surface inside another shows its tint over that one.
    const auto nested = ctx.component != nullptr && (surfaceRound (*ctx.component) || (! wholeComponent && ctx.component->getProperties().contains (surfaceProperty)));
    const auto seesThrough = m.fill.kind == Fill::Kind::glass && ! nested;

    // 2.–8. The surface itself, inside its shape: one cached image, over what glass shows through it, unless it
    // depends on where it sits (grain, one noise pixel per physical pixel of the window). In a panel's picture grain
    // stays where it is, and each piece of the picture drawn again paints the surface under it: cached there too.
    const auto& f = m.fill;
    const auto surface = [&] (juce::Graphics& out)
    {
        // 2. Fill.
        if (ctx.fill.has_value())
        {
            out.setColour (colourOf (*ctx.fill));
            out.fillPath (shape);
        }
        else if (f.kind == Fill::Kind::solid)
        {
            out.setColour (colourOf (f.colours.front()));
            out.fillPath (shape);
        }
        else if (f.kind == Fill::Kind::glass)
        {
            out.setColour (colourOf (m.glass.tint));
            out.fillPath (shape);
        }
        else if (f.kind == Fill::Kind::linear || f.kind == Fill::Kind::radial)
        {
            juce::ColourGradient gradient;
            if (f.kind == Fill::Kind::linear)
            {
                const auto [from, to] = gradientLine (r, f.angle);
                gradient = juce::ColourGradient (colourOf (f.colours.front()), from, colourOf (f.colours.back()), to, false);
            }
            else
            {
                const juce::Point<float> at (r.getX() + f.at.x * r.getWidth(), r.getY() + f.at.y * r.getHeight());
                const auto reach = std::max ({ at.getDistanceFrom (r.getTopLeft()), at.getDistanceFrom (r.getTopRight()),
                                               at.getDistanceFrom (r.getBottomLeft()), at.getDistanceFrom (r.getBottomRight()) });
                gradient = juce::ColourGradient (colourOf (f.colours.front()), at, colourOf (f.colours.back()), at.translated (reach, 0), true);
            }
            for (size_t i = 1; i + 1 < f.colours.size(); ++i)
                gradient.addColour ((double) i / (double) (f.colours.size() - 1), colourOf (f.colours[i]));
            out.setGradientFill (gradient);
            out.fillPath (shape);
        }
        else if (f.kind == Fill::Kind::mesh)
        {
            out.setColour (colourOf (f.base));
            out.fillPath (shape);
            const auto longer = std::max (r.getWidth(), r.getHeight());
            for (const auto& blob : f.mesh)
            {
                const auto colour = colourOf (blob.colour);
                const juce::Point<float> at (r.getX() + blob.x * r.getWidth(), r.getY() + blob.y * r.getHeight());
                out.setGradientFill (juce::ColourGradient (colour.withMultipliedAlpha (blob.a), at, colour.withAlpha (0.0f),
                                                         at.translated (std::max (1.0f, blob.r * longer), 0), true));
                out.fillPath (shape);
            }
        }

        // 3. Reflection: a sheen from the light side.
        if (const auto reflection = m.reflection > 0.0f ? m.reflection : f.kind == Fill::Kind::glass ? m.glass.reflection : 0.0f; reflection > 0.0f)
        {
            const auto [from, to] = gradientLine (r, lightAngle + 180.0f);
            // White: the sheen is light itself, not a theme colour (as in the prototype).
            juce::ColourGradient sheen (juce::Colours::white.withAlpha (0.3f * reflection), from, juce::Colours::white.withAlpha (0.0f), to, false);
            sheen.addColour (0.38, juce::Colours::white.withAlpha (0.07f * reflection));
            sheen.addColour (0.52, juce::Colours::white.withAlpha (0.0f));
            out.setGradientFill (sheen);
            out.fillPath (shape);
        }

        // 4. Grain: noise over the fill, one noise pixel per physical pixel.
        if (m.grain > 0.0f)
        {
            juce::Graphics::ScopedSaveState state (out);
            out.setFillType (juce::FillType (RenderCaches::grain(), juce::AffineTransform::scale (1.0f / grid.scale)));
            out.setOpacity (juce::jlimit (0.0f, 1.0f, m.grain));
            out.fillPath (shape);
        }

        // A focus or highlight outline shows on any material, at `line` width where the material has no stroke.
        const bool stroked = ctx.outline.has_value() ? ! ctx.outline->isTransparent() : m.stroke.has_value();
        const auto sw = stroked ? grid.line ((m.stroke.has_value() ? m.stroke->width : 1.0f) * (float) t.line) : 0.0f;

        // The part of the inner shape (inside the stroke) that moving it by `shift` uncovers: a band along the whole side
        // facing away from `shift`, corners included (the prototype's inset-shadow look). A cached mask, drawn 1:1.
        const auto band = [&] (juce::Point<float> shift, juce::Colour colour)
        {
            const auto s = grid.scale;
            const auto& mask = RenderCaches::band (juce::roundToInt (r.getWidth() * s), juce::roundToInt (r.getHeight() * s),
                                                   radius * s, sw * s, shift * s);
            out.setColour (colour);
            out.drawImageTransformed (mask.image, juce::AffineTransform::scale (1.0f / s).translated (r.getPosition()), true);
        };

        // 5. Inner shading: pressed in (inset), or a hard two-sided bevel.
        if (m.inner.has_value() && m.inner->strength > 0.0f)
        {
            const auto& d = *m.inner;
            const auto k = d.strength;
            if (d.kind == Material::Depth::Kind::inset)
            {
                juce::Graphics::ScopedSaveState state (out);
                out.reduceClipRegion (shape);
                const auto blur = d.size * std::min (1.6f, 0.4f + 0.6f * k);
                const auto off = d.offset * k;
                paintMask (out, grid, r, radius, blur, true, -u * off, d.dark.at (backdrop).withMultipliedAlpha (std::min (1.5f, k) * m.opacity));
                paintMask (out, grid, r, radius, blur, true, u * off, d.light.at (backdrop).withMultipliedAlpha (std::min (1.3f, k) * m.opacity));
            }
            else if (d.kind == Material::Depth::Kind::bevel || d.kind == Material::Depth::Kind::bevelIn)
            {
                const auto w = grid.line (std::max (1.0f, std::round (d.size)));
                const auto sign = [] (float v) { return std::abs (v) < 0.01f ? 0.0f : v > 0 ? 1.0f : -1.0f; };
                const juce::Point<float> side (sign (u.x), sign (u.y) != 0.0f ? sign (u.y) : -1.0f);
                const auto sg = d.kind == Material::Depth::Kind::bevel ? 1.0f : -1.0f;
                band (-side * (sg * w), d.light.at (backdrop).withMultipliedAlpha (std::min (1.0f, k) * m.opacity));
                band (side * (sg * w), d.dark.at (backdrop).withMultipliedAlpha (std::min (1.0f, k) * m.opacity));
            }
        }

        // 6. Edge light: a band on the side facing the light, shade on the far side, just inside the outline.
        if (m.edge.has_value())
        {
            const auto shift = u * grid.line (m.edge->width);
            const auto edgeColour = [&] (const ThemeColour& c)
            {
                const auto colour = c.at (backdrop);
                return colour.withAlpha (juce::jlimit (0.0f, 1.0f, colour.getFloatAlpha() * m.edge->strength));
            };
            if (m.edge->top)
                band (-shift, edgeColour (*m.edge->top));
            if (m.edge->bottom)
                band (shift, edgeColour (*m.edge->bottom));
        }

        // 7. Stroke: a full outline, or brackets at the corners.
        if (stroked)
        {
            out.setColour (ctx.outline.has_value() ? *ctx.outline : m.stroke->colour.at (backdrop));
            // Inside the component's own pixels: at 125 or 150 % its edge can fall mid-pixel, and an outline snapped
            // past it loses a pixel to the clip there (thinner on two sides).
            const auto kept = ctx.component != nullptr ? r.getIntersection (grid.snapInside (ctx.component->getLocalBounds().toFloat())) : r;
            const auto s = kept.reduced (sw / 2);
            if (! m.stroke.has_value() || ! m.stroke->corners)
            {
                out.drawRoundedRectangle (s, radius, sw);
            }
            else
            {
                const auto L = std::min ({ m.stroke->length, s.getWidth() / 2, s.getHeight() / 2 });
                juce::Path p;
                for (auto [corner, dx, dy] : { std::tuple { s.getTopLeft(), 1.0f, 1.0f }, { s.getTopRight(), -1.0f, 1.0f },
                                               { s.getBottomLeft(), 1.0f, -1.0f }, { s.getBottomRight(), -1.0f, -1.0f } })
                {
                    p.startNewSubPath (corner.translated (0, dy * L));
                    p.lineTo (corner);
                    p.lineTo (corner.translated (dx * L, 0));
                }
                out.strokePath (p, juce::PathStrokeType (sw, juce::PathStrokeType::mitered, juce::PathStrokeType::square));
            }
        }

        // 8. Decals, over a corner-bracket stroke.
        if (m.decals.has_value())
            paintDecals (out, r, *m.decals, m.decals->colour.at (backdrop));
    };
    if (seesThrough && ctx.layers != SurfaceLayers::overGlass)
    {
        // Frosted glass: what's under the shape, blurred and saturated (a cached glass level), under the tint. A
        // floating panel sees the docked panels under it (its GlassUnder); anything else the window's background.
        float pixelsPerPx = 1.0f;
        juce::Point<float> topLeft;
        const auto* level = [&]() -> const juce::Image*
        {
            for (auto* p = ctx.component != nullptr ? ctx.component->getParentComponent() : nullptr; p != nullptr; p = p->getParentComponent())
                if (auto* under = dynamic_cast<GlassUnder*> (const_cast<juce::Component*> (p)))
                    if (const auto* image = under->glassUnder (*ctx.component, m.glass.blur, m.glass.saturate, pixelsPerPx, topLeft))
                        return image;
            return scene != nullptr ? scene->glass (m.glass.blur, m.glass.saturate, pixelsPerPx, topLeft) : nullptr;
        }();
        g.setColour (backdrop);
        if (level != nullptr)   // as the fill's brush: cutting it to the shape would cost a layer
        {
            const auto at = ctx.component->getTopLevelComponent()->getLocalPoint (ctx.component, juce::Point<float>());
            g.setFillType (juce::FillType (*level, juce::AffineTransform::scale (1.0f / pixelsPerPx).translated (topLeft - at)));
        }
        g.fillRoundedRectangle (r, radius);
    }
    if (ctx.layers == SurfaceLayers::glass)
        return;
    if (m.grain > 0.0f && ctx.layers != SurfaceLayers::overGlass)
        surface (g);
    else
        RenderCaches::paintSurface (g, r, grid.scale, surface);

    // A surface is a host: its children's shadows and glows go over it, under them.
    if (wholeComponent && ! ctx.bare)
        paintHeldShadows (g, *ctx.component, r, radius);
}

void paintHeldShadows (juce::Graphics& g, const juce::Component& host, juce::Rectangle<float> shape, float radius)
{
    juce::Graphics::ScopedSaveState state (g);
    if (radius > 0.0f && touchesCorner (g.getClipBounds().toFloat(), shape, radius))   // cut to its shape, never to its rectangle
        clipToShape (g, shape, radius);
    paintOutsideLayers (g, host);
}

void paintOutsideLayers (juce::Graphics& g, const juce::Component& host)
{
    if (outsides().empty())
        return;
    const PixelGrid grid (g, &host);
    // Children, and the children of components that paint no surface of their own (a surface paints its own), clipped
    // only to those on the way that cut what they hold: a plain row of buttons must not cut their shadows square.
    const std::function<void (const juce::Component&, juce::Rectangle<int>)> visit = [&] (const juce::Component& parent, juce::Rectangle<int> clip)
    {
        for (auto* child : parent.getChildren())
        {
            const auto bounds = host.getLocalArea (child, child->getLocalBounds());
            if (! child->isVisible() || ! bounds.intersects (clip) || ! child->getBounds().intersects (parent.getLocalBounds()))
                continue;
            if (const auto found = outsides().find (child); found != outsides().end())
            {
                juce::Graphics::ScopedSaveState state (g);
                g.reduceClipRegion (clip);
                paintOutside (g, grid, grid.snap (bounds.toFloat()), found->second);
            }
            if (! child->getProperties().contains (surfaceProperty))
                visit (*child, cuts (*child) ? clip.getIntersection (bounds) : clip);
        }
    };
    visit (host, host.getLocalBounds());
}

juce::Colour shownOver (const Material& m, juce::Colour under)
{
    const auto fill = m.fill.kind == Fill::Kind::glass ? m.glass.tint.approx() : m.fill.main();
    return over (fill.withMultipliedAlpha (m.opacity), under);
}

Material panelMaterial (const Theme& t, bool floating)
{
    auto m = t.material (MaterialRole::panel);
    if (floating)   // parts.float's outline (edge by default): its own stroke is often its divider, dark on dark
        m.stroke = Material::Stroke { std::max (1.0f, m.stroke.has_value() ? m.stroke->width : 0.0f), t.partsOf ("window/float").floating.outline.value_or (t.roles.edge) };
    else if (t.gap == 0)
    {
        m.stroke.reset();   // docked panels are divided by paintDivider, and have no corners
        m.radius = 0.0f;
        m.fullyRound = false;
    }
    return m;
}

void paintPanel (juce::Graphics& g, const juce::Component& c, const Theme& t, juce::Rectangle<float> area, bool floating, SurfaceLayers layers)
{
    PaintContext ctx { t, &c };
    ctx.bare = true;
    ctx.layers = layers;
    paintMaterial (g, area, panelMaterial (t, floating), ctx);
}

namespace
{
std::optional<Material::Depth> floatShadow (const Theme& t)
{
    const auto& f = t.partsOf ("window/float").floating;
    if (f.darkness <= 0.0f)
        return {};
    return Material::Depth { Material::Depth::Kind::drop, f.shadow, f.offset, 1.0f, juce::Colours::black.withAlpha (f.darkness), {}, {} };
}
}

int floatShadowReach (const Theme& t)
{
    return (int) std::ceil (Outside { nullptr, floatShadow (t) }.reach());
}

void paintFloatShadow (juce::Graphics& g, const juce::Component& c, const Theme& t, juce::Rectangle<float> shape)
{
    if (const auto shadow = floatShadow (t))
    {
        const PixelGrid grid (g, &c);
        const auto r = grid.snap (shape);
        paintOutside (g, grid, r, { nullptr, shadow, {}, materialRadius (panelMaterial (t, true), r, {}), t.lightAngle, 1.0f, {} });
    }
}

void paintHeader (juce::Graphics& g, const juce::Component& c, const Theme& t, juce::Rectangle<float> area,
                  const juce::String& element, Side divider)
{
    const auto& part = t.partsOf (element).header;
    auto material = t.material (part.material, element);
    const auto all = c.getLocalBounds().toFloat();
    if (const auto& about = c.getProperties(); about.contains (surfaceProperty) && area != all && (divider == Side::top || divider == Side::bottom))
    {
        // A strip across its own card: from side to side inside the outline, cut to the card's shape. The card has the
        // corners, outline, edge and marks; the strip only tints it, with a line where it ends.
        const auto outline = (float) about[outlineProperty];
        const auto shape = all.reduced (outline);
        Material tint;
        tint.fill = material.fill;
        tint.opacity = material.opacity;
        const auto strip = area.withX (all.getX()).withWidth (all.getWidth()).getIntersection (shape);
        juce::Graphics::ScopedSaveState state (g);
        if (const auto radius = (float) about[radiusProperty] - outline; radius > 0.0f)
            clipToShape (g, shape, radius);
        paintMaterial (g, strip, tint, { t, &c });
        if (material.stroke.has_value())
        {
            const PixelGrid grid (g, &c);
            const auto width = grid.line (material.stroke->width * (float) t.line);
            auto rest = grid.snap (strip);
            g.setColour (material.stroke->colour.at (t.roles.surface).withMultipliedAlpha (material.opacity));
            g.fillRect (divider == Side::top ? rest.removeFromTop (width) : rest.removeFromBottom (width));
        }
        else if (part.divider)
            paintDivider (g, c, t, strip, divider);
        return;
    }
    paintMaterial (g, area, material, { t, &c });
    if (part.divider)
        paintDivider (g, c, t, area, divider);
}

void paintRuler (juce::Graphics& g, const juce::Component& c, const Theme& t, juce::Rectangle<float> area, const juce::String& element)
{
    paintMaterial (g, area, t.material (t.partsOf (element).ruler.material, element), { t, &c });
}

void paintGlow (juce::Graphics& g, juce::Rectangle<float> shape, float radius, juce::Colour colour, float glow)
{
    if (glow <= 0.0f)
        return;
    // One picture for every box that glows alike, whatever its size: a thousand notes share it.
    const PixelGrid grid (g, nullptr);
    const auto s = grid.scale;
    const auto r = (grid.snap (shape) * s).toNearestInt();
    const auto reach = (int) std::ceil (glow * 1.5f * s) + 2;
    RenderCaches::KeyHash key;
    for (const auto v : { s, radius, glow })
        key.add (v);
    key.add (colour.getARGB());
    RenderCaches::paintFrame (g, r, juce::AffineTransform::scale (1.0f / s), key.hash, (int) std::ceil (radius * s) + reach, reach, false, [&] (juce::Graphics& to, juce::Rectangle<int> box)
    {
        paintMask (to, PixelGrid (to, nullptr), box.toFloat() / s, radius, glow, false, {}, colour.withMultipliedAlpha (0.6f));
    });
}

void paintChevron (juce::Graphics& g, const Theme& t, juce::Point<float> c, Chevron direction, std::optional<juce::Colour> colour)
{
    const auto& mark = t.partsOf ("window/icon").icon;
    const auto a = (float) t.space.xs * mark.foldSize;
    juce::Path p;
    if (direction == Chevron::down)
    {
        p.startNewSubPath (c.x - a, c.y - a / 2);
        p.lineTo (c.x, c.y + a / 2);
        p.lineTo (c.x + a, c.y - a / 2);
    }
    else
    {
        p.startNewSubPath (c.x - a / 2, c.y - a);
        p.lineTo (c.x + a / 2, c.y);
        p.lineTo (c.x - a / 2, c.y + a);
    }
    g.setColour (colour.value_or (t.roles.textFaint));
    if (mark.triangles)
    {
        p.closeSubPath();
        return g.fillPath (p);
    }
    g.strokePath (p, juce::PathStrokeType ((float) t.line * mark.weight, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void paintSelection (juce::Graphics& g, const Theme& t, juce::Rectangle<float> area, float radius, const juce::String& element, std::optional<juce::Colour> usual)
{
    const auto& part = t.partsOf (element).selection;
    if (part.width <= 0.0f)
        return;
    const auto colour = part.colour.value_or (usual.value_or (selectionColour (t)));
    const auto box = area.reduced (part.width / 2);
    const auto corner = std::max (0.0f, radius - part.width / 2);
    juce::Path outline;
    outline.addRoundedRectangle (box, corner);
    if (part.glow > 0.0f)   // round the line, on both sides of it: a filled glow would lie over what's selected
    {
        const PixelGrid grid (g, nullptr);
        const auto r = grid.snap (box);
        const auto soft = colour.withMultipliedAlpha (0.6f);
        paintOutside (g, grid, r, { nullptr, {}, Material::Glow { part.glow, 0.6f, 1.0f, colour }, corner, 0.0f, 1.0f, {} });
        juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (outline);
        paintMask (g, grid, r, corner, part.glow, true, {}, soft);
    }
    g.setColour (colour);
    g.strokePath (outline, juce::PathStrokeType (part.width));
}

void paintRowHighlight (juce::Graphics& g, const Theme& t, juce::Rectangle<float> area)
{
    g.setColour (t.roles.surfaceHighlight);
    g.fillRoundedRectangle (area, (float) t.radius.s);
}

void paintDivider (juce::Graphics& g, const juce::Component& c, const Theme& t, juce::Rectangle<float> area, Side side)
{
    if (t.gap > 0)
        return;   // floating panels have their own outline
    const PixelGrid grid (g, &c);
    const auto lw = grid.line ((float) t.line);
    const auto r = grid.snap (area);
    const auto& panel = t.material (MaterialRole::panel);
    g.setColour (panel.stroke.has_value() ? panel.stroke->colour.at (t.roles.surface) : t.roles.divider);
    switch (side)
    {
        case Side::top:    g.fillRect (r.withHeight (lw)); break;
        case Side::bottom: g.fillRect (r.withTop (r.getBottom() - lw)); break;
        case Side::left:   g.fillRect (r.withWidth (lw)); break;
        case Side::right:  g.fillRect (r.withLeft (r.getRight() - lw)); break;
    }
}
} // namespace wwd
