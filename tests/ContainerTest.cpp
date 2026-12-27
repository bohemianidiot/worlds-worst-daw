#include "ui/Panel.h"
#include "ui/theme/Material.h"
#include "ui/theme/RenderCaches.h"
#include "ui/theme/ThemeManager.h"

// Corners, once for all (graphics.md "Containers"): nothing square outside a round corner, no shadow cut in a straight
// line, corners that share a centre, words and boxes on their lines. In every theme and mode, at every scaling.
namespace
{
/** Fills itself, or nothing: what a view does that runs to its box's edge. */
struct Filled final : juce::Component
{
    std::optional<juce::Colour> fill;
    void paint (juce::Graphics& g) override
    {
        if (fill)
            g.fillAll (*fill);
    }
};

/** A card holding a view that runs to its edge, as Properties holds its list, and with a header strip when asked. */
struct Card final : juce::Component
{
    Filled inside;
    bool header = false;
    Card() { addAndMakeVisible (inside); wwd::runToEdge (inside); }
    void resized() override { inside.setBounds (getLocalBounds()); }
    void paint (juce::Graphics& g) override
    {
        const auto& t = wwd::ThemeLookAndFeel::theme (*this);
        wwd::paintMaterial (g, getLocalBounds().toFloat(), t.material (wwd::MaterialRole::card), { t, this });
        if (header)   // starting short of the side, past the edge you drag, as Properties' does
            wwd::paintHeader (g, *this, t, getLocalBounds().removeFromTop (24).withTrimmedLeft (4).toFloat(), "arrangement/notes/portal");
    }
};

/** What a panel holds: a card on the box line, then a plain row of buttons, which paints nothing itself. */
struct Content final : juce::Component
{
    Filled back;
    Card card;
    juce::Component row;
    juce::TextButton one, two;
    Content()
    {
        for (juce::Component* c : std::initializer_list<juce::Component*> { &back, &card, &row })
            addAndMakeVisible (c);
        row.addAndMakeVisible (one);
        row.addAndMakeVisible (two);
    }
    void resized() override
    {
        back.setBounds (getLocalBounds());
        card.setBounds (getLocalBounds().removeFromTop (getHeight() / 2));
        row.setBounds (10, getHeight() / 2 + 16, 150, 24);   // no taller than its buttons: it would cut their shadows
        one.setBounds (0, 0, 60, 24);
        two.setBounds (80, 0, 60, 24);
    }
};

/** A window as the app lays it out: a holder that paints nothing, just big enough for its panels. */
struct Window final : juce::Component
{
    juce::Component holder;
    Content content, other;
    wwd::Panel panel, second;

    Window (const wwd::Theme& t) : panel (wwd::Zone::mixer, "Hold", content), second (wwd::Zone::devices, "Next", other)
    {
        addAndMakeVisible (holder);
        holder.addAndMakeVisible (panel);
        holder.addAndMakeVisible (second);
        setSize (420, 200);
        holder.setBounds (getLocalBounds().reduced (std::max (8, t.gap)));
        const auto half = (holder.getWidth() - t.gap) / 2;
        panel.setBounds (holder.getLocalBounds().withWidth (half));
        second.setBounds (holder.getLocalBounds().withTrimmedLeft (half + t.gap));
    }
    void paint (juce::Graphics& g) override
    {
        g.fillAll (wwd::ThemeLookAndFeel::window().getTheme().background.base.withAlpha (1.0f));
        wwd::paintOutsideLayers (g, *this);
    }

    juce::Image image (float scale)
    {
        juce::Image out (juce::Image::RGB, juce::roundToInt ((float) getWidth() * scale), juce::roundToInt ((float) getHeight() * scale), true, juce::SoftwareImageType());
        for (int pass = 0; pass < 2; ++pass)   // a shadow reaches its host the frame after its surface first paints
        {
            juce::Graphics g (out);
            g.addTransform (juce::AffineTransform::scale (scale));
            paintEntireComponent (g, false);
        }
        return out;
    }
    juce::Rectangle<float> shapeOf (const juce::Component& c, float scale) const { return getLocalArea (&c, c.getLocalBounds()).toFloat() * scale; }
};

/** How far (x, y) is outside a rounded box: negative inside it. */
float outsideBy (juce::Rectangle<float> box, float radius, float x, float y)
{
    radius = std::min ({ radius, box.getWidth() / 2, box.getHeight() / 2 });
    const auto dx = std::abs (x - box.getCentreX()) - box.getWidth() / 2 + radius;
    const auto dy = std::abs (y - box.getCentreY()) - box.getHeight() / 2 + radius;
    return std::hypot (std::max (dx, 0.0f), std::max (dy, 0.0f)) + std::min (std::max (dx, dy), 0.0f) - radius;
}

/** An image as plain numbers: these tests look at some hundred million pixels. */
struct Pixels
{
    int w, h;
    std::vector<std::array<int, 3>> all;

    explicit Pixels (const juce::Image& image) : w (image.getWidth()), h (image.getHeight()), all ((size_t) (w * h))
    {
        const juce::Image::BitmapData data (image, juce::Image::BitmapData::readOnly);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                const auto c = data.getPixelColour (x, y);
                all[(size_t) (y * w + x)] = { c.getRed(), c.getGreen(), c.getBlue() };
            }
    }
};

int levels (const std::array<int, 3>& a, const std::array<int, 3>& b)
{
    return std::max ({ std::abs (a[0] - b[0]), std::abs (a[1] - b[1]), std::abs (a[2] - b[2]) });
}

/** The longest straight line where neighbouring pixels jump by more than 3 levels (two, and one for the rounding of a
    stack of shadows) beyond how the colour was already changing there, looking only at pixels `counts` lets through: a cut, never a shadow's own slope. */
int longestCut (const Pixels& p, const std::function<bool (float, float)>& counts, juce::String& where)
{
    std::vector<char> seen (p.all.size());
    for (int y = 0; y < p.h; ++y)
        for (int x = 0; x < p.w; ++x)
            seen[(size_t) (y * p.w + x)] = counts ((float) x + 0.5f, (float) y + 0.5f);
    int longest = 0;
    for (const bool upright : { false, true })
    {
        const auto along = upright ? p.h : p.w, across = upright ? p.w : p.h, step = upright ? 1 : p.w;
        for (int line = 1; line + 2 < across; ++line)
            for (int i = 0, run = 0; i < along; ++i)
            {
                const auto* s = seen.data() + (upright ? i * p.w + line : line * p.w + i);
                const auto* c = p.all.data() + (s - seen.data());
                const auto cut = s[-step] && s[0] && s[step] && s[2 * step]
                                 && levels (c[0], c[step]) > 3 + std::max (levels (c[-step], c[0]), levels (c[step], c[2 * step]));
                run = cut ? run + 1 : 0;
                if (run > longest)
                {
                    longest = run;
                    where = (upright ? "x " : "y ") + juce::String (line) + " to " + juce::String (i);
                }
            }
    }
    return longest;
}

/** Several tests rather than one, so the test app's parts (TestMain.cpp) share the drawing out: `scale` draws every
    theme and mode at that scaling, `gaps` the gap and corner sizes, neither works out the curves alone. */
class ContainerTest final : public juce::UnitTest
{
public:
    ContainerTest (const juce::String& part, std::optional<float> s, bool g = false)
        : UnitTest ("Containers: " + part, "WorldsWorstDAW"), scale (s), gaps (g) {}

    void wear (const wwd::ThemeFile& file, const juce::String& variant, std::optional<int> gap, std::optional<int> corners)
    {
        auto edit = std::make_unique<juce::DynamicObject>();
        juce::var draft (edit.release());
        if (variant.isNotEmpty())
            wwd::themeJson::set (draft, "variant", variant);
        if (gap)
            wwd::themeJson::set (draft, "layout/gap", *gap);
        if (corners)
            wwd::themeJson::set (draft, "materials/panel/radius", *corners);
        std::vector<wwd::ThemeFile> chain { wwd::ThemeManager::graphiteFile() };
        if (file.name != "Graphite")
            chain.push_back (file);
        wwd::RenderCaches::clear();
        wwd::ThemeLookAndFeel::window().apply (wwd::resolveTheme (chain, draft));
    }

    void check (const juce::String& name, float at)
    {
        const auto what = name + " at " + juce::String (juce::roundToInt (at * 100)) + "%: ";
        Window w (wwd::ThemeLookAndFeel::window().getTheme());
        const Pixels before (w.image (at));

        const auto& zone = wwd::ThemeLookAndFeel::theme (w.panel);
        const auto panelLook = wwd::panelMaterial (zone);
        const auto panel = w.shapeOf (w.panel, at), second = w.shapeOf (w.second, at);
        const auto radius = panelLook.radius * at, secondRadius = wwd::panelMaterial (wwd::ThemeLookAndFeel::theme (w.second)).radius * at;

        // No cuts: out among the panels, and inside the first one round its row of buttons.
        juce::String where;
        const auto outside = longestCut (before, [&] (float px, float py)
        {
            return outsideBy (panel, radius, px, py) > 1.5f && outsideBy (second, secondRadius, px, py) > 1.5f;
        }, where);
        expectLessThan (outside, 12, what + "a straight cut outside the panels, " + where);
        const auto one = w.shapeOf (w.content.one, at), two = w.shapeOf (w.content.two, at);
        const auto buttons = wwd::materialRadius (zone.material (wwd::MaterialRole::raised), w.content.one.getLocalBounds().toFloat()) * at;
        const auto round = w.shapeOf (w.content.row, at).expanded (9.0f * at);
        const auto inside = longestCut (before, [&] (float px, float py)
        {
            return round.contains (px, py) && outsideBy (one, buttons, px, py) > 1.5f && outsideBy (two, buttons, px, py) > 1.5f;
        }, where);
        expectLessThan (inside, 12, what + "a straight cut round the buttons, " + where);

        // Behind: a view that fills its whole rectangle shows nowhere outside its box's shape.
        const auto cardLook = zone.material (wwd::MaterialRole::card);
        const auto card = w.shapeOf (w.content.card, at);
        const auto inset = (float) wwd::containerInset (zone, panelLook) * at;
        w.content.card.inside.fill = juce::Colours::magenta;
        expectEquals (spill (before, Pixels (w.image (at)), card, wwd::materialRadius (cardLook, w.content.card.getLocalBounds().toFloat()) * at), 0, what + "outside a card's corners");
        w.content.card.inside.fill.reset();

        // A header strip has no box of its own: the card's outline is untouched, and down either side it's one colour's step at most.
        w.content.card.header = true;
        const Pixels strip (w.image (at));
        w.content.card.header = false;
        const auto cardRadius = wwd::materialRadius (cardLook, w.content.card.getLocalBounds().toFloat()) * at;
        const auto line = cardLook.stroke ? std::max (1.0f, std::round (cardLook.stroke->width * (float) zone.line * at)) : 0.0f;
        expectEquals (spill (before, strip, card.reduced (line), std::max (0.0f, cardRadius - line)), 0, what + "a header strip over its card's outline");
        const auto cy = (size_t) (card.getY() + 13.0f * at), left = (size_t) std::ceil (card.getX() + line + 1.0f);
        for (size_t i = left; i < left + (size_t) (8.0f * at); ++i)
        {
            const auto k = cy * (size_t) strip.w + i;
            if (std::max (levels (strip.all[k], strip.all[k + 1]), 0) > 4 + levels (before.all[k], before.all[k + 1]))
            {
                expect (false, what + "a header strip has a side of its own at " + juce::String ((int) i));
                break;
            }
        }

        w.content.back.fill = juce::Colours::magenta;
        w.content.card.setVisible (false);
        const Pixels bare (w.image (at));
        w.content.back.fill.reset();
        expectEquals (spill (Pixels (w.image (at)), bare, panel.reduced (inset), std::max (0.0f, radius - inset)), 0, what + "outside a panel's inner corners");

        // Lines: the title starts on the word line.
        const auto word = (panel.getX() / at + (float) wwd::wordInset (zone, panelLook)) * at;
        const auto top = panel.getY() + inset;
        Window untitled (wwd::ThemeLookAndFeel::window().getTheme());
        wwd::Panel plain (wwd::Zone::mixer, " ", untitled.content);
        plain.setBounds (untitled.panel.getBounds());
        untitled.panel.setVisible (false);
        untitled.holder.addAndMakeVisible (plain);
        const Pixels without (untitled.image (at));
        expectWithinAbsoluteError ((float) firstColumn (before, without, panel.withY (top).withHeight (20.0f * at).toNearestInt()), word, 2.5f * at, what + "the title's line");
    }

    /** Pixels that differ outside a rounded box. */
    static int spill (const Pixels& a, const Pixels& b, juce::Rectangle<float> box, float radius)
    {
        int count = 0;
        for (size_t i = 0; i < a.all.size(); ++i)
            if (levels (a.all[i], b.all[i]) > 2 && outsideBy (box, radius, (float) ((int) i % a.w) + 0.5f, (float) ((int) i / a.w) + 0.5f) > 1.0f)
                ++count;
        return count;
    }

    /** The first column in `area` where the two images differ. */
    static int firstColumn (const Pixels& a, const Pixels& b, juce::Rectangle<int> area)
    {
        for (int x = area.getX(); x < area.getRight(); ++x)
            for (int y = area.getY(); y < area.getBottom(); ++y)
                if (levels (a.all[(size_t) (y * a.w + x)], b.all[(size_t) (y * a.w + x)]) > 24)
                    return x;
        return -1;
    }

    void runTest() override
    {
        wwd::ThemeLookAndFeel look;
        juce::LookAndFeel::setDefaultLookAndFeel (&look);
        std::vector<wwd::ThemeFile> files { wwd::ThemeManager::graphiteFile() };
        for (const auto& file : wwd::ThemeManager::presets())
            if (file.name != "Graphite")
                files.push_back (file);

        if (scale)
            everyTheme (files);
        else if (gaps)
            everyGap (files);
        else
            curves (files);
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        wwd::RenderCaches::clear();
    }

    void curves (const std::vector<wwd::ThemeFile>& files)
    {
        beginTest ("a box in a corner shares its holder's centre, at every gap and corner size");
        for (const auto& file : files)
            for (const auto gap : { 0, 6, 14 })
                for (const auto corners : { 0, 5, 16, 28 })
                {
                    wear (file, {}, gap, corners);
                    const auto& t = wwd::ThemeLookAndFeel::window().getTheme();
                    const auto name = file.name + ", gap " + juce::String (gap) + ", corners " + juce::String (corners);
                    const auto inset = (float) wwd::containerInset (t, t.material (wwd::MaterialRole::panel));
                    const auto fits = corners == 0 ? 0.0f : gap == 0 ? (float) corners : std::max (3.0f, (float) corners - inset);
                    expectWithinAbsoluteError (t.material (wwd::MaterialRole::card).radius, fits, 0.5f, name);
                    expectWithinAbsoluteError (wwd::panelMaterial (t).radius, gap == 0 ? 0.0f : (float) corners, 0.01f, name);
                }
    }

    void everyTheme (const std::vector<wwd::ThemeFile>& files)
    {
        beginTest ("every theme and mode: nothing behind a corner, no cut shadow, titles on their line");
        for (const auto& file : files)
        {
            juce::StringArray variants { {} };
            if (const auto* own = file.json["variants"].getDynamicObject())
                for (const auto& v : own->getProperties())
                    variants.add (v.name.toString());
            for (const auto& variant : variants)
            {
                wear (file, variant, {}, {});
                check (file.name + " " + variant, *scale);
            }
        }
    }

    void everyGap (const std::vector<wwd::ThemeFile>& files)
    {
        beginTest ("the same at every gap and corner size, in the two themes with the largest shadows");
        for (const auto& file : files)
            if (file.name == "Porcelain" || file.name == "Lava")
                for (const auto gap : { 0, 6, 14 })
                    for (const auto corners : { 0, 5, 16, 28 })
                    {
                        wear (file, {}, gap, corners);
                        check (file.name + ", gap " + juce::String (gap) + ", corners " + juce::String (corners), 1.5f);
                    }
    }

    std::optional<float> scale;
    bool gaps;
};

const ContainerTest curvesTest ("corners share a centre", {}), gapsTest ("shadows and lines at every gap and corner size", {}, true),
    at100 ("shadows and lines at 100%", 1.0f), at125 ("shadows and lines at 125%", 1.25f),
    at150 ("shadows and lines at 150%", 1.5f), at200 ("shadows and lines at 200%", 2.0f);
} // namespace
