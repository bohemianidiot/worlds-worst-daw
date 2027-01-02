#pragma once

#include "SongSlider.h"
#include "engine/Devices.h"

namespace wwd
{
/** A line through points, for a screen. (Not by asking Path::isEmpty() whether to start: that stays true until there's
    a line, so the path would be nothing but starts.) */
class ScreenLine
{
public:
    void add (juce::Point<float> p)
    {
        if (std::exchange (started, true))
            path.lineTo (p);
        else
            path.startNewSubPath (p);
    }
    const juce::Path& get() const { return path; }

private:
    juce::Path path;
    bool started = false;
};

/** A device card's face (devices.md "Faces"): a screen beside the knobs showing what the device does. The EQ's response
    curve with a handle per band you can drag, the compressor's level over time and what it takes away, the limiter's gain
    reduction over the last few seconds. Drawn in the theme's `screen` material and through the effects aimed at
    screens; it repaints only when what it shows changes. Message thread only. */
class DeviceFace : public juce::Component,
                   public juce::TooltipClient,
                   private juce::Timer
{
public:
    /** The face for a stock device that has one, else nullptr. */
    static std::unique_ptr<DeviceFace> forPlugin (te::Plugin&);
    ~DeviceFace() override;

    void paint (juce::Graphics&) final;
    juce::String getTooltip() override;

    /** What a drag across and up the picture turns, where it started: the control under that part of the picture. */
    struct Axis
    {
        te::AutomatableParameter* param = nullptr;
        /** Where a value is on the picture (0..1) and back; none: along the control's own range. */
        std::function<float (float value)> toPlace;
        std::function<float (float place)> toValue;
    };
    struct Drag { Axis across, up; };

    /** A dot on the picture. Drag it: what `across` and `up` turn (one undo step). The wheel over it: `wheel`. A
        double-click: `onOff`, which also fills it. A press picks it. */
    struct Handle
    {
        Axis across, up;
        te::AutomatableParameter* wheel = nullptr;
        te::AutomatableParameter* onOff = nullptr;
        juce::Point<float> rest { 0.5f, 0.5f };   // where it stays along an axis that turns nothing
    };
    const std::vector<Handle>& getHandles() const { return handles; }
    /** In this component. */
    juce::Point<float> centreOf (const Handle&) const;
    int getPickedHandle() const { return picked; }   // -1: none
    void pickHandle (int);
    std::function<void()> onPick;   // another one was picked

    /** From `low` at one end to `high` at the other, evenly. */
    static Axis scale (const te::AutomatableParameter::Ptr&, float low, float high);
    /** 20 Hz to 20 kHz. */
    static Axis hertz (const te::AutomatableParameter::Ptr&);

protected:
    DeviceFace();

    /** Draws inside the screen: `ink` for the device's lines, `faint` for guides. */
    virtual void paintScreen (juce::Graphics&, juce::Rectangle<float> area, juce::Colour ink, juce::Colour faint) = 0;
    /** A number that changes whenever the picture would: polled 30 times a second. */
    virtual double state() = 0;
    /** The screen's drawing area in this component, clear of its corners and outline. */
    juce::Rectangle<float> screenArea() const;
    /** The part of it that values are placed on: clear of the edges where there are handles, so they stay whole. */
    juce::Rectangle<float> plotArea() const;
    std::vector<Handle> handles;   // set by the picture that has them; the same ones for as long as it's there
    void paintHandles (juce::Graphics&, juce::Colour ink) const;

    /** `at`: 0..1 across and up, off any handle. */
    virtual Drag dragFor (juce::Point<float> /*at*/) { return {}; }

    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;   // puts back what a drag there turns
    void mouseMove (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    int picked = -1, wheeled = -1;
    WheelTurn wheelTurn;
    int handleAt (juce::Point<float>) const;
    Drag dragAt (juce::Point<float>);   // the handle's there, else the picture's
    struct Turning { Axis axis; std::unique_ptr<ParameterGesture> gesture; float from = 0.0f; };
    std::vector<Turning> turning;   // while dragging: across, up
    bool turns[2] {};
    juce::Point<float> placeOf (juce::Point<float>) const;
    double lastState = 0.0;
    void timerCallback() override;
};
} // namespace wwd
