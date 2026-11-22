#include "StatusBar.h"
#include "theme/ThemeLookAndFeel.h"

namespace wwd
{
juce::String formatMs (int samples, double sampleRate)
{
    return juce::String (sampleRate > 0 ? samples * 1000.0 / sampleRate : 0.0, 1) + " ms";
}

juce::String describeDevice (juce::AudioIODevice* device)
{
    if (device == nullptr || ! device->isOpen())
        return "No audio device";

    const auto rate = device->getCurrentSampleRate();
    const auto kHz = rate / 1000.0;
    const auto kHzText = juce::approximatelyEqual (kHz, std::round (kHz)) ? juce::String (juce::roundToInt (kHz))
                                                                         : juce::String (kHz, 1);
    const juce::String dot (juce::CharPointer_UTF8 (" \xc2\xb7 "));

    return device->getName() + dot + kHzText + " kHz" + dot + juce::String (device->getCurrentBufferSizeSamples())
           + " samples" + dot + "out " + formatMs (device->getOutputLatencyInSamples(), rate);
}

StatusBar::StatusBar (juce::AudioDeviceManager& dm) : deviceManager (dm)
{
    for (auto* label : { &readout, &notice })
    {
        addAndMakeVisible (*label);
        label->setInterceptsMouseClicks (false, false);
        ThemeLookAndFeel::setTextStyle (*label, TextStyle::small);
    }

    notice.setJustificationType (juce::Justification::centredRight);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);

    deviceManager.addChangeListener (this);
    changeListenerCallback (nullptr);
    lookAndFeelChanged();
}

StatusBar::~StatusBar()
{
    deviceManager.removeChangeListener (this);
}

void StatusBar::showNotice (const juce::String& message)
{
    notice.setText (message, juce::dontSendNotification);
    startTimer (10000);   // a notice stays up for 10 s
}

void StatusBar::paint (juce::Graphics& g)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    g.fillAll (t.roles.surfaceStrip);
    ThemeLookAndFeel::drawDivider (g, *this, t, getLocalBounds().toFloat(), true);
}

void StatusBar::resized()
{
    auto area = getLocalBounds().reduced (ThemeLookAndFeel::theme (*this).space.m, 0);
    readout.setBounds (area.removeFromLeft (area.getWidth() / 2));
    notice.setBounds (area);
}

void StatusBar::lookAndFeelChanged()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    readout.setColour (juce::Label::textColourId, t.roles.textMuted);
    notice.setColour (juce::Label::textColourId, t.roles.stateWarning);
    resized();
    repaint();
}

void StatusBar::mouseUp (const juce::MouseEvent&)
{
    if (onClick != nullptr)
        onClick();
}

void StatusBar::changeListenerCallback (juce::ChangeBroadcaster*)
{
    readout.setText (describeDevice (deviceManager.getCurrentAudioDevice()), juce::dontSendNotification);
}

void StatusBar::timerCallback()
{
    stopTimer();
    notice.setText ({}, juce::dontSendNotification);
}
} // namespace wwd
