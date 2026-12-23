#include "TrackMark.h"
#include "PostEffect.h"

namespace wwd
{
namespace
{
float dotSize (const Parts::Track::Mark& mark) { return 3.0f * mark.width; }
}

int trackMarkRoom (const Theme& t, const Parts::Track::Mark& mark)
{
    return mark.show && mark.shape == Parts::Track::Mark::Shape::dot ? juce::roundToInt (dotSize (mark)) + t.space.s : 0;
}

void paintTrackMark (juce::Graphics& g, const juce::Component& c, const Theme& t, const Parts::Track::Mark& mark, juce::Rectangle<float> bounds,
                     float cornerRadius, juce::Rectangle<float> name, juce::Colour colour, Side edge)
{
    using Shape = Parts::Track::Mark::Shape;
    if (! mark.show)
        return;
    const juce::Graphics::ScopedSaveState clip (g);
    clipToShape (g, bounds, cornerRadius);
    const auto top = edge == Side::top;
    if (mark.shape == Shape::wash)
    {
        const auto end = top ? bounds.getTopLeft().translated (0.0f, (float) (2 * t.size.row)) : bounds.getTopRight();
        g.setGradientFill ({ colour.withMultipliedAlpha (mark.wash), bounds.getTopLeft(), colour.withAlpha (0.0f), end, false });
        g.fillRect (bounds);
        return;
    }
    const auto dot = mark.shape == Shape::dot;
    const auto across = (float) t.space.xs;   // a strip's bar
    auto shape = top ? bounds.withHeight (across) : bounds.reduced (0.0f, mark.inset).withWidth (mark.width);
    auto radius = top ? 0.0f : mark.radius;
    if (dot)
    {
        const auto size = dotSize (mark);
        shape = top ? bounds.withHeight (across).translated (0.0f, across).withSizeKeepingCentre (3.0f * size, across)
                    : juce::Rectangle<float> (name.getX() - (float) trackMarkRoom (t, mark), name.getCentreY() - size / 2, size, size);
        radius = std::min (shape.getWidth(), shape.getHeight()) / 2;
    }
    paintGlow (g, shape, radius, colour, mark.glow);
    const auto reach = Post::bloomReach (t.post, Post::Kind::lit);
    paintArt (g, c, Post::Kind::lit, dot ? shape.expanded (reach) : top ? shape.withHeight (across + reach) : shape.withWidth (mark.width + reach),
              [&] (juce::Graphics& art)
              {
                  art.setColour (colour);
                  art.fillRoundedRectangle (shape, radius);
              });
}
} // namespace wwd
