#pragma once

#include "engine/Devices.h"
#include "theme/ThemeLookAndFeel.h"

namespace wwd
{
/** The strip along the bottom of the window: the selected track's device chain, one card per device, left to right
    (see docs/systems/devices.md). It polls the chain and the parameters at 30 Hz, so it follows every change,
    whoever made it. */
class DevicePanel final : public juce::Component,
                          private juce::Timer
{
public:
    DevicePanel();
    ~DevicePanel() override;

    /** The track whose chain is shown, or none. */
    void setTrack (te::AudioTrack*);

    void paint (juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override;

private:
    class Knob;
    class Card;

    te::AudioTrack::Ptr track;
    juce::Viewport viewport;
    juce::Component content;
    std::vector<std::unique_ptr<Card>> cards;
    juce::Label hint;
    juce::TextButton addDevice { "+ Device" };

    void showAddMenu();

    void timerCallback() override;
    void layoutCards();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DevicePanel)
};
} // namespace wwd
