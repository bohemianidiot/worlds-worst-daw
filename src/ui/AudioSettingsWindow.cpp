#include "AudioSettingsWindow.h"
#include "StatusBar.h"
#include "theme/ThemeLookAndFeel.h"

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

        for (auto& label : captions)
        {
            addAndMakeVisible (label);
            ThemeLookAndFeel::setTextStyle (label, TextStyle::label);
        }
        for (auto& label : values)
        {
            addAndMakeVisible (label);
            ThemeLookAndFeel::setTextStyle (label, TextStyle::readout);
        }

        deviceManager.addChangeListener (this);
        changeListenerCallback (nullptr);
        lookAndFeelChanged();
    }

    ~LatencyRows() override { deviceManager.removeChangeListener (this); }

    static constexpr int numRows = 3;

    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        auto area = getLocalBounds();

        for (int i = 0; i < numRows; ++i)
        {
            auto row = area.removeFromTop (t.size.row);
            captions[i].setBounds (row.removeFromLeft (t.size.caption));
            values[i].setBounds (row);
        }
    }

    void lookAndFeelChanged() override
    {
        for (auto& label : captions)
            label.setColour (juce::Label::textColourId, ThemeLookAndFeel::theme (*this).roles.textMuted);
        resized();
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
        ThemeLookAndFeel::setTextStyle (heading, TextStyle::title);
        stopCaption.setText ("Stop", juce::dontSendNotification);
        ThemeLookAndFeel::setTextStyle (stopCaption, TextStyle::label);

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
        lookAndFeelChanged();
    }

    static constexpr int numRows = 2;

    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        auto area = getLocalBounds();
        heading.setBounds (area.removeFromTop (t.size.row));
        stopCaption.setBounds (area.removeFromLeft (t.size.caption));
        stopBehaviour.setBounds (area);
    }

    void lookAndFeelChanged() override
    {
        stopCaption.setColour (juce::Label::textColourId, ThemeLookAndFeel::theme (*this).roles.textMuted);
        resized();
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
        const auto& t = ThemeLookAndFeel::theme (*this);
        setSize (t.size.settingsWidth, t.size.settingsHeight);
    }

    // Two panels: the device setup with its latency, and Preferences.
    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const Surface panel { t.roles.surfacePanel, t.roles.surfacePanel, 0.0f, 0.0f };
        for (auto area : { selector.getBounds().getUnion (latency.getBounds()), preferences.getBounds() })
            ThemeLookAndFeel::drawSurface (g, *this, t, area.expanded (t.space.m).toFloat(), panel,
                                           ThemeLookAndFeel::Edge::raised, (float) t.radius.m, t.roles.edge);
    }

    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        auto area = getLocalBounds().reduced (t.space.xl);
        preferences.setBounds (area.removeFromBottom (Preferences::numRows * t.size.row));
        area.removeFromBottom (t.space.xxl);
        latency.setBounds (area.removeFromBottom (LatencyRows::numRows * t.size.row));
        area.removeFromBottom (t.space.m);
        selector.setBounds (area);
    }

    void lookAndFeelChanged() override { resized(); repaint(); }

private:
    juce::AudioDeviceSelectorComponent selector;
    LatencyRows latency;
    Preferences preferences;
};
} // namespace

AudioSettingsWindow::AudioSettingsWindow (juce::AudioDeviceManager& dm, AppPropertyStorage& storage)
    : ThemedWindow ("Audio Settings", closeButton)
{
    setContentOwned (new Content (dm, storage), true);
    setResizable (true, false);
    centreWithSize (getWidth(), getHeight());
}
} // namespace wwd
