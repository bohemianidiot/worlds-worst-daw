#pragma once

#include "theme/Material.h"
#include "theme/PostEffect.h"

namespace wwd
{
/** What a panel holds, kept as a picture (graphics.md "Cost"): its header, its views and their shadows are drawn into an
    image, again only where they change, and laid over the panel's glass. So a background moving under a glass
    panel draws no text, waveform or knob again. The zone's bloom and tint work on the picture too, only where it
    changed. Kept only where one of those is there to gain from it: a panel with nothing moving behind it is drawn
    straight to the window, which is less work. A panel out of sight keeps no image. Set with setCachedComponentImage. */
class PanelPicture final : public juce::CachedComponentImage
{
public:
    /** The panel it's kept for: draws its own surface, or part of it. */
    struct Drawn
    {
        virtual ~Drawn() = default;
        virtual void paintSurface (juce::Graphics&, SurfaceLayers) = 0;
        virtual const PanelPostEffect& postEffect() const = 0;
        virtual bool isGlass() const = 0;
    };

    PanelPicture (juce::Component& c, Drawn& p) : component (c), panel (p) {}

    void paint (juce::Graphics&) override;
    bool invalidateAll() override;
    bool invalidate (const juce::Rectangle<int>&) override;
    void releaseResources() override;

    /** The panel as it was last drawn, onto something at another scale (what floating glass blurs). */
    void paintLast (juce::Graphics&);
    /** What the panel's paint() draws of its surface: all of it, or, while it fills the picture, what the picture holds:
        nothing where a bloom is worked out from it (only what the panel holds glows), all of it where it's tinted,
        else what lies over the glass. */
    std::optional<SurfaceLayers> surfaceToPaint() const;

private:
    bool isWorthIt() const;
    void paintUnder (juce::Graphics&) const;   // what of the surface the picture leaves out
    void update();
    void updateEffects (juce::Rectangle<int> changed);
    void lay (juce::Graphics&, juce::Graphics::ResamplingQuality) const;

    juce::Component& component;
    Drawn& panel;
    juce::Image art, glow;                 // physical px; the glow at a quarter of them
    float scale = 0.0f;                    // physical px in a logical one
    juce::Point<float> offset;             // the panel's top-left in the image: the image keeps to the window's own pixels
    juce::Rectangle<int> place;            // where the panel sat in its window's area: colours come from the background there
    juce::Point<int> window;
    juce::RectangleList<int> stale;        // logical px, the panel's own coordinates
    bool drawing = false, onCpu = false;
};
} // namespace wwd
