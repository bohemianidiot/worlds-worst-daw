#include "StatusBar.h"
#include "theme/Material.h"
#include "theme/ThemeLookAndFeel.h"
#include "theme/ThemeText.h"

namespace wwd
{
juce::String formatMs (int samples, double sampleRate)
{
    return formatMs (sampleRate > 0 ? samples / sampleRate : 0.0);
}

juce::String formatMs (double seconds)
{
    return juce::String (seconds * 1000.0, 1) + " ms";
}

juce::String formatDb (float dB)
{
    if (dB <= silenceDb)
        return juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x92\xe2\x88\x9e"));   // minus infinity
    return (dB > 0.0f ? "+" : "") + juce::String (dB, 1);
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
    midi.setText ("MIDI", juce::dontSendNotification);
    midi.setTooltip ("Lights while notes or knobs come in from a MIDI keyboard. Nothing? Click here: Settings lists the MIDI inputs.");
    for (auto* label : { &readout, &message, &midi })
    {
        addAndMakeVisible (*label);
        label->setInterceptsMouseClicks (false, false);
        ThemeLookAndFeel::setTextStyle (*label, TextStyle::small);
    }

    offer.setWantsKeyboardFocus (false);
    ThemeLookAndFeel::setTextStyle (offer, TextStyle::small);
    offer.onClick = [this] { if (onOffer != nullptr) onOffer (offer); };
    addChildComponent (offer);

    midi.setInterceptsMouseClicks (true, false);   // for its tooltip; a click goes on to the bar
    midi.addMouseListener (this, false);
    message.setJustificationType (juce::Justification::centredRight);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);

    deviceManager.addChangeListener (this);
    changeListenerCallback (nullptr);
    lookAndFeelChanged();
    startTimerHz (10);   // follows the mouse for the info line
}

StatusBar::~StatusBar()
{
    deviceManager.removeChangeListener (this);
}

void StatusBar::setReadoutSuffix (const juce::String& newSuffix)
{
    if (std::exchange (suffix, newSuffix) != newSuffix)
        changeListenerCallback (nullptr);
}

void StatusBar::showNotice (const juce::String& text)
{
    noticeUntil = juce::Time::getMillisecondCounterHiRes() + 10000.0;   // a notice stays up for 10 s
    message.setText (text, juce::dontSendNotification);
    message.setColour (juce::Label::textColourId, ThemeLookAndFeel::theme (*this).roles.stateWarning);
}

void StatusBar::setOffer (const juce::String& text, const juce::String& tooltip)
{
    if (offer.getButtonText() == text && offer.getTooltip() == tooltip)
        return;
    offer.setButtonText (text);
    offer.setTooltip (tooltip);
    offer.setVisible (text.isNotEmpty());
    resized();
}

void StatusBar::resized()
{
    auto area = getLocalBounds();   // its panel keeps it clear of the edges
    const auto& t = ThemeLookAndFeel::theme (*this);
    midi.setBounds (area.removeFromLeft (ThemeText::fitWidth (t, TextStyle::small, midi.getText())
                                            + 2 * containerInset (t, t.material (MaterialRole::card))));   // its word on the word line;
    if (offer.isVisible())
    {
        offer.setBounds (area.removeFromRight (ThemeText::fitWidth (t, TextStyle::small, offer.getButtonText()) + 2 * t.space.m));
        area.removeFromRight (t.space.s);
    }
    readout.setBounds (area.removeFromLeft (area.getWidth() / 2));
    message.setBounds (area);
}

void StatusBar::lookAndFeelChanged()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    readout.setColour (juce::Label::textColourId, t.roles.textMuted);
    midi.setColour (juce::Label::textColourId, midiLit ? t.roles.accent : t.roles.textDisabled);
    message.setColour (juce::Label::textColourId, noticeUntil > 0.0 ? t.roles.stateWarning : t.roles.textMuted);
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
    readout.setText (describeDevice (deviceManager.getCurrentAudioDevice()) + suffix, juce::dontSendNotification);
}

void StatusBar::timerCallback()
{
    if (const auto now = midiHeard != nullptr && midiHeard(); std::exchange (midiLit, now) != now)
        midi.setColour (juce::Label::textColourId, now ? ThemeLookAndFeel::theme (*this).roles.accent : ThemeLookAndFeel::theme (*this).roles.textDisabled);
    if (noticeUntil > juce::Time::getMillisecondCounterHiRes())
        return;
    if (std::exchange (noticeUntil, 0.0) > 0.0)
        message.setColour (juce::Label::textColourId, ThemeLookAndFeel::theme (*this).roles.textMuted);

    // What's being waited for, else the nearest tooltip at or above the component under the mouse.
    auto info = waitingFor != nullptr ? waitingFor() : juce::String();
    for (auto* c = juce::Desktop::getInstance().getMainMouseSource().getComponentUnderMouse(); c != nullptr && info.isEmpty();
         c = c->getParentComponent())
        if (auto* client = dynamic_cast<juce::TooltipClient*> (c))
            info = client->getTooltip();

    if (info != message.getText())
        message.setText (info, juce::dontSendNotification);
}
} // namespace wwd
