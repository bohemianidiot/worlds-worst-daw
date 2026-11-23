#include "SettingsWindow.h"
#include "AppearanceSection.h"
#include "PluginsSection.h"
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
        stopCaption.setText ("Stop", juce::dontSendNotification);
        ThemeLookAndFeel::setTextStyle (stopCaption, TextStyle::label);

        // Item index = StopBehaviour value.
        stopBehaviour.addItemList ({ "Return to where Play began", "Stay where stopped (Stop again: go to start)" }, 1);
        stopBehaviour.setSelectedItemIndex ((int) storage.getStopBehaviour(), juce::dontSendNotification);
        stopBehaviour.onChange = [this, &storage]
        {
            storage.setStopBehaviour ((StopBehaviour) stopBehaviour.getSelectedItemIndex());
        };

        addAndMakeVisible (stopCaption);
        addAndMakeVisible (stopBehaviour);
        lookAndFeelChanged();
    }

    static constexpr int numRows = 1;

    void resized() override
    {
        auto area = getLocalBounds();
        stopCaption.setBounds (area.removeFromLeft (ThemeLookAndFeel::theme (*this).size.caption));
        stopBehaviour.setBounds (area);
    }

    void lookAndFeelChanged() override
    {
        stopCaption.setColour (juce::Label::textColourId, ThemeLookAndFeel::theme (*this).roles.textMuted);
        resized();
    }

private:
    juce::Label stopCaption;
    juce::ComboBox stopBehaviour;
};

/** The sections, each a heading and its rows on a panel, laid out for the view's width. */
class Content final : public juce::Component,
                      private juce::ComponentListener,
                      private juce::AsyncUpdater
{
public:
    Content (juce::AudioDeviceManager& dm, AppPropertyStorage& storage, ThemeManager& themeManager, PluginScanner& scanner)
        : selector (dm, 0, 256, 0, 256, false, false, true, false), latency (dm), preferences (storage),
          appearance (themeManager), plugins (scanner)
    {
        const char* names[numSections] = { "Audio", "Preferences", "Appearance", "Plugins" };
        for (int i = 0; i < numSections; ++i)
        {
            headings[i].setText (names[i], juce::dontSendNotification);
            ThemeLookAndFeel::setTextStyle (headings[i], TextStyle::title);
            addAndMakeVisible (headings[i]);
        }

        for (auto* c : std::initializer_list<juce::Component*> { &selector, &latency, &preferences, &appearance, &plugins })
            addAndMakeVisible (c);
        plugins.onHeightChanged = [this] { triggerAsyncUpdate(); };

        selector.addComponentListener (this);   // it sets its own height, e.g. when the device changes
    }

    ~Content() override { selector.removeComponentListener (this); }

    AppearanceSection& getAppearance() { return appearance; }

    /** Places the sections for `width` and sizes this to fit them. */
    void layout (int width)
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        selector.setItemHeight (t.size.row);

        const int x = t.space.xl, w = width - 2 * t.space.xl;
        int y = t.space.xl;
        const auto place = [&] (juce::Component& c, int height, int gapAfter)
        {
            c.setBounds (x, y, w, height);   // the selector may change its own height here
            y += c.getHeight() + gapAfter;
        };

        place (headings[0], t.size.row, t.space.s);
        place (selector, selector.getHeight(), t.space.m);
        place (latency, LatencyRows::numRows * t.size.row, t.space.xxl);
        place (headings[1], t.size.row, t.space.s);
        place (preferences, Preferences::numRows * t.size.row, t.space.xxl);
        place (headings[2], t.size.row, t.space.s);
        place (appearance, AppearanceSection::numRows * t.size.row + (AppearanceSection::numRows - 1) * t.space.s, t.space.xxl);
        place (headings[3], t.size.row, t.space.s);
        place (plugins, plugins.getIdealHeight(), t.space.xl);

        setSize (width, y);
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const Surface panel { t.roles.surfacePanel, t.roles.surfacePanel, 0.0f, 0.0f };
        const juce::Component* lastOfSection[numSections] = { &latency, &preferences, &appearance, &plugins };

        for (int i = 0; i < numSections; ++i)
            ThemeLookAndFeel::drawSurface (g, *this, t, headings[i].getBounds().getUnion (lastOfSection[i]->getBounds())
                                                            .expanded (t.space.m).toFloat(),
                                           panel, ThemeLookAndFeel::Edge::raised, (float) t.radius.m, t.roles.edge);
    }

    void lookAndFeelChanged() override { layout (getWidth()); }

private:
    static constexpr int numSections = 4;
    juce::Label headings[numSections];
    juce::AudioDeviceSelectorComponent selector;
    LatencyRows latency;
    Preferences preferences;
    AppearanceSection appearance;
    PluginsSection plugins;

    // Later, not now: the selector also resizes itself in the middle of layout().
    void componentMovedOrResized (juce::Component&, bool, bool wasResized) override
    {
        if (wasResized)
            triggerAsyncUpdate();
    }

    void handleAsyncUpdate() override { layout (getWidth()); }
};
} // namespace

/** Scrolls the sections vertically; they always fill its width. */
class SettingsWindow::View final : public juce::Viewport
{
public:
    View (juce::AudioDeviceManager& dm, AppPropertyStorage& storage, ThemeManager& themeManager, PluginScanner& scanner)
        : content (dm, storage, themeManager, scanner)
    {
        setViewedComponent (&content, false);
        setScrollBarsShown (true, false);
        const auto& t = ThemeLookAndFeel::theme (*this);
        setSize (t.size.settingsWidth, t.size.settingsHeight);
    }

    void resized() override
    {
        Viewport::resized();
        content.layout (getWidth() - getScrollBarThickness());
    }

    Content content;
};

SettingsWindow::SettingsWindow (juce::AudioDeviceManager& dm, AppPropertyStorage& storage, ThemeManager& themeManager,
                                PluginScanner& scanner)
    : ThemedWindow ("Settings", closeButton), view (new View (dm, storage, themeManager, scanner))
{
    setContentOwned (view, true);
    setResizable (true, false);
    centreWithSize (getWidth(), getHeight());
    fitToScreen();
}

void SettingsWindow::visibilityChanged()
{
    ThemedWindow::visibilityChanged();
    if (isVisible())
        view->content.getAppearance().refresh();
}
} // namespace wwd
