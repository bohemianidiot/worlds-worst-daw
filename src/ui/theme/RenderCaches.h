#pragma once

#include "Theme.h"

namespace wwd
{
/** A window's background (theme-engine.md "Background", "Light", "Moving backgrounds"): painted into an image at
    physical resolution once, redrawn only when the window's size, scale or background changes, or on each frame of a
    moving background (at quarter resolution, which its edgeless lights hide). It also answers what colour is behind
    a point (`backdrop`) and where the light comes from when the background has a light point. Message thread only. */
class Backdrop final : private juce::Timer
{
public:
    explicit Backdrop (juce::Component& window);
    ~Backdrop() override;

    /** The window's backdrop, if it has one: found through the component's top-level window. */
    static Backdrop* of (const juce::Component*);

    /** Makes this window's screen area the field every backdrop paints its slice of (the main window), so all the
        app's windows share one background. Without a field, each window is its own. */
    void makeField();
    /** The window moved or resized: repaints its slice, or every window's when it's the field. */
    void moved();

    /** The background, and the window's post effects (pixels and dither aimed at `background`). */
    void setBackground (const Background&, const PostSpec&);
    void paint (juce::Graphics&);

    /** The background blurred by `blur` logical px and saturated (a glass level), with how many of its pixels make
        one logical px; nullptr for a solid background, which blurs to itself. Made once per level, per backdrop. */
    const juce::Image* glass (float blur, float saturate, float& pixelsPerPx);

    /** The background colour under a point in the window's coordinates (taken from the shared field). */
    juce::Colour colourAt (juce::Point<float>) const;
    /** Degrees clockwise from up towards the light point, from the window's centre; none without a light point. */
    std::optional<float> lightAngle() const;

private:
    void timerCallback() override;
    void moveLights();   // where the lights are now, kept in `lights`
    void render (juce::Image&, float scale, float physical) const;
    bool moving() const;
    juce::Rectangle<float> field() const;   // in screen coordinates
    juce::Point<float> origin() const;      // the window's top-left in the field

    juce::Component& window;
    Background background;
    PostSpec post;
    std::vector<Background::Light> lights;
    juce::Image image;
    std::map<std::pair<int, int>, juce::Image> glassLevels;   // (blur, saturate) × 100
    float imageScale = 0.0f;
    juce::Rectangle<float> imageArea;   // the window's area in the field, and the field's size, it was rendered for
    juce::Point<float> imageField;
};

/** Blurred alpha masks for outer shadows, glows and inner shading, keyed by shape, blur and physical scale (the
    "Shadow / glow masks" cache), and a 128 × 128 noise tile drawn at one noise pixel per physical pixel ("Grain tile").
    Drawn once, tinted at paint time. Message thread only. */
namespace RenderCaches
{
    struct Mask
    {
        juce::Image image;     // single channel, physical pixels
        juce::Point<int> pad;  // physical pixels from the image's top-left to the shape's
    };

    /** The shape (a `w` × `h` rounded rectangle, physical pixels) filled, or with `inner` the area around it
        (reaching `offset` px further in, for the shading's offset), blurred by `blur` physical pixels (a CSS blur
        radius: a Gaussian of sigma blur / 2). */
    const Mask& mask (int w, int h, float radius, float blur, bool inner, int offset = 0);
    /** A blur of an image's premultiplied pixels (three box passes, close to a Gaussian of `sigma` pixels). */
    void blur (juce::Image&, float sigma);
    const juce::Image& grain();

    size_t size();   // masks held; past 64 MB of them, they're all let go
    void clear();    // on every theme change
}
} // namespace wwd
