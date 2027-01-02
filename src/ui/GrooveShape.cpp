#include "GrooveShape.h"
#include "DeviceFace.h"
#include "SongSlider.h"
#include "theme/ThemeLookAndFeel.h"
#include "theme/ThemeText.h"

namespace wwd
{
namespace
{
constexpr double mostVelocity = 64.0;   // a bar's full height, either way

/** Bars from a middle line, a step each: drag across them to draw, double-click one to clear it. */
class StepBars final : public DeviceFace
{
public:
    StepBars (std::function<std::vector<double>()> v, std::function<void (size_t, double)> s, std::function<void()> b)
        : values (std::move (v)), set (std::move (s)), begin (std::move (b))
    {
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    }

    std::function<void()> onHover;
    int hovered = -1;

private:
    std::function<std::vector<double>()> values;       // -1..1 each
    std::function<void (size_t, double)> set;
    std::function<void()> begin;

    double state() override
    {
        double s = hovered + 1;
        for (auto v : values())
            s = s * 1.618 + v;
        return s;
    }

    void paintScreen (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour ink, juce::Colour faint) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto all = values();
        const auto width = a.getWidth() / (float) all.size();
        const auto perBeat = all.size() / 4;
        for (size_t i = 0; i < all.size(); ++i)
        {
            const auto cell = juce::Rectangle<float> (a.getX() + width * (float) i, a.getY(), width, a.getHeight()).withTrimmedRight ((float) t.line);
            g.setColour (faint.withMultipliedAlpha (i % perBeat == 0 ? 0.9f : 0.5f));   // the beats stand out
            g.fillRect (cell);
            const auto to = a.getCentreY() - (float) all[i] * a.getHeight() / 2.0f;
            g.setColour ((int) i == hovered ? ink : ink.withMultipliedAlpha (0.6f));
            g.fillRect (cell.withTop (std::min (to, a.getCentreY() - (float) t.line / 2.0f)).withBottom (std::max (to, a.getCentreY() + (float) t.line / 2.0f)));
        }
    }

    int stepAt (const juce::MouseEvent& e) const
    {
        const auto a = screenArea();
        const auto count = (int) values().size();
        return juce::jlimit (0, count - 1, (int) ((e.position.x - a.getX()) / a.getWidth() * (float) count));
    }
    void hover (int step)
    {
        if (std::exchange (hovered, step) != step && onHover)
            onHover();
    }
    void draw (const juce::MouseEvent& e)
    {
        const auto a = screenArea();
        hover (stepAt (e));
        const auto to = juce::jlimit (-1.0, 1.0, (double) ((a.getCentreY() - e.position.y) / (a.getHeight() / 2.0f)));
        set ((size_t) hovered, std::abs (to) < 0.04 ? 0.0 : to);   // catches on the middle
        if (onHover)
            onHover();
    }

    void mouseMove (const juce::MouseEvent& e) override { hover (stepAt (e)); }
    void mouseExit (const juce::MouseEvent&) override { hover (-1); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            return;
        begin();
        draw (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) draw (e); }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        set ((size_t) stepAt (e), 0.0);
        if (onHover)
            onHover();
    }
};

class GrooveShape final : public juce::Component
{
public:
    explicit GrooveShape (std::function<te::MidiClip*()> c) : clipOf (std::move (c))
    {
        swing.setRange (50.0, 75.0, 0.5);
        swing.setWantsKeyboardFocus (false);
        swing.setTooltip ("Every second step late by this much: 50% is straight, 67% is a triplet. Replaces the timing below");   // DRAFT
        swing.editOf = [this]() -> te::Edit* { auto* clip = clipOf(); return clip != nullptr ? &clip->edit : nullptr; };
        swing.onDragStart = [this]
        {
            if (! swing.wheeling())
                begin();
        };
        swing.onValueChange = [this]
        {
            if (! swing.isMouseButtonDown() && ! swing.wheeling())
                begin();
            change ([v = swing.getValue()] (Groove& g) { setSwing (g, v / 100.0); });
        };
        for (auto* bars : { &timing, &loudness })
        {
            bars->onHover = [this] { repaint(); };
            addAndMakeVisible (bars);
        }
        addAndMakeVisible (swing);
        showSwing();
        const auto& t = ThemeLookAndFeel::theme (*this);
        setSize (t.size.field * 3, 5 * t.size.row + 2 * screenHeight (t) + 2 * t.space.s);
    }

    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        auto area = getLocalBounds().reduced (t.space.m, t.space.s);
        area.removeFromTop (2 * t.size.row);
        swing.setBounds (area.removeFromTop (t.size.row));
        for (auto* bars : { &timing, &loudness })
        {
            area.removeFromTop (t.size.row);
            bars->setBounds (area.removeFromTop (screenHeight (t)));
        }
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto groove = now();
        auto area = getLocalBounds().reduced (t.space.m, t.space.s).toFloat();
        const auto row = [&] (const juce::String& name, const juce::String& value, TextStyle style)
        {
            const auto line = area.removeFromTop ((float) t.size.row);
            g.setColour (style == TextStyle::label ? t.roles.textPrimary : t.roles.textMuted);
            ThemeText::draw (g, t, style, name, line, juce::Justification::centredLeft);
            g.setColour (t.roles.textPrimary);
            ThemeText::draw (g, t, TextStyle::readout, value, line, juce::Justification::centredRight);
        };
        row (groove.name, {}, TextStyle::label);
        const auto ratio = swingOf (groove);
        row ("Swing", ratio.has_value() ? juce::String (*ratio * 100.0, 1) + "%" : juce::String ("Drawn"), TextStyle::body);
        area.removeFromTop ((float) t.size.row);

        const auto step = [] (const StepBars& bars) { return "Step " + juce::String (bars.hovered + 1) + ": "; };
        juce::String late, loud;
        if (juce::isPositiveAndBelow (timing.hovered, (int) groove.late.size()))
        {
            const auto percent = juce::roundToInt (groove.late[(size_t) timing.hovered] * groove.stepsPerBeat * 100.0);
            late = step (timing) + (percent == 0 ? juce::String ("on time") : juce::String (std::abs (percent)) + (percent > 0 ? "% of a step late" : "% of a step early"));
        }
        if (juce::isPositiveAndBelow (loudness.hovered, (int) groove.velocity.size()))
        {
            const auto v = juce::roundToInt (groove.velocity[(size_t) loudness.hovered]);
            loud = step (loudness) + (v == 0 ? juce::String ("as played") : (v > 0 ? "+" : "") + juce::String (v));
        }
        row ("Late (up) or early", late, TextStyle::body);
        area.removeFromTop ((float) screenHeight (t));
        row ("Louder (up) or softer", loud, TextStyle::body);
    }

private:
    std::function<te::MidiClip*()> clipOf;
    SongSlider swing { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox };

    StepBars timing { [this] { return scaled (now().late, 2.0 * now().stepsPerBeat); },
                      [this] (size_t i, double v) { change ([i, v] (Groove& g) { g.late[i] = v / (2.0 * g.stepsPerBeat); }); showSwing(); },
                      [this] { begin(); } };
    StepBars loudness { [this] { return scaled (now().velocity, 1.0 / mostVelocity); },
                        [this] (size_t i, double v) { change ([i, v] (Groove& g) { g.velocity[i] = std::round (v * mostVelocity); }); },
                        [this] { begin(); } };

    static int screenHeight (const Theme& t) { return 4 * t.size.row; }
    static std::vector<double> scaled (std::vector<double> values, double by)
    {
        for (auto& v : values)
            v = juce::jlimit (-1.0, 1.0, v * by);
        return values;
    }

    /** The clip's groove; a straight one if it's gone (undone, or the clip deleted). */
    Groove now() const
    {
        if (auto* clip = clipOf())
            if (auto g = findGroove (clip->edit, grooveOf (*clip).name))
                return *g;
        return { {}, 4, std::vector<double> (16, 0.0), std::vector<double> (16, 0.0) };
    }
    void begin()
    {
        if (auto* clip = clipOf())
            clip->edit.getUndoManager().beginNewTransaction();
    }
    void change (const std::function<void (Groove&)>& how)
    {
        if (auto* clip = clipOf(); clip != nullptr && ! grooveOf (*clip).isOff())
            shapeGroove (*clip, how);
        repaint();
    }
    void showSwing()
    {
        swing.setValue (swingOf (now()).value_or (0.5) * 100.0, juce::dontSendNotification);
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GrooveShape)
};
} // namespace

void showGrooveShape (std::function<te::MidiClip*()> clipOf, juce::Rectangle<int> screenArea)
{
    if (auto* clip = clipOf(); clip == nullptr || grooveOf (*clip).isOff())
        return;
    juce::CallOutBox::launchAsynchronously (std::make_unique<GrooveShape> (std::move (clipOf)), screenArea, nullptr);
}
} // namespace wwd
