#include "DeviceFace.h"
#include "engine/Vocoder.h"
#include "engine/Wavetable.h"
#include "engine/Modulation.h"
#include "Panel.h"
#include "engine/Devices.h"
#include "engine/MixDevices.h"
#include "engine/Sampler.h"
#include "theme/ThemeText.h"
#include "theme/Elements.h"
#include "theme/Material.h"
#include "theme/PostEffect.h"
#include "theme/ThemeLookAndFeel.h"

namespace wwd
{
namespace
{
const Theme& themeOf (const juce::Component& c) { return ThemeLookAndFeel::theme (c); }

/** A curve's stroke: two thirds of a knob's arc, so a face reads with the knobs beside it. */
float curveWidth (const Theme& t) { return (float) t.size.knobArc * 2.0f / 3.0f; }

/** Every parameter's value folded into one number: it changes when any of them does. */
double parametersState (te::Plugin& plugin)
{
    double s = plugin.isEnabled() ? 1.0 : 0.0;
    for (auto* p : plugin.getAutomatableParameters())
        s = s * 1.618 + p->getCurrentValue();
    return s;
}

//==============================================================================
/** 20 Hz to 20 kHz across, ±18 dB up the screen (the bands' gain range). Drag a handle: frequency and gain, one undo
    step. Mouse wheel over a handle: its Q. Double-click a handle: the band on or off. */
class EqFace final : public DeviceFace
{
public:
    explicit EqFace (EqPlugin& p) : eq (p) {}

private:
    static constexpr double lowest = 20.0, highest = 20000.0;
    static constexpr float range = 18.0f;
    EqPlugin& eq;
    int dragged = -1, wheeled = -1;
    juce::uint32 lastWheel = 0;
    std::unique_ptr<ParameterGesture> frequencyMove, gainMove;

    double state() override { return parametersState (eq); }

    float xOf (double hz, juce::Rectangle<float> a) const   { return a.getX() + a.getWidth() * (float) (std::log (hz / lowest) / std::log (highest / lowest)); }
    double hzAt (float x, juce::Rectangle<float> a) const   { return lowest * std::pow (highest / lowest, juce::jlimit (0.0, 1.0, (double) ((x - a.getX()) / a.getWidth()))); }
    float yOf (double dB, juce::Rectangle<float> a) const   { return a.getCentreY() - a.getHeight() / 2.0f * (float) juce::jlimit (-1.0, 1.0, dB / range); }
    float dBAt (float y, juce::Rectangle<float> a) const    { return juce::jlimit (-range, range, (a.getCentreY() - y) / (a.getHeight() / 2.0f) * range); }

    /** The plot inside the screen: inset by half a handle so handles at the ends of the range stay whole. */
    juce::Rectangle<float> plotIn (juce::Rectangle<float> screen) const { return screen.reduced ((float) themeOf (*this).space.m / 2.0f); }

    juce::Point<float> handleOf (size_t band, juce::Rectangle<float> a) const
    {
        const auto& b = eq.bands[band];
        return { xOf (baseValue (*b.frequency), a), yOf (EqPlugin::isCut (band) ? 0.0 : baseValue (*b.gain), a) };   // where the hand put it; the curve moves with modulation
    }

    void paintScreen (juce::Graphics& g, juce::Rectangle<float> screen, juce::Colour ink, juce::Colour faint) override
    {
        const auto& t = themeOf (*this);
        const auto a = plotIn (screen);
        if (t.parts.screenGuides)
        {
            g.setColour (faint);
            for (const auto dB : { -12.0, 0.0, 12.0 })
                g.fillRect (a.getX(), yOf (dB, a), a.getWidth(), (float) t.line);
            for (const auto hz : { 100.0, 1000.0, 10000.0 })
                g.fillRect (xOf (hz, a), a.getY(), (float) t.line, a.getHeight());
        }

        // The response, sampled every couple of pixels: the same filters the EQ plays.
        ScreenLine curve;
        for (float x = a.getX(); x <= a.getRight(); x += (float) t.space.xxs)
        {
            const juce::Point<float> p (x, yOf (eq.responseDb (hzAt (x, a)), a));
            curve.add (p);
        }
        auto area = curve.get();   // filled down (or up) to 0 dB
        area.lineTo (a.getRight(), yOf (0.0, a));
        area.lineTo (a.getX(), yOf (0.0, a));
        area.closeSubPath();
        g.setColour (ink.withMultipliedAlpha (0.18f));
        g.fillPath (area);
        g.setColour (ink);
        g.strokePath (curve.get(), juce::PathStrokeType (curveWidth (t), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // A handle per band: filled while on, an outline while off.
        const auto d = (float) t.space.m;
        for (size_t i = 0; i < eq.bands.size(); ++i)
        {
            const auto dot = juce::Rectangle<float> (d, d).withCentre (handleOf (i, a));
            g.setColour (ink);
            if (eq.isOn (i))
                g.fillEllipse (dot);
            else
                g.drawEllipse (dot.reduced ((float) t.line / 2.0f), (float) t.line);
        }
    }

    int handleAt (juce::Point<float> p) const
    {
        const auto a = plotIn (screenArea());
        const auto reach = (float) themeOf (*this).size.toggle / 2.0f;
        int best = -1;
        float nearest = reach;
        for (size_t i = 0; i < eq.bands.size(); ++i)
            if (const auto distance = handleOf (i, a).getDistanceFrom (p); distance <= nearest)
            {
                nearest = distance;
                best = (int) i;
            }
        return best;
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragged = handleAt (e.position);
        if (dragged < 0)
            return;
        auto& band = eq.bands[(size_t) dragged];
        frequencyMove = std::make_unique<ParameterGesture> (*band.frequency);
        frequencyMove->begin();
        if (! EqPlugin::isCut ((size_t) dragged))
        {
            gainMove = std::make_unique<ParameterGesture> (*band.gain);
            gainMove->begin (false);   // the same undo step as the frequency
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragged < 0)
            return;
        const auto a = plotIn (screenArea());
        auto& band = eq.bands[(size_t) dragged];
        frequencyMove->set (band.frequency->valueRange.convertTo0to1 ((float) hzAt (e.position.x, a)));
        if (gainMove != nullptr)
            gainMove->set (band.gain->valueRange.convertTo0to1 (dBAt (e.position.y, a)));
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        for (auto* move : { frequencyMove.get(), gainMove.get() })
            if (move != nullptr)
                move->end();
        frequencyMove.reset();
        gainMove.reset();
        dragged = -1;
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (const auto i = handleAt (e.position); i >= 0)
            ParameterGesture (*eq.bands[(size_t) i].on).set (eq.isOn ((size_t) i) ? 0.0f : 1.0f);
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        const auto i = handleAt (e.position);
        if (i < 0 || wheel.deltaY == 0.0f)
            return Component::mouseWheelMove (e, wheel);   // off the handles the panel still scrolls

        // A wheel turn moves Q a quarter of its range per unit of wheel, or a cut's slope one step per notch.
        auto& q = *eq.bands[(size_t) i].q;
        const auto& values = q.valueRange;
        const auto step = values.interval > 0.0f ? std::copysign (values.interval, wheel.deltaY)
                                                 : wheel.deltaY * 0.25f * (values.end - values.start);

        // One turn of the wheel is one undo step: a notch soon after the last on the same handle joins its step.
        const auto now = juce::Time::getMillisecondCounter();
        ParameterGesture turn (q);
        turn.begin (i != wheeled || now - lastWheel > 500);
        turn.set (values.convertTo0to1 (values.snapToLegalValue (baseValue (q) + step)));
        turn.end();
        wheeled = i;
        lastWheel = now;
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        setMouseCursor (handleAt (e.position) >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
    }
};

//==============================================================================
/** Level in across, level out up, −60 to 0 dB each; the gain reduction now as a bar down the right edge (0–24 dB). */
class CompressorFace final : public DeviceFace
{
public:
    explicit CompressorFace (CompressorPlugin& p) : compressor (p) {}

private:
    static constexpr float floor = -60.0f, reductionRange = 24.0f;
    CompressorPlugin& compressor;

    double state() override { return parametersState (compressor) * 7.0 + compressor.getGainReduction(); }

    void paintScreen (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour ink, juce::Colour faint) override
    {
        const auto& t = themeOf (*this);
        auto meter = a.removeFromRight ((float) t.space.s);
        a.removeFromRight ((float) t.space.s);
        const auto x = [&] (float dB) { return a.getX() + a.getWidth() * (dB - floor) / -floor; };
        const auto y = [&] (float dB) { return a.getBottom() - a.getHeight() * juce::jlimit (0.0f, 1.0f, (dB - floor) / -floor); };

        if (t.parts.screenGuides)
        {
            g.setColour (faint);
            g.drawLine (a.getX(), a.getBottom(), a.getRight(), a.getY(), (float) t.line);   // 1:1, nothing done
            g.fillRect (x (compressor.threshold->getCurrentValue()), a.getY(), (float) t.line, a.getHeight());
        }

        ScreenLine curve;
        for (float px = a.getX(); px <= a.getRight(); px += (float) t.space.xxs)
        {
            const auto in = floor + (px - a.getX()) / a.getWidth() * -floor;
            const juce::Point<float> p (px, y (compressor.outputDb (in)));
            curve.add (p);
        }
        g.setColour (ink);
        g.strokePath (curve.get(), juce::PathStrokeType (curveWidth (t), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        g.setColour (faint);
        g.fillRect (meter);
        g.setColour (ink);
        g.fillRect (meter.withHeight (meter.getHeight() * juce::jlimit (0.0f, 1.0f, compressor.getGainReduction() / reductionRange)));
    }
};

//==============================================================================
/** One line across the screen, or more, each a function of how far across it is (0-1) giving how far up (0-1): what a
    device's knobs make of it. Later lines are fainter. */
class PlotFace final : public DeviceFace
{
public:
    using Line = std::function<float (float)>;
    PlotFace (te::Plugin& p, std::vector<Line> l, bool straight = false) : plugin (p), lines (std::move (l)), diagonal (straight) {}

private:
    te::Plugin& plugin;
    std::vector<Line> lines;
    bool diagonal;   // with a guide where out is in

    double state() override { return parametersState (plugin); }

    void paintScreen (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour ink, juce::Colour faint) override
    {
        const auto& t = themeOf (*this);
        if (diagonal && t.parts.screenGuides)
        {
            g.setColour (faint);
            g.drawLine ({ a.getBottomLeft(), a.getTopRight() }, (float) t.line);
        }
        const auto inside = a.reduced (0.0f, curveWidth (t));   // a line along the top or bottom isn't cut
        for (size_t i = lines.size(); i-- > 0;)   // the first on top
        {
            ScreenLine curve;
            for (float x = 0.0f; x <= a.getWidth(); x += 1.0f)
                curve.add ({ a.getX() + x, inside.getBottom() - inside.getHeight() * juce::jlimit (0.0f, 1.0f, lines[i] (x / a.getWidth())) });
            g.setColour (i == 0 ? ink : ink.withMultipliedAlpha (0.45f));
            g.strokePath (curve.get(), juce::PathStrokeType (curveWidth (t), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }
};

/** A delay's repeats over two seconds, each as loud as it comes back; with Ping-pong the right's hang below the middle. */
class DelayFace final : public DeviceFace
{
public:
    explicit DelayFace (DelayPlugin& p) : delay (p) {}

private:
    static constexpr double seconds = 2.0;
    DelayPlugin& delay;

    double state() override { return parametersState (delay) + delay.delaySeconds() * 100.0; }

    void paintScreen (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour ink, juce::Colour faint) override
    {
        const auto& t = themeOf (*this);
        const auto pingPong = delay.pingPong->getCurrentValue() >= 0.5f;
        const auto offset = 1.0 + delay.offset->getCurrentValue() / 100.0;
        const auto twoSided = pingPong || std::abs (offset - 1.0) > 0.001;   // left above the line, right below
        const auto width = curveWidth (t) * 2.0f, base = twoSided ? a.getCentreY() : a.getBottom(), most = twoSided ? a.getHeight() / 2.0f : a.getHeight();
        g.setColour (faint);
        g.fillRect (a.withY (base - (float) t.line).withHeight ((float) t.line));
        const auto bar = [&] (double at, float level, bool down)
        {
            const auto x = a.getX() + (a.getWidth() - width) * (float) (at / seconds);
            g.fillRect (juce::Rectangle<float> (x, down ? base : base - most * level, width, most * level));
        };
        bar (0.0, 1.0f, false);   // the sound itself
        if (twoSided)
            bar (0.0, 1.0f, true);
        const auto apart = std::max (0.004, delay.delaySeconds());
        const auto fed = delay.feedback->getCurrentValue() / 100.0f;
        auto level = std::sqrt (delay.mix->getCurrentValue() / 100.0f);
        g.setColour (ink);
        const auto held = delay.hold->getCurrentValue() >= 0.5f;
        double left = 0.0, right = 0.0;
        for (int n = 1; n < 500 && std::min (left, right) <= seconds && level > 0.01f; ++n, level = held ? level : std::min (1.0f, level * fed))
        {
            // A repeat that crosses over takes the time of the side it plays on.
            left += pingPong && n % 2 == 0 ? apart * offset : apart;
            right += apart * offset;
            const auto down = pingPong && n % 2 == 0;
            if (left <= seconds)
                bar (left, level, down);
            if (! pingPong && twoSided && right <= seconds)
                bar (right, level, true);
        }
    }
};

/** The Wavetable's two oscillators, A over B: the shapes of each one's table going back into the distance, and in front
    the one heard now, which moves as a note's links move it. Drag up and down on one for its Position; double-click to
    put it back. */
class WavetableFace final : public DeviceFace
{
public:
    explicit WavetableFace (WavetablePlugin& p) : synth (p) { setMouseCursor (juce::MouseCursor::UpDownResizeCursor); }

private:
    static constexpr int behind = 8, points = 64;
    WavetablePlugin& synth;
    std::array<juce::Path, 2> shapes;   // the ones behind, kept while the table, the warp and the size stay
    std::array<double, 2> drawnFor { -1.0, -1.0 };
    std::unique_ptr<ParameterGesture> move;
    float from = 0.0f;

    double state() override { return parametersState (synth) * 3.0 + synth.shownPlace (0) * 97.0 + synth.shownPlace (1) * 31.0; }

    /** Half the screen each. */
    static juce::Rectangle<float> half (juce::Rectangle<float> a, int o) { return a.withHeight (a.getHeight() / 2.0f).translated (0.0f, (float) o * a.getHeight() / 2.0f); }

    /** One shape, `place` of the way through the table: further on is higher and further right. */
    ScreenLine line (int o, float place, juce::Rectangle<float> a) const
    {
        const auto deep = a.getWidth() * 0.22f, high = a.getHeight() * 0.42f;
        ScreenLine out;
        for (int i = 0; i <= points; ++i)
        {
            const auto phase = (float) i / (float) points;
            const auto y = synth.shape (o, place, std::min (phase, 0.9999f));
            out.add ({ a.getX() + place * deep + phase * (a.getWidth() - deep), a.getBottom() - a.getHeight() * 0.27f - place * high - juce::jlimit (-1.4f, 1.4f, y) * a.getHeight() * 0.16f });
        }
        return out;
    }

    void paintScreen (juce::Graphics& g, juce::Rectangle<float> area, juce::Colour ink, juce::Colour faint) override
    {
        const auto& t = themeOf (*this);
        for (int o = 0; o < 2; ++o)
        {
            const auto a = half (area, o);
            const auto& osc = synth.oscillators[(size_t) o];
            const auto wanted = osc.table->getCurrentValue() + osc.warp->getCurrentValue() * 10.0 + osc.amount->getCurrentValue() * 100.0 + (double) (a.getWidth() * 1.0e5f) + (double) (a.getHeight() * 1.0e8f);
            if (std::exchange (drawnFor[(size_t) o], wanted) != wanted)
            {
                shapes[(size_t) o].clear();
                for (int n = 0; n < behind; ++n)
                    shapes[(size_t) o].addPath (line (o, (float) n / (float) (behind - 1), a).get());
            }
            const auto heard = osc.level->getCurrentValue() > 0.0f;
            g.setColour (faint);
            g.strokePath (shapes[(size_t) o], juce::PathStrokeType ((float) t.line));
            g.setColour (heard ? ink : ink.withMultipliedAlpha (0.4f));
            g.strokePath (line (o, synth.shownPlace (o), a).get(), juce::PathStrokeType (curveWidth (t)));
            ThemeText::draw (g, t, TextStyle::small, o == 0 ? "A" : "B", a, juce::Justification::topLeft);
        }
    }

    te::AutomatableParameter& placeAt (juce::Point<float> p) const { return *synth.oscillators[p.y < screenArea().getCentreY() ? 0 : 1].place; }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            return;
        auto& place = placeAt (e.position);
        from = baseValue (place) / 100.0f;
        move = std::make_unique<ParameterGesture> (place);
        move->begin();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (move != nullptr)
            move->set (juce::jlimit (0.0f, 1.0f, from - (float) e.getDistanceFromDragStartY() / (screenArea().getHeight() / 2.0f)));
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (move != nullptr)
            move->end();
        move = nullptr;
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        auto& place = placeAt (e.position);
        ParameterGesture back (place);
        back.begin();
        back.set (place.valueRange.convertTo0to1 (place.getDefaultValue().value_or (0.0f)));
        back.end();
    }
};

/** Attack, decay, sustain, release across the width: each time takes more room the longer it is, never all of it. */
float envelopeAt (float x, float attack, float decay, float sustain, float release)
{
    const auto room = [] (float s) { return 0.01f + 0.28f * std::sqrt (std::min (1.0f, s / 10.0f)); };
    const auto a = room (attack), d = room (decay), r = room (release), held = 1.0f - r;
    if (x < a)
        return x / a;
    if (x < a + d)
        return 1.0f + (sustain - 1.0f) * (1.0f - juce::square (1.0f - (x - a) / d));
    return x < held ? sustain : sustain * juce::square (1.0f - (x - held) / r);
}

//==============================================================================
/** The gain reduction over the last three seconds, hanging from the top (0–12 dB), newest at the right. */
class LimiterFace final : public DeviceFace
{
public:
    explicit LimiterFace (LimiterPlugin& p) : limiter (p) { history.fill (0.0f); }

private:
    static constexpr float reductionRange = 12.0f;
    LimiterPlugin& limiter;
    std::array<float, 90> history;   // 30 a second
    size_t next = 0;

    double state() override
    {
        history[next] = limiter.getGainReduction();
        next = (next + 1) % history.size();
        // While any reduction is on screen the picture scrolls every tick, so the write position counts as state.
        const bool showing = std::any_of (history.begin(), history.end(), [] (float v) { return v > 0.0f; });
        return parametersState (limiter) + (showing ? (double) next + 1.0 : 0.0);
    }

    void paintScreen (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour ink, juce::Colour faint) override
    {
        const auto& t = themeOf (*this);
        if (t.parts.screenGuides)
        {
            g.setColour (faint);
            for (const auto dB : { 3.0f, 6.0f, 9.0f })
                g.fillRect (a.getX(), a.getY() + a.getHeight() * dB / reductionRange, a.getWidth(), (float) t.line);
        }

        juce::Path reduction;
        reduction.startNewSubPath (a.getTopLeft());
        const auto step = a.getWidth() / (float) (history.size() - 1);
        for (size_t i = 0; i < history.size(); ++i)
        {
            const auto v = history[(next + i) % history.size()];   // oldest first
            reduction.lineTo (a.getX() + step * (float) i, a.getY() + a.getHeight() * juce::jlimit (0.0f, 1.0f, v / reductionRange));
        }
        reduction.lineTo (a.getTopRight());
        reduction.closeSubPath();
        g.setColour (ink.withMultipliedAlpha (0.35f));
        g.fillPath (reduction);
        g.setColour (ink);
        g.strokePath (reduction, juce::PathStrokeType (curveWidth (t)));
    }
};

//==============================================================================
/** The sample's waveform: drag Start, End and, with Loop on, Loop start; what won't play is dim, and a line follows
    the newest note. Double-click a handle to put it back. */
class SamplerFace final : public DeviceFace
{
public:
    explicit SamplerFace (SamplerPlugin& p) : sampler (p) {}

private:
    SamplerPlugin& sampler;
    std::unique_ptr<ParameterGesture> move;
    te::AutomatableParameter* dragged = nullptr;

    double state() override
    {
        return parametersState (sampler) * 3.0 + sampler.getPlayPosition() + (double) ((juce::pointer_sized_uint) sampler.getWaveform().get() % 1000003);
    }

    bool looping() const { return sampler.loop->getCurrentValue() >= 0.5f; }
    float xOf (const te::AutomatableParameter::Ptr& p, juce::Rectangle<float> a) const { return a.getX() + a.getWidth() * baseValue (*p) / 100.0f; }

    void paintScreen (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour ink, juce::Colour faint) override
    {
        const auto& t = themeOf (*this);
        const auto wave = sampler.getWaveform();
        if (wave == nullptr || wave->empty())
        {
            g.setColour (ink);
            ThemeText::draw (g, t, TextStyle::small, "Drop a sound here", a, juce::Justification::centred);   // DRAFT wording
            return;
        }

        const auto from = xOf (sampler.start, a), to = xOf (sampler.end, a), loopFrom = xOf (sampler.loopStart, a);
        if (looping())
        {
            g.setColour (ink.withMultipliedAlpha (0.18f));
            g.fillRect (juce::Rectangle<float>::leftTopRightBottom (loopFrom, a.getY(), std::max (loopFrom, to), a.getBottom()));
        }
        const auto step = a.getWidth() / (float) wave->size();
        for (size_t i = 0; i < wave->size(); ++i)
        {
            const auto x = a.getX() + step * (float) i;
            const auto top = a.getCentreY() - juce::jlimit (0.0f, 1.0f, (*wave)[i].getEnd()) * a.getHeight() / 2.0f;
            const auto bottom = a.getCentreY() - juce::jlimit (-1.0f, 0.0f, (*wave)[i].getStart()) * a.getHeight() / 2.0f;
            g.setColour (x >= from && x < to ? ink : faint);
            g.fillRect (x, top, std::max (step, 1.0f), std::max ((float) t.line, bottom - top));
        }

        // Start and End hold their line at the top, Loop start at the bottom, so two on one spot can both be reached.
        const auto d = (float) t.space.m;
        const auto handle = [&] (float x, float y)
        {
            g.setColour (ink);
            g.fillRect (x - (float) t.line / 2.0f, a.getY(), (float) t.line, a.getHeight());
            g.fillEllipse (juce::Rectangle<float> (d, d).withCentre ({ juce::jlimit (a.getX() + d / 2.0f, a.getRight() - d / 2.0f, x), y }));
        };
        handle (from, a.getY() + d / 2.0f);
        handle (to, a.getY() + d / 2.0f);
        if (looping())
            handle (loopFrom, a.getBottom() - d / 2.0f);

        if (const auto at = sampler.getPlayPosition(); at >= 0.0f)
        {
            g.setColour (t.roles.playhead);
            g.fillRect (a.getX() + a.getWidth() * at, a.getY(), (float) t.line, a.getHeight());
        }
    }

    te::AutomatableParameter* handleAt (juce::Point<float> p) const
    {
        const auto a = screenArea();
        const auto reach = (float) themeOf (*this).size.toggle / 2.0f;
        if (sampler.getWaveform() == nullptr || ! a.expanded (reach).contains (p))
            return nullptr;
        const auto fromStart = std::abs (p.x - xOf (sampler.start, a)), fromEnd = std::abs (p.x - xOf (sampler.end, a));
        const auto fromLoop = std::abs (p.x - xOf (sampler.loopStart, a));
        if (looping() && fromLoop <= reach && (p.y > a.getCentreY() || std::min (fromStart, fromEnd) > reach))
            return sampler.loopStart.get();
        if (std::min (fromStart, fromEnd) > reach)
            return nullptr;
        return fromStart < fromEnd ? sampler.start.get() : sampler.end.get();
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragged = e.mods.isPopupMenu() ? nullptr : handleAt (e.position);
        if (dragged != nullptr)
        {
            move = std::make_unique<ParameterGesture> (*dragged);
            move->begin();
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragged == nullptr)
            return;
        const auto a = screenArea();
        auto value = juce::jlimit (0.0f, 1.0f, (e.position.x - a.getX()) / a.getWidth());
        constexpr auto least = 0.002f;   // Start stays before End
        if (dragged == sampler.start.get())
            value = std::min (value, baseValue (*sampler.end) / 100.0f - least);
        else
            value = std::max (value, baseValue (*sampler.start) / 100.0f + (dragged == sampler.end.get() ? least : 0.0f));
        move->set (juce::jlimit (0.0f, 1.0f, value));
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (move != nullptr)
            move->end();
        move.reset();
        dragged = nullptr;
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (auto* p = handleAt (e.position))
            ParameterGesture (*p).set (p == sampler.end.get() ? 1.0f : 0.0f);
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        setMouseCursor (handleAt (e.position) != nullptr ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
    }
};
//==============================================================================
/** How loud the voice is in each of the vocoder's bands, low to high. */
class VocoderFace final : public DeviceFace
{
public:
    explicit VocoderFace (VocoderPlugin& p) : vocoder (p) {}

private:
    VocoderPlugin& vocoder;

    float height (int band) const { return juce::jlimit (0.0f, 1.0f, 1.0f + dsp::gainToDb (vocoder.levelOf (band)) / 60.0f); }

    double state() override
    {
        double s = vocoder.bandCount();
        for (int i = 0; i < vocoder.bandCount(); ++i)
            s = s * 1.618 + juce::roundToInt (height (i) * 100.0f);
        return s;
    }

    void paintScreen (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour ink, juce::Colour faint) override
    {
        const auto& t = themeOf (*this);
        const auto width = a.getWidth() / (float) vocoder.bandCount();
        for (int i = 0; i < vocoder.bandCount(); ++i)
        {
            const auto cell = juce::Rectangle<float> (a.getX() + width * (float) i, a.getY(), width, a.getHeight()).withTrimmedRight ((float) t.line);
            g.setColour (faint.withMultipliedAlpha (0.5f));
            g.fillRect (cell);
            g.setColour (ink);
            g.fillRect (cell.withTop (cell.getBottom() - cell.getHeight() * height (i)));
        }
    }
};

/** Lines for the devices whose knobs shape a level, a wave or a tone. */
std::unique_ptr<DeviceFace> plotFor (te::Plugin& plugin)
{
    const auto value = [] (const te::AutomatableParameter::Ptr& p) { return p->getCurrentValue(); };
    const auto percent = [] (const te::AutomatableParameter::Ptr& p) { return p->getCurrentValue() / 100.0f; };
    const auto hertz = [] (float x) { return 20.0f * std::pow (1000.0f, x); };
    if (auto* filter = dynamic_cast<FilterPlugin*> (&plugin))   // 20 Hz to 20 kHz, -36 to +24 dB
        return std::make_unique<PlotFace> (plugin, std::vector<PlotFace::Line> { [=] (float x) { return (filter->responseDb (hertz (x)) + 36.0f) / 60.0f; } });
    if (auto* saturator = dynamic_cast<SaturatorPlugin*> (&plugin))   // level in across, out up
        return std::make_unique<PlotFace> (plugin, std::vector<PlotFace::Line> { [=] (float x) { return 0.5f + 0.5f * saturator->shape (2.0f * x - 1.0f); } }, true);
    if (auto* crusher = dynamic_cast<CrusherPlugin*> (&plugin))   // one wave, as many steps across and up as it's left with (across: of 32 kHz)
        return std::make_unique<PlotFace> (plugin, std::vector<PlotFace::Line> { [=] (float x)
        {
            const auto across = std::max (2.0f, 128.0f * value (crusher->sampleRate) / 48000.0f), up = std::pow (2.0f, value (crusher->bits) - 1.0f);
            return 0.5f + 0.45f * std::round (std::sin (juce::MathConstants<float>::twoPi * std::floor (x * across) / across) * up) / up;
        }, [] (float x) { return 0.5f + 0.45f * std::sin (juce::MathConstants<float>::twoPi * x); } });
    if (auto* reverb = dynamic_cast<ReverbPlugin*> (&plugin))   // six seconds, 0 to -60 dB
        return std::make_unique<PlotFace> (plugin, std::vector<PlotFace::Line> { [=] (float x)
        {
            const auto after = x * 6.0f - value (reverb->preDelay) / 1000.0f;
            return after < 0.0f ? 0.0f : value (reverb->hold) >= 0.5f ? 1.0f : 1.0f - after / value (reverb->decay);
        } });
    if (auto* tremolo = dynamic_cast<TremoloPlugin*> (&plugin))   // two pulses, left over right
        return std::make_unique<PlotFace> (plugin, std::vector<PlotFace::Line> { [=] (float x) { return tremolo->level (std::fmod (x * 2.0f, 1.0f), 0); },
                                                                               [=] (float x) { return tremolo->level (std::fmod (x * 2.0f, 1.0f), 1); } });
    const auto sweep = [=] (te::AutomatableParameter::Ptr depth, te::AutomatableParameter::Ptr width, float apart)
    {
        return [=] (float x) { return 0.5f + 0.45f * percent (depth) * std::sin (juce::MathConstants<float>::twoPi * (x + apart * percent (width))); };
    };
    if (auto* chorus = dynamic_cast<ChorusPlugin*> (&plugin))   // one cycle, left over right
        return std::make_unique<PlotFace> (plugin, std::vector<PlotFace::Line> { sweep (chorus->depth, chorus->width, 0.0f), sweep (chorus->depth, chorus->width, 0.25f) });
    if (auto* phaser = dynamic_cast<PhaserPlugin*> (&plugin))
        return std::make_unique<PlotFace> (plugin, std::vector<PlotFace::Line> { sweep (phaser->depth, phaser->width, 0.0f), sweep (phaser->depth, phaser->width, 0.25f) });
    if (auto* gate = dynamic_cast<GatePlugin*> (&plugin))   // level in across, out up, -80 to 0 dB
        return std::make_unique<PlotFace> (plugin, std::vector<PlotFace::Line> { [=] (float x)
        {
            const auto in = -80.0f + 80.0f * x;
            return x + (in < value (gate->threshold) ? value (gate->range) / 80.0f : 0.0f);
        } }, true);
    if (auto* synth = dynamic_cast<SynthPlugin*> (&plugin))   // the volume's envelope over the filter's
        return std::make_unique<PlotFace> (plugin, std::vector<PlotFace::Line> {
            [=] (float x) { return envelopeAt (x, value (synth->attack), value (synth->decay), percent (synth->sustain), value (synth->release)); },
            [=] (float x) { return envelopeAt (x, value (synth->filterAttack), value (synth->filterDecay), percent (synth->filterSustain), value (synth->filterRelease)); } });
    return nullptr;
}
} // namespace

std::unique_ptr<DeviceFace> DeviceFace::forPlugin (te::Plugin& plugin)
{
    if (auto* eq = dynamic_cast<EqPlugin*> (&plugin))
        return std::make_unique<EqFace> (*eq);
    if (auto* compressor = dynamic_cast<CompressorPlugin*> (&plugin))
        return std::make_unique<CompressorFace> (*compressor);
    if (auto* limiter = dynamic_cast<LimiterPlugin*> (&plugin))
        return std::make_unique<LimiterFace> (*limiter);
    if (auto* vocoder = dynamic_cast<VocoderPlugin*> (&plugin))
        return std::make_unique<VocoderFace> (*vocoder);
    if (auto* sampler = dynamic_cast<SamplerPlugin*> (&plugin))
        return std::make_unique<SamplerFace> (*sampler);
    if (auto* wavetable = dynamic_cast<WavetablePlugin*> (&plugin))
        return std::make_unique<WavetableFace> (*wavetable);
    if (auto* delay = dynamic_cast<DelayPlugin*> (&plugin))
        return std::make_unique<DelayFace> (*delay);
    return plotFor (plugin);
}

DeviceFace::DeviceFace()
{
    tagElement (*this, "devices/screen");
    startTimerHz (30);
}

DeviceFace::~DeviceFace() = default;

juce::Rectangle<float> DeviceFace::screenArea() const
{
    const auto& t = themeOf (*this);
    const auto inset = std::max (t.space.s, Panel::insetsFor (t, t.material (MaterialRole::screen, "devices/screen")));
    return getLocalBounds().toFloat().reduced ((float) inset);
}

void DeviceFace::paint (juce::Graphics& g)
{
    const auto& t = themeOf (*this);
    const auto& screen = t.material (MaterialRole::screen, "devices/screen");
    const auto bounds = getLocalBounds().toFloat();
    paintMaterial (g, bounds, screen, { t, this });

    const auto ink = textColour (screen, t.roles.accent);
    const auto faint = ink.withMultipliedAlpha (0.22f);
    paintArt (g, *this, Post::Kind::screens, bounds, [&] (juce::Graphics& art)
    {
        const auto area = screenArea();
        if (const auto n = t.parts.screenGrid; n > 0)   // the theme's grid over every screen
        {
            art.setColour (faint);
            for (int i = 1; i < n; ++i)
            {
                art.fillRect (area.getX() + area.getWidth() * (float) i / (float) n, area.getY(), (float) t.line, area.getHeight());
                art.fillRect (area.getX(), area.getY() + area.getHeight() * (float) i / (float) n, area.getWidth(), (float) t.line);
            }
        }
        juce::Graphics::ScopedSaveState state (art);
        art.reduceClipRegion (area.toNearestInt());
        paintScreen (art, area, ink, faint);
    });
}

void DeviceFace::timerCallback()
{
    if (! isShowing())
        return;
    if (const auto now = state(); now != lastState)
    {
        lastState = now;
        repaint();
    }
}
} // namespace wwd
