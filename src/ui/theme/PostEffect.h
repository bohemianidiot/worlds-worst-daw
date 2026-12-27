#pragma once

#include "Theme.h"
#include <functional>

namespace wwd
{
/** The image pass (theme-engine.md "Post effects"). Effects run in a fixed order: pixels, dither, tint, bloom; then
    scanlines are drawn over as vector lines. Images are ARGB at physical resolution. */
namespace Post
{
    using Effect = PostSpec::Effect;
    using Kind = PostSpec::Kind;

    /** Each `block` × `block` cell (from the image's top-left, physical px) becomes the average of what's in it; a
        cell at least a quarter covered is drawn solid, any other is cleared. */
    void pixelate (juce::Image&, int block);
    /** 4×4 ordered dither down to round(2 + 6 × (1 − amount)) levels per channel, in cells of `block` px (1 without
        pixels); `mono` greys first. Transparent pixels stay transparent. */
    void dither (juce::Image&, float amount, bool mono, int block);
    /** Monochrome phosphor: luminance mapped onto `colour`. */
    void tint (juce::Image&, juce::Colour colour);
    /** What glows, from a quarter-size copy of the artwork (`quarter`, ARGB, software; changed): the bright parts (over
        `threshold` perceived lightness; 0 = everything), blurred, in their own colour or `colour`, drawn into `g` at
        `area` (the artwork's full size), to go under it. */
    void paintBloom (juce::Graphics&, juce::Image& quarter, juce::Rectangle<float> area, float amount, float threshold,
                     std::optional<juce::Colour> colour, float scale);
    /** A quarter-size ARGB copy of an image, on the CPU (a glow has no edges, so it looks the same and costs 16 times less). */
    juce::Image quarterOf (const juce::Image&);
    /** Dark lines every max(2, pixel) + 1 px and a slight vignette, over `area`. */
    void paintScanlines (juce::Graphics&, juce::Rectangle<float> area, float amount, int pixel);

    /** Perceived lightness, 0-1, of a colour's channels. */
    float luma (float r, float g, float b);
    /** A bloom's blur (sigma, logical px) and alpha, for an amount 0-1: one rule for glows, blooms and repaints. */
    float bloomSize (float bloom);
    float bloomStrength (float bloom);

    /** How far a bloom aimed at `kind` reaches past what glows, logical px (0 without one): repaint that much more. */
    float bloomReach (const PostSpec&, Kind);

    /** The bloom threshold for a zone: how bright something must be to glow over the panel under it. */
    float bloomThreshold (const Theme&, Kind);

    /** The effects `post` aims at `kind` in a zone, less those it already puts on the whole panel. */
    std::vector<Effect> effectsOn (const PostSpec&, Kind);
}

/** A zone's whole-panel tint and bloom (what `post.on` aims at `panels`): they need the panel as an image, so its
    picture (PanelPicture) applies them, where it changed. Scanlines don't (`PanelScanlines`). */
class PanelPostEffect final
{
public:
    void setTheme (const Theme&);
    bool any() const { return tinted || bloom > 0.0f; }
    bool tints() const { return tinted; }
    /** How far a glow reaches past what glows, logical px; 0 without one. */
    float reach() const { return bloom > 0.0f ? Post::bloomSize (bloom) * 3 : 0.0f; }   // three sigma
    void tint (juce::Image&) const;
    /** What glows in `art` (physical px, `scale` to a logical one), drawn into `area` of `g`, to go under the art. */
    void paintGlow (juce::Graphics& g, const juce::Image& art, juce::Rectangle<float> area, float scale) const;

private:
    PostSpec post;
    bool tinted = false;
    float bloom = 0.0f, threshold = 0.0f;
};

/** Scanlines aimed at whole panels: vector lines over a zone's root and everything in it, drawn by a child on top
    that takes no clicks, so the panel never renders through an offscreen image for them. */
class PanelScanlines final : public juce::Component, private juce::ComponentListener
{
public:
    /** Puts the lines on `root` when `post` aims scanlines at panels, else takes them away. */
    static void update (juce::Component& root, const PostSpec& post);
    ~PanelScanlines() override;
    void paint (juce::Graphics&) override;

private:
    PanelScanlines (juce::Component& root, const PostSpec&);
    void componentMovedOrResized (juce::Component&, bool, bool) override;
    void componentBeingDeleted (juce::Component&) override;

    juce::Component& root;
    PostSpec post;
};

/** Paints one kind of artwork (`art` draws it) through the zone's effects for that kind (`post.on`): it's drawn
    into an image of its area that pixels, dither and tint change and bloom glows from, then the image goes back 1:1
    over the glow. With bloom alone the image only feeds the glow, and `art` draws again straight onto `g`. Text drawn
    after it is never touched. Without effects it draws straight through, at no cost. */
void paintArt (juce::Graphics& g, const juce::Component&, Post::Kind, juce::Rectangle<float> area,
               const std::function<void (juce::Graphics&)>& art);
} // namespace wwd
