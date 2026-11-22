#include "AudioSettingsWindow.h"
#include "Layout.h"
#include "StatusBar.h"

namespace wwd
{
namespace
{
class LatencyRows final : public juce::Component,
                          private juce::ChangeListener
{
public:
    explicit LatencyRows (juce::AudioDeviceManager& dm) : deviceManager (dm)
    {
        captions[0].setText ("Input latency", juce::dontSendNotification);
        captions[1].setText ("Output latency", juce::dontSendNotification);
        captions[2].setText ("Round trip", juce::dontSendNotification);

        for (auto& label : captions) addAndMakeVisible (label);
        for (auto& label : values)   addAndMakeVisible (label);

        deviceManager.addChangeListener (this);
        changeListenerCallback (nullptr);
    }

    ~LatencyRows() override { deviceManager.removeChangeListener (this); }

    static constexpr int numRows = 3;

    void resized() override
    {
        auto area = getLocalBounds();

        for (int i = 0; i < numRows; ++i)
        {
            auto row = area.removeFromTop (layout::rowHeight);
            captions[i].setBounds (row.removeFromLeft (layout::labelWidth));
            values[i].setBounds (row);
        }
    }

private:
    juce::AudioDeviceManager& deviceManager;
    juce::Label captions[numRows], values[numRows];

    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        auto* device = deviceManager.getCurrentAudioDevice();
        const bool open = device != nullptr && device->isOpen();
        const int in  = open ? device->getInputLatencyInSamples() : 0;
        const int out = open ? device->getOutputLatencyInSamples() : 0;
        const double rate = open ? device->getCurrentSampleRate() : 0.0;
        const int samples[numRows] = { in, out, in + out };   // round trip matches DeviceManager::getRecordAdjustmentSamples

        for (int i = 0; i < numRows; ++i)
            values[i].setText (open ? formatMs (samples[i], rate) + " (" + juce::String (samples[i]) + " samples)" : "-",
                               juce::dontSendNotification);
    }
};

class Content final : public juce::Component
{
public:
    explicit Content (juce::AudioDeviceManager& dm)
        : selector (dm, 0, 256, 0, 256, false, false, true, false), latency (dm)
    {
        addAndMakeVisible (selector);
        addAndMakeVisible (latency);
        setSize (layout::settingsWidth, layout::settingsHeight);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (layout::gap);
        latency.setBounds (area.removeFromBottom (LatencyRows::numRows * layout::rowHeight));
        area.removeFromBottom (layout::gap);
        selector.setBounds (area);
    }

private:
    juce::AudioDeviceSelectorComponent selector;
    LatencyRows latency;
};
} // namespace

AudioSettingsWindow::AudioSettingsWindow (juce::AudioDeviceManager& dm)
    : DocumentWindow ("Audio Settings",
                      juce::LookAndFeel::getDefaultLookAndFeel().findColour (backgroundColourId),
                      closeButton)
{
    setUsingNativeTitleBar (true);
    setContentOwned (new Content (dm), true);
    setResizable (true, false);
    centreWithSize (getWidth(), getHeight());
}
} // namespace wwd
