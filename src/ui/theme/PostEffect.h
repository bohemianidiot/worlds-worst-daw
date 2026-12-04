#pragma once

#include "Theme.h"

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
    /** What glows: the bright parts (over `threshold` perceived lightness; 0 = everything), blurred, in their own
        colour or `colour`, drawn under the image into `g` at `area`. */
    void paintBloom (juce::Graphics&, const juce::Image&, juce::Rectangle<float> area, float amount, float threshold,
                     std::optional<juce::Colour> colour, float scale);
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

/** A zone's whole-panel effects (what `post.on` aims at `panels`), set on the zone's root with setComponentEffect. */
class PanelPostEffect final : public juce::ImageEffectFilter
{
public:
    void setTheme (const Theme&);
    bool any() const { return ! effects.empty(); }
    void applyEffect (juce::Image&, juce::Graphics&, float scaleFactor, float alpha) override;

private:
    PostSpec post;
    std::vector<Post::Effect> effects;
    float threshold;
};

/** Paints one kind of artwork through the zone's effects for that kind (`post.on`): while it exists, draw the artwork
    into graphics(); it's pixelated, dithered, tinted and bloomed when it goes. Text drawn after it is never touched.
    Without effects it draws straight through, at no cost. */
class PostLayer
{
public:
    PostLayer (juce::Graphics&, const juce::Component&, Post::Kind, juce::Rectangle<float> area);
    ~PostLayer();

    juce::Graphics& graphics() { return image != nullptr ? *image : g; }

private:
    juce::Graphics& g;
    const Theme& theme;
    Post::Kind kind;
    std::vector<Post::Effect> effects;
    juce::Rectangle<float> area;
    juce::Rectangle<int> box;       // physical px from the component's top-left, rounded out to whole blocks
    juce::Point<float> shift;       // from the component's top-left to the window's pixel grid, physical px
    float scale = 1.0f;
    juce::Image canvas;
    std::unique_ptr<juce::Graphics> image;
};
} // namespace wwd
