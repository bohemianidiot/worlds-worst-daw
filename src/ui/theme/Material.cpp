#include "Material.h"

namespace wwd
{
namespace
{
const juce::Identifier radiusProperty { "wwdRadius" };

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

/** A round control drawn as a stepped circle on 8 × 8 vector cells; cells facing the light take the edge's light. */
void paintPixelShape (juce::Graphics& g, const PixelGrid& grid, juce::Rectangle<float> r, juce::Colour fill,
                      const Material& m, const PaintContext& ctx, float lightAngle)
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
    const auto backdrop = ctx.theme.roles.surface;
    for (int cy = 0; cy < 8; ++cy)
        for (int cx = 0; cx < 8; ++cx)
        {
            if (! inside (cx, cy))
                continue;
            auto c = fill;
            if (m.edge)
            {
                if (m.edge->top && ! inside (cx + lx, cy + ly))
                    c = over (m.edge->top->at (backdrop), c).withAlpha (c.getFloatAlpha());
                else if (m.edge->bottom && ! inside (cx - lx, cy - ly))
                    c = over (m.edge->bottom->at (backdrop), c).withAlpha (c.getFloatAlpha());
            }
            g.setColour (c);
            g.fillRect (grid.snap ({ box.getX() + (float) cx * cell, box.getY() + (float) cy * cell, cell, cell }));
        }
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

float materialRadius (const Material& m, juce::Rectangle<float> box, std::optional<float> radius)
{
    const auto shortSide = std::min (box.getWidth(), box.getHeight());
    const auto r = radius.has_value() ? *radius : m.fullyRound ? (shortSide <= 48.0f ? shortSide / 2 : 16.0f) : m.radius;
    return std::max (0.0f, std::min (r, shortSide / 2));
}

float concentricRadius (float radius, float containerRadius, float inset)
{
    return std::min (radius, std::max (1.0f, containerRadius - inset));
}

int cornerPadding (float radius)
{
    return juce::roundToInt (std::min (radius, 40.0f) * 0.29f);
}

juce::Colour textColour (const Material& m, juce::Colour fallback)
{
    return m.text.has_value() ? lineColour (*m.text, m.fill.main()) : fallback;
}

void setContainerRadius (juce::Component& c, float radius)
{
    c.getProperties().set (radiusProperty, radius);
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

    // Concentric corners: a box in its container's corner follows the container's curve.
    if (ctx.component != nullptr && radius > 0.0f)
        for (auto* p = ctx.component; p != nullptr; p = p->getParentComponent())
            if (const auto* cr = p->getProperties().getVarPointer (radiusProperty))
            {
                const auto box = p->getLocalArea (ctx.component, r);
                const auto R = (float) (double) *cr;
                const auto dx = std::min (box.getX(), (float) p->getWidth() - box.getRight());
                const auto dy = std::min (box.getY(), (float) p->getHeight() - box.getBottom());
                if (p != ctx.component && dx >= 0 && dy >= 0 && dx < R && dy < R)
                    radius = concentricRadius (radius, R, std::max (dx, dy));
                break;
            }

    const auto backdrop = t.roles.surface;
    const auto colourOf = [&] (const ThemeColour& c)
    {
        auto out = c.at (backdrop);
        if (ctx.hover)
            out = lift (out, t.roles.textPrimary, 0.025f);
        return out.withMultipliedAlpha (m.opacity);
    };

    if (m.pixel && m.fullyRound)
    {
        const auto fill = ctx.fill ? colourOf (*ctx.fill)
                        : m.fill.kind == Fill::Kind::mesh  ? colourOf (m.fill.base)
                        : m.fill.kind == Fill::Kind::glass ? colourOf (m.glass.tint)
                        : m.fill.colours.empty()           ? juce::Colours::transparentBlack
                                                           : colourOf (m.fill.colours.front());
        paintPixelShape (g, grid, r, fill, m, ctx, t.lightAngle);
        return;
    }

    juce::Path shape;
    shape.addRoundedRectangle (r, radius);

    // 1. Fill. (Glass shows its tint until the backdrop exists, 11.6.)
    const auto& f = m.fill;
    if (ctx.fill.has_value())
    {
        g.setColour (colourOf (*ctx.fill));
        g.fillPath (shape);
    }
    else if (f.kind == Fill::Kind::solid)
    {
        g.setColour (colourOf (f.colours.front()));
        g.fillPath (shape);
    }
    else if (f.kind == Fill::Kind::glass)
    {
        g.setColour (colourOf (m.glass.tint));
        g.fillPath (shape);
    }
    else if (f.kind == Fill::Kind::linear || f.kind == Fill::Kind::radial)
    {
        const auto c = r.getCentre();
        juce::ColourGradient gradient;
        if (f.kind == Fill::Kind::linear)
        {
            // As CSS: the line through the centre at `angle`, just long enough that the corners take the end colours.
            const auto a = juce::degreesToRadians (f.angle);
            const juce::Point<float> dir (std::sin (a), -std::cos (a));
            const auto half = (std::abs (r.getWidth() * dir.x) + std::abs (r.getHeight() * dir.y)) / 2;
            gradient = juce::ColourGradient (colourOf (f.colours.front()), c - dir * half, colourOf (f.colours.back()), c + dir * half, false);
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
        g.setGradientFill (gradient);
        g.fillPath (shape);
    }
    else if (f.kind == Fill::Kind::mesh)
    {
        g.setColour (colourOf (f.base));
        g.fillPath (shape);
        const auto longer = std::max (r.getWidth(), r.getHeight());
        for (const auto& blob : f.mesh)
        {
            const auto colour = colourOf (blob.colour);
            const juce::Point<float> at (r.getX() + blob.x * r.getWidth(), r.getY() + blob.y * r.getHeight());
            g.setGradientFill (juce::ColourGradient (colour.withMultipliedAlpha (blob.a), at, colour.withAlpha (0.0f),
                                                     at.translated (std::max (1.0f, blob.r * longer), 0), true));
            g.fillPath (shape);
        }
    }

    // A focus or highlight outline shows on any material, at `line` width where the material has no stroke.
    const bool stroked = ctx.outline.has_value() ? ! ctx.outline->isTransparent() : m.stroke.has_value();
    const auto sw = stroked ? grid.line ((m.stroke.has_value() ? m.stroke->width : 1.0f) * (float) t.line) : 0.0f;

    // 6. Edge light: a band on the side facing the light, shade on the far side, just inside the outline.
    if (m.edge.has_value())
    {
        const auto inner = r.reduced (sw);
        juce::Path innerShape;
        innerShape.addRoundedRectangle (inner, std::max (0.0f, radius - sw));
        const auto a = juce::degreesToRadians (t.lightAngle);
        const auto ew = grid.line (m.edge->width);
        const juce::Point<float> towardsLight (std::sin (a) * ew, -std::cos (a) * ew);
        const auto band = [&] (juce::Point<float> shift, const ThemeColour& colour)
        {
            auto p = innerShape;
            auto moved = innerShape;
            moved.applyTransform (juce::AffineTransform::translation (shift));
            p.addPath (moved);
            p.setUsingNonZeroWinding (false);
            juce::Graphics::ScopedSaveState state (g);
            g.reduceClipRegion (innerShape);
            // Light straight from a side lights that side's straight run only, as a lit edge would; diagonal light
            // wraps the corners between its two sides.
            if (const auto ir = std::max (0.0f, radius - std::max (sw, grid.line ((float) t.line))); std::abs (std::remainder (t.lightAngle, 90.0f)) < 0.01f && ir > 0.0f)
            {
                juce::Path run;
                run.addRectangle (std::abs (shift.x) < 0.01f ? inner.reduced (ir, 0) : inner.reduced (0, ir));
                g.reduceClipRegion (run);
            }
            const auto c = colour.at (backdrop);
            g.setColour (c.withAlpha (juce::jlimit (0.0f, 1.0f, c.getFloatAlpha() * m.edge->strength)));
            g.fillPath (p);
        };
        if (m.edge->top)
            band (-towardsLight, *m.edge->top);
        if (m.edge->bottom)
            band (towardsLight, *m.edge->bottom);
    }

    // 7. Stroke: a full outline, or brackets at the corners.
    if (stroked)
    {
        g.setColour (ctx.outline.has_value() ? *ctx.outline : m.stroke->colour.at (backdrop));
        const auto s = r.reduced (sw / 2);
        if (! m.stroke.has_value() || ! m.stroke->corners)
        {
            g.drawRoundedRectangle (s, radius, sw);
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
            g.strokePath (p, juce::PathStrokeType (sw, juce::PathStrokeType::mitered, juce::PathStrokeType::square));
        }
    }

    // 8. Decals, over a corner-bracket stroke.
    if (m.decals.has_value())
        paintDecals (g, r, *m.decals, m.decals->colour.at (backdrop));
}

void paintPanel (juce::Graphics& g, const juce::Component& c, const Theme& t, juce::Rectangle<float> area)
{
    auto panel = t.material (MaterialRole::panel);
    panel.stroke.reset();   // docked panels are divided by paintDivider
    paintMaterial (g, area, panel, { t, &c }, t.gap == 0 ? std::optional<float> (0.0f) : std::nullopt);
}

void paintDivider (juce::Graphics& g, const juce::Component& c, const Theme& t, juce::Rectangle<float> area, Side side)
{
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
