#include "SettingsPage.h"
#include "engine/AppSettings.h"
#include "theme/ThemeText.h"
#include "BrowserPanel.h"
#include "LookPage.h"
#include "SettingRows.h"
#include "Panel.h"
#include "PluginsSection.h"
#include "StatusBar.h"
#include "theme/ThemeLookAndFeel.h"

namespace wwd
{
namespace
{
/** A caption and its control in the Audio group, in the device selector's own columns (JUCE lays it out: captions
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

/** The browser's places, managed in one spot (docs/systems/browser.md). */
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

/** A group, or what a search found: a card for each group with its heading, its settings and what else it holds, laid
    out for the view's width. */
class SettingsPage::Sheet final : public juce::Component,
                                  private juce::ComponentListener,
                                  private juce::AsyncUpdater
{
public:
    Sheet (juce::AudioDeviceManager& dm, AppPropertyStorage& s, PluginScanner& scanner, Places& places)
        : storage (s), selector (dm, 0, 256, 0, 256, false, false, true, false), latency (dm), plugins (scanner), browser (places)
    {
        for (auto* c : std::initializer_list<juce::Component*> { &selector, &latency, &plugins, &browser, &nothing })
            addChildComponent (c);
        plugins.onHeightChanged = [this] { triggerAsyncUpdate(); };
        selector.addComponentListener (this);   // it sets its own height, e.g. when the device changes
        ThemeLookAndFeel::setTextStyle (nothing, TextStyle::body);
    }

    ~Sheet() override { selector.removeComponentListener (this); }

    std::function<void (int group)> onOpen;

    /** One whole group. */
    void showGroup (int group)
    {
        clear();
        auto& card = add (group, settingsIn (settings::groups[group].name));
        const juce::String name (settings::groups[group].name);
        if (name == settings::audio)
            card.rest = { { &selector, [this] { return selector.getHeight(); } }, { &latency, [this] { return LatencyRows::numRows * row(); } } };
        else if (name == settings::sounds)
            card.rest = { { &browser, [this] { return BrowserSection::numRows * row(); } } };
        else if (name == settings::plugins)
            card.rest = { { &plugins, [this] { return plugins.getIdealHeight(); } } };
        for (auto& [part, height] : card.rest)
            part->setVisible (true);
        layout (getWidth());
    }

    /** What a search found; each card's heading opens its whole group. `none` says there's nothing. */
    void showFound (const std::vector<FoundGroup>& found, const juce::String& none)
    {
        clear();
        for (const auto& in : found)
        {
            auto& card = add (in.group, in.settings);
            card.open = std::make_unique<juce::TextButton> ("Open");
            card.open->setTooltip (juce::String ("Shows all of ") + settings::groups[in.group].name);
            card.open->onClick = [this, group = in.group]   // later: it replaces the button
            {
                juce::MessageManager::callAsync ([safe = juce::Component::SafePointer (this), group] { if (safe != nullptr) safe->onOpen (group); });
            };
            addAndMakeVisible (*card.open);
            if (in.rest)
            {
                card.holds = std::make_unique<juce::Label> (juce::String(), settings::groups[in.group].holds);
                ThemeLookAndFeel::setTextStyle (*card.holds, TextStyle::body);
                addAndMakeVisible (*card.holds);
            }
        }
        nothing.setText (none, juce::dontSendNotification);
        nothing.setVisible (found.empty());
        layout (getWidth());
    }

    /** Places the cards for `width` and sizes this to fit them. */
    void layout (int width)
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        selector.setItemHeight (t.size.row);
        const auto pad = settingsCardPadding (t);
        const int x = t.space.m + pad, w = std::max (1, width - 2 * x);
        int y = t.space.m;
        if (nothing.isVisible())
        {
            nothing.setBounds (x, y, w, t.size.row);
            y += t.size.row;
        }
        for (auto& card : cards)
        {
            y += pad;
            const auto top = y;
            const auto place = [&] (juce::Component& c, int height)
            {
                c.setBounds (x, y, w, height);   // the selector may change its own height here
                y += c.getHeight();
            };
            place (*card.heading, t.size.row);
            if (card.open != nullptr)
                card.open->setBounds (card.heading->getBounds().removeFromRight (ThemeText::fitWidth (t, TextStyle::button, card.open->getButtonText())));
            y += t.space.xs;
            for (auto& [part, height] : card.rest)
            {
                place (*part, height());
                y += t.space.m;
            }
            if (card.holds != nullptr)
                place (*card.holds, t.size.row);
            if (card.rows != nullptr)
                place (*card.rows, card.rows->heightFor (w));
            card.area = { x, top, w, y - top };
            y += pad + t.space.m;
        }
        setSize (width, y);
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        for (const auto& card : cards)
            paintSettingsCard (g, *this, card.area);
    }

    void lookAndFeelChanged() override
    {
        const auto muted = ThemeLookAndFeel::theme (*this).roles.textMuted;
        nothing.setColour (juce::Label::textColourId, muted);
        for (auto& card : cards)
            if (card.holds != nullptr)
                card.holds->setColour (juce::Label::textColourId, muted);
        layout (getWidth());
    }

private:
    struct Card
    {
        std::unique_ptr<juce::Label> heading, holds;
        std::unique_ptr<juce::TextButton> open;
        std::unique_ptr<SettingRows> rows;
        std::vector<std::pair<juce::Component*, std::function<int()>>> rest;
        juce::Rectangle<int> area;
    };

    AppPropertyStorage& storage;
    std::vector<Card> cards;
    juce::AudioDeviceSelectorComponent selector;
    LatencyRows latency;
    PluginsSection plugins;
    BrowserSection browser;
    juce::Label nothing;

    int row() const { return ThemeLookAndFeel::theme (*this).size.row; }

    void clear()
    {
        for (auto& card : cards)
            for (auto& [part, height] : card.rest)
                part->setVisible (false);
        cards.clear();
        nothing.setVisible (false);
    }

    Card& add (int group, std::vector<const SettingInfo*> found)
    {
        auto& card = cards.emplace_back();
        card.heading = std::make_unique<juce::Label> (juce::String(), settings::groups[group].name);
        ThemeLookAndFeel::setTextStyle (*card.heading, TextStyle::title);
        card.heading->setInterceptsMouseClicks (false, false);
        addAndMakeVisible (*card.heading);
        if (! found.empty())
            addAndMakeVisible (*(card.rows = std::make_unique<SettingRows> (storage, std::move (found))));
        return card;
    }

    // Later, not now: the selector also resizes itself in the middle of layout().
    void componentMovedOrResized (juce::Component&, bool, bool wasResized) override
    {
        if (wasResized)
            triggerAsyncUpdate();
    }

    void handleAsyncUpdate() override { layout (getWidth()); }
};

//==============================================================================
namespace
{
constexpr const char* lastGroup = "settings.group";
constexpr const char* listWidthKey = "settings.list";

int groupNamed (const juce::String& name)
{
    for (int i = 0; i < (int) std::size (settings::groups); ++i)
        if (name == settings::groups[i].name)
            return i;
    return 0;
}
} // namespace

bool SettingsPage::Search::keyPressed (const juce::KeyPress& key)
{
    if (key != juce::KeyPress::escapeKey)
        return TextEditor::keyPressed (key);
    if (isEmpty())
        return false;   // on to the panel, which closes
    setText ({});   // clear() tells nobody
    return true;
}

void SettingsPage::Search::paintOverChildren (juce::Graphics& g)
{
    TextEditor::paintOverChildren (g);
    if (! isEmpty())
        return;
    const auto& t = ThemeLookAndFeel::theme (*this);
    g.setColour (t.roles.textMuted);
    ThemeText::draw (g, t, TextStyle::body, "Search settings", getLocalBounds().reduced (t.space.m, 0).toFloat(), juce::Justification::centredLeft);
}

/** The Appearance group: its settings, and under them what the Look panel holds. */
class SettingsPage::Appearance final : public juce::Component
{
public:
    Appearance (AppPropertyStorage& s, ThemeManager& themes) : rows (s, { &settings::uiScale, &settings::effects }), look (themes, true)
    {
        beside.setTooltip ("Opens these beside the song, so you see each change on it");
        beside.onClick = [this] { if (onBeside != nullptr) onBeside(); };
        addAndMakeVisible (rows);
        addAndMakeVisible (beside);
        addAndMakeVisible (look);
    }

    std::function<void()> onBeside;

    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto padding = settingsCardPadding (t);
        auto area = getLocalBounds().reduced (t.space.m, 0).withTrimmedTop (t.space.m);
        rows.setBounds (area.removeFromTop (rows.heightFor (area.getWidth() - 2 * padding) + 2 * padding).reduced (padding));
        area.removeFromTop (t.space.m);
        beside.setBounds (area.removeFromTop (t.size.row).withWidth (std::min (area.getWidth(), ThemeText::fitWidth (t, TextStyle::button, beside.getButtonText()))));
        area.removeFromTop (t.space.m);
        look.setBounds (area);
    }

    void lookAndFeelChanged() override { resized(); }
    void paint (juce::Graphics& g) override { paintSettingsCard (g, *this, rows.getBounds()); }

private:
    SettingRows rows;
    juce::TextButton beside { "Open beside the song" };
    LookPage look;
};

SettingsPage::SettingsPage (juce::AudioDeviceManager& dm, AppPropertyStorage& s, ThemeManager& themeManager,
                            PluginScanner& scanner, Places& places, Shortcuts& shortcuts, MidiMap& midi)
    : storage (s), sheet (std::make_unique<Sheet> (dm, s, scanner, places)), appearance (std::make_unique<Appearance> (s, themeManager)), keys (shortcuts, midi, s),
      watcher (s, declaredSettings(), [this] { countChanged(); })
{
    view.setViewedComponent (sheet.get(), false);
    view.setScrollBarsShown (true, false);
    sheet->onOpen = [this] (int group) { showGroup (settings::groups[group].name); };
    search.onTextChange = [this] { showFound(); };
    changedOnly.setClickingTogglesState (true);
    changedOnly.setTooltip ("Shows only the settings you've changed");
    changedOnly.onClick = [this] { showFound(); };
    resetAll.setTooltip ("Puts every setting back to its default");
    resetAll.onClick = [this]
    {
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::NoIcon, "Reset all settings",
                                            "Put every setting back to its default? Your audio device, plugins, sample folders, theme, shortcuts, MIDI map and workspaces stay as they are.",
                                            "Reset", "Cancel", this, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer (this)] (int ok)
                                            {
                                                if (ok != 1 || safe == nullptr)
                                                    return;
                                                safe->storage.resetAllSettings();
                                                safe->showFound();
                                            }));
    };
    yours.setText ("These are yours: the same in every song. A song's own settings are in each panel's Properties.", juce::dontSendNotification);
    ThemeLookAndFeel::setTextStyle (yours, TextStyle::small);
    list.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    list.setTitle ("Groups");
    listEdge.onDrag = [this] (int x)
    {
        storage.setPortalState (listWidthKey, juce::String (std::max (1, x - ThemeLookAndFeel::theme (*this).space.m)));
        resized();
    };
    for (auto* c : std::initializer_list<juce::Component*> { &search, &resetAll, &changedOnly, &list, &view, &yours, &listEdge })
        addAndMakeVisible (c);
    appearance->onBeside = [this] { if (onLookBeside != nullptr) onLookBeside(); };
    addChildComponent (*appearance);
    addChildComponent (keys);
    countChanged();
    showGroup (storage.getPortalState (lastGroup));
}

SettingsPage::~SettingsPage() = default;

void SettingsPage::start()
{
    search.setText ({}, false);
    changedOnly.setToggleState (false, juce::dontSendNotification);
    showGroup (settings::groups[group].name);
    if (search.isShowing())
        search.grabKeyboardFocus();
}

void SettingsPage::showGroup (const juce::String& name)
{
    group = groupNamed (name);
    storage.setPortalState (lastGroup, settings::groups[group].name);
    search.setText ({}, false);
    changedOnly.setToggleState (false, juce::dontSendNotification);
    list.selectRow (group);
    const juce::String shown (settings::groups[group].name);
    show (shown == settings::appearance ? (juce::Component&) *appearance : shown == settings::keys ? (juce::Component&) keys : view);
    if (view.isVisible())
        sheet->showGroup (group);
    view.setViewPosition (0, 0);
}

void SettingsPage::find (const juce::String& text, bool changed)
{
    search.setText (text, false);
    changedOnly.setToggleState (changed, juce::dontSendNotification);
    showFound();
}

/** What the search and Changed leave, or the group again when neither is on. */
void SettingsPage::showFound()
{
    const auto typed = search.getText().trim();
    const auto changed = changedOnly.getToggleState();
    if (typed.isEmpty() && ! changed)
        return showGroup (settings::groups[group].name);
    list.deselectAllRows();
    show (view);
    sheet->showFound (storage.findSettings (typed, changed),
                      typed.isEmpty() ? juce::String ("Nothing is changed: every setting is at its default.")
                                      : changed ? "No changed setting matches \"" + typed + "\"." : "No setting matches \"" + typed + "\".");
    view.setViewPosition (0, 0);
}

void SettingsPage::show (juce::Component& page)
{
    for (auto* c : std::initializer_list<juce::Component*> { &view, appearance.get(), &keys })
        c->setVisible (c == &page);
    resetAll.setVisible (changedOnly.getToggleState());
    resized();
}

void SettingsPage::countChanged()
{
    const auto& all = declaredSettings();
    const auto count = (int) std::count_if (all.begin(), all.end(), [this] (const SettingInfo* s) { return storage.isChanged (*s); });
    changedOnly.setButtonText (count > 0 ? "Changed (" + juce::String (count) + ")" : juce::String ("Changed"));
    resetAll.setEnabled (count > 0);
    resized();
}

int SettingsPage::listWidth() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto saved = storage.getPortalState (listWidthKey).getIntValue();
    return juce::jlimit (t.size.button, std::max (t.size.button, getWidth() / 3), saved > 0 ? saved : t.size.settingsList);
}

void SettingsPage::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const juce::Rectangle<int> area (width, height);
    if (selected)
        paintRowHighlight (g, t, area.toFloat());
    g.setColour (selected ? t.roles.textPrimary : t.roles.textMuted);
    ThemeText::draw (g, t, TextStyle::list, settings::groups[row].name, area.reduced (t.space.s, 0).toFloat(), juce::Justification::centredLeft);
}

void SettingsPage::selectedRowsChanged (int row)
{
    if (row >= 0 && (row != group || ! search.isEmpty() || changedOnly.getToggleState()))
        showGroup (settings::groups[row].name);
}

void SettingsPage::lookAndFeelChanged()
{
    const auto muted = ThemeLookAndFeel::theme (*this).roles.textMuted;
    yours.setColour (juce::Label::textColourId, muted);
    resized();
}

void SettingsPage::resized()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto area = getLocalBounds();
    auto top = area.removeFromTop (t.size.row + 2 * t.space.m).reduced (t.space.m);
    for (auto* b : { &changedOnly, &resetAll })
        if (b->isVisible())
        {
            b->setBounds (top.removeFromRight (ThemeText::fitWidth (t, TextStyle::button, b->getButtonText())));
            top.removeFromRight (t.space.s);
        }
    search.setBounds (top);
    yours.setBounds (area.removeFromBottom (t.size.row).reduced (t.space.m, 0));

    list.setRowHeight (t.size.row + t.space.xs);
    list.setBounds (area.removeFromLeft (t.space.m + listWidth()).withTrimmedLeft (t.space.m).withTrimmedTop (t.space.m));
    listEdge.setBounds (area.withWidth (t.size.edgeGrab));
    listEdge.toFront (false);
    view.setBounds (area);
    appearance->setBounds (area);
    keys.setBounds (area);
    sheet->layout (view.getWidth() - view.getScrollBarThickness());
}
} // namespace wwd
