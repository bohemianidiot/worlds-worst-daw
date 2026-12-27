#pragma once

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace wwd
{
/** "Focusrite USB ASIO · 48 kHz · 128 samples · out 4.1 ms" for an open device. */
juce::String describeDevice (juce::AudioIODevice*);

/** Latency in ms to one decimal, e.g. "4.1 ms". */
juce::String formatMs (int samples, double sampleRate);
juce::String formatMs (double seconds);
/** What Tracktion reports for no signal. */
constexpr float silenceDb = -100.0f;

/** Minus infinity at silenceDb and below (what Tracktion reports for silence), or the level to one decimal with its sign: "+1.5", "-12.0". */
juce::String formatDb (float dB);

/** The bottom strip: the device readout (click to open Settings) and, on the right, a short notice while there is one,
    otherwise what the control under the mouse does (its tooltip), like an info line. */
class StatusBar final : public juce::Component,
                        private juce::ChangeListener,
                        private juce::Timer
{
public:
    explicit StatusBar (juce::AudioDeviceManager&);
    ~StatusBar() override;

    std::function<void()> onClick;

    /** Whether MIDI is coming in now: lights the word MIDI. */
    std::function<bool()> midiHeard;

    /** What the app is waiting for, shown for as long as it's not empty (Map to...). */
    std::function<juce::String()> waitingFor;

    /** Text appended to the device readout, e.g. " · PDC 3.0 ms" (empty for none). */
    void setReadoutSuffix (const juce::String&);

    /** Shows a message beside the readout for a few seconds. */
    void showNotice (const juce::String&);

    /** A button at the right end while there's something to answer ("Fewer effects"); no text takes it away. */
    void setOffer (const juce::String& text, const juce::String& tooltip);
    std::function<void (juce::Component& button)> onOffer;

    void resized() override;
    void lookAndFeelChanged() override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    juce::AudioDeviceManager& deviceManager;
    juce::Label readout, message, midi;
    juce::TextButton offer;
    bool midiLit = false;
    juce::String suffix;
    double noticeUntil = 0.0;   // ms; the notice holds the message until then

    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StatusBar)
};
} // namespace wwd
