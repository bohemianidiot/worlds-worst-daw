#include "PanelPicture.h"
#include "platform/Platform.h"
#include "theme/RenderCaches.h"

namespace wwd
{
namespace
{
constexpr int quarter = 4;   // a glow has no edges: a quarter of the pixels each way looks the same

void clear (juce::Graphics& g, juce::Rectangle<int> area)
{
    auto& context = g.getInternalContext();
    context.setFill (juce::Colours::transparentBlack);
    context.fillRect (area, true);
    context.setFill (juce::Colours::black);
}

/** Draws the part of a picture that `g` wants, `toLocal` taking the picture's pixels there. The picture is changed in place
    at the next paint, so where the screen may still be reading it by then, the part goes out as a copy: else what's being
    drawn again shows half wiped (the Beat panel's flicker on the Mac, 2026-12-27). */
void drawPicture (juce::Graphics& g, const juce::Image& picture, const juce::AffineTransform& toLocal)
{
    if (! platform::readsPicturesLater())
        return g.drawImageTransformed (picture, toLocal);
    const auto part = g.getClipBounds().toFloat().transformedBy (toLocal.inverted()).getSmallestIntegerContainer().expanded (2).getIntersection (picture.getBounds());
    if (! part.isEmpty())
        g.drawImageTransformed (picture.getClippedImage (part).createCopy(), juce::AffineTransform::translation (part.getPosition()).followedBy (toLocal));
}

const juce::ImageType& imageType (bool onCpu)
{
    static const juce::SoftwareImageType software;
    static const juce::NativeImageType native;
    return onCpu ? static_cast<const juce::ImageType&> (software) : native;
}
} // namespace

bool PanelPicture::isWorthIt() const
{
    const auto* backdrop = Backdrop::of (&component);
    return panel.isGlass() || panel.postEffect().any() || (backdrop != nullptr && backdrop->moving());
}

std::optional<SurfaceLayers> PanelPicture::surfaceToPaint() const
{
    if (! drawing || panel.postEffect().tints())
        return SurfaceLayers::all;
    return panel.postEffect().any() ? std::nullopt : std::optional (SurfaceLayers::overGlass);
}

void PanelPicture::paintUnder (juce::Graphics& g) const
{
    if (! panel.postEffect().tints())
        panel.paintSurface (g, panel.postEffect().any() ? SurfaceLayers::all : SurfaceLayers::glass);
}

void PanelPicture::paint (juce::Graphics& g)
{
    if (! isWorthIt())
    {
        releaseResources();
        return component.paintEntireComponent (g, false);
    }
    const auto bounds = component.getLocalBounds();
    const auto physical = g.getInternalContext().getPhysicalPixelScaleFactor();
    const auto& top = *component.getTopLevelComponent();
    const auto corner = top.getLocalPoint (&component, juce::Point<float>()) * physical;
    const juce::Point<float> within (corner.x - std::floor (corner.x), corner.y - std::floor (corner.y));
    const auto size = (bounds.toFloat() * physical + within).getSmallestIntegerContainer();
    if (size.isEmpty())
        return;
    // Rendered the way the target renders (the GPU, or the CPU for a software image), so it's the same pixels.
    const auto cpu = dynamic_cast<juce::LowLevelGraphicsSoftwareRenderer*> (&g.getInternalContext()) != nullptr;
    if (art.isNull() || cpu != onCpu || art.getWidth() < size.getRight() || art.getHeight() < size.getBottom())
    {
        // A little larger than it needs, so dragging a panel's edge doesn't make a new one for each size.
        const auto room = [] (int v) { return (v / 128 + 1) * 128; };
        art = juce::Image (juce::Image::ARGB, room (size.getRight()), room (size.getBottom()), true, imageType (cpu));
        onCpu = cpu;
        art.setBackupEnabled (false);
        glow = {};
        stale = bounds;
    }
    // A picture the graphics card lost (it was reset, or the window moved to another) is drawn again.
    if (auto pixels = art.getPixelData())
        if (auto* backup = pixels->getBackupExtensions(); backup != nullptr && backup->needsBackup() && ! backup->canBackup())
            stale = bounds;
    const auto nowAt = top.getLocalArea (&component, bounds);
    const juce::Point<int> nowIn (top.getWidth(), top.getHeight());
    if (std::abs (scale - physical) > 1e-4f || place != nowAt || window != nowIn)
        stale = bounds;
    place = nowAt;
    window = nowIn;
    // A tint takes in the surface, and what glass shows moves with the background.
    if (panel.postEffect().tints() && panel.isGlass())
        stale = bounds;
    scale = physical;
    offset = within;

    // The surface first: it says what the panel's children sit on (their glass, and where their shadows are drawn).
    paintUnder (g);
    update();
    lay (g, juce::Graphics::lowResamplingQuality);   // pixel for pixel
}

void PanelPicture::lay (juce::Graphics& g, juce::Graphics::ResamplingQuality quality) const
{
    juce::Graphics::ScopedSaveState state (g);
    g.reduceClipRegion (component.getLocalBounds());
    g.setOpacity (1.0f);
    const auto toLocal = juce::AffineTransform::translation (-offset).scaled (1.0f / scale);
    if (glow.isValid())
    {
        g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
        drawPicture (g, glow, juce::AffineTransform::scale ((float) quarter).followedBy (toLocal));
    }
    g.setImageResamplingQuality (quality);
    drawPicture (g, art, toLocal);
}

void PanelPicture::paintLast (juce::Graphics& g)
{
    if (art.isNull() || scale <= 0.0f)
        return component.paintEntireComponent (g, false);
    paintUnder (g);
    lay (g, juce::Graphics::mediumResamplingQuality);
}

void PanelPicture::update()
{
    stale.clipTo (component.getLocalBounds());
    if (stale.isEmpty())
        return;
    const auto parts = std::exchange (stale, {});   // painting may ask for more
    const auto toImage = juce::AffineTransform::scale (scale).translated (offset);
    juce::RectangleList<int> pixels;
    for (const auto& part : parts)
        pixels.add (part.toFloat().transformedBy (toImage).getSmallestIntegerContainer());
    if (pixels.getNumRectangles() > 6)   // each is drawn on its own: past a few, all of them at once is less
        pixels = pixels.getBounds();

    drawing = true;
    {
        juce::Graphics g (art);
        for (const auto& part : pixels)
        {
            juce::Graphics::ScopedSaveState state (g);
            g.reduceClipRegion (part);
            clear (g, part);
            g.addTransform (toImage);
            component.paintEntireComponent (g, true);
        }
    }
    drawing = false;
    if (panel.postEffect().any())
        for (const auto& part : pixels)
            updateEffects (part);
    else
        glow = {};
}

void PanelPicture::updateEffects (juce::Rectangle<int> changed)
{
    const auto& effect = panel.postEffect();
    if (effect.tints())
    {
        const auto part = changed.getIntersection (art.getBounds());
        auto tinted = juce::SoftwareImageType().convert (art.getClippedImage (part));
        effect.tint (tinted);
        juce::Graphics g (art);
        g.reduceClipRegion (part);
        clear (g, part);
        g.drawImageAt (tinted, part.getX(), part.getY());
    }
    const auto reach = juce::roundToInt (std::ceil (effect.reach() * scale));
    if (reach == 0)
        return;
    if (glow.isNull())
    {
        glow = juce::Image (juce::Image::ARGB, art.getWidth() / quarter, art.getHeight() / quarter, true, imageType (onCpu));
        glow.setBackupEnabled (false);
    }
    // What changed glows as far as `reach`, and what glows into that is as far away again. Whole blocks of four.
    const auto whole = [this] (juce::Rectangle<int> r)
    {
        return juce::Rectangle<int>::leftTopRightBottom (r.getX() / quarter * quarter, r.getY() / quarter * quarter, (r.getRight() / quarter + 1) * quarter,
                                                         (r.getBottom() / quarter + 1) * quarter).getIntersection (art.getBounds());
    };
    const auto lit = whole (changed.expanded (reach).getIntersection (art.getBounds()));
    const auto from = whole (lit.expanded (reach).getIntersection (art.getBounds()));
    juce::Graphics g (glow);
    const auto target = lit / quarter;
    g.reduceClipRegion (target);
    clear (g, target);
    effect.paintGlow (g, art.getClippedImage (from), (from / quarter).toFloat(), scale);
}

bool PanelPicture::invalidateAll()
{
    stale = component.getLocalBounds();
    return true;
}

bool PanelPicture::invalidate (const juce::Rectangle<int>& area)
{
    stale.add (area);
    if (const auto reach = panel.postEffect().reach(); reach > 0.0f)   // its glow falls on what's beside it
        if (auto* parent = component.getParentComponent())
            parent->repaint (parent->getLocalArea (&component, area.expanded (juce::roundToInt (std::ceil (reach))).getIntersection (component.getLocalBounds())));
    return true;
}

void PanelPicture::releaseResources()
{
    art = {};
    glow = {};
}
} // namespace wwd
