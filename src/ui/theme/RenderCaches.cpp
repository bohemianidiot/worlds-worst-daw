#define NOMINMAX
#include <windows.h>
#include <shellapi.h>

#include "RenderCaches.h"
#include "PostEffect.h"

namespace wwd
{
namespace
{
std::map<const juce::Component*, Backdrop*>& backdrops()
{
    static std::map<const juce::Component*, Backdrop*> map;
    return map;
}

/** Windows' "Animation effects" setting (reduce motion when off). */
bool animationsOn()
{
    BOOL on = TRUE;
    SystemParametersInfoW (SPI_GETCLIENTAREAANIMATION, 0, &on, 0);
    return on != FALSE;
}

/** Another app is fullscreen (a game, a presentation). */
bool otherAppFullscreen()
{
    QUERY_USER_NOTIFICATION_STATE state {};
    return SUCCEEDED (SHQueryUserNotificationState (&state))
        && (state == QUNS_RUNNING_D3D_FULL_SCREEN || state == QUNS_PRESENTATION_MODE || state == QUNS_BUSY);
}

float luminance (juce::Colour c)
{
    return (c.getFloatRed() * 0.3f + c.getFloatGreen() * 0.59f + c.getFloatBlue() * 0.11f);
}

/** A gradient's colour at `t` (0–1) along its stops. */
juce::Colour gradientAt (const std::vector<Background::Stop>& stops, float t)
{
    if (stops.empty())
        return juce::Colours::black;
    t = juce::jlimit (0.0f, 1.0f, t);
    if (t <= stops.front().at)
        return stops.front().colour;
    for (size_t i = 1; i < stops.size(); ++i)
        if (t <= stops[i].at)
            return stops[i - 1].colour.interpolatedWith (stops[i].colour, (t - stops[i - 1].at) / std::max (1e-6f, stops[i].at - stops[i - 1].at));
    return stops.back().colour;
}

/** The background at (x, y) in a w × h window: base or gradient, then each light blended by screen on a dark base
    and multiply on a light one. Falloff: `a` at the centre, 60% of it at `spread`, nothing at the radius. */
juce::Colour backgroundAt (const Background& b, const std::vector<Background::Light>& lights, float x, float y, float w, float h)
{
    auto c = b.base.withAlpha (1.0f);
    if (b.kind == Background::Kind::gradient)
    {
        const auto a = juce::degreesToRadians (b.gradientAngle);
        const auto dx = std::sin (a), dy = -std::cos (a);
        const auto half = (std::abs (w * dx) + std::abs (h * dy)) / 2;
        c = gradientAt (b.stops, ((x - w / 2) * dx + (y - h / 2) * dy) / std::max (1e-6f, 2 * half) + 0.5f).withAlpha (1.0f);
    }
    if (b.kind != Background::Kind::freeform)
        return c;

    const bool screen = luminance (b.base) < 0.5f;
    float r = c.getFloatRed(), g = c.getFloatGreen(), bl = c.getFloatBlue();
    const auto big = std::max (w, h);
    const auto spread = juce::jlimit (0.05f, 0.9f, b.spread);
    for (const auto& L : lights)
    {
        const auto d = std::hypot (x - L.x * w, y - L.y * h) / std::max (1e-6f, L.r * big);
        if (d >= 1.0f)
            continue;
        const auto a = L.a * (d < spread ? 1.0f - 0.4f * d / spread : 0.6f * (1.0f - d) / (1.0f - spread));
        const auto lr = L.colour.getFloatRed() * a, lg = L.colour.getFloatGreen() * a, lb = L.colour.getFloatBlue() * a;
        if (screen)
        {
            r = 1 - (1 - r) * (1 - lr); g = 1 - (1 - g) * (1 - lg); bl = 1 - (1 - bl) * (1 - lb);
        }
        else
        {
            r *= 1 - a + lr; g *= 1 - a + lg; bl *= 1 - a + lb;
        }
    }
    return juce::Colour::fromFloatRGBA (r, g, bl, 1.0f);
}
} // namespace

//==============================================================================
namespace
{
Backdrop*& fieldOwner()
{
    static Backdrop* owner = nullptr;
    return owner;
}

// One clock for the field's moving lights.
double& clockStart()
{
    static double start = juce::Time::getMillisecondCounterHiRes();
    return start;
}
double clockFrozen = 0.0;   // where reduced motion stopped the lights

void repaintAll()
{
    for (auto& [w, b] : backdrops())
        const_cast<juce::Component*> (w)->repaint();
}
} // namespace

Backdrop::Backdrop (juce::Component& w) : window (w)
{
    backdrops()[&window] = this;
}

Backdrop::~Backdrop()
{
    backdrops().erase (&window);
    if (fieldOwner() == this)
    {
        fieldOwner() = nullptr;
        repaintAll();   // the others become fields of their own
    }
}

Backdrop& Backdrop::host()
{
    return fieldOwner() != nullptr ? *fieldOwner() : *this;
}

const Backdrop& Backdrop::host() const
{
    return fieldOwner() != nullptr ? *fieldOwner() : *this;
}

void Backdrop::makeField()
{
    fieldOwner() = this;
    setBackground (background, post);
    repaintAll();
}

void Backdrop::moved()
{
    // The field's image is in field coordinates: a window moving shows another slice of it; the field moving moves
    // every other window's slice.
    if (fieldOwner() == this)
        repaintAll();
    else
        window.repaint();
}

juce::Rectangle<float> Backdrop::field() const
{
    // A minimised main window reports a far-off place: keep its last one.
    const auto& h = host();
    if (const auto* peer = h.window.getPeer(); peer == nullptr || ! peer->isMinimised())
        h.lastField = h.window.getScreenBounds().toFloat();
    return h.lastField;
}

juce::Point<float> Backdrop::origin() const
{
    return window.getScreenPosition().toFloat() - field().getPosition();
}

Backdrop* Backdrop::of (const juce::Component* c)
{
    if (c == nullptr)
        return nullptr;
    const auto found = backdrops().find (c->getTopLevelComponent());
    return found != backdrops().end() ? found->second : nullptr;
}

juce::Colour Backdrop::behind (const juce::Component& c, juce::Point<float> at, const Theme& t)
{
    const auto* scene = of (&c);
    return scene != nullptr ? scene->colourAt (c.getTopLevelComponent()->getLocalPoint (&c, at)) : t.background.base;
}

void Backdrop::setBackground (const Background& b, const PostSpec& p)
{
    background = b;
    post = p;
    moveLights();
    image = {};
    glassLevels.clear();
    // The field's host animates it for every window.
    if (moving() && &host() == this)
        startTimerHz (30);
    else
        stopTimer();
    window.repaint();
}

bool Backdrop::moving() const
{
    return background.kind == Background::Kind::freeform && background.motion > 0.0f && ! background.lights.empty();
}

void Backdrop::timerCallback()
{
    if (&host() != this)
        return stopTimer();
    // Frozen where they are while reduce motion is on; not repainted while nobody can see them.
    const auto* peer = window.getPeer();
    const auto now = juce::Time::getMillisecondCounterHiRes();
    if (! animationsOn())
    {
        clockStart() = now - clockFrozen;
        return;
    }
    clockFrozen = now - clockStart();
    if (peer == nullptr || peer->isMinimised() || otherAppFullscreen())
        return;
    moveLights();
    image = {};
    glassLevels.clear();
    repaintAll();   // the background is under everything, so every window whole
}

void Backdrop::moveLights()
{
    lights = background.lights;
    if (! moving())
        return;
    const auto s = clockFrozen * 0.00022 * (0.5 + background.motion);
    for (size_t i = 0; i < lights.size(); ++i)
    {
        const auto k = (double) i;
        lights[i].x += (float) (std::sin (s * (1 + k * 0.37) + k * 1.7) * 0.14);
        lights[i].y += (float) (std::cos (s * (0.8 + k * 0.29) + k * 2.3) * 0.12);
        lights[i].r *= (float) (1 + 0.12 * std::sin (s * 1.3 + k));
    }
}

juce::Colour Backdrop::colourAt (juce::Point<float> p) const
{
    const auto& h = host();
    const auto f = field();
    const auto at = origin() + p;
    return backgroundAt (h.background, h.lights, at.x, at.y, f.getWidth(), f.getHeight());
}

std::optional<float> Backdrop::lightAngle() const
{
    const auto& h = host();
    if (h.background.kind != Background::Kind::freeform)
        return {};
    for (const auto& L : h.lights)
        if (L.isLight)
        {
            // From the window's centre, in the field.
            const auto f = field();
            const auto centre = origin() + juce::Point<float> ((float) window.getWidth(), (float) window.getHeight()) / 2;
            const auto dx = L.x * f.getWidth() - centre.x, dy = L.y * f.getHeight() - centre.y;
            if (std::abs (dx) + std::abs (dy) < 1e-3f)
                return {};
            return juce::radiansToDegrees (std::atan2 (dx, -dy));
        }
    return {};
}

juce::Image Backdrop::fieldImage (juce::Rectangle<float> region, float scale) const
{
    const auto f = field();
    juce::Image out (juce::Image::ARGB, std::max (1, juce::roundToInt (region.getWidth() * scale)),
                     std::max (1, juce::roundToInt (region.getHeight() * scale)), false, juce::SoftwareImageType());
    juce::Image::BitmapData data (out, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < data.height; ++y)
        for (int x = 0; x < data.width; ++x)
            data.setPixelColour (x, y, backgroundAt (background, lights, region.getX() + ((float) x + 0.5f) / scale,
                                                     region.getY() + ((float) y + 0.5f) / scale, f.getWidth(), f.getHeight()));
    return out;
}

void Backdrop::render (float scale, float physical)
{
    // The field, grown to take in every window off its edge, so each window draws its slice without a render.
    const auto f = field();
    auto region = juce::Rectangle<float> (f.getWidth(), f.getHeight());
    for (auto& [w, b] : backdrops())
        if (w->isShowing())
            region = region.getUnion (juce::Rectangle<float> ((float) w->getWidth(), (float) w->getHeight()).withPosition (b->origin()));
    region = region.getSmallestIntegerContainer().toFloat();

    image = fieldImage (region, scale);

    // The window's pixels and dither, where aimed at the background (block sizes are physical px).
    const auto block = std::max (1, juce::roundToInt ((float) post.pixel * scale / physical));
    if (post.aimsAt (PostSpec::Effect::pixel, PostSpec::Kind::background))
        Post::pixelate (image, block);
    if (post.aimsAt (PostSpec::Effect::dither, PostSpec::Kind::background))
        Post::dither (image, post.dither, post.ditherMono, post.aimsAt (PostSpec::Effect::pixel, PostSpec::Kind::background) ? block : 1);
    image = juce::NativeImageType().convert (image);
    imageScale = scale;
    imageRegion = region;
    imageField = { f.getWidth(), f.getHeight() };
    glassLevels.clear();
}

const juce::Image* Backdrop::glass (float blur, float saturate, float& pixelsPerPx, juce::Point<float>& topLeft)
{
    auto& h = host();
    if (! h.image.isValid())
        return nullptr;   // a solid background, or not painted yet
    // A blur has no detail finer than its sigma (blur / 2, a CSS radius), so the level is drawn from the field itself
    // at about three pixels per sigma, never finer than the field's image: a big blur costs little, even while the
    // lights move. Pixels and dither on the background don't survive a blur, so the level leaves them out.
    const auto sigma = blur / 2;
    const auto levelScale = std::min (h.imageScale, 3.0f / std::max (1.0f, sigma));
    pixelsPerPx = levelScale;
    topLeft = h.imageRegion.getPosition() - origin();
    const std::pair<int, int> key { juce::roundToInt (blur * 100), juce::roundToInt (saturate * 100) };
    if (const auto found = h.glassLevels.find (key); found != h.glassLevels.end())
        return &found->second;

    auto level = h.fieldImage (h.imageRegion, levelScale);
    if (std::abs (saturate - 1.0f) > 0.01f)
    {
        juce::Image::BitmapData d (level, juce::Image::BitmapData::readWrite);
        for (int y = 0; y < d.height; ++y)
            for (int x = 0; x < d.width; ++x)
            {
                const auto p = d.getPixelColour (x, y);
                const auto l = Post::luma (p.getFloatRed(), p.getFloatGreen(), p.getFloatBlue());
                const auto sat = [&] (float c) { return juce::jlimit (0.0f, 1.0f, l + (c - l) * saturate); };
                d.setPixelColour (x, y, juce::Colour::fromFloatRGBA (sat (p.getFloatRed()), sat (p.getFloatGreen()), sat (p.getFloatBlue()), 1.0f));
            }
    }
    RenderCaches::blur (level, sigma * levelScale);
    return &h.glassLevels.emplace (key, juce::NativeImageType().convert (level)).first->second;
}

void Backdrop::paint (juce::Graphics& g)
{
    auto& h = host();
    const auto& bg = h.background;
    const auto physical = g.getInternalContext().getPhysicalPixelScaleFactor();
    if (bg.kind == Background::Kind::solid)   // pixels and dither leave a flat colour as it is
    {
        h.image = {};
        g.fillAll (bg.base.withAlpha (1.0f));
    }
    else
    {
        // A moving background renders at quarter resolution; its lights have no edges, so it looks the same. Pixels
        // or dither on it have edges, so then it stays at full resolution.
        const auto quarter = h.moving() && ! h.post.aimsAt (PostSpec::Effect::pixel, PostSpec::Kind::background)
                                        && ! h.post.aimsAt (PostSpec::Effect::dither, PostSpec::Kind::background);
        const auto scale = quarter ? physical / 4.0f : physical;
        // The field's one image, rendered again only when it no longer covers this window (or the field resized).
        const auto f = field();
        const juce::Rectangle<float> area (origin(), origin() + juce::Point<float> ((float) window.getWidth(), (float) window.getHeight()));
        if (! h.image.isValid() || h.imageScale != scale || ! h.imageRegion.contains (area)
            || h.imageField != juce::Point<float> (f.getWidth(), f.getHeight()))
            h.render (scale, physical);
        juce::Graphics::ScopedSaveState state (g);
        g.setOpacity (1.0f);   // images draw at the current colour's opacity
        g.setImageResamplingQuality (quarter ? juce::Graphics::highResamplingQuality : juce::Graphics::lowResamplingQuality);
        g.drawImageTransformed (h.image, juce::AffineTransform::scale (1.0f / h.imageScale).translated (h.imageRegion.getPosition() - origin()));
    }

    if (bg.grain > 0.0f)
    {
        juce::Graphics::ScopedSaveState state (g);
        g.setFillType (juce::FillType (RenderCaches::grain(), juce::AffineTransform::scale (1.0f / physical)));
        g.setOpacity (juce::jlimit (0.0f, 1.0f, bg.grain));
        g.fillRect (window.getLocalBounds());
    }
}

//==============================================================================
namespace RenderCaches
{
namespace
{
using Key = std::tuple<int, int, int, int, int, int, int>;   // w, h, radius, blur or inset, kind, x, y
std::map<Key, Mask>& masks()
{
    static std::map<Key, Mask> map;
    return map;
}
size_t bytes = 0;
} // namespace

void blur (juce::Image& image, float sigma)
{
    // Three box passes of radius r give a variance of ((2r + 1)² − 1) / 4.
    const auto r = juce::roundToInt ((std::sqrt (4 * sigma * sigma + 1) - 1) / 2);
    if (r < 1 || ! image.isValid())
        return;
    juce::Image::BitmapData d (image, juce::Image::BitmapData::readWrite);
    const auto channels = d.pixelStride;   // premultiplied: blurring the bytes keeps colour and alpha together
    std::vector<int> line ((size_t) std::max (d.width, d.height) * (size_t) channels);
    const auto pass = [&] (int count, int length, auto&& at)
    {
        for (int i = 0; i < count; ++i)
            for (int repeat = 0; repeat < 3; ++repeat)
            {
                for (int j = 0; j < length; ++j)
                    for (int c = 0; c < channels; ++c)
                        line[(size_t) (j * channels + c)] = at (i, j)[c];
                for (int c = 0; c < channels; ++c)
                {
                    int sum = 0;
                    for (int j = -r; j <= r; ++j)
                        sum += line[(size_t) (juce::jlimit (0, length - 1, j) * channels + c)];
                    for (int j = 0; j < length; ++j)
                    {
                        at (i, j)[c] = (juce::uint8) (sum / (2 * r + 1));
                        sum += line[(size_t) (std::min (length - 1, j + r + 1) * channels + c)]
                             - line[(size_t) (std::max (0, j - r) * channels + c)];
                    }
                }
            }
    };
    pass (d.height, d.width, [&] (int y, int x) { return d.getPixelPointer (x, y); });
    pass (d.width, d.height, [&] (int x, int y) { return d.getPixelPointer (x, y); });
}

const Mask& mask (int w, int h, float radius, float blur, bool inner, int offset)
{
    const Key key { w, h, juce::roundToInt (radius * 4), juce::roundToInt (blur * 4), inner ? 1 : 0, inner ? offset : 0, 0 };
    auto& map = masks();
    if (const auto found = map.find (key); found != map.end())
        return found->second;
    if (bytes > (size_t) 64 << 20)
        clear();

    // A Gaussian reaches about 3 sigma (1.5 × the blur); inner masks also leave room for the shading's offset.
    const auto pad = (int) std::ceil (blur * 1.5f) + 2 + (inner ? std::abs (offset) : 0);
    Mask m { juce::Image (juce::Image::SingleChannel, w + 2 * pad, h + 2 * pad, true, juce::SoftwareImageType()), { pad, pad } };
    {
        juce::Graphics g (m.image);
        juce::Path shape;
        shape.addRoundedRectangle (juce::Rectangle<float> ((float) pad, (float) pad, (float) w, (float) h), radius);
        if (inner)
        {
            shape.addRectangle (m.image.getBounds().toFloat());
            shape.setUsingNonZeroWinding (false);
        }
        g.setColour (juce::Colours::white);
        g.fillPath (shape);
    }
    RenderCaches::blur (m.image, blur / 2);
    m.image = juce::NativeImageType().convert (m.image);   // drawn by the GPU from here on
    bytes += (size_t) m.image.getWidth() * (size_t) m.image.getHeight();
    return map.emplace (key, std::move (m)).first->second;
}

const Mask& band (int w, int h, float radius, float inset, juce::Point<float> shift)
{
    const Key key { w, h, juce::roundToInt (radius * 4), juce::roundToInt (inset * 4), 2, juce::roundToInt (shift.x * 4), juce::roundToInt (shift.y * 4) };
    shift = { (float) std::get<5> (key) / 4, (float) std::get<6> (key) / 4 };   // the shift the key stands for
    auto& map = masks();
    if (const auto found = map.find (key); found != map.end())
        return found->second;
    if (bytes > (size_t) 64 << 20)
        clear();

    Mask m { juce::Image (juce::Image::SingleChannel, std::max (1, w), std::max (1, h), true, juce::SoftwareImageType()), {} };
    {
        juce::Graphics g (m.image);
        juce::Path shape;
        shape.addRoundedRectangle (juce::Rectangle<float> ((float) w, (float) h).reduced (inset), std::max (0.0f, radius - inset));
        auto uncovered = shape;
        uncovered.addPath (shape, juce::AffineTransform::translation (shift));
        uncovered.setUsingNonZeroWinding (false);
        g.reduceClipRegion (shape);
        g.setColour (juce::Colours::white);
        g.fillPath (uncovered);
    }
    m.image = juce::NativeImageType().convert (m.image);   // drawn by the GPU from here on
    bytes += (size_t) m.image.getWidth() * (size_t) m.image.getHeight();
    return map.emplace (key, std::move (m)).first->second;
}

const juce::Image& grain()
{
    // Overlay-like noise: lighter and darker than the middle in equal measure, the same every run. White and black
    // are the effect itself, not theme colours (as in the prototype).
    static const juce::Image tile = []
    {
        juce::Image image (juce::Image::ARGB, 128, 128, true);
        juce::Random random (20261203);
        for (int y = 0; y < 128; ++y)
            for (int x = 0; x < 128; ++x)
            {
                const auto v = random.nextFloat() * 2 - 1;
                image.setPixelAt (x, y, (v > 0 ? juce::Colours::white : juce::Colours::black).withAlpha (std::abs (v) * 0.5f));
            }
        return image;
    }();
    return tile;
}

size_t size()
{
    return masks().size();
}

void clear()
{
    masks().clear();
    bytes = 0;
}
} // namespace RenderCaches
} // namespace wwd
