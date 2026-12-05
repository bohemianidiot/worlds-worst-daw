#pragma once

#include "engine/AudioEngine.h"

namespace wwd
{
/** A device card's face (devices.md "Faces"): a screen beside the knobs showing what the device does. The EQ's response
    curve with a handle per band you can drag, the compressor's transfer curve and gain reduction, the limiter's gain
    reduction over the last few seconds. Drawn in the theme's `screen` material and through the effects aimed at
    screens; it repaints only when what it shows changes. Message thread only. */
class DeviceFace : public juce::Component,
                   private juce::Timer
{
public:
    /** The face for a stock device that has one, else nullptr. */
    static std::unique_ptr<DeviceFace> forPlugin (te::Plugin&);
    ~DeviceFace() override;

    void paint (juce::Graphics&) final;

protected:
    DeviceFace();

    /** Draws inside the screen: `ink` for the device's lines, `faint` for guides. */
    virtual void paintScreen (juce::Graphics&, juce::Rectangle<float> area, juce::Colour ink, juce::Colour faint) = 0;
    /** A number that changes whenever the picture would: polled 30 times a second. */
    virtual double state() = 0;
    /** The screen's drawing area in this component, clear of its corners and outline. */
    juce::Rectangle<float> screenArea() const;

private:
    double lastState = 0.0;
    void timerCallback() override;
};
} // namespace wwd
