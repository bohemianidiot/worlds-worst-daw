#include <set>

#include "RenderCaches.h"
#include "PostEffect.h"
#include "platform/Platform.h"

namespace wwd
{
namespace
{
std::map<const juce::Component*, Backdrop*>& backdrops()
{
    static std::map<const juce::Component*, Backdrop*> map;
    return map;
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

} // namespace

/** The background, ready to evaluate at many points of a w × h field: base or gradient, then each light blended by
    screen on a dark base and multiply on a light one. Falloff: `a` at the centre, 60% of it at `spread`, nothing at
    the radius. The per-light constants are worked out once, so a whole image costs a few multiplies per light. */
class FieldColours
{
public:
    FieldColours (const Background& b, const std::vector<Background::Light>& lights, float w, float h)
        : bg (b), width (w), height (h), screen (luminance (b.base) < 0.5f), spread (juce::jlimit (0.05f, 0.9f, b.spread))
    {
        const auto big = std::max (w, h);
        if (b.kind == Background::Kind::freeform)
            for (const auto& L : lights)
            {
                const auto reach = std::max (1e-6f, L.r * big);
                spots.push_back ({ L.x * w, L.y * h, 1.0f / (reach * reach), L.a,
                                   L.colour.getFloatRed(), L.colour.getFloatGreen(), L.colour.getFloatBlue() });
            }
        if (b.kind == Background::Kind::gradient)
        {
            const auto a = juce::degreesToRadians (b.gradientAngle);
            dx = std::sin (a);
            dy = -std::cos (a);
            const auto half = (std::abs (w * dx) + std::abs (h * dy)) / 2;
            along = 1.0f / std::max (1e-6f, 2 * half);
        }
    }

    /** Red, green and blue (0–1) at (x, y). */
    std::array<float, 3> at (float x, float y) const
    {
        auto c = bg.base;
        if (bg.kind == Background::Kind::gradient)
            c = gradientAt (bg.stops, ((x - width / 2) * dx + (y - height / 2) * dy) * along + 0.5f);
        float r = c.getFloatRed(), g = c.getFloatGreen(), b = c.getFloatBlue();
        for (const auto& s : spots)
        {
            const auto d2 = ((x - s.x) * (x - s.x) + (y - s.y) * (y - s.y)) * s.inv2;
            if (d2 >= 1.0f)
                continue;
            const auto d = std::sqrt (d2);
            const auto a = s.a * (d < spread ? 1.0f - 0.4f * d / spread : 0.6f * (1.0f - d) / (1.0f - spread));
            const auto lr = s.r * a, lg = s.g * a, lb = s.b * a;
            if (screen)
            {
                r = 1 - (1 - r) * (1 - lr); g = 1 - (1 - g) * (1 - lg); b = 1 - (1 - b) * (1 - lb);
            }
            else
            {
                r *= 1 - a + lr; g *= 1 - a + lg; b *= 1 - a + lb;
            }
        }
        return { r, g, b };
    }

private:
    struct Spot { float x, y, inv2, a, r, g, b; };
    const Background& bg;
    float width, height;
    bool screen;
    float spread;
    float dx = 0, dy = 0, along = 0;
    std::vector<Spot> spots;
};

namespace
{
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
double clockFrozen = 0.0;   // where it stands: kept while the lights stay still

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
    if (const auto now = h.window.getScreenBounds().toFloat(); now.getX() > -30000.0f)   // not asked of the system: every surface comes here
        h.lastField = now;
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
    colours.reset();
    drawn.clear();
    moveLights();
    image = {};
    glassLevels.clear();
    // The field's host animates it for every window.
    if (moving() && &host() == this)
    {
        if (! isTimerRunning())
            clockStart() = juce::Time::getMillisecondCounterHiRes() - clockFrozen;   // on from where they stood
        startTimerHz (15);   // it drifts: nobody sees more (graphics.md "Cost")
    }
    else
        stopTimer();
    window.repaint();
}

bool Backdrop::moving() const { return drifts() && ! host().background.still; }

bool Backdrop::drifts() const
{
    const auto& b = host().background;
    return b.kind == Background::Kind::freeform && b.motion > 0.0f && ! b.lights.empty();
}

void Backdrop::timerCallback()
{
    if (&host() != this)
        return stopTimer();
    // Not repainted while nobody can see them.
    const auto* peer = window.getPeer();
    const auto now = juce::Time::getMillisecondCounterHiRes();
    clockFrozen = now - clockStart();
    if (peer == nullptr || peer->isMinimised() || platform::otherAppFullscreen())
        return;
    moveLights();
    if (! hasMoved())
        return;
    image = {};
    glassLevels.clear();
    repaintAll();   // the background is under everything, so every window whole
}

bool Backdrop::hasMoved()
{
    // Slow lights change nothing you'd see from one tick to the next, and a whole window costs the same whatever changed:
    // it's drawn when some part of it is over two levels of 255 off, about 6 times a second in Lava (graphics.md "Cost").
    constexpr int across = 32, down = 18;   // the lights are far wider than one of these
    const FieldColours now (background, lights, (float) across, (float) down);
    std::vector<std::array<float, 3>> seen;
    seen.reserve ((size_t) (across * down));
    auto most = 0.0f;
    for (int y = 0; y < down; ++y)
        for (int x = 0; x < across; ++x)
        {
            seen.push_back (now.at ((float) x + 0.5f, (float) y + 0.5f));
            if (drawn.size() >= seen.size())
                for (size_t c = 0; c < 3; ++c)
                    most = std::max (most, std::abs (seen.back()[c] - drawn[seen.size() - 1][c]));
        }
    if (drawn.size() == seen.size() && most <= 2.5f / 255.0f)
        return false;
    drawn = std::move (seen);
    return true;
}

void Backdrop::moveLights()
{
    lights = background.lights;
    if (! drifts())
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
    // Of the lights at rest: a surface's shading, a shadow's colour and a panel's picture stay as they are while the
    // lights drift. Worked out once, not per call: every surface asks for the colour behind it.
    if (h.colours == nullptr || h.coloursField != juce::Point<float> (f.getWidth(), f.getHeight()))
    {
        h.colours = std::make_unique<FieldColours> (h.background, h.background.lights, f.getWidth(), f.getHeight());
        h.coloursField = { f.getWidth(), f.getHeight() };
    }
    const auto [r, g, b] = h.colours->at (at.x, at.y);
    return juce::Colour::fromFloatRGBA (r, g, b, 1.0f);
}

std::optional<float> Backdrop::lightAngle() const
{
    const auto& h = host();
    if (h.background.kind != Background::Kind::freeform)
        return {};
    for (const auto& L : h.background.lights)   // at rest, as colourAt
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

juce::Image Backdrop::fieldImage (juce::Rectangle<float> region, float scale, float saturate) const
{
    const auto f = field();
    const FieldColours palette (background, lights, f.getWidth(), f.getHeight());
    juce::Image out (juce::Image::ARGB, std::max (1, juce::roundToInt (region.getWidth() * scale)),
                     std::max (1, juce::roundToInt (region.getHeight() * scale)), false, juce::SoftwareImageType());
    juce::Image::BitmapData data (out, juce::Image::BitmapData::writeOnly);
    const auto byte = [] (float v) { return (juce::uint8) juce::jlimit (0, 255, juce::roundToInt (v * 255.0f)); };
    const auto saturated = std::abs (saturate - 1.0f) > 0.01f;
    for (int y = 0; y < data.height; ++y)
    {
        const auto fy = region.getY() + ((float) y + 0.5f) / scale;
        auto* pixel = reinterpret_cast<juce::PixelARGB*> (data.getLinePointer (y));
        for (int x = 0; x < data.width; ++x, ++pixel)
        {
            auto [r, g, b] = palette.at (region.getX() + ((float) x + 0.5f) / scale, fy);
            if (saturated)
            {
                const auto l = Post::luma (r, g, b);
                const auto sat = [&] (float c) { return juce::jlimit (0.0f, 1.0f, l + (c - l) * saturate); };
                r = sat (r); g = sat (g); b = sat (b);
            }
            pixel->setARGB (255, byte (r), byte (g), byte (b));
        }
    }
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

    auto level = h.fieldImage (h.imageRegion, levelScale, saturate);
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
        // A background that drifts is rendered about 160 px wide and stretched, whatever the window's size or the display's
        // scale; its lights have no edges, so it looks the same. Pixels or dither on it have edges, so then it stays
        // at full resolution.
        const auto small = h.drifts() && ! h.post.aimsAt (PostSpec::Effect::pixel, PostSpec::Kind::background)
                                      && ! h.post.aimsAt (PostSpec::Effect::dither, PostSpec::Kind::background);
        // The field's one image, rendered again only when it no longer covers this window (or the field resized).
        const auto f = field();
        const auto scale = small ? std::min (0.25f, 160.0f / std::max (1.0f, f.getWidth())) : physical;
        const juce::Rectangle<float> area (origin(), origin() + juce::Point<float> ((float) window.getWidth(), (float) window.getHeight()));
        if (! h.image.isValid() || h.imageScale != scale || ! h.imageRegion.contains (area)
            || h.imageField != juce::Point<float> (f.getWidth(), f.getHeight()))
            h.render (scale, physical);
        juce::Graphics::ScopedSaveState state (g);
        g.setOpacity (1.0f);   // images draw at the current colour's opacity
        g.setImageResamplingQuality (small ? juce::Graphics::mediumResamplingQuality : juce::Graphics::lowResamplingQuality);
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

void saturate (juce::Image& image, float amount)
{
    if (std::abs (amount - 1.0f) <= 0.01f)
        return;
    const juce::Image::BitmapData data (image, juce::Image::BitmapData::readWrite);
    for (int y = 0; y < data.height; ++y)
        for (int x = 0; x < data.width; ++x)
        {
            const auto c = data.getPixelColour (x, y);
            const auto r = c.getFloatRed(), g = c.getFloatGreen(), b = c.getFloatBlue();
            const auto l = Post::luma (r, g, b);
            const auto sat = [&] (float v) { return juce::jlimit (0.0f, 1.0f, l + (v - l) * amount); };
            data.setPixelColour (x, y, juce::Colour::fromFloatRGBA (sat (r), sat (g), sat (b), c.getFloatAlpha()));
        }
}

void blur (juce::Image& image, float sigma)
{
    // Three box passes of radius r give a variance of ((2r + 1)² − 1) / 4.
    const auto r = juce::roundToInt ((std::sqrt (4 * sigma * sigma + 1) - 1) / 2);
    if (r < 1 || ! image.isValid())
        return;
    juce::Image::BitmapData d (image, juce::Image::BitmapData::readWrite);
    const auto channels = d.pixelStride;   // premultiplied: blurring the bytes keeps colour and alpha together
    const auto window = 2 * r + 1;
    std::vector<int> line ((size_t) std::max (d.width, d.height) * (size_t) channels);
    // One row or column: `length` pixels from `first`, `step` bytes apart, blurred in place.
    const auto pass = [&] (juce::uint8* first, int length, int step)
    {
        for (int repeat = 0; repeat < 3; ++repeat)
        {
            for (int j = 0; j < length; ++j)
                for (int c = 0; c < channels; ++c)
                    line[(size_t) (j * channels + c)] = first[j * step + c];
            for (int c = 0; c < channels; ++c)
            {
                int sum = 0;
                for (int j = -r; j <= r; ++j)
                    sum += line[(size_t) (juce::jlimit (0, length - 1, j) * channels + c)];
                for (int j = 0; j < length; ++j)
                {
                    first[j * step + c] = (juce::uint8) (sum / window);
                    sum += line[(size_t) (std::min (length - 1, j + r + 1) * channels + c)]
                         - line[(size_t) (std::max (0, j - r) * channels + c)];
                }
            }
        }
    };
    for (int y = 0; y < d.height; ++y)
        pass (d.getLinePointer (y), d.width, d.pixelStride);
    for (int x = 0; x < d.width; ++x)
        pass (d.getPixelPointer (x, 0), d.height, d.lineStride);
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

namespace
{
/** A graphics context that draws nothing and hashes every command, in physical pixels from the area's top-left,
    rounded to 1/64 px, so the same surface hashes alike wherever it sits. */
class DrawingHash final : public juce::LowLevelGraphicsContext
{
public:
    juce::uint64 hash = 14695981039346656037ull;   // FNV-1a

    bool isVectorDevice() const override { return false; }
    void setOrigin (juce::Point<int> o) override { addTransform (juce::AffineTransform::translation (o.toFloat())); }
    void addTransform (const juce::AffineTransform& t) override { state.transform = t.followedBy (state.transform); }
    float getPhysicalPixelScaleFactor() const override { return state.transform.getDeterminant() > 0 ? std::sqrt (state.transform.getDeterminant()) : 1.0f; }

    bool clipToRectangle (const juce::Rectangle<int>& r) override { add (1); add (r.toFloat()); return true; }
    bool clipToRectangleList (const juce::RectangleList<int>& list) override { add (2); for (auto r : list) add (r.toFloat()); return true; }
    void excludeClipRectangle (const juce::Rectangle<int>& r) override { add (3); add (r.toFloat()); }
    void clipToPath (const juce::Path& p, const juce::AffineTransform& t) override { add (4); add (p, t); }
    void clipToImageAlpha (const juce::Image& i, const juce::AffineTransform& t) override { add (5); add (i, t); }
    bool clipRegionIntersects (const juce::Rectangle<int>&) override { return true; }
    juce::Rectangle<int> getClipBounds() const override { return { -(1 << 20), -(1 << 20), 1 << 21, 1 << 21 }; }
    bool isClipEmpty() const override { return false; }

    void saveState() override { add (6); saved.push_back (state); }
    void restoreState() override { add (7); if (! saved.empty()) { state = saved.back(); saved.pop_back(); } }
    void beginTransparencyLayer (float opacity) override { add (8); add (opacity); }
    void endTransparencyLayer() override { add (9); }

    void setFill (const juce::FillType& f) override { state.fill = f; }
    void setOpacity (float o) override { state.fill.setOpacity (o); }
    void setInterpolationQuality (juce::Graphics::ResamplingQuality q) override { add (10); add ((int) q); }

    void fillAll() override { add (18); addFill(); }   // what's filled is the clip, hashed already (a mask through clipToImageAlpha)
    void fillRect (const juce::Rectangle<int>& r, bool replace) override { add (11); add ((int) replace); add (r.toFloat()); addFill(); }
    void fillRect (const juce::Rectangle<float>& r) override { add (12); add (r); addFill(); }
    void fillRectList (const juce::RectangleList<float>& list) override { add (13); for (auto r : list) add (r); addFill(); }
    void fillPath (const juce::Path& p, const juce::AffineTransform& t) override { add (14); add (p, t); addFill(); }
    void drawImage (const juce::Image& i, const juce::AffineTransform& t) override { add (15); add (i, t); addFill(); }
    void drawLine (const juce::Line<float>& l) override { add (16); add (l.getStart()); add (l.getEnd()); addFill(); }
    void setFont (const juce::Font& f) override { font = f; }
    const juce::Font& getFont() override { return font; }
    void drawGlyphs (juce::Span<const uint16_t> glyphs, juce::Span<const juce::Point<float>> at, const juce::AffineTransform& t) override
    {
        add (17);
        add (font.getHeight());
        add (font.getTypefacePtr().get());
        for (auto glyph : glyphs) add ((int) glyph);
        for (auto p : at) add (p.transformedBy (t));
        addFill();
    }
    uint64_t getFrameId() const override { return 0; }

private:
    struct State { juce::AffineTransform transform; juce::FillType fill; };
    State state;
    std::vector<State> saved;
    juce::Font font { juce::FontOptions() };

    void add (juce::uint64 v)
    {
        for (int i = 0; i < 8; ++i)
            hash = (hash ^ ((v >> (8 * i)) & 0xff)) * 1099511628211ull;
    }
    void add (int v) { add ((juce::uint64) (juce::int64) v); }
    void add (float v) { add ((juce::uint64) (juce::int64) std::llround ((double) v * 64.0)); }
    void add (const void* p) { add ((juce::uint64) reinterpret_cast<std::uintptr_t> (p)); }
    void add (juce::Point<float> p) { p = p.transformedBy (state.transform); add (p.x); add (p.y); }
    void add (juce::Rectangle<float> r) { add (r.getTopLeft()); add (r.getBottomRight()); }
    void add (const juce::AffineTransform& t)
    {
        const auto full = t.followedBy (state.transform);
        for (auto v : { full.mat00, full.mat01, full.mat02, full.mat10, full.mat11, full.mat12 }) add (v);
    }
    void add (const juce::Path& p, const juce::AffineTransform& t)
    {
        add ((int) p.isUsingNonZeroWinding());
        for (juce::Path::Iterator i (p); i.next();)
        {
            add ((int) i.elementType);
            // Only the points this element uses: the others still hold an earlier element's.
            const auto points = i.elementType == juce::Path::Iterator::cubicTo     ? 3
                              : i.elementType == juce::Path::Iterator::quadraticTo ? 2
                              : i.elementType == juce::Path::Iterator::closePath   ? 0 : 1;
            const std::pair<float, float> xy[] { { i.x1, i.y1 }, { i.x2, i.y2 }, { i.x3, i.y3 } };
            for (int n = 0; n < points; ++n)
                add (juce::Point<float> (xy[n].first, xy[n].second).transformedBy (t));
        }
    }
    void add (const juce::Image& i, const juce::AffineTransform& t)
    {
        add (i.getPixelData().get());   // cached masks only: they live as long as the surfaces drawn from them
        add (i.getWidth());
        add (i.getHeight());
        add (t);
    }
    void addFill()
    {
        const auto& f = state.fill;
        add ((juce::uint64) f.colour.getARGB());
        add (f.getOpacity());
        if (f.isGradient())
        {
            const auto& gr = *f.gradient;
            add ((int) gr.isRadial);
            add (gr.point1.transformedBy (f.transform));
            add (gr.point2.transformedBy (f.transform));
            for (int i = 0; i < gr.getNumColours(); ++i)
            {
                add ((juce::uint64) gr.getColour (i).getARGB());
                add ((float) gr.getColourPosition (i));
            }
        }
        if (f.isTiledImage())
            add (f.image, f.transform);
    }
};

struct Surface { juce::Image image; };
size_t surfaceBytes = 0;   // their own budget: going over lets go of the surfaces only, never the masks
int generation = 0;        // counts clear(): a key made across one holds freed masks' addresses
std::map<juce::uint64, Surface>& surfaces()
{
    static std::map<juce::uint64, Surface> map;
    return map;
}
struct Frame { juce::Image parts[3][3]; };   // rows, columns; a side that isn't stretched has only its first
std::map<juce::uint64, Frame>& frames()
{
    static std::map<juce::uint64, Frame> map;
    return map;
}
std::set<juce::uint64>& seenOnce()
{
    static std::set<juce::uint64> set;
    return set;
}
} // namespace

void paintFrame (juce::Graphics& g, juce::Rectangle<int> box, const juce::AffineTransform& toLocal, juce::uint64 key, int corner, int reach, bool hollow,
                 const std::function<void (juce::Graphics&, juce::Rectangle<int>)>& draw)
{
    const auto onCpu = dynamic_cast<juce::LowLevelGraphicsSoftwareRenderer*> (&g.getInternalContext()) != nullptr;
    // A side long enough is drawn as two corners and one stretched pixel; a shorter one whole.
    const auto least = 2 * corner + 1, ends = corner + reach;
    const auto w = std::min (box.getWidth(), least), h = std::min (box.getHeight(), least);
    const auto split = [&] (int length) { return length == least ? std::array { ends, 1, ends } : std::array { length + 2 * reach, 0, 0 }; };
    const auto columns = split (w), rows = split (h);
    KeyHash hash;
    hash.hash = key;
    for (const auto v : { w, h, (int) onCpu })
        hash.add ((juce::uint32) v);

    auto& map = frames();
    auto found = map.find (hash.hash);
    if (found == map.end())
    {
        if (bytes > (size_t) 64 << 20)
            clear();
        const auto make = [onCpu] (int width, int height)
        {
            return onCpu ? juce::Image (juce::Image::ARGB, width, height, true, juce::SoftwareImageType())
                         : juce::Image (juce::Image::ARGB, width, height, true, juce::NativeImageType());
        };
        auto whole = make (w + 2 * reach, h + 2 * reach);
        {
            juce::Graphics ig (whole);
            ig.addTransform (juce::AffineTransform::scale (1.0f / toLocal.getScaleFactor()));
            draw (ig, { reach, reach, w, h });
        }
        Frame frame;
        for (int row = 0, y = 0; row < 3 && rows[(size_t) row] > 0; y += rows[(size_t) row++])
            for (int column = 0, x = 0; column < 3 && columns[(size_t) column] > 0; x += columns[(size_t) column++])
            {
                auto& part = frame.parts[row][column];
                part = make (columns[(size_t) column], rows[(size_t) row]);
                juce::Graphics pg (part);
                pg.drawImageAt (whole, -x, -y);
                bytes += (size_t) part.getWidth() * (size_t) part.getHeight() * 4;
            }
        found = map.emplace (hash.hash, std::move (frame)).first;
    }

    const auto clip = g.getClipBounds().toFloat();
    juce::Graphics::ScopedSaveState state (g);
    g.setOpacity (1.0f);   // images draw at the current colour's opacity
    g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);   // pixel for pixel, or one pixel's colour along a side
    const auto place = [reach, ends] (int from, int length, int part, int size)
    {
        return part == 0 ? std::pair { from - reach, size } : part == 1 ? std::pair { from - reach + ends, length + 2 * reach - 2 * ends }
                                                                        : std::pair { from + length + reach - ends, size };
    };
    for (int row = 0; row < 3 && rows[(size_t) row] > 0; ++row)
        for (int column = 0; column < 3 && columns[(size_t) column] > 0; ++column)
        {
            if (hollow && row == 1 && column == 1)
                continue;
            const auto& part = found->second.parts[row][column];
            const auto [x, width] = place (box.getX(), box.getWidth(), column, part.getWidth());
            const auto [y, height] = place (box.getY(), box.getHeight(), row, part.getHeight());
            const auto at = juce::AffineTransform::scale ((float) width / (float) part.getWidth(), (float) height / (float) part.getHeight())
                                .translated ((float) x, (float) y).followedBy (toLocal);
            if (part.getBounds().toFloat().transformedBy (at).intersects (clip))
                g.drawImageTransformed (part, at);
        }
}

juce::uint64 drawingKey (const juce::AffineTransform& toArea, const std::function<void (juce::Graphics&)>& paint)
{
    DrawingHash hash;
    {
        juce::Graphics g (hash);
        g.addTransform (toArea);
        paint (g);
    }
    return hash.hash;
}

void paintSurface (juce::Graphics& g, juce::Rectangle<float> area, float scale, const std::function<void (juce::Graphics&)>& paint)
{
    const auto w = juce::roundToInt (area.getWidth() * scale), h = juce::roundToInt (area.getHeight() * scale);
    if (w <= 0 || h <= 0)
        return;
    // Rendered the way the target renders (the GPU, or the CPU for a software image), so it's the same pixels.
    const auto onCpu = dynamic_cast<juce::LowLevelGraphicsSoftwareRenderer*> (&g.getInternalContext()) != nullptr;
    const auto toArea = juce::AffineTransform::translation (-area.getPosition()).scaled (scale);
    const auto before = generation;
    const auto key = drawingKey (toArea, paint) ^ ((juce::uint64) w << 40) ^ ((juce::uint64) h << 20) ^ (juce::uint64) onCpu;

    auto& map = surfaces();
    juce::Image image;
    if (auto found = map.find (key); found != map.end())
        image = found->second.image;
    else
    {
        auto& seen = seenOnce();
        if (seen.size() > 4096)
            seen.clear();   // a moving background makes every frame's surfaces new
        if (seen.insert (key).second)
            return paint (g);   // first use: drawn directly
        if (surfaceBytes > (size_t) 64 << 20)
        {
            map.clear();
            surfaceBytes = 0;
        }
        image = onCpu ? juce::Image (juce::Image::ARGB, w, h, true, juce::SoftwareImageType())
                      : juce::Image (juce::Image::ARGB, w, h, true, juce::NativeImageType());
        {
            juce::Graphics ig (image);
            ig.addTransform (toArea);
            paint (ig);
        }
        if (generation == before)
        {
            surfaceBytes += (size_t) w * (size_t) h * 4;
            map.emplace (key, Surface { image });
        }
    }
    juce::Graphics::ScopedSaveState state (g);
    g.setOpacity (1.0f);   // images draw at the current colour's opacity
    g.drawImageTransformed (image, juce::AffineTransform::scale (1.0f / scale).translated (area.getPosition()));
}

const juce::Image& grain()
{
    // Overlay-like noise: lighter and darker than the middle in equal measure, the same every run. White and black
    // are the effect itself, not theme colours (as in the prototype).
    static const juce::Image tile = []
    {
        constexpr int size = 512;   // the Mac draws each tile by itself: a small one is hundreds of draws a frame
        juce::Image image (juce::Image::ARGB, size, size, true);
        juce::Random random (20261203);
        for (int y = 0; y < size; ++y)
            for (int x = 0; x < size; ++x)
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
    return masks().size() + surfaces().size() + frames().size();
}

void clear()
{
    masks().clear();
    frames().clear();
    surfaces().clear();   // they may hold masks' pixels in their keys
    seenOnce().clear();
    bytes = surfaceBytes = 0;
    ++generation;
}
} // namespace RenderCaches
} // namespace wwd
