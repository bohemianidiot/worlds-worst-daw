#include "Container.h"

namespace wwd
{
namespace
{
/** Draws its component as usual, cut to the shape of the surface round it where it reaches into that surface's corners. */
struct CutToHolder final : juce::CachedComponentImage
{
    explicit CutToHolder (juce::Component& c) : child (c) {}

    void paint (juce::Graphics& g) override
    {
        if (const auto holder = surfaceRound (child))
        {
            // The holder's shape, brought in to where the child begins: both curves share a centre.
            const auto own = child.getLocalBounds().toFloat();
            const auto in = std::max (holder->outline, std::min ({ own.getX() - holder->area.getX(), own.getY() - holder->area.getY(),
                                                                   holder->area.getRight() - own.getRight(), holder->area.getBottom() - own.getBottom() }));
            const auto radius = holder->radius - in;
            const auto shape = holder->area.reduced (in);
            if (radius >= 0.5f && touchesCorner (g.getClipBounds().toFloat().getIntersection (own), shape, radius))
            {
                juce::Graphics::ScopedSaveState state (g);
                clipToShape (g, shape, radius);
                child.paintEntireComponent (g, false);
                return;
            }
        }
        child.paintEntireComponent (g, false);
    }
    bool invalidateAll() override                             { return true; }
    bool invalidate (const juce::Rectangle<int>&) override    { return true; }
    void releaseResources() override                          {}

    juce::Component& child;
};
} // namespace

int wordInset (const Theme& t, const Material& holder)
{
    return containerInset (t, holder) + containerInset (t, t.material (MaterialRole::card));
}

void runToEdge (juce::Component& child) { child.setCachedComponentImage (new CutToHolder (child)); }
} // namespace wwd
