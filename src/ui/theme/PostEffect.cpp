#include "PostEffect.h"
#include "RenderCaches.h"
#include "ThemeLookAndFeel.h"

namespace wwd
{
namespace Post
{
namespace
{
constexpr float bayer[4][4] { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };

/** Whole cells of `block` px from the image's top-left, covering it. */
template <typename Fn>
void forEachCell (const juce::Image::BitmapData& d, int block, Fn&& fn)
{
    for (int y0 = 0; y0 < d.height; y0 += block)
        for (int x0 = 0; x0 < d.width; x0 += block)
            fn (juce::Rectangle<int> (x0, y0, block, block).getIntersection ({ d.width, d.height }), x0, y0);
}
} // namespace

void pixelate (juce::Image& image, int block)
{
    if (block < 2)
        return;
    juce::Image::BitmapData d (image, juce::Image::BitmapData::readWrite);
    forEachCell (d, block, [&] (juce::Rectangle<int> cell, int, int)
    {
        float r = 0, g = 0, b = 0, a = 0;
        for (int y = cell.getY(); y < cell.getBottom(); ++y)
            for (int x = cell.getX(); x < cell.getRight(); ++x)
            {
                const auto p = d.getPixelColour (x, y);
                const auto pa = p.getFloatAlpha();
                r += p.getFloatRed() * pa; g += p.getFloatGreen() * pa; b += p.getFloatBlue() * pa; a += pa;
            }
        // Coverage counts the whole block, so a block cut by the image's edge isn't favoured.
        const auto covered = a / (float) (block * block) >= 0.25f;
        const auto c = covered ? juce::Colour::fromFloatRGBA (r / a, g / a, b / a, 1.0f) : juce::Colours::transparentBlack;
        for (int y = cell.getY(); y < cell.getBottom(); ++y)
            for (int x = cell.getX(); x < cell.getRight(); ++x)
                d.setPixelColour (x, y, c);
    });
}

void dither (juce::Image& image, float amount, bool mono, int block)
{
    block = std::max (1, block);
    const auto levels = std::max (2, juce::roundToInt (2 + 6 * (1 - juce::jlimit (0.0f, 1.0f, amount))));
    const auto step = 1.0f / (float) (levels - 1);
    const auto quantise = [&] (float v) { return (float) juce::jlimit (0, levels - 1, (int) std::floor (v * (float) levels)) * step; };
    juce::Image::BitmapData d (image, juce::Image::BitmapData::readWrite);
    forEachCell (d, block, [&] (juce::Rectangle<int> cell, int x0, int y0)
    {
        // The threshold is per cell, so a dithered pixel effect stays in whole blocks.
        const auto bx = (x0 / block) % 4;
        const auto by = (y0 / block) % 4;
        const auto offset = ((bayer[by][bx] + 0.5f) / 16.0f - 0.5f) * step;
        for (int y = cell.getY(); y < cell.getBottom(); ++y)
            for (int x = cell.getX(); x < cell.getRight(); ++x)
            {
                const auto p = d.getPixelColour (x, y);
                if (p.getAlpha() == 0)
                    continue;
                auto r = p.getFloatRed(), g = p.getFloatGreen(), b = p.getFloatBlue();
                if (mono)
                    r = g = b = luma (r, g, b);
                d.setPixelColour (x, y, juce::Colour::fromFloatRGBA (quantise (r + offset), quantise (g + offset), quantise (b + offset), p.getFloatAlpha()));
            }
    });
}

void tint (juce::Image& image, juce::Colour colour)
{
    juce::Image::BitmapData d (image, juce::Image::BitmapData::readWrite);
    const auto k = 1.4f;
    for (int y = 0; y < d.height; ++y)
        for (int x = 0; x < d.width; ++x)
        {
            const auto p = d.getPixelColour (x, y);
            if (p.getAlpha() == 0)
                continue;
            const auto l = luma (p.getFloatRed(), p.getFloatGreen(), p.getFloatBlue()) * k;
            d.setPixelColour (x, y, juce::Colour::fromFloatRGBA (std::min (1.0f, l * colour.getFloatRed()), std::min (1.0f, l * colour.getFloatGreen()),
                                                                 std::min (1.0f, l * colour.getFloatBlue()), p.getFloatAlpha()));
        }
}

juce::Image quarterOf (const juce::Image& source)
{
    return juce::SoftwareImageType().convert (source.convertedToFormat (juce::Image::ARGB)
                                                    .rescaled (std::max (1, source.getWidth() / 4), std::max (1, source.getHeight() / 4),
                                                               juce::Graphics::mediumResamplingQuality));
}

void paintBloom (juce::Graphics& g, juce::Image& bright, juce::Rectangle<float> area, float amount, float threshold,
                 std::optional<juce::Colour> colour, float scale)
{
    const auto w = bright.getWidth(), h = bright.getHeight();
    {
        juce::Image::BitmapData d (bright, juce::Image::BitmapData::readWrite);
        const auto flood = colour.has_value() ? juce::PixelARGB (255, colour->getRed(), colour->getGreen(), colour->getBlue()) : juce::PixelARGB();
        for (int y = 0; y < h; ++y)
        {
            auto* p = reinterpret_cast<juce::PixelARGB*> (d.getLinePointer (y));
            for (int x = 0; x < w; ++x, ++p)
            {
                if (p->getAlpha() == 0)
                    continue;
                auto c = p->getUnpremultiplied();
                const auto l = luma (c.getRed() / 255.0f, c.getGreen() / 255.0f, c.getBlue() / 255.0f);
                const auto mask = threshold <= 0.0f ? 1.0f : juce::jlimit (0.0f, 1.0f, (l - threshold) * 1.4f / (1 - threshold));
                if (colour.has_value())
                    c = flood;
                c.setAlpha ((juce::uint8) juce::roundToInt ((float) p->getAlpha() * mask));
                c.premultiply();
                *p = c;
            }
        }
    }
    RenderCaches::blur (bright, bloomSize (amount) * scale / 4);
    bright.multiplyAllAlphas (bloomStrength (amount));
    juce::Graphics::ScopedSaveState state (g);
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (bright, area);
}

void paintScanlines (juce::Graphics& g, juce::Rectangle<float> area, float amount, int pixel)
{
    const auto every = (float) (std::max (2, pixel) + 1);
    g.setColour (juce::Colours::black.withAlpha (0.55f * amount));
    for (auto y = area.getY(); y < area.getBottom(); y += every)
        g.fillRect (area.getX(), y, area.getWidth(), 1.0f);
    const auto c = area.getCentre();
    juce::ColourGradient vignette (juce::Colours::transparentBlack, c, juce::Colours::black.withAlpha (0.5f * amount),
                                   c.translated (std::hypot (area.getWidth(), area.getHeight()) / 2, 0), true);
    vignette.addColour (0.55, juce::Colours::transparentBlack);
    g.setGradientFill (vignette);
    g.fillRect (area);
}

float luma (float r, float g, float b) { return 0.2126f * r + 0.7152f * g + 0.0722f * b; }
float bloomSize (float bloom)     { return 1.5f + bloom * 5; }
float bloomStrength (float bloom) { return std::min (1.0f, 0.4f + bloom * 1.1f); }

float bloomReach (const PostSpec& post, Kind kind)
{
    const auto on = effectsOn (post, kind);
    return std::find (on.begin(), on.end(), Effect::bloom) != on.end() ? bloomSize (post.bloom) * 3 : 0.0f;   // three sigma
}

float bloomThreshold (const Theme& t, Kind kind)
{
    if (kind == Kind::lit)
        return 0.0f;   // lit things glow whole
    const auto under = t.material (MaterialRole::panel).fill.main().getPerceivedBrightness();
    return kind == Kind::panels ? juce::jlimit (0.55f, 0.97f, under + 0.2f) : juce::jlimit (0.45f, 0.97f, under + 0.1f);
}

std::vector<Effect> effectsOn (const PostSpec& post, Kind kind)
{
    std::vector<Effect> out;
    for (auto e : { Effect::pixel, Effect::dither, Effect::tint, Effect::bloom, Effect::scanlines })
        if (post.aimsAt (e, kind) && (kind == Kind::panels || ! post.aimsAt (e, Kind::panels)))
            out.push_back (e);
    return out;
}
} // namespace Post

//==============================================================================
void PanelPostEffect::setTheme (const Theme& t)
{
    post = t.post;
    effects = Post::effectsOn (post, Post::Kind::panels);   // never pixels or dither: they don't take panels
    std::erase (effects, Post::Effect::scanlines);           // PanelScanlines draws those
    threshold = Post::bloomThreshold (t, Post::Kind::panels);
}

void PanelPostEffect::applyEffect (juce::Image& image, juce::Graphics& g, float scale, float alpha)
{
    const auto has = [&] (Post::Effect e) { return std::find (effects.begin(), effects.end(), e) != effects.end(); };
    if (has (Post::Effect::tint))
        Post::tint (image, *post.tint);

    // JUCE has already scaled `g` by 1 / scale (Component's effect path), so the image goes back 1:1 at its own size.
    juce::Graphics::ScopedSaveState state (g);
    g.setOpacity (alpha);
    if (has (Post::Effect::bloom))
    {
        auto quarter = Post::quarterOf (image);
        Post::paintBloom (g, quarter, image.getBounds().toFloat(), post.bloom, threshold, post.bloomColour, scale);
    }
    g.drawImageAt (image, 0, 0);
}

//==============================================================================
void PanelScanlines::update (juce::Component& root, const PostSpec& post)
{
    PanelScanlines* lines = nullptr;
    for (auto* child : root.getChildren())
        if (auto* found = dynamic_cast<PanelScanlines*> (child))
            lines = found;
    if (! post.aimsAt (Post::Effect::scanlines, Post::Kind::panels))
        delete lines;
    else if (lines == nullptr)
        new PanelScanlines (root, post);   // owned by `root`: deleted with it
    else
    {
        lines->post = post;
        lines->repaint();
    }
}

PanelScanlines::PanelScanlines (juce::Component& r, const PostSpec& p) : root (r), post (p)
{
    setInterceptsMouseClicks (false, false);
    setAccessible (false);
    setAlwaysOnTop (true);
    root.addAndMakeVisible (this);
    root.addComponentListener (this);
    setBounds (root.getLocalBounds());
}

PanelScanlines::~PanelScanlines()
{
    root.removeComponentListener (this);
    root.removeChildComponent (this);
}

void PanelScanlines::paint (juce::Graphics& g)
{
    Post::paintScanlines (g, getLocalBounds().toFloat(), post.scanlines, post.pixel);
}

void PanelScanlines::componentMovedOrResized (juce::Component&, bool, bool) { setBounds (root.getLocalBounds()); }
void PanelScanlines::componentBeingDeleted (juce::Component&) { delete this; }

//==============================================================================
void paintArt (juce::Graphics& g, const juce::Component& c, Post::Kind kind, juce::Rectangle<float> area,
               const std::function<void (juce::Graphics&)>& art)
{
    const auto& theme = ThemeLookAndFeel::theme (c);
    const auto& post = theme.post;
    const auto effects = Post::effectsOn (post, kind);
    const auto has = [&] (Post::Effect e) { return std::find (effects.begin(), effects.end(), e) != effects.end(); };
    const auto onCpu = has (Post::Effect::pixel) || has (Post::Effect::dither) || has (Post::Effect::tint);

    // Physical pixels counted from the component's top-left, rounded to the window's pixel grid, so the image goes
    // back 1:1 at any scaling. Blocks start there, and the area is rounded out to whole blocks: a partial repaint
    // computes the same blocks as a full one, so nothing shimmers.
    const auto scale = g.getInternalContext().getPhysicalPixelScaleFactor();
    const auto origin = c.getTopLevelComponent()->getLocalPoint (&c, juce::Point<float>()) * scale;
    const auto shift = origin.roundToInt().toFloat() - origin;
    const auto block = has (Post::Effect::pixel) ? post.pixel : 1;
    const auto wanted = (area.getIntersection (g.getClipBounds().toFloat()) * scale + shift).getSmallestIntegerContainer();
    const auto down = [block] (int v) { return (int) std::floor ((float) v / (float) block) * block; };
    const auto up = [block] (int v) { return (int) std::ceil ((float) v / (float) block) * block; };
    const auto box = juce::Rectangle<int>::leftTopRightBottom (down (wanted.getX()), down (wanted.getY()), up (wanted.getRight()), up (wanted.getBottom()));

    const auto bloom = has (Post::Effect::bloom);
    if (wanted.isEmpty() || (! onCpu && ! bloom))
    {
        art (g);
    }
    else
    {
        juce::Image canvas (juce::Image::ARGB, box.getWidth(), box.getHeight(), true, juce::SoftwareImageType());
        {
            juce::Graphics image (canvas);
            image.addTransform (juce::AffineTransform::scale (scale).translated (shift - box.getPosition().toFloat()));
            art (image);
        }
        if (has (Post::Effect::pixel))
            Post::pixelate (canvas, post.pixel);
        if (has (Post::Effect::dither))
            Post::dither (canvas, post.dither, post.ditherMono, block);
        if (has (Post::Effect::tint))
            Post::tint (canvas, *post.tint);
        {
            juce::Graphics::ScopedSaveState state (g);
            g.setOpacity (1.0f);   // images draw at the current colour's opacity, whatever painted last
            g.addTransform (juce::AffineTransform::translation (box.getPosition().toFloat() - shift).scaled (1.0f / scale));
            if (bloom)
            {
                auto quarter = Post::quarterOf (canvas);
                Post::paintBloom (g, quarter, canvas.getBounds().toFloat(), post.bloom, Post::bloomThreshold (theme, kind), post.bloomColour, scale);
            }
            if (onCpu)
                g.drawImageAt (canvas, 0, 0);
        }
        // Bloom alone changes no pixel of the artwork, so it's drawn again straight onto the screen rather than
        // uploading the canvas: the canvas only feeds the glow.
        if (! onCpu)
            art (g);
    }

    if (has (Post::Effect::scanlines))
        Post::paintScanlines (g, area, post.scanlines, post.pixel);
}
} // namespace wwd
