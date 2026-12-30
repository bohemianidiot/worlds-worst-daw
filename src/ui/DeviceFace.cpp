#include "DeviceFace.h"
#include "engine/Vocoder.h"
#include "engine/Wavetable.h"
#include "engine/Modulation.h"
#include "Panel.h"
#include "engine/Devices.h"
#include "engine/MidiEffects.h"
#include "engine/MixDevices.h"
#include "engine/Notes.h"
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
/** 20 Hz to 20 kHz across, ±18 dB up the screen (the bands' gain range), with a handle a band: frequency and gain, the
    wheel its Q, a double-click the band on or off. */
class EqFace final : public DeviceFace
{
public:
    explicit EqFace (EqPlugin& p) : eq (p), spectrum (p.heard)
    {
        for (auto& band : eq.bands)   // a cut has no gain: it stays on the middle line, and its wheel is its slope
            handles.push_back ({ hertz (band.frequency), { band.gain.get(), {}, {} }, band.q.get(), band.on.get() });
    }

private:
    static constexpr double lowest = 20.0, highest = 20000.0;
    static constexpr float range = 18.0f;
    EqPlugin& eq;
    Spectrum spectrum;
    double frames = 0.0;   // counts the pictures while there's sound

    double state() override
    {
        if (spectrum.update())
            frames += 1.0;
        return parametersState (eq) + frames;
    }

    /** What's playing, behind the curve: -80 to 0 dB up the screen, leaning 3 dB an octave so a full mix looks level. */
    void paintSpectrum (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour ink) const
    {
        const auto step = (float) themeOf (*this).space.xxs;
        juce::Path shape;
        shape.startNewSubPath (a.getBottomLeft());
        for (float x = a.getX(); x <= a.getRight(); x += step)
        {
            const auto low = hzAt (x, a), high = hzAt (x + step, a);
            const auto dB = spectrum.between (low, high, eq.sampleRate()) + 3.0f * (float) std::log2 (low / 1000.0);
            shape.lineTo (x, a.getBottom() - a.getHeight() * juce::jlimit (0.0f, 1.0f, (dB + 80.0f) / 80.0f));
        }
        shape.lineTo (a.getBottomRight());
        shape.closeSubPath();
        g.setColour (ink);
        g.fillPath (shape);
    }

    float xOf (double hz, juce::Rectangle<float> a) const   { return a.getX() + a.getWidth() * (float) (std::log (hz / lowest) / std::log (highest / lowest)); }
    double hzAt (float x, juce::Rectangle<float> a) const   { return lowest * std::pow (highest / lowest, juce::jlimit (0.0, 1.0, (double) ((x - a.getX()) / a.getWidth()))); }
    float yOf (double dB, juce::Rectangle<float> a) const   { return a.getCentreY() - a.getHeight() / 2.0f * (float) juce::jlimit (-1.0, 1.0, dB / range); }

    void paintScreen (juce::Graphics& g, juce::Rectangle<float>, juce::Colour ink, juce::Colour faint) override
    {
        const auto& t = themeOf (*this);
        const auto a = plotArea();
        if (t.parts.screenGuides)
        {
            g.setColour (faint);
            for (const auto dB : { -12.0, 0.0, 12.0 })
                g.fillRect (a.getX(), yOf (dB, a), a.getWidth(), (float) t.line);
            for (const auto hz : { 100.0, 1000.0, 10000.0 })
                g.fillRect (xOf (hz, a), a.getY(), (float) t.line, a.getHeight());
        }

        paintSpectrum (g, a, ink.withMultipliedAlpha (0.3f));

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

        paintHandles (g, ink);
    }
};

//==============================================================================
/** A level over the last four seconds, up a screen from `floor` to 0 dB, newest at the right: what's left of it, and over
    that, brighter, what a device takes away. */
class LevelHistory
{
public:
    explicit LevelHistory (float lowest) : floor (lowest) { moments.fill ({ lowest, 0.0f }); }

    /** Adds the newest moment. Returns a number that moves on while there's anything to see, as the picture scrolls. */
    double add (LevelTap& heard, float taken)
    {
        const auto peak = std::max (heard.takePeak (0), heard.takePeak (1));
        moments[next] = { std::max (floor, dsp::gainToDb (peak)), taken };
        next = (next + 1) % moments.size();
        const auto showing = std::any_of (moments.begin(), moments.end(), [this] (auto& m) { return m.level > floor; });
        return showing ? (double) next + 1.0 : 0.0;
    }

    float y (juce::Rectangle<float> a, float dB) const { return a.getBottom() - a.getHeight() * juce::jlimit (0.0f, 1.0f, (dB - floor) / -floor); }

    void paint (juce::Graphics& g, juce::Rectangle<float> a, const Theme& t, juce::Colour ink, juce::Colour faint) const
    {
        if (t.parts.screenGuides)
        {
            g.setColour (faint);
            for (const auto part : { 0.8f, 0.6f, 0.4f, 0.2f })
                g.fillRect (a.getX(), y (a, floor * part), a.getWidth(), (float) t.line);
        }

        const auto step = a.getWidth() / (float) (moments.size() - 1);
        const auto between = [&] (auto top, auto low)   // two heights over time
        {
            juce::Path shape;
            for (size_t i = 0; i < moments.size(); ++i)
            {
                const juce::Point<float> p (a.getX() + step * (float) i, y (a, top (moments[(next + i) % moments.size()])));
                if (i == 0)
                    shape.startNewSubPath (p);
                else
                    shape.lineTo (p);
            }
            for (size_t i = moments.size(); i-- > 0;)
                shape.lineTo (a.getX() + step * (float) i, y (a, low (moments[(next + i) % moments.size()])));
            shape.closeSubPath();
            return shape;
        };
        const auto left = [] (const Moment& m) { return m.level - m.taken; };
        g.setColour (ink.withMultipliedAlpha (0.25f));
        g.fillPath (between (left, [this] (const Moment&) { return floor; }));
        g.setColour (ink.withMultipliedAlpha (0.7f));
        g.fillPath (between ([] (const Moment& m) { return m.level; }, left));
    }

private:
    struct Moment { float level, taken; };
    const float floor;
    std::array<Moment, 120> moments {};   // 30 a second
    size_t next = 0;
};

/** The level it listens to and what's taken away (LevelHistory, -60 to 0 dB). The threshold is a line across, with a
    handle: up and down for it, the wheel for the ratio. The curve of level in (across) against out (up) lies over it, on
    the same scale: it's what shows while nothing plays. */
class CompressorFace final : public DeviceFace
{
public:
    explicit CompressorFace (CompressorPlugin& p) : compressor (p), listening (p.detected)
    {
        handles.push_back ({ {}, scale (p.threshold, floor, 0.0f), p.ratio.get(), nullptr, { 0.04f, 0.0f } });
    }

private:
    static constexpr float floor = -60.0f;
    CompressorPlugin& compressor;
    LevelTap::Watch listening;
    LevelHistory history { floor };

    double state() override
    {
        const auto scrolled = history.add (compressor.detected, compressor.getGainReduction());
        return parametersState (compressor) + scrolled;
    }
    Drag dragFor (juce::Point<float>) override { return { { compressor.ratio.get(), {}, {} }, handles.front().up }; }

    void paintScreen (juce::Graphics& g, juce::Rectangle<float>, juce::Colour ink, juce::Colour faint) override
    {
        const auto& t = themeOf (*this);
        const auto a = plotArea();
        history.paint (g, a, t, ink, faint);

        ScreenLine curve;
        for (float x = 0.0f; x <= a.getWidth(); x += (float) t.space.xxs)
            curve.add ({ a.getX() + x, history.y (a, compressor.outputDb (floor - floor * x / a.getWidth())) });
        g.setColour (ink.withMultipliedAlpha (0.45f));
        g.strokePath (curve.get(), juce::PathStrokeType (curveWidth (t), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        g.setColour (ink);
        g.fillRect (a.getX(), history.y (a, compressor.threshold->getCurrentValue()) - (float) t.line / 2.0f, a.getWidth(), (float) t.line);
        paintHandles (g, ink);
    }
};

/** The level coming in and what the gate shuts out (LevelHistory, -80 to 0 dB). Two lines, each with a handle: Threshold
    at the left, and Range, fainter, at the right. */
class GateFace final : public DeviceFace
{
public:
    explicit GateFace (GatePlugin& p) : gate (p), listening (p.detected)
    {
        handles.push_back ({ {}, scale (p.threshold, floor, 0.0f), nullptr, nullptr, { 0.04f, 0.0f } });
        handles.push_back ({ {}, scale (p.range, floor, 0.0f), nullptr, nullptr, { 0.96f, 0.0f } });
    }

private:
    static constexpr float floor = -80.0f;
    GatePlugin& gate;
    LevelTap::Watch listening;
    LevelHistory history { floor };

    double state() override
    {
        const auto scrolled = history.add (gate.detected, gate.getGainReduction());
        return parametersState (gate) + scrolled;
    }
    Drag dragFor (juce::Point<float>) override { return { {}, handles.front().up }; }

    void paintScreen (juce::Graphics& g, juce::Rectangle<float>, juce::Colour ink, juce::Colour faint) override
    {
        const auto& t = themeOf (*this);
        const auto a = plotArea();
        history.paint (g, a, t, ink, faint);
        const auto line = [&] (const te::AutomatableParameter::Ptr& p, float strength)
        {
            g.setColour (ink.withMultipliedAlpha (strength));
            g.fillRect (a.getX(), history.y (a, p->getCurrentValue()) - (float) t.line / 2.0f, a.getWidth(), (float) t.line);
        };
        line (gate.range, 0.45f);
        line (gate.threshold, 1.0f);
        paintHandles (g, ink);
    }
};

//==============================================================================
/** One line across the screen, or more, each a function of how far across it is (0-1) giving how far up (0-1): what a
    device's knobs make of it. Later lines are fainter. */
class PlotFace final : public DeviceFace
{
public:
    using Line = std::function<float (float)>;
    using Turns = std::function<Drag (juce::Point<float>)>;
    PlotFace (te::Plugin& p, std::vector<Line> l, Turns t = {}, bool straight = false, std::vector<Handle> h = {})
        : plugin (p), lines (std::move (l)), drags (std::move (t)), diagonal (straight) { handles = std::move (h); }
    /** For a picture that moves by itself: a number that changes as it does. */
    std::function<double()> moving;

    /** The same controls wherever the drag starts. */
    static Turns both (Axis across, Axis up) { return [=] (juce::Point<float>) { return Drag { across, up }; }; }
    static Axis along (const te::AutomatableParameter::Ptr& p) { return { p.get(), {}, {} }; }

private:
    te::Plugin& plugin;
    std::vector<Line> lines;
    Turns drags;
    bool diagonal;   // with a guide where out is in

    double state() override { return parametersState (plugin) + (moving != nullptr ? moving() : 0.0); }
    Drag dragFor (juce::Point<float> at) override { return drags != nullptr ? drags (at) : Drag(); }

    void paintScreen (juce::Graphics& g, juce::Rectangle<float>, juce::Colour ink, juce::Colour faint) override
    {
        const auto& t = themeOf (*this);
        const auto a = plotArea();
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
        paintHandles (g, ink);
    }
};

/** A delay's repeats over two seconds, each as loud as it comes back; with Ping-pong the right's hang below the middle.
    The first repeat's top is a handle for the time between them and Mix, the second's for Feedback. */
class DelayFace final : public DeviceFace
{
public:
    explicit DelayFace (DelayPlugin& p) : delay (p) { aimHandles(); }

private:
    static constexpr double seconds = 2.0;
    DelayPlugin& delay;
    double aimedFor = 0.0;

    bool isSynced() const { return delay.sync->getCurrentValue() >= 0.5f; }
    bool isPingPong() const { return delay.pingPong->getCurrentValue() >= 0.5f; }
    double offset() const { return 1.0 + delay.offset->getCurrentValue() / 100.0; }
    bool isTwoSided() const { return isPingPong() || std::abs (offset() - 1.0) > 0.001; }   // left above the line, right below
    static float loudness (float mix) { return std::sqrt (mix / 100.0f); }

    /** Along the time between repeats: in steps of a note length while it follows the song. */
    Axis timeAxis() const
    {
        if (! isSynced())
            return scale (delay.time, 0.0f, (float) seconds * 1000.0f);
        return { delay.note.get(), [this] (float note) { return (float) (delay.noteSeconds (note) / seconds); },
                 [this] (float place)
                 {
                     auto best = 0.0f;
                     const auto away = [&] (float note) { return std::abs (delay.noteSeconds (note) - place * seconds); };
                     for (auto note = 0.0f; note <= delay.note->getValueRange().getEnd(); note += 1.0f)
                         best = away (note) < away (best) ? note : best;
                     return best;
                 } };
    }

    /** What the handles turn follows Timing and Ping-pong. */
    void aimHandles()
    {
        const auto half = [this] { return isTwoSided() ? 0.5f : 1.0f; };
        const auto base = [this] { return isTwoSided() ? 0.5f : 0.0f; };
        const auto first = [this] { return std::max (0.05f, loudness (baseValue (*delay.mix))); };   // as loud as the repeats start
        const auto way = [this] { return isPingPong() ? -1.0f : 1.0f; };   // the second hangs down
        const auto apart = [this] { return isSynced() ? (float) delay.noteSeconds (baseValue (*delay.note)) : baseValue (*delay.time) / 1000.0f; };
        const auto spread = [this] { return isPingPong() ? (float) (1.0 + offset()) : 2.0f; };
        handles.assign ({
            { timeAxis(),
              { delay.mix.get(), [=] (float v) { return base() + half() * loudness (v); }, [=] (float place) { return 100.0f * juce::square (std::max (0.0f, (place - base()) / half())); } } },
            { {},
              { delay.feedback.get(), [=] (float v) { return base() + way() * half() * first() * v / 100.0f; }, [=] (float place) { return 100.0f * way() * (place - base()) / (half() * first()); } },
              nullptr, nullptr, { apart() * spread() / (float) seconds, 0.0f } } });
    }

    double state() override
    {
        const auto now = parametersState (delay) + delay.delaySeconds() * 100.0;
        if (std::exchange (aimedFor, now) != now)
            aimHandles();
        return now;
    }
    /** Anywhere else: the time across, Feedback up. */
    Drag dragFor (juce::Point<float>) override
    {
        return { { isSynced() ? delay.note.get() : delay.time.get(), {}, {} }, { delay.feedback.get(), {}, {} } };
    }

    void paintScreen (juce::Graphics& g, juce::Rectangle<float>, juce::Colour ink, juce::Colour faint) override
    {
        const auto& t = themeOf (*this);
        const auto a = plotArea();
        const auto pingPong = isPingPong(), twoSided = isTwoSided();
        const auto width = curveWidth (t) * 2.0f, base = twoSided ? a.getCentreY() : a.getBottom(), most = twoSided ? a.getHeight() / 2.0f : a.getHeight();
        g.setColour (faint);
        g.fillRect (a.withY (base - (float) t.line).withHeight ((float) t.line));
        const auto bar = [&] (double at, float level, bool down)
        {
            const auto x = a.getX() + a.getWidth() * (float) (at / seconds) - width / 2.0f;
            g.fillRect (juce::Rectangle<float> (x, down ? base : base - most * level, width, most * level));
        };
        bar (0.0, 1.0f, false);   // the sound itself
        if (twoSided)
            bar (0.0, 1.0f, true);
        const auto apart = std::max (0.004, delay.delaySeconds());
        const auto fed = delay.feedback->getCurrentValue() / 100.0f;
        auto level = loudness (delay.mix->getCurrentValue());
        g.setColour (ink);
        const auto held = delay.hold->getCurrentValue() >= 0.5f;
        double left = 0.0, right = 0.0;
        for (int n = 1; n < 500 && std::min (left, right) <= seconds && level > 0.01f; ++n, level = held ? level : std::min (1.0f, level * fed))
        {
            // A repeat that crosses over takes the time of the side it plays on.
            left += pingPong && n % 2 == 0 ? apart * offset() : apart;
            right += apart * offset();
            const auto down = pingPong && n % 2 == 0;
            if (left <= seconds)
                bar (left, level, down);
            if (! pingPong && twoSided && right <= seconds)
                bar (right, level, true);
        }
        paintHandles (g, ink);
    }
};

/** Piano keys from a C to a C, some of them lit and some with a ring. A click on one is the device's to use. */
class KeyboardFace : public DeviceFace
{
protected:
    /** In semitones from a C. */
    virtual juce::Range<int> shown() const { return { 0, 25 }; }
    virtual bool isLit (int step) const = 0;
    virtual bool hasRing (int step) const = 0;
    virtual bool takesClick (int /*step*/) const { return true; }
    virtual void click (int step) = 0;
    /** The key under the mouse, if a click there does something. */
    std::optional<int> keyAt (juce::Point<float> p) const
    {
        for (const auto black : { true, false })
            for (int step = shown().getStart(); step < shown().getEnd(); ++step)
                if (isBlack (step) == black && keyArea (step).contains (p))
                    return takesClick (step) ? std::optional (step) : std::nullopt;
        return std::nullopt;
    }

private:
    static bool isBlack (int step) { return juce::MidiMessage::isMidiNoteBlack (60 + step); }
    juce::Rectangle<float> keyArea (int step) const
    {
        const auto a = screenArea();
        const auto range = shown();
        const auto whitesTo = [&] (int to) { int n = 0; for (int i = range.getStart(); i < to; ++i) n += isBlack (i) ? 0 : 1; return (float) n; };
        const auto width = a.getWidth() / whitesTo (range.getEnd());
        const auto x = a.getX() + whitesTo (step) * width;
        return isBlack (step) ? juce::Rectangle<float> (x - width * 0.3f, a.getY(), width * 0.6f, a.getHeight() * 0.6f)
                              : juce::Rectangle<float> (x, a.getY(), width - (float) themeOf (*this).line, a.getHeight());
    }

    void paintScreen (juce::Graphics& g, juce::Rectangle<float>, juce::Colour ink, juce::Colour faint) override
    {
        const auto& t = themeOf (*this);
        const auto range = shown();
        for (const auto black : { false, true })
        {
            juce::Graphics::ScopedSaveState clip (g);
            for (int step = range.getStart(); ! black && step < range.getEnd(); ++step)   // the white keys leave room for the black ones
                if (isBlack (step))
                    g.excludeClipRegion (keyArea (step).expanded ((float) t.line).toNearestInt());
            for (int step = range.getStart(); step < range.getEnd(); ++step)
                if (isBlack (step) == black)
                {
                    g.setColour (isLit (step) ? ink : black ? faint.withMultipliedAlpha (0.5f) : faint);
                    if (hasRing (step))
                        paintRinged (g, step, ink);
                    else
                        g.fillRect (keyArea (step));
                }
        }
    }

    /** Its ring is cut out of the key while that's lit. */
    void paintRinged (juce::Graphics& g, int step, juce::Colour ink) const
    {
        const auto& t = themeOf (*this);
        const auto area = keyArea (step);
        const auto d = std::min ((float) t.space.s, area.getWidth() - 2.0f * (float) t.line);
        const auto ring = juce::Rectangle<float> (d, d).withCentre ({ area.getCentreX(), area.getBottom() - (float) t.space.s });
        juce::Path key;
        key.setUsingNonZeroWinding (false);
        key.addRectangle (area);
        key.addEllipse (ring);
        key.addEllipse (ring.reduced ((float) t.line * 1.5f));
        g.fillPath (key);
        if (! isLit (step))
        {
            g.setColour (ink);
            g.drawEllipse (ring, (float) t.line * 1.5f);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        setMouseCursor (keyAt (e.position).has_value() ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (const auto key = keyAt (e.position); key.has_value() && ! e.mods.isPopupMenu())
            click (*key);
        else
            DeviceFace::mouseDown (e);
    }
};

/** The keys from the one you play up, with those the Chord adds lit; the one you play has a ring. A click on another adds
    it or takes it out, which makes the chord your own. */
class ChordFace final : public KeyboardFace
{
public:
    explicit ChordFace (ChordPlugin& p) : chord (p) {}

private:
    ChordPlugin& chord;

    double state() override { return parametersState (chord); }

    /** Two octaves, or as many as hold the notes there are. */
    juce::Range<int> shown() const override
    {
        const auto notes = chord.notes();
        const auto lowest = notes.steps[0], highest = notes.steps[notes.count - 1];
        return { -12 * ((11 - std::min (0, lowest)) / 12), 12 * std::max (2, (highest + 11) / 12) + 1 };
    }
    bool isLit (int step) const override
    {
        const auto notes = chord.notes();
        const auto end = notes.steps.begin() + notes.count;
        return std::find (notes.steps.begin(), end, step) != end;
    }
    bool hasRing (int step) const override { return step == 0; }
    bool takesClick (int step) const override { return step != 0; }

    juce::String getTooltip() override
    {
        return keyAt (getMouseXYRelative().toFloat()).has_value() ? "Click to add this note to the chord, or take it out."
                                                                 : "The key you play has a ring. Click another to add it to the chord or take it out.";
    }

    void click (int key) override
    {
        // What's lit becomes the chord, with no Inversion left to move what's clicked: only the key you play comes back
        // down if it had been moved up.
        const auto heard = chord.notes();
        std::vector<int> own (heard.steps.begin(), heard.steps.begin() + heard.count);
        const auto takeOut = [&] (int step)
        {
            const auto found = std::find (own.begin(), own.end(), step);
            const auto there = found != own.end();
            if (there)
                own.erase (found);
            return there;
        };
        const auto lit = std::find (own.begin(), own.end(), key) != own.end();
        if (! takeOut (0))
            takeOut (12);
        if (! lit && (own.size() >= chord.added.size() || key > 24))
            return;
        if (! lit)
            own.push_back (key);
        else
            takeOut (key);
        for (auto& step : own)   // as far as a note of your own goes
            step = step > 24 ? step - 12 : step;
        std::sort (own.begin(), own.end());
        own.resize (chord.added.size());

        auto first = true;   // all one undo step
        const auto put = [&] (const te::AutomatableParameter::Ptr& p, int value)
        {
            if (juce::roundToInt (baseValue (*p)) == value)
                return;
            ParameterGesture turn (*p);
            turn.begin (std::exchange (first, false));
            turn.set (p->valueRange.convertTo0to1 ((float) value));
            turn.end();
        };
        for (size_t i = 0; i < own.size(); ++i)
            put (chord.added[i], own[i]);
        put (chord.chord, 0);
        put (chord.inversion, 0);
    }
};

/** The scale's notes lit over two octaves, with a ring on its home note. A click on a key makes that the home note. */
class ScaleFace final : public KeyboardFace
{
public:
    explicit ScaleFace (ScalePlugin& p) : scale (p) {}

private:
    ScalePlugin& scale;

    int root() const { return juce::roundToInt (scale.root->getCurrentValue()); }
    double state() override { return parametersState (scale); }
    bool isLit (int step) const override { return inScale (60 + step, root(), juce::roundToInt (scale.scale->getCurrentValue())); }
    bool hasRing (int step) const override { return step % 12 == root(); }
    juce::String getTooltip() override { return "The notes of the scale; its home note has a ring. Click a key to make it the home note."; }
    void click (int key) override
    {
        ParameterGesture turn (*scale.root);
        turn.begin();
        turn.set (scale.root->valueRange.convertTo0to1 ((float) (key % 12)));
        turn.end();
    }
};

/** Sixteen steps of the Arpeggiator as it plays three held keys: how high, how long, how late and how loud each is; paler
    all over the less often a step plays. Drag across for Gate, up for Octaves. */
class ArpFace final : public DeviceFace
{
public:
    explicit ArpFace (ArpPlugin& p) : arp (p) {}

private:
    static constexpr int steps = 16, keys = 3;
    ArpPlugin& arp;

    double state() override { return parametersState (arp); }
    Drag dragFor (juce::Point<float>) override { return { { arp.gate.get(), {}, {} }, { arp.octaves.get(), {}, {} } }; }

    void paintScreen (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour ink, juce::Colour faint) override
    {
        const auto& t = themeOf (*this);
        const auto style = juce::roundToInt (arp.style->getCurrentValue()), octaves = juce::roundToInt (arp.octaves->getCurrentValue());
        const auto total = keys * octaves;
        const auto wide = a.getWidth() / (float) steps, high = a.getHeight() / (float) std::max (2 * keys, total);
        const auto lowest = a.getCentreY() + high * (float) total / 2.0f;
        if (t.parts.screenGuides)
        {
            g.setColour (faint);
            for (int beat = 1; beat < steps / 4; ++beat)
                g.fillRect (a.getX() + wide * (float) (4 * beat), a.getY(), (float) t.line, a.getHeight());
        }
        const auto often = 0.3f + 0.7f * arp.chance->getCurrentValue() / 100.0f;
        juce::Random any (3);   // the same picture every time
        for (int step = 0; step < steps; ++step)
        {
            const auto x = a.getX() + wide * (float) (step + arp.lateAt (step));
            const auto length = std::max ((float) t.line, wide * arp.gate->getCurrentValue() / 100.0f - (float) t.line);
            g.setColour (ink.withMultipliedAlpha (often * arp.levelAt (step)));
            const auto bar = [&] (int place)
            {
                g.fillRect (juce::Rectangle<float> (x, lowest - high * (float) (place + 1), length, high - (float) t.line).getIntersection (a));
            };
            if (style == ArpPlugin::together)
                for (int key = 0; key < keys; ++key)
                    bar (keys * (step % octaves) + key);
            else
                bar (style == ArpPlugin::anyOrder ? any.nextInt (total) : ArpPlugin::placeOf (style, step, total));
        }
    }
};

/** The note, then its repeats side by side: each as high as it's moved, as tall as it's loud and as long as Gate holds it.
    Drag up for Pitch, across for Fade. */
class NoteEchoFace final : public DeviceFace
{
public:
    explicit NoteEchoFace (NoteEchoPlugin& p) : echo (p) {}

private:
    NoteEchoPlugin& echo;

    double state() override { return parametersState (echo); }
    Drag dragFor (juce::Point<float>) override { return { { echo.fade.get(), {}, {} }, { echo.pitch.get(), {}, {} } }; }

    void paintScreen (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour ink, juce::Colour faint) override
    {
        const auto& t = themeOf (*this);
        const auto repeats = juce::roundToInt (echo.repeats->getCurrentValue());
        const auto pitch = echo.pitch->getCurrentValue();
        const auto tallest = a.getHeight() * 0.3f, wide = a.getWidth() / (float) (repeats + 1);
        const auto last = pitch * (float) repeats;
        const auto perStep = (a.getHeight() - tallest) / std::max (24.0f, std::abs (last));   // two octaves, or as far as they go
        const auto played = a.getCentreY() + perStep * last / 2.0f;
        if (t.parts.screenGuides)
        {
            g.setColour (faint);
            g.fillRect (a.getX(), played, a.getWidth(), (float) t.line);
        }
        auto level = 1.0f;
        for (int i = 0; i <= repeats; ++i)
        {
            const auto length = (wide - (float) t.line) * echo.gate->getCurrentValue() / 100.0f;
            const auto tall = tallest * level;
            g.setColour (ink.withMultipliedAlpha (0.4f + 0.6f * level));
            if (tall > 0.0f)
                g.fillRect (a.getX() + wide * (float) i, played - perStep * pitch * (float) i - tall / 2.0f, length, tall);
            level *= 1.0f - echo.fade->getCurrentValue() / 100.0f;
        }
    }
};

/** The Wavetable's two oscillators, A over B: the shapes of each one's table going back into the distance, and in front
    the one heard now, which moves as a note's links move it. Drag up and down on one for its Position; double-click to
    put it back. */
class WavetableFace final : public DeviceFace
{
public:
    explicit WavetableFace (WavetablePlugin& p) : synth (p) {}

private:
    static constexpr int behind = 8, points = 64;
    WavetablePlugin& synth;
    std::array<juce::Path, 2> shapes;   // the ones behind, kept while the table, the warp and the size stay
    std::array<double, 2> drawnFor { -1.0, -1.0 };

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

    Drag dragFor (juce::Point<float> at) override
    {
        return { {}, { synth.oscillators[at.y > 0.5f ? 0 : 1].place.get(), [] (float v) { return v / 200.0f; }, [] (float place) { return place * 200.0f; } } };   // half the screen is the whole table
    }
};

/** Attack, decay, sustain, release across the width: each time takes more room the longer it is, never all of it. */
constexpr float leastRoom = 0.01f, mostRoom = 0.28f;
float envelopeRoom (float seconds) { return leastRoom + mostRoom * std::sqrt (std::min (1.0f, seconds / 10.0f)); }
float secondsIn (float room) { return 10.0f * juce::square (std::max (0.0f, room - leastRoom) / mostRoom); }

float envelopeAt (float x, float attack, float decay, float sustain, float release)
{
    const auto a = envelopeRoom (attack), d = envelopeRoom (decay), r = envelopeRoom (release), held = 1.0f - r;
    if (x < a)
        return x / a;
    if (x < a + d)
        return 1.0f + (sustain - 1.0f) * (1.0f - juce::square (1.0f - (x - a) / d));
    return x < held ? sustain : sustain * juce::square (1.0f - (x - held) / r);
}

//==============================================================================
/** The gain reduction over the last three seconds, hanging from the top (0–12 dB), newest at the right. The Ceiling is a
    line on the same scale, with a handle. */
class LimiterFace final : public DeviceFace
{
public:
    explicit LimiterFace (LimiterPlugin& p) : limiter (p)
    {
        history.fill (0.0f);
        handles.push_back ({ {}, scale (p.ceiling, -reductionRange, 0.0f), nullptr, nullptr, { 0.04f, 0.0f } });
    }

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

    Drag dragFor (juce::Point<float>) override { return { {}, handles.front().up }; }

    void paintScreen (juce::Graphics& g, juce::Rectangle<float>, juce::Colour ink, juce::Colour faint) override
    {
        const auto& t = themeOf (*this);
        const auto a = plotArea();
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
        g.fillRect (a.getX(), a.getY() - a.getHeight() * limiter.ceiling->getCurrentValue() / reductionRange - (float) t.line / 2.0f, a.getWidth(), (float) t.line);
        paintHandles (g, ink);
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

    // Attack: the line the sound fades in along, from where it starts (at End and leftwards with Reverse), its dot near the top,
    // clear of the wave.
    static constexpr float dotAt = 0.875f;
    bool backwards() const { return sampler.reverse->getCurrentValue() >= 0.5f; }
    float fadeFrom (juce::Rectangle<float> a) const { return xOf (backwards() ? sampler.end : sampler.start, a); }
    /** How far across the picture a second is, towards where the sound goes. */
    float acrossASecond (juce::Rectangle<float> a) const
    {
        const auto seconds = (float) sampler.getSecondsTuned();
        return seconds > 0.0f ? (backwards() ? -1.0f : 1.0f) * a.getWidth() / seconds : 0.0f;
    }
    juce::Point<float> fadeDot (juce::Rectangle<float> a) const
    {
        const auto x = fadeFrom (a) + acrossASecond (a) * baseValue (*sampler.attack) * dotAt;
        return { juce::jlimit (a.getX(), a.getRight(), x), a.getBottom() - a.getHeight() * dotAt };
    }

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
        const auto fade = acrossASecond (a) * baseValue (*sampler.attack);
        for (size_t i = 0; i < wave->size(); ++i)
        {
            const auto x = a.getX() + step * (float) i;
            const auto plays = x >= from && x < to;
            const auto loud = (plays && fade != 0.0f ? juce::jlimit (0.0f, 1.0f, (x - fadeFrom (a)) / fade) : 1.0f) * a.getHeight() / 2.0f;
            const auto top = a.getCentreY() - juce::jlimit (0.0f, 1.0f, (*wave)[i].getEnd()) * loud;
            const auto bottom = a.getCentreY() - juce::jlimit (-1.0f, 0.0f, (*wave)[i].getStart()) * loud;
            g.setColour (plays ? ink : faint);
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
        {
            juce::Graphics::ScopedSaveState clip (g);
            g.reduceClipRegion (a.toNearestInt());
            const auto x = fadeFrom (a);
            g.setColour (ink);
            g.drawLine ({ x, a.getBottom(), x + fade, a.getY() }, curveWidth (t));
            g.fillEllipse (juce::Rectangle<float> (d, d).withCentre (fadeDot (a)));
        }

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
        // The fade's dot may be just under Start's or End's: the nearer one.
        const auto dotOf = [&] (const te::AutomatableParameter::Ptr& edge) { return juce::Point<float> (xOf (edge, a), a.getY() + (float) themeOf (*this).space.m / 2.0f); };
        const auto toFade = p.getDistanceFrom (fadeDot (a)), toEdge = std::min (p.getDistanceFrom (dotOf (sampler.start)), p.getDistanceFrom (dotOf (sampler.end)));
        if (sampler.getSecondsTuned() > 0.0 && toFade <= reach && toFade < toEdge)
            return sampler.attack.get();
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
        else
        {
            DeviceFace::mouseDown (e);
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragged == nullptr)
            return;
        const auto a = screenArea();
        if (dragged == sampler.attack.get())
        {
            const auto& range = dragged->valueRange;
            const auto seconds = (e.position.x - fadeFrom (a)) / acrossASecond (a) / dotAt;
            return move->set (range.convertTo0to1 (juce::jlimit (range.start, range.end, seconds)));
        }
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

    juce::String getTooltip() override
    {
        const auto* p = handleAt (getMouseXYRelative().toFloat());
        return p != nullptr ? "Drag for " + p->getParameterName() + ". Double-click to put it back." : juce::String();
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

/** Dragging an envelope as envelopeAt draws it: its attack, its decay with Sustain, Sustain, or its release, by where. */
DeviceFace::Drag envelopeDrag (float x, const te::AutomatableParameter::Ptr& attack, const te::AutomatableParameter::Ptr& decay,
                               const te::AutomatableParameter::Ptr& sustain, const te::AutomatableParameter::Ptr& release)
{
    const auto time = [] (const te::AutomatableParameter::Ptr& p, float way) -> DeviceFace::Axis
    {
        return { p.get(), [way] (float s) { return way * envelopeRoom (s); }, [way] (float place) { return secondsIn (way * place); } };
    };
    const auto room = [] (const te::AutomatableParameter::Ptr& p) { return envelopeRoom (baseValue (*p)); };
    const DeviceFace::Axis level { sustain.get(), {}, {} };
    const auto a = std::max (0.05f, room (attack)), d = std::max (0.08f, room (decay));   // wide enough to catch
    if (x < a)
        return { time (attack, 1.0f), {} };
    if (x < a + d)
        return { time (decay, 1.0f), level };
    return x < 1.0f - std::max (0.08f, room (release)) ? DeviceFace::Drag { {}, level } : DeviceFace::Drag { time (release, -1.0f), {} };
}

/** Its corners: the top of the attack, where the decay meets Sustain, and where the release begins. */
std::vector<DeviceFace::Handle> envelopeHandles (const te::AutomatableParameter::Ptr& attack, const te::AutomatableParameter::Ptr& decay,
                                                 const te::AutomatableParameter::Ptr& sustain, const te::AutomatableParameter::Ptr& release)
{
    const auto after = [attack] { return envelopeRoom (baseValue (*attack)); };
    const auto level = DeviceFace::scale (sustain, 0.0f, 100.0f);
    return { { { attack.get(), envelopeRoom, secondsIn }, {}, nullptr, nullptr, { 0.0f, 1.0f } },
             { { decay.get(), [after] (float s) { return after() + envelopeRoom (s); }, [after] (float place) { return secondsIn (place - after()); } }, level },
             { { release.get(), [] (float s) { return 1.0f - envelopeRoom (s); }, [] (float place) { return secondsIn (1.0f - place); } }, level } };
}

/** Lines for the devices whose knobs shape a level, a wave or a tone. */
std::unique_ptr<DeviceFace> plotFor (te::Plugin& plugin)
{
    const auto value = [] (const te::AutomatableParameter::Ptr& p) { return p->getCurrentValue(); };
    const auto percent = [] (const te::AutomatableParameter::Ptr& p) { return p->getCurrentValue() / 100.0f; };
    const auto hertz = [] (float x) { return 20.0f * std::pow (1000.0f, x); };
    if (auto* filter = dynamic_cast<FilterPlugin*> (&plugin))   // 20 Hz to 20 kHz, -36 to +24 dB; fainter, where the LFO and Follow have it
    {
        const auto moved = [=]
        {
            const auto moves = value (filter->amount) != 0.0f || value (filter->follow) != 0.0f;
            return moves && filter->movedCutoff() > 0.0f ? filter->movedCutoff() : value (filter->cutoff);
        };
        const auto at = [=] (float x, float cutoff) { return (filter->responseDb (hertz (x), cutoff) + 36.0f) / 60.0f; };
        // The handle rides the curve, which at the cutoff is as high as Resonance makes it (responseDb, for a low or high pass).
        const DeviceFace::Axis peak { filter->resonance.get(), [] (float v) { return (36.0f - 20.0f * std::log10 (2.0f - 0.0196f * v)) / 60.0f; },
                                      [] (float place) { return (2.0f - std::pow (10.0f, (36.0f - 60.0f * place) / 20.0f)) / 0.0196f; } };
        auto face = std::make_unique<PlotFace> (plugin, std::vector<PlotFace::Line> { [=] (float x) { return at (x, value (filter->cutoff)); }, [=] (float x) { return at (x, moved()); } },
                                                PlotFace::both (PlotFace::hertz (filter->cutoff), PlotFace::along (filter->resonance)), false,
                                                std::vector<DeviceFace::Handle> { { DeviceFace::hertz (filter->cutoff), peak, filter->resonance.get() } });
        face->moving = [=] { return (double) moved(); };
        return face;
    }
    if (auto* saturator = dynamic_cast<SaturatorPlugin*> (&plugin))   // level in across, out up
        return std::make_unique<PlotFace> (plugin, std::vector<PlotFace::Line> { [=] (float x) { return 0.5f + 0.5f * saturator->shape (2.0f * x - 1.0f); } },
                                           PlotFace::both (PlotFace::along (saturator->tone), PlotFace::along (saturator->drive)), true);
    if (auto* crusher = dynamic_cast<CrusherPlugin*> (&plugin))   // one wave, as many steps across and up as it's left with (across: of 32 kHz)
        return std::make_unique<PlotFace> (plugin, std::vector<PlotFace::Line> { [=] (float x)
        {
            const auto across = std::max (2.0f, 128.0f * value (crusher->sampleRate) / 48000.0f), up = std::pow (2.0f, value (crusher->bits) - 1.0f);
            return 0.5f + 0.45f * std::round (std::sin (juce::MathConstants<float>::twoPi * std::floor (x * across) / across) * up) / up;
        }, [] (float x) { return 0.5f + 0.45f * std::sin (juce::MathConstants<float>::twoPi * x); } }, PlotFace::both (PlotFace::along (crusher->sampleRate), PlotFace::along (crusher->bits)));
    if (auto* reverb = dynamic_cast<ReverbPlugin*> (&plugin))   // the tail: twenty seconds, stretched so a short one has room; taller the bigger the space
    {
        constexpr float longest = 20.0f;
        const auto pre = [=] { return baseValue (*reverb->preDelay) / 1000.0f; };
        const auto tall = [] (float size) { return 0.5f + 0.5f * (size - 20.0f) / 180.0f; };
        // The handle is halfway down the tail; with Hold on there's no way down, so it sits on the level line.
        const auto along = [=] { return value (reverb->hold) >= 0.5f ? 1.0f : 0.5f; };
        const DeviceFace::Axis length { reverb->decay.get(), [=] (float s) { return std::sqrt ((pre() + s / 2.0f) / longest); },
                                        [=] (float place) { return 2.0f * (longest * juce::square (std::max (0.0f, place)) - pre()); } };
        const DeviceFace::Axis room { reverb->size.get(), [=] (float size) { return tall (size) * along(); },
                                      [=] (float place) { return 20.0f + 360.0f * (place / along() - 0.5f); } };
        return std::make_unique<PlotFace> (plugin, std::vector<PlotFace::Line> { [=] (float x)
        {
            const auto after = x * x * longest - value (reverb->preDelay) / 1000.0f;
            const auto left = value (reverb->hold) >= 0.5f ? 1.0f : std::max (0.0f, 1.0f - after / value (reverb->decay));
            return after < 0.0f ? 0.0f : tall (value (reverb->size)) * left;
        } }, PlotFace::both (length, room), false, std::vector<DeviceFace::Handle> { { length, room } });
    }
    if (auto* tremolo = dynamic_cast<TremoloPlugin*> (&plugin))   // two pulses, left over right
        return std::make_unique<PlotFace> (plugin, std::vector<PlotFace::Line> { [=] (float x) { return tremolo->level (std::fmod (x * 2.0f, 1.0f), 0); },
                                                                               [=] (float x) { return tremolo->level (std::fmod (x * 2.0f, 1.0f), 1); } },
                                           PlotFace::both (PlotFace::along (tremolo->shape), PlotFace::scale (tremolo->depth, 100.0f, 0.0f)), false,
                                           // Where the first pulse is quietest, which widens as Shape hardens.
                                           std::vector<DeviceFace::Handle> { { { tremolo->shape.get(), [] (float v) { return 0.25f + 0.2f * v / 100.0f; }, [] (float place) { return (place - 0.25f) / 0.2f * 100.0f; } },
                                                                               PlotFace::scale (tremolo->depth, 100.0f, 0.0f) } });
    const auto sweep = [=] (te::AutomatableParameter::Ptr depth, te::AutomatableParameter::Ptr width, float apart)
    {
        return [=] (float x) { return 0.5f + 0.45f * percent (depth) * std::sin (juce::MathConstants<float>::twoPi * (x + apart * percent (width))); };
    };
    if (auto* chorus = dynamic_cast<ChorusPlugin*> (&plugin))   // one cycle, left over right
        return std::make_unique<PlotFace> (plugin, std::vector<PlotFace::Line> { sweep (chorus->depth, chorus->width, 0.0f), sweep (chorus->depth, chorus->width, 0.25f) },
                                           PlotFace::both (PlotFace::along (chorus->width), PlotFace::along (chorus->depth)));
    if (auto* phaser = dynamic_cast<PhaserPlugin*> (&plugin))
        return std::make_unique<PlotFace> (plugin, std::vector<PlotFace::Line> { sweep (phaser->depth, phaser->width, 0.0f), sweep (phaser->depth, phaser->width, 0.5f) },
                                           PlotFace::both (PlotFace::along (phaser->centre), PlotFace::along (phaser->depth)));
    if (auto* synth = dynamic_cast<SynthPlugin*> (&plugin))   // the volume's envelope, with its handles, over the filter's
        return std::make_unique<PlotFace> (plugin, std::vector<PlotFace::Line> {
            [=] (float x) { return envelopeAt (x, value (synth->attack), value (synth->decay), percent (synth->sustain), value (synth->release)); },
            [=] (float x) { return envelopeAt (x, value (synth->filterAttack), value (synth->filterDecay), percent (synth->filterSustain), value (synth->filterRelease)); } },
            [=] (juce::Point<float> at) { return envelopeDrag (at.x, synth->attack, synth->decay, synth->sustain, synth->release); }, false,
            envelopeHandles (synth->attack, synth->decay, synth->sustain, synth->release));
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
    if (auto* gate = dynamic_cast<GatePlugin*> (&plugin))
        return std::make_unique<GateFace> (*gate);
    if (auto* vocoder = dynamic_cast<VocoderPlugin*> (&plugin))
        return std::make_unique<VocoderFace> (*vocoder);
    if (auto* sampler = dynamic_cast<SamplerPlugin*> (&plugin))
        return std::make_unique<SamplerFace> (*sampler);
    if (auto* wavetable = dynamic_cast<WavetablePlugin*> (&plugin))
        return std::make_unique<WavetableFace> (*wavetable);
    if (auto* delay = dynamic_cast<DelayPlugin*> (&plugin))
        return std::make_unique<DelayFace> (*delay);
    if (auto* chord = dynamic_cast<ChordPlugin*> (&plugin))
        return std::make_unique<ChordFace> (*chord);
    if (auto* scale = dynamic_cast<ScalePlugin*> (&plugin))
        return std::make_unique<ScaleFace> (*scale);
    if (auto* arp = dynamic_cast<ArpPlugin*> (&plugin))
        return std::make_unique<ArpFace> (*arp);
    if (auto* echo = dynamic_cast<NoteEchoPlugin*> (&plugin))
        return std::make_unique<NoteEchoFace> (*echo);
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
    const auto inset = containerInset (t, t.material (MaterialRole::screen, "devices/screen"));
    return getLocalBounds().toFloat().reduced ((float) inset);
}

juce::Rectangle<float> DeviceFace::plotArea() const
{
    return handles.empty() ? screenArea() : screenArea().reduced ((float) themeOf (*this).space.m / 2.0f);
}

DeviceFace::Axis DeviceFace::scale (const te::AutomatableParameter::Ptr& p, float low, float high)
{
    return { p.get(), [=] (float v) { return (v - low) / (high - low); }, [=] (float place) { return low + place * (high - low); } };
}

DeviceFace::Axis DeviceFace::hertz (const te::AutomatableParameter::Ptr& p)
{
    return { p.get(), [] (float v) { return std::log (std::max (1.0f, v) / 20.0f) / std::log (1000.0f); }, [] (float place) { return 20.0f * std::pow (1000.0f, place); } };
}

namespace
{
float placeOn (const DeviceFace::Axis& axis, float value, float rest)
{
    return axis.param == nullptr ? rest : axis.toPlace != nullptr ? axis.toPlace (value) : axis.param->valueRange.convertTo0to1 (value);
}

juce::Point<float> pointIn (juce::Rectangle<float> a, float across, float up)
{
    return { a.getX() + a.getWidth() * juce::jlimit (0.0f, 1.0f, across), a.getBottom() - a.getHeight() * juce::jlimit (0.0f, 1.0f, up) };
}
} // namespace

juce::Point<float> DeviceFace::centreOf (const Handle& h) const
{
    // Where the hand put it; the picture itself moves with modulation.
    const auto set = [] (const Axis& axis) { return axis.param != nullptr ? baseValue (*axis.param) : 0.0f; };
    return pointIn (plotArea(), placeOn (h.across, set (h.across), h.rest.x), placeOn (h.up, set (h.up), h.rest.y));
}

int DeviceFace::handleAt (juce::Point<float> p) const
{
    auto nearest = (float) themeOf (*this).size.toggle / 2.0f;
    auto best = -1;
    for (size_t i = 0; i < handles.size(); ++i)
    {
        // Of two in one place, the picked one stays in reach.
        const auto distance = centreOf (handles[i]).getDistanceFrom (p) - ((int) i == picked ? 1.0f : 0.0f);
        if (distance <= nearest)
        {
            nearest = distance;
            best = (int) i;
        }
    }
    return best;
}

void DeviceFace::pickHandle (int index)
{
    if (std::exchange (picked, index) == index)
        return;
    repaint();
    if (onPick != nullptr)
        onPick();
}

DeviceFace::Drag DeviceFace::dragAt (juce::Point<float> p)
{
    if (const auto i = handleAt (p); i >= 0)
        return { handles[(size_t) i].across, handles[(size_t) i].up };
    return dragFor (placeOf (p));
}

void DeviceFace::paintHandles (juce::Graphics& g, juce::Colour ink) const
{
    const auto& t = themeOf (*this);
    const auto d = (float) t.space.m;
    for (size_t i = 0; i < handles.size(); ++i)
    {
        const auto& h = handles[i];
        const auto centre = centreOf (h);
        // From where it's set to where its sources have it now.
        for (const auto* axis : { &h.across, &h.up })
            if (axis->param != nullptr && axis->param->hasActiveModifierAssignments())
                if (const auto moving = modulationsOf (*axis->param); ! moving.empty())
                {
                    const auto now = [] (const Axis& a) { return a.param != nullptr ? a.param->getCurrentValue() : 0.0f; };
                    g.setColour (t.trackColour (moving.front().source.colour()));
                    g.drawLine ({ centre, pointIn (plotArea(), placeOn (h.across, now (h.across), h.rest.x), placeOn (h.up, now (h.up), h.rest.y)) },
                                t.partsOf ("devices/modulation").knobArc.width);
                    break;
                }
        const auto dot = juce::Rectangle<float> (d, d).withCentre (centre);
        g.setColour (ink);
        if (h.onOff == nullptr || h.onOff->getCurrentValue() >= 0.5f)
            g.fillEllipse (dot);
        else
            g.drawEllipse (dot.reduced ((float) t.line / 2.0f), (float) t.line);
        if ((int) i == picked)
            g.drawEllipse (dot.expanded ((float) t.space.xxs), (float) t.line);
    }
}

void DeviceFace::paint (juce::Graphics& g)
{
    const auto& t = themeOf (*this);
    const auto& screen = t.material (MaterialRole::screen, "devices/screen");
    const auto bounds = getLocalBounds().toFloat();
    paintMaterial (g, bounds, screen, { t, this });

    const auto ink = textColour (t, screen, t.roles.accent);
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

juce::Point<float> DeviceFace::placeOf (juce::Point<float> p) const
{
    const auto a = screenArea();
    return { juce::jlimit (0.0f, 1.0f, (p.x - a.getX()) / a.getWidth()), juce::jlimit (0.0f, 1.0f, (a.getBottom() - p.y) / a.getHeight()) };
}

juce::String DeviceFace::getTooltip()
{
    const auto mouse = getMouseXYRelative().toFloat();
    const auto drag = dragAt (mouse);
    juce::StringArray ways;
    if (drag.across.param != nullptr)
        ways.add ("across for " + drag.across.param->getParameterName());
    if (drag.up.param != nullptr)
        ways.add ("up and down for " + drag.up.param->getParameterName());
    if (const auto i = handleAt (mouse); i >= 0)
    {
        const auto& h = handles[(size_t) i];
        return "Drag " + ways.joinIntoString (", ") + "." + (h.wheel != nullptr ? " Turn the wheel for " + h.wheel->getParameterName() + "." : juce::String())
               + (h.onOff != nullptr ? " Double-click to switch it on or off." : "");
    }
    return ways.isEmpty() ? juce::String() : "Drag " + ways.joinIntoString (", ") + ". Double-click to put it back.";
}

void DeviceFace::mouseDown (const juce::MouseEvent& e)
{
    turning.clear();
    if (auto* card = getParentComponent(); card != nullptr && e.mods.isPopupMenu())   // its menu, as anywhere else on the card
        return card->mouseDown (e.getEventRelativeTo (card));
    if (e.getNumberOfClicks() > 1)   // a second click puts it back, or switches a handle
        return;
    const auto drag = dragAt (e.position);
    if (const auto handle = handleAt (e.position); handle >= 0)
        pickHandle (handle);
    for (const auto* axis : { &drag.across, &drag.up })
        if (axis->param != nullptr)
        {
            const auto value = baseValue (*axis->param);
            auto& t = turning.emplace_back (Turning { *axis, std::make_unique<ParameterGesture> (*axis->param),
                                                      axis->toPlace != nullptr ? axis->toPlace (value) : axis->param->valueRange.convertTo0to1 (value) });
            turns[turning.size() - 1] = axis == &drag.across;
            t.gesture->begin (turning.size() == 1);   // both are one undo step
        }
}

void DeviceFace::mouseDrag (const juce::MouseEvent& e)
{
    const auto a = plotArea();
    for (size_t i = 0; i < turning.size(); ++i)
    {
        auto& t = turning[i];
        const auto& range = t.axis.param->valueRange;
        // One past the picture's edge (a long note's repeat) still comes all the way back.
        const auto place = t.from + std::max (1.0f, t.from) * (turns[i] ? (float) e.getDistanceFromDragStartX() / a.getWidth() : (float) -e.getDistanceFromDragStartY() / a.getHeight());
        const auto value = t.axis.toValue != nullptr ? juce::jlimit (range.start, range.end, t.axis.toValue (place)) : range.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, place));
        t.gesture->set (range.convertTo0to1 (range.snapToLegalValue (value)));
    }
}

void DeviceFace::mouseUp (const juce::MouseEvent&)
{
    for (auto& t : turning)
        t.gesture->end();
    turning.clear();
}

void DeviceFace::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    const auto i = handleAt (e.position);
    if (i < 0 || handles[(size_t) i].wheel == nullptr || wheel.deltaY == 0.0f)
        return Component::mouseWheelMove (e, wheel);   // off the handles the panel still scrolls

    // A quarter of its travel for a whole unit of wheel, or a step a notch for one that has steps.
    auto& param = *handles[(size_t) i].wheel;
    const auto& values = param.valueRange;
    const auto step = values.interval > 0.0f ? std::copysign (values.interval / (values.end - values.start), wheel.deltaY) : wheel.deltaY * 0.25f;

    // One turn of the wheel is one undo step: a notch soon after the last on the same handle joins its step.
    const auto now = juce::Time::getMillisecondCounter();
    ParameterGesture turn (param);
    turn.begin (i != wheeled || now - lastWheel > 500);
    turn.set (juce::jlimit (0.0f, 1.0f, baseNormalised (param) + step));
    turn.end();
    wheeled = i;
    lastWheel = now;
    pickHandle (i);
}

void DeviceFace::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (const auto i = handleAt (e.position); i >= 0)
    {
        if (auto* onOff = handles[(size_t) i].onOff)
            ParameterGesture (*onOff).set (baseNormalised (*onOff) >= 0.5f ? 0.0f : 1.0f);
        return;
    }
    const auto drag = dragFor (placeOf (e.position));
    auto first = true;
    for (const auto* axis : { &drag.across, &drag.up })
        if (axis->param != nullptr)
            if (const auto usual = axis->param->getDefaultValue())
            {
                ParameterGesture back (*axis->param);
                back.begin (std::exchange (first, false));
                back.set (axis->param->valueRange.convertTo0to1 (*usual));
                back.end();
            }
}

void DeviceFace::mouseMove (const juce::MouseEvent& e)
{
    if (handleAt (e.position) >= 0)
        return setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    const auto drag = dragFor (placeOf (e.position));
    const auto across = drag.across.param != nullptr, up = drag.up.param != nullptr;
    setMouseCursor (across && up ? juce::MouseCursor::DraggingHandCursor : across ? juce::MouseCursor::LeftRightResizeCursor
                    : up         ? juce::MouseCursor::UpDownResizeCursor   : juce::MouseCursor::NormalCursor);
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
