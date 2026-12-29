#pragma once

#include "StatusBar.h"
#include "engine/AudioEngine.h"
#include "theme/Elements.h"
#include "theme/PostEffect.h"
#include "theme/ThemeLookAndFeel.h"

namespace wwd
{
// Meter ballistics (DRAFT).
constexpr float meterFloorDb = -60.0f;     // the bottom of the scale
constexpr float meterHotDb = -12.0f;       // green below, amber above
constexpr float meterFallDbPerSecond = 24.0f;
constexpr double peakHoldSeconds = 1.5;

inline float meterProportion (float dB)
{
    return juce::jlimit (0.0f, 1.0f, (dB - meterFloorDb) / -meterFloorDb);
}

//==============================================================================
/** A stereo peak meter after the fader (or, while an armed track isn't monitored, its input): green, amber above
    −12 dBFS, red at 0 dBFS, a peak-hold line, and a clip light on top that stays lit until the meter is clicked. */
class LevelMeter final : public juce::Component,
                               public juce::SettableTooltipClient
{
public:
    LevelMeter (te::LevelMeterPlugin& p, const char* styleElement) : plugin (&p), element (styleElement)
    {
        tagElement (*this, element);
        setTooltip ("Level. Click to clear the red clip light.");
        listen (&plugin->measurer);
    }
    /** A device's own: `peak` gives a side's loudest since it was last asked, as a gain. */
    LevelMeter (std::function<float (int side)> peak, const char* styleElement) : element (styleElement), peakOf (std::move (peak))
    {
        tagElement (*this, element);
        setTooltip ("Level. Click to clear the red clip light.");
    }
    ~LevelMeter() override { listen (nullptr); }

    /** Reads `input` instead of the track's own level, or the track again for nullptr. */
    void showInput (te::LevelMeasurer* input)
    {
        if (auto* wanted = input != nullptr ? input : &plugin->measurer; wanted != source.get())
            listen (wanted);
    }

    void refresh()
    {
        const auto now = juce::Time::getMillisecondCounterHiRes() / 1000.0;
        const auto elapsed = (float) std::min (0.1, now - lastRefresh);
        lastRefresh = now;

        const auto mono = peakOf == nullptr && client.getNumChannelsUsed() < 2;
        const auto shown = [this]   // what's drawn of it: silence below the scale is all the same
        {
            const auto drawn = [] (float dB) { return std::max (dB, meterFloorDb); };
            return std::tuple (drawn (channels[0].level), drawn (channels[0].hold), drawn (channels[1].level), drawn (channels[1].hold), clipped);
        };
        const auto before = shown();
        for (int ch = 0; ch < 2; ++ch)
        {
            auto& c = channels[(size_t) ch];
            const auto peak = peakOf != nullptr ? juce::Decibels::gainToDecibels (peakOf (ch), silenceDb) : client.getAndClearAudioLevel (mono ? 0 : ch).dB;
            c.level = std::max (peak, c.level - meterFallDbPerSecond * elapsed);
            if (peak >= c.hold || now - c.holdSince > peakHoldSeconds)
            {
                c.hold = c.level;
                c.holdSince = now;
            }
            clipped = clipped || peak >= 0.0f;
        }
        if (shown() != before)
            repaint();
    }

    void paint (juce::Graphics& g) override
    {
        paintArt (g, *this, Post::Kind::meters, getLocalBounds().toFloat(), [this] (juce::Graphics& art) { paintMeter (art); });
    }

    void paintMeter (juce::Graphics& g) const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        auto area = getLocalBounds().toFloat();
        // The wells are inset surfaces in the meter's shape; the clip light fills its well red.
        const auto& part = t.partsOf (element).meter;
        PaintContext well { t, this };
        well.outline = juce::Colours::transparentBlack;
        if (clipped)
            well.fill = ThemeColour (t.roles.meterClip);
        paintMaterial (g, area.removeFromTop ((float) t.space.s), t.material (MaterialRole::inset), well, part.radius);
        well.fill.reset();
        area.removeFromTop ((float) t.space.xxs);

        for (const auto& c : channels)
        {
            auto bar = area.removeFromLeft (part.width);
            area.removeFromLeft ((float) t.space.xxs);
            paintMaterial (g, bar, t.material (MaterialRole::inset), well, part.radius);

            const auto heightAt = [&] (float dB) { return bar.getHeight() * meterProportion (dB); };
            const auto level = heightAt (c.level);
            const auto bottom = bar.getBottom();
            const auto fill = [&] (juce::Colour colour, float from, float to)
            {
                if (level > from)
                {
                    g.setColour (colour);
                    g.fillRect (bar.getX(), bottom - std::min (level, to), bar.getWidth(), std::min (level, to) - from);
                }
            };
            fill (t.roles.meterOk, 0.0f, heightAt (meterHotDb));
            fill (t.roles.meterHot, heightAt (meterHotDb), heightAt (0.0f) - (float) t.line);
            fill (t.roles.meterClip, heightAt (0.0f) - (float) t.line, bar.getHeight());

            if (c.hold > meterFloorDb)
            {
                g.setColour (t.roles.meterPeakHold);
                g.fillRect (bar.getX(), bottom - heightAt (c.hold), bar.getWidth(), (float) t.line);
            }
        }
    }

    void mouseDown (const juce::MouseEvent&) override
    {
        clipped = false;
        repaint();
    }

    int widthNeeded() const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        return 2 * (int) std::ceil (t.partsOf (element).meter.width) + t.space.xxs;
    }

private:
    struct Channel
    {
        float level = silenceDb, hold = silenceDb;
        double holdSince = 0.0;
        bool operator== (const Channel&) const = default;
    };

    juce::ReferenceCountedObjectPtr<te::LevelMeterPlugin> plugin;
    const char* element;
    std::function<float (int)> peakOf;
    juce::WeakReference<te::LevelMeasurer> source;   // an input's measurer can go with its device
    te::LevelMeasurer::Client client;

    void listen (te::LevelMeasurer* measurer)
    {
        if (source != nullptr)
            source->removeClient (client);
        source = measurer;
        if (measurer != nullptr)
            measurer->addClient (client);
        client.reset();
    }
    std::array<Channel, 2> channels;
    bool clipped = false;
    double lastRefresh = juce::Time::getMillisecondCounterHiRes() / 1000.0;
};
} // namespace wwd
