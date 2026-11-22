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

class Preferences final : public juce::Component
{
public:
    explicit Preferences (AppPropertyStorage& storage)
    {
        heading.setText ("Preferences", juce::dontSendNotification);
        heading.setFont (heading.getFont().boldened());
        stopCaption.setText ("Stop", juce::dontSendNotification);

        // Item index = StopBehaviour value.
        stopBehaviour.addItemList ({ "Return to where Play began", "Stay where stopped (Stop again: go to start)" }, 1);
        stopBehaviour.setSelectedItemIndex ((int) storage.getStopBehaviour(), juce::dontSendNotification);
        stopBehaviour.onChange = [this, &storage]
        {
            storage.setStopBehaviour ((StopBehaviour) stopBehaviour.getSelectedItemIndex());
        };

        addAndMakeVisible (heading);
        addAndMakeVisible (stopCaption);
        addAndMakeVisible (stopBehaviour);
    }

    static constexpr int numRows = 2;

    void resized() override
    {
        auto area = getLocalBounds();
        heading.setBounds (area.removeFromTop (layout::rowHeight));
        stopCaption.setBounds (area.removeFromLeft (layout::labelWidth));
        stopBehaviour.setBounds (area);
    }

private:
    juce::Label heading, stopCaption;
    juce::ComboBox stopBehaviour;
};

class Content final : public juce::Component
{
public:
    Content (juce::AudioDeviceManager& dm, AppPropertyStorage& storage)
        : selector (dm, 0, 256, 0, 256, false, false, true, false), latency (dm), preferences (storage)
    {
        addAndMakeVisible (selector);
        addAndMakeVisible (latency);
        addAndMakeVisible (preferences);
        setSize (layout::settingsWidth, layout::settingsHeight);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (layout::gap);
        preferences.setBounds (area.removeFromBottom (Preferences::numRows * layout::rowHeight));
        area.removeFromBottom (layout::gap);
        latency.setBounds (area.removeFromBottom (LatencyRows::numRows * layout::rowHeight));
        area.removeFromBottom (layout::gap);
        selector.setBounds (area);
    }

private:
    juce::AudioDeviceSelectorComponent selector;
    LatencyRows latency;
    Preferences preferences;
};
} // namespace

AudioSettingsWindow::AudioSettingsWindow (juce::AudioDeviceManager& dm, AppPropertyStorage& storage)
    : DocumentWindow ("Audio Settings",
                      juce::LookAndFeel::getDefaultLookAndFeel().findColour (backgroundColourId),
                      closeButton)
{
    setUsingNativeTitleBar (true);
    setContentOwned (new Content (dm, storage), true);
    setResizable (true, false);
    centreWithSize (getWidth(), getHeight());
}
} // namespace wwd
