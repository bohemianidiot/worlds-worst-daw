#pragma once

#include "engine/Devices.h"
#include "theme/ThemeLookAndFeel.h"

namespace wwd
{
/** The right-click menu every parameter control shares: Learn MIDI / Cancel, the mapping with Forget, and Unpin for
    a hosted plugin's pinned parameter. */
void showParameterMenu (te::AutomatableParameter&);

/** A rotary slider that leaves right-clicks to a menu. */
class Dial final : public juce::Slider
{
public:
    Dial() : juce::Slider (RotaryHorizontalVerticalDrag, NoTextBox) {}

    std::function<void()> onMenu;

    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
};

/** One parameter: its name, a dial and the value as the device spells it. Polled with refresh(). A small accent dot
    beside the dial marks a parameter mapped to a MIDI controller. */
class Knob final : public juce::Component
{
public:
    explicit Knob (te::AutomatableParameter&);

    te::AutomatableParameter& getParameter() { return *param; }
    void refresh();

    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override;

private:
    te::AutomatableParameter::Ptr param;
    Dial dial;
    ParameterGesture gesture;
    bool mapped = false;
    juce::Label name, value;
};
} // namespace wwd
