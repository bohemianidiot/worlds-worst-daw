#include "SettingsPage.h"
#include "engine/AppSettings.h"
#include "theme/ThemeText.h"
#include "AppearancePage.h"
#include "BrowserPanel.h"
#include "Panel.h"
#include "PluginsSection.h"
#include "StatusBar.h"
#include "theme/ThemeLookAndFeel.h"

namespace wwd
{
namespace
{
/** A caption and its control on the General page, in the device selector's own columns (JUCE lays it out: captions
    right-aligned before 35% of the width, controls from there across the next 60%), so the page has one label column. */
void placeRow (juce::Label& caption, juce::Component& control, juce::Rectangle<int> row)
{
    const auto left = row.getX() + row.proportionOfWidth (0.35f);
    caption.setBounds (row.withRight (left));
    control.setBounds (row.withX (left).withWidth (row.proportionOfWidth (0.6f)));
}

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
            label.setJustificationType (juce::Justification::centredRight);   // placeRow's column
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
            placeRow (captions[i], values[i], area.removeFromTop (t.size.row));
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

class Preferences final : public juce::Component,
                          private juce::ChangeListener
{
public:
    explicit Preferences (AppPropertyStorage& storage) : settings (storage.getPropertiesFile())
    {
        stopCaption.setText ("Stop", juce::dontSendNotification);
        ThemeLookAndFeel::setTextStyle (stopCaption, TextStyle::label);
        stopCaption.setJustificationType (juce::Justification::centredRight);   // placeRow's column

        // Item index = StopBehaviour value.
        stopBehaviour.addItemList ({ "Return to where Play began", "Stay where stopped (Stop again: go to start)", "Return to the start" }, 1);
        stopBehaviour.setSelectedItemIndex ((int) storage.get (settings::stopBehaviour), juce::dontSendNotification);
        // The Play button's right-click sets it too (actions.md), and the question about a sound's sample rate has a
        // "Don't ask again": read again whenever a setting changes.
        reread = [this, &storage]
        {
            stopBehaviour.setSelectedItemIndex ((int) storage.get (settings::stopBehaviour), juce::dontSendNotification);
            offerRate.setToggleState (storage.get (settings::offerSampleRate), juce::dontSendNotification);
            keepWorkspaces.setToggleState (storage.get (settings::keepWorkspaces), juce::dontSendNotification);
        };
        playheadCaption.setText ("Playhead", juce::dontSendNotification);
        playFromCaption.setText ("Play from", juce::dontSendNotification);
        for (auto* caption : { &playheadCaption, &playFromCaption })
        {
            ThemeLookAndFeel::setTextStyle (*caption, TextStyle::label);
            caption->setJustificationType (juce::Justification::centredRight);
            addAndMakeVisible (caption);
        }
        playheadSnaps.setTooltip ("Where a click in the bar numbers puts it. Alt-click always puts it exactly where you click.");
        playheadSnaps.setToggleState (storage.get (settings::playheadSnaps), juce::dontSendNotification);
        playheadSnaps.onClick = [this, &storage] { storage.set (settings::playheadSnaps, playheadSnaps.getToggleState()); };
        playFrom.addItemList ({ "Exactly where the playhead is", "The beat line before it", "The bar line before it" }, 1);   // item index = PlayFrom value
        playFrom.setSelectedItemIndex ((int) storage.get (settings::playFrom), juce::dontSendNotification);
        playFrom.onChange = [this, &storage] { storage.set (settings::playFrom, (PlayFrom) playFrom.getSelectedItemIndex()); };
        addAndMakeVisible (playheadSnaps);
        addAndMakeVisible (playFrom);
        workspacesCaption.setText ("Workspaces", juce::dontSendNotification);
        ThemeLookAndFeel::setTextStyle (workspacesCaption, TextStyle::label);
        workspacesCaption.setJustificationType (juce::Justification::centredRight);
        keepWorkspaces.setTooltip ("Off: every launch puts the workspace tabs back to the presets they were made from.");
        keepWorkspaces.onClick = [this, &storage] { storage.set (settings::keepWorkspaces, keepWorkspaces.getToggleState()); };
        addAndMakeVisible (workspacesCaption);
        addAndMakeVisible (keepWorkspaces);
        rateCaption.setText ("Sample rate", juce::dontSendNotification);
        ThemeLookAndFeel::setTextStyle (rateCaption, TextStyle::label);
        rateCaption.setJustificationType (juce::Justification::centredRight);
        offerRate.onClick = [this, &storage] { storage.set (settings::offerSampleRate, offerRate.getToggleState()); };
        addAndMakeVisible (rateCaption);
        addAndMakeVisible (offerRate);
        stopBehaviour.onChange = [this, &storage]
        {
            storage.set (settings::stopBehaviour, (StopBehaviour) stopBehaviour.getSelectedItemIndex());
        };

        addAndMakeVisible (stopCaption);
        addAndMakeVisible (stopBehaviour);
        reread();
        settings.addChangeListener (this);
        lookAndFeelChanged();
    }

    ~Preferences() override { settings.removeChangeListener (this); }

    static constexpr int numRows = 5;

    void resized() override
    {
        auto area = getLocalBounds();
        const auto rowHeight = ThemeLookAndFeel::theme (*this).size.row;
        placeRow (stopCaption, stopBehaviour, area.removeFromTop (rowHeight));
        placeRow (playFromCaption, playFrom, area.removeFromTop (rowHeight));
        placeRow (playheadCaption, playheadSnaps, area.removeFromTop (rowHeight));
        placeRow (rateCaption, offerRate, area.removeFromTop (rowHeight));
        placeRow (workspacesCaption, keepWorkspaces, area.removeFromTop (rowHeight));
    }

    void lookAndFeelChanged() override
    {
        for (auto* caption : { &stopCaption, &rateCaption, &workspacesCaption, &playheadCaption, &playFromCaption })
            caption->setColour (juce::Label::textColourId, ThemeLookAndFeel::theme (*this).roles.textMuted);
        resized();
    }


private:
    juce::Label stopCaption, rateCaption, workspacesCaption, playheadCaption, playFromCaption;
    juce::ComboBox playFrom;
    juce::ComboBox stopBehaviour;
    juce::ToggleButton offerRate { "Offer to switch when a sound's is different" }, keepWorkspaces { "Open as I left them" }, playheadSnaps { "Clicks put it on the grid" };
    std::function<void()> reread;
    juce::PropertiesFile& settings;

    void changeListenerCallback (juce::ChangeBroadcaster*) override { reread(); }
};

/** Settings -> Browser: the browser's places, managed in one spot (see docs/systems/browser.md). */
class BrowserSection final : public juce::Component,
                             private juce::ListBoxModel,
                             private juce::ChangeListener
{
public:
    explicit BrowserSection (Places& p) : places (p)
    {
        add.onClick = [this] { BrowserPanel::chooseFolder (chooser, places); };
        remove.onClick = [this] { places.remove (list.getSelectedRow()); };
        up.onClick = [this] { move (-1); };
        down.onClick = [this] { move (1); };

        for (auto* c : std::initializer_list<juce::Component*> { &list, &add, &remove, &up, &down })
            addAndMakeVisible (c);
        places.addChangeListener (this);
        changeListenerCallback (nullptr);
    }

    ~BrowserSection() override { places.removeChangeListener (this); }

    static constexpr int numRows = 5;

    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        auto area = getLocalBounds();
        auto buttons = area.removeFromRight (t.size.field);
        area.removeFromRight (t.space.m);
        list.setBounds (area);
        list.setRowHeight (t.size.row);
        for (auto* b : { &add, &remove, &up, &down })
        {
            b->setBounds (buttons.removeFromTop (t.size.row));
            buttons.removeFromTop (t.space.xs);
        }
    }

private:
    Places& places;
    juce::ListBox list { {}, this };
    juce::TextButton add { juce::String (juce::CharPointer_UTF8 ("Add folder\xe2\x80\xa6")) }, remove { "Remove" },
        up { "Move up" }, down { "Move down" };
    std::unique_ptr<juce::FileChooser> chooser;

    void move (int delta)
    {
        const auto row = list.getSelectedRow();
        places.move (row, delta);
        list.selectRow (juce::jlimit (0, places.getFolders().size() - 1, row + delta));
    }

    int getNumRows() override { return places.getFolders().size(); }
    void selectedRowsChanged (int) override { changeListenerCallback (nullptr); }

    void paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto folder = places.getFolders()[row];
        if (selected)
            paintRowHighlight (g, t, juce::Rectangle<int> (width, height).toFloat());
        auto area = juce::Rectangle<int> (width, height).reduced (t.space.s, 0);
        if (places.isMissing (folder))
        {
            g.setColour (t.roles.stateWarning);
            ThemeText::draw (g, t, TextStyle::body, "Missing", area.removeFromRight (t.size.button).toFloat(), juce::Justification::centredRight);
        }
        g.setColour (t.roles.textPrimary);
        ThemeText::draw (g, t, TextStyle::list, folder.getFullPathName(), area.toFloat(), juce::Justification::centredLeft);
    }

    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        list.updateContent();
        list.repaint();
        const auto row = list.getSelectedRow();
        const auto own = row >= 0 && ! places.isBuiltIn (row);   // the stock sounds and presets stay at the top
        remove.setEnabled (own);
        up.setEnabled (own && ! places.isBuiltIn (row - 1));
        down.setEnabled (own && row < places.getFolders().size() - 1);
    }
};

} // namespace

/** The sections, each a heading and its rows on a panel, laid out for the view's width. */
class SettingsPage::Content final : public juce::Component,
                      private juce::ComponentListener,
                      private juce::AsyncUpdater
{
public:
    Content (juce::AudioDeviceManager& dm, AppPropertyStorage& storage, PluginScanner& scanner, Places& places)
        : selector (dm, 0, 256, 0, 256, false, false, true, false), latency (dm), preferences (storage),
          plugins (scanner), browser (places)
    {
        const char* names[numSections] = { "Audio", "Preferences", "Plugins", "Browser" };
        for (int i = 0; i < numSections; ++i)
        {
            headings[i].setText (names[i], juce::dontSendNotification);
            ThemeLookAndFeel::setTextStyle (headings[i], TextStyle::title);
            addAndMakeVisible (headings[i]);
        }

        for (auto* c : std::initializer_list<juce::Component*> { &selector, &latency, &preferences, &plugins, &browser })
            addAndMakeVisible (c);
        plugins.onHeightChanged = [this] { triggerAsyncUpdate(); };

        selector.addComponentListener (this);   // it sets its own height, e.g. when the device changes
    }

    ~Content() override { selector.removeComponentListener (this); }

    /** Places the sections for `width` and sizes this to fit them. */
    void layout (int width)
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        selector.setItemHeight (t.size.row);

        // Each section is a card whose content keeps clear of its corners, outline and bevel (the panel rule).
        const auto pad = cardPadding();
        const int x = t.space.m + pad, w = width - 2 * x;
        int y = x;
        const auto between = 2 * pad + t.space.m;   // card to card
        const auto place = [&] (juce::Component& c, int height, int gapAfter)
        {
            c.setBounds (x, y, w, height);   // the selector may change its own height here
            y += c.getHeight() + gapAfter;
        };

        place (headings[0], t.size.row, t.space.s);
        place (selector, selector.getHeight(), t.space.m);
        place (latency, LatencyRows::numRows * t.size.row, between);
        place (headings[1], t.size.row, t.space.s);
        place (preferences, Preferences::numRows * t.size.row, between);
        place (headings[2], t.size.row, t.space.s);
        place (plugins, plugins.getIdealHeight(), between);
        place (headings[3], t.size.row, t.space.s);
        place (browser, BrowserSection::numRows * t.size.row, x);

        setSize (width, y);
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const juce::Component* lastOfSection[numSections] = { &latency, &preferences, &plugins, &browser };

        for (int i = 0; i < numSections; ++i)
            paintMaterial (g, headings[i].getBounds().getUnion (lastOfSection[i]->getBounds()).expanded (cardPadding()).toFloat(),
                           t.material (MaterialRole::card, "settings/section"), { t, this });
    }

    void lookAndFeelChanged() override { layout (getWidth()); }

private:
    static constexpr int numSections = 4;

    int cardPadding() const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        return std::max (t.space.m, Panel::insetsFor (t, t.material (MaterialRole::card, "settings/section")));
    }
    juce::Label headings[numSections];
    juce::AudioDeviceSelectorComponent selector;
    LatencyRows latency;
    Preferences preferences;
    PluginsSection plugins;
    BrowserSection browser;

    // Later, not now: the selector also resizes itself in the middle of layout().
    void componentMovedOrResized (juce::Component&, bool, bool wasResized) override
    {
        if (wasResized)
            triggerAsyncUpdate();
    }

    void handleAsyncUpdate() override { layout (getWidth()); }
};

SettingsPage::SettingsPage (juce::AudioDeviceManager& dm, AppPropertyStorage& storage, ThemeManager& themeManager,
                            PluginScanner& scanner, Places& places, Shortcuts& shortcuts, MidiMap& midi)
    : content (std::make_unique<Content> (dm, storage, scanner, places)), appearance (themeManager), keys (shortcuts, midi, storage)
{
    general.setViewedComponent (content.get(), false);
    general.setScrollBarsShown (true, false);
    for (auto* b : { &generalTab, &appearanceTab, &keysTab })
    {
        b->setClickingTogglesState (false);
        addAndMakeVisible (b);
    }
    generalTab.onClick = [this] { showPage (0); };
    appearanceTab.onClick = [this] { showPage (1); };
    addAndMakeVisible (general);
    keysTab.onClick = [this] { showPage (2); };
    addChildComponent (appearance);
    addChildComponent (keys);
    showPage (0);
}

SettingsPage::~SettingsPage() = default;

void SettingsPage::showPage (int page)
{
    generalTab.setToggleState (page == 0, juce::dontSendNotification);
    appearanceTab.setToggleState (page == 1, juce::dontSendNotification);
    keysTab.setToggleState (page == 2, juce::dontSendNotification);
    general.setVisible (page == 0);
    keys.setVisible (page == 2);
    appearance.setVisible (page == 1);
}

void SettingsPage::resized()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto area = getLocalBounds();
    auto tabs = area.removeFromTop (t.size.row + t.space.m).reduced (t.space.xl, 0).withTrimmedTop (t.space.m);
    const auto width = std::min (t.size.button * 4, tabs.getWidth() / 3);
    for (auto* b : { &generalTab, &appearanceTab, &keysTab })
        b->setBounds (tabs.removeFromLeft (width));
    general.setBounds (area);
    appearance.setBounds (area);
    keys.setBounds (area);
    content->layout (general.getWidth() - general.getScrollBarThickness());
}

void SettingsPage::showAppearance()
{
    showPage (1);
}

void SettingsPage::showKeys() { showPage (2); }

void SettingsPage::showStyle (const StyleTarget& target)
{
    appearance.showStyle (target);
    showPage (1);
}
} // namespace wwd
