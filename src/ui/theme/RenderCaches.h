#pragma once

#include "Theme.h"
#include <functional>

namespace wwd
{
class FieldColours;

/** A window's background (theme-engine.md "Background", "Light", "Moving backgrounds"). Every window shows its slice
    of one field, the main window's screen area (theme-adoption.md "One background in screen space"): the field's host
    paints it into one image at physical resolution, grown to take in windows off its edge, and redraws it only when
    the field resizes, the scale or background changes, a window leaves the image, or on each frame of a moving
    background (about 160 px wide, which its edgeless lights hide). It also answers what colour is behind
    a point (`backdrop`) and where the light comes from when the background has a light point. Message thread only. */
class Backdrop final : private juce::Timer
{
public:
    explicit Backdrop (juce::Component& window);
    ~Backdrop() override;

    /** The window's backdrop, if it has one: found through the component's top-level window. */
    static Backdrop* of (const juce::Component*);
    /** Whether its lights drift now, so what lies over it is drawn again and again. */
    bool moving() const;
    /** The background colour under a point of a component (its own coordinates): its window's slice of the field, or
        the theme's base colour where it has no backdrop. */
    static juce::Colour behind (const juce::Component&, juce::Point<float>, const Theme&);

    /** Makes this window's screen area the field every backdrop paints its slice of (the main window), so all the
        app's windows share one background. Without a field, each window is its own. */
    void makeField();
    /** The window moved or resized: repaints its slice, or every window's when it's the field. */
    void moved();

    /** The background, and the window's post effects (pixels and dither aimed at `background`). */
    void setBackground (const Background&, const PostSpec&);
    void paint (juce::Graphics&);

    /** The field blurred by `blur` logical px and saturated (a glass level), with how many of its pixels make one
        logical px and where its top-left lies in the window; nullptr for a solid background, which blurs to itself.
        Made once per level, for the whole field. */
    const juce::Image* glass (float blur, float saturate, float& pixelsPerPx, juce::Point<float>& topLeft);

    /** The background colour under a point in the window's coordinates (taken from the shared field). */
    juce::Colour colourAt (juce::Point<float>) const;
    /** Degrees clockwise from up towards the light point, from the window's centre; none without a light point. */
    std::optional<float> lightAngle() const;

private:
    void timerCallback() override;
    bool drifts() const;   // whether they'd move, were they not kept still
    void moveLights();   // where the lights are now, kept in `lights`
    bool hasMoved();     // whether they're far enough from where they were drawn to see; if so, that's now
    void render (float scale, float physical);   // the host's image of the field
    juce::Image fieldImage (juce::Rectangle<float> region, float scale, float saturate = 1.0f) const;   // the field's colours, software
    Backdrop& host();                            // the field's backdrop, or this one without a field
    const Backdrop& host() const;
    juce::Rectangle<float> field() const;   // in screen coordinates
    juce::Point<float> origin() const;      // the window's top-left in the field

    juce::Component& window;
    Background background;
    PostSpec post;
    std::vector<Background::Light> lights;
    mutable std::unique_ptr<FieldColours> colours;   // the field's colours with its lights at rest, for colourAt
    mutable juce::Point<float> coloursField;         // the field's size they were worked out for
    std::vector<std::array<float, 3>> drawn;   // the field as last drawn, coarsely (hasMoved)
    juce::Image image;
    std::map<std::pair<int, int>, juce::Image> glassLevels;   // (blur, saturate) × 100
    float imageScale = 0.0f;
    juce::Rectangle<float> imageRegion;   // what the image covers, in field coordinates
    juce::Point<float> imageField;        // the field's size it was rendered for
    mutable juce::Rectangle<float> lastField;   // the field's place while its window isn't minimised
};

/** A component that shows its floating children's glass what lies under them (the docking host, docking.md "Glass
    over the docked panels"), rather than the window's background alone. Found by glass through its parents. */
struct GlassUnder
{
    virtual ~GlassUnder() = default;
    /** The blurred scene under `c` for a glass level, as Backdrop::glass gives it (top-left in the window's
        coordinates); nullptr when `c` floats over nothing of its own (it sees the background). */
    virtual const juce::Image* glassUnder (const juce::Component& c, float blur, float saturate, float& pixelsPerPx,
                                           juce::Point<float>& topLeft) = 0;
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

    /** A key made of what a picture depends on. */
    struct KeyHash
    {
        juce::uint64 hash = 14695981039346656037ull;   // FNV-1a
        void add (juce::uint32 v) { for (int i = 0; i < 4; ++i) hash = (hash ^ ((v >> (8 * i)) & 0xff)) * 1099511628211ull; }
        void add (float v) { add ((juce::uint32) (int) std::lround (v * 64.0f)); }
    };

    /** Soft shadows and glows round `box` (physical px), in nine parts: `draw` makes them once for each `key`, round a box
        no larger than its corners need (`corner` px of each side), reaching `reach` px out, and the sides (and the middle,
        unless `hollow`) are stretched. One small picture serves every size, drawn without a mask or a clip. */
    void paintFrame (juce::Graphics&, juce::Rectangle<int> box, const juce::AffineTransform& toLocal, juce::uint64 key, int corner, int reach, bool hollow,
                     const std::function<void (juce::Graphics&, juce::Rectangle<int> box)>& draw);

    /** The shape (a `w` × `h` rounded rectangle, physical pixels) filled, or with `inner` the area around it
        (reaching `offset` px further in, for the shading's offset), blurred by `blur` physical pixels (a CSS blur
        radius: a Gaussian of sigma blur / 2). */
    const Mask& mask (int w, int h, float radius, float blur, bool inner, int offset = 0);
    /** The part of a `w` × `h` rounded rectangle, `inset` px inside its edge, that moving it by `shift` uncovers: a band
        along the side facing away from `shift`, corners included (edge light and bevels). Physical pixels, no pad; the
        shift keeps a quarter-pixel fraction, so a light at an angle still gets its anti-aliased sliver. */
    const Mask& band (int w, int h, float radius, float inset, juce::Point<float> shift);
    /** Paints a finished surface (`paint` draws it into `area`, whose edges lie on physical pixels at `scale`) from a
        cached image drawn 1:1. The key is what `paint` draws, every shape, colour and image of it, relative to the
        area, so the image is right by construction. A surface is cached on its second use, so sizes seen once
        (a resize) never fill the cache; until then it's drawn directly. */
    void paintSurface (juce::Graphics&, juce::Rectangle<float> area, float scale, const std::function<void (juce::Graphics&)>& paint);
    /** What `paint` draws into an area at `toArea` (to physical pixels from the area's top-left), as a 64-bit key. */
    juce::uint64 drawingKey (const juce::AffineTransform& toArea, const std::function<void (juce::Graphics&)>& paint);
    /** A blur of an image's premultiplied pixels (three box passes, close to a Gaussian of `sigma` pixels). */
    void blur (juce::Image&, float sigma);
    /** Scales an opaque image's saturation around each pixel's luma (a glass level's `saturate`). */
    void saturate (juce::Image&, float amount);
    const juce::Image& grain();

    size_t size();   // masks and surfaces held; past 64 MB of them, they're all let go
    void clear();    // on every theme change
}
} // namespace wwd
