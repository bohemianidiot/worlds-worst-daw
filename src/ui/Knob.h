#pragma once

#include "engine/Devices.h"
#include "theme/ThemeLookAndFeel.h"

namespace wwd
{
/** The right-click menu every parameter control shares: Show automation, Learn MIDI / Cancel, the mapping with
    Forget, and Unpin for a hosted plugin's pinned parameter; `extra` items (a send's Remove send) follow a separator. */
void showParameterMenu (te::AutomatableParameter&, juce::PopupMenu extra = {});

/** The mark a control with automation shows (automation.md, DRAFT): a dot in the automation colour at the bottom-left
    of `control`. */
void paintAutomatedMark (juce::Graphics&, const Theme&, juce::Rectangle<float> control);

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

/** A button that leaves right-clicks to a menu. */
class SwitchButton final : public juce::TextButton
{
public:
    std::function<void()> onMenu;

    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
};

/** One parameter: its name above a dial and the value as the device spells it, or, for a parameter with two states
    (on/off, 12/24 dB), above a button that shows the value and flips it with a click. Polled with refresh(). A small
    accent dot marks a parameter mapped to a MIDI controller, and the automation mark one with automation.
    Right-click for MIDI learn and Show automation. */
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
    const bool isSwitch;
    Dial dial;
    SwitchButton toggle;
    ParameterGesture gesture;
    bool mapped = false, automated = false;
    juce::Label name, value;

    juce::Component& control() { return isSwitch ? static_cast<juce::Component&> (toggle) : dial; }
};
} // namespace wwd
