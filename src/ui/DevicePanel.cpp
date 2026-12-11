#include "DevicePanel.h"
#include "DeviceFace.h"
#include "Panel.h"
#include "theme/ThemeText.h"
#include "ui/theme/Elements.h"
#include "Knob.h"
#include "engine/MixDevices.h"
#include "engine/Beat.h"
#include "engine/Mixer.h"
#include "engine/Sampler.h"
#include "engine/Song.h"
#include "StatusBar.h"
#include "SoundDrop.h"

namespace wwd
{
namespace
{
/** A searchable list of a plugin's unpinned parameters; clicking one pins it (the list stays open for more). */
class PinPicker final : public juce::Component,
                        private juce::ListBoxModel
{
public:
    explicit PinPicker (te::Plugin& p) : plugin (&p)
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        search.setTextToShowWhenEmpty (ThemeText::spelled (t, TextStyle::body, "Search parameters"), t.roles.textFaint);
        search.onTextChange = [this] { filter(); };
        addAndMakeVisible (search);
        addAndMakeVisible (list);
        list.setRowHeight (t.size.row);
        filter();
        setSize (t.size.fieldWide, t.size.row * (1 + listRows) + t.space.s);
    }

    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        auto area = getLocalBounds();
        search.setBounds (area.removeFromTop (t.size.row));
        area.removeFromTop (t.space.s);
        list.setBounds (area);
    }

private:
    static constexpr int listRows = 12;

    te::Plugin::Ptr plugin;
    juce::TextEditor search;
    juce::ListBox list { {}, this };
    juce::Array<te::AutomatableParameter*> matches;

    void filter()
    {
        matches.clear();
        for (auto* param : plugin->getAutomatableParameters())
            if (! isPinned (*param) && param->getParameterName().containsIgnoreCase (search.getText()))
                matches.add (param);
        list.updateContent();
        list.repaint();
    }

    int getNumRows() override { return matches.size(); }

    void paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        g.setColour (t.roles.textPrimary);
        ThemeText::draw (g, t, TextStyle::list, matches[row]->getParameterName(), juce::Rectangle<float> ((float) width, (float) height).reduced ((float) t.space.s, 0),
                         juce::Justification::centredLeft);
    }

    void listBoxItemClicked (int row, const juce::MouseEvent&) override
    {
        if (auto* param = matches[row])
        {
            plugin->edit.getUndoManager().beginNewTransaction();
            setPinned (*param, true);
            filter();
        }
    }
};
} // namespace

//==============================================================================
/** A device: a header (on/off, name, its readout and added latency, the sidechain picker for devices that take one,
    Edit and + for plugins, Sample... for a Sampler, remove) over a grid of knobs. A Sampler's card also takes a sound
    dropped on it (from the browser or Explorer), outlined while one is over it. */
class DevicePanel::Card final : public juce::Component,
                                public SoundDropTarget
{
public:
    Card (DevicePanel& owner, te::Plugin& p) : devicePanel (owner), plugin (&p), sampler (dynamic_cast<SamplerPlugin*> (&p))
    {
        tagElement (*this, "devices/card");
        name.setInterceptsMouseClicks (false, false);
        ThemeLookAndFeel::setTextStyle (name, TextStyle::label);
        on.setTooltip ("On / bypass");
        on.onClick = [this] { setDeviceOn (*plugin, on.getToggleState()); };
        remove.setTooltip ("Remove");
        remove.onClick = [this] { removeDevice (*plugin); };   // the panel drops this card on its next poll
        edit.setTooltip ("Open the plugin's window");
        edit.onClick = [this] { plugin->showWindowExplicitly(); };
        pin.setTooltip ("Pin parameters to this card");
        pin.onClick = [this]
        {
            juce::CallOutBox::launchAsynchronously (std::make_unique<PinPicker> (*plugin), pin.getScreenBounds(), nullptr);
        };
        readout.setInterceptsMouseClicks (false, false);
        ThemeLookAndFeel::setTextStyle (readout, TextStyle::readout);   // fixed-width: a changing value keeps its width
        sample.setTooltip ("Load a sample (or drop an audio file on this card). It's copied into the song folder.");
        sample.onClick = [this] { chooseSample(); };
        sidechain.setTooltip ("Sidechain: the track that drives this device's detector");
        sidechain.onChange = [this]
        {
            const auto index = sidechain.getSelectedItemIndex();
            setSidechain (*plugin, index > 0 ? sidechainChoices[index - 1] : nullptr);
        };

        for (auto* c : std::initializer_list<juce::Component*> { &name, &readout, &sidechain, &on, &edit, &pin, &sample, &remove })
        {
            c->setWantsKeyboardFocus (false);
            addAndMakeVisible (c);
        }
        edit.setVisible (isHosted (*plugin));
        pin.setVisible (isHosted (*plugin));
        sample.setVisible (sampler != nullptr);
        sidechain.setVisible (takesSidechain());
        if ((face = DeviceFace::forPlugin (*plugin)) != nullptr)
            addAndMakeVisible (*face);
        rebuildKnobs();
        songChanged();
        lookAndFeelChanged();
    }

    te::Plugin& getPlugin() { return *plugin; }

    /** The sidechain picker: it walks the routing graph, so only when the song changes. */
    void songChanged()
    {
        if (takesSidechain())
            refreshSidechain();
    }

    /** Polled: follows the parameter list, the values and the on state. True if the knobs changed (so the width may). */
    bool refresh()
    {
        bool rebuilt = false;
        const auto params = shownParameters (*plugin);
        if (params.size() != (int) knobs.size()
            || ! std::equal (knobs.begin(), knobs.end(), params.begin(),
                             [] (auto& k, auto* p) { return &k->getParameter() == p; }))
        {
            rebuildKnobs();
            rebuilt = true;
        }

        name.setText (displayName(), juce::dontSendNotification);
        on.setToggleState (plugin->isEnabled(), juce::dontSendNotification);
        edit.setEnabled (! plugin->isMissing());
        pin.setEnabled (! plugin->isMissing());
        // A stock device's live readout (the compressor's gain reduction), then any latency the device adds.
        StockPlugin::Readout stockReadout;
        if (auto* stock = dynamic_cast<StockPlugin*> (plugin.get()))
            stockReadout = stock->getReadout();
        auto text = stockReadout.text;
        if (stockReadout.warning != readoutWarning)
        {
            readoutWarning = stockReadout.warning;
            lookAndFeelChanged();
        }
        if (const auto seconds = plugin->getLatencySeconds(); seconds > 0.0)
            text << (text.isEmpty() ? "" : "  ") << "+" << formatMs (seconds);
        if (text != readout.getText())
        {
            const auto width = readoutWidth();
            readout.setText (text, juce::dontSendNotification);
            if (readoutWidth() != width)   // only a new width moves the header (and maybe the card)
            {
                resized();
                rebuilt = true;
            }
        }
        for (auto& knob : knobs)
            knob->refresh();
        return rebuilt;
    }

    /** The width the card needs at `height`: enough knob columns for every parameter. */
    int widthFor (int height) const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto rows = std::max (1, bodyHeight (height) / cellHeight());
        const auto columns = ((int) knobs.size() + rows - 1) / rows;
        const auto header = t.size.switchWidth + textWidth (displayName(), TextStyle::label) + readoutWidth()
                            + (takesSidechain() ? t.size.field + t.space.s : 0)
                            + t.size.toggle + 2 * t.space.s + (isHosted (*plugin) ? t.size.button + t.size.toggle + 2 * t.space.s : 0)
                            + (sampler != nullptr ? t.size.button + t.space.s : 0);
        return 2 * inset() + std::max (header, faceWidth() + columns * t.size.knobCell);
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        PaintContext ctx { t, this };
        if (soundOver || devicePanel.getHighlighted() == plugin.get())
            ctx.outline = t.roles.accent;
        paintMaterial (g, getLocalBounds().toFloat(), t.material (MaterialRole::card, "devices/card"), ctx);
    }

    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        auto area = getLocalBounds().reduced (inset());
        auto header = area.removeFromTop (t.size.row);
        on.setBounds (header.removeFromLeft (t.size.switchWidth));
        header.removeFromLeft (t.space.s);
        remove.setBounds (header.removeFromRight (t.size.toggle));
        header.removeFromRight (t.space.s);
        if (isHosted (*plugin))
        {
            pin.setBounds (header.removeFromRight (t.size.toggle));
            header.removeFromRight (t.space.s);
            edit.setBounds (header.removeFromRight (t.size.button));
            header.removeFromRight (t.space.s);
        }
        if (sampler != nullptr)
        {
            sample.setBounds (header.removeFromRight (t.size.button));
            header.removeFromRight (t.space.s);
        }
        if (takesSidechain())
        {
            sidechain.setBounds (header.removeFromRight (t.size.field));
            header.removeFromRight (t.space.s);
        }
        readout.setBounds (header.removeFromRight (readoutWidth()));
        name.setBounds (header);

        area.removeFromTop (t.space.xs);
        if (face != nullptr)
            face->setBounds (area.removeFromLeft (faceWidth()).withTrimmedRight (t.space.m));
        const auto rows = std::max (1, area.getHeight() / cellHeight());
        for (int i = 0; i < (int) knobs.size(); ++i)
            knobs[(size_t) i]->setBounds (area.getX() + (i / rows) * t.size.knobCell, area.getY() + (i % rows) * cellHeight(),
                                          t.size.knobCell, cellHeight());
    }

    void lookAndFeelChanged() override
    {
        const auto& r = ThemeLookAndFeel::theme (*this).roles;
        name.setColour (juce::Label::textColourId, plugin->isMissing() ? r.stateWarning : r.textPrimary);
        readout.setColour (juce::Label::textColourId, readoutWarning ? r.stateWarning : r.textMuted);
        resized();
    }

private:
    DevicePanel& devicePanel;
    te::Plugin::Ptr plugin;
    SamplerPlugin* sampler;   // this card's plugin, if it's a Sampler
    bool readoutWarning = false;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Label name, readout;
    juce::ComboBox sidechain;
    juce::Array<te::AudioTrack*> sidechainChoices;   // after "No sidechain", as the picker lists them
    juce::StringArray sidechainNames;

    /** Our compressor, or a plugin that declares a sidechain input; not one still missing. */
    bool takesSidechain() const { return ! plugin->isMissing() && plugin->canSidechain(); }

    void refreshSidechain()
    {
        sidechainChoices = sidechainSources (*plugin);
        juce::StringArray names { "No sidechain" };
        for (auto* source : sidechainChoices)
            names.add ("SC: " + source->getName());
        if (names != sidechainNames)   // don't disturb an open picker
        {
            sidechainNames = names;
            sidechain.clear (juce::dontSendNotification);
            sidechain.addItemList (names, 1);
        }
        sidechain.setSelectedItemIndex (sidechainChoices.indexOf (dynamic_cast<te::AudioTrack*> (sidechainOf (*plugin))) + 1,
                                        juce::dontSendNotification);
    }
    juce::ToggleButton on;
    juce::TextButton edit { "Edit" }, pin { "+" }, sample { juce::String (juce::CharPointer_UTF8 ("Sample\xe2\x80\xa6")) };
    juce::TextButton remove { juce::String (juce::CharPointer_UTF8 ("\xc3\x97")) };   // ×
    std::vector<std::unique_ptr<Knob>> knobs;
    std::unique_ptr<DeviceFace> face;   // a stock device's screen, left of the knobs

    /** Clear of the card's corners, outline, bevel and decals (the panel rule), and never tighter than space.m. */
    int inset() const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        return std::max (t.space.m, Panel::insetsFor (t, t.material (MaterialRole::card, "devices/card")));
    }

    /** The face and its gap to the knobs: three knob columns wide (DRAFT). */
    int faceWidth() const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        return face != nullptr ? 3 * t.size.knobCell + t.space.m : 0;
    }

    void chooseSample()
    {
        chooser = std::make_unique<juce::FileChooser> ("Load a sample", juce::File(), sampleFilePattern);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
                              {
                                  if (fc.getResult().existsAsFile())
                                      load (fc.getResult());
                              });
    }

    bool soundOver = false;

    bool wantsSounds (const juce::Array<juce::File>&) override { return sampler != nullptr; }
    bool soundsOver (const juce::Array<juce::File>&, juce::Point<int>) override { setSoundOver (true); return true; }
    void soundsGone() override                                                  { setSoundOver (false); }
    void dropSounds (const juce::Array<juce::File>& files, juce::Point<int>) override { load (files.getFirst()); }

    void setSoundOver (bool over)
    {
        if (over != soundOver)
        {
            soundOver = over;
            repaint();
        }
    }

    void load (const juce::File& file)
    {
        plugin->edit.getUndoManager().beginNewTransaction();
        if (const auto error = loadSample (*sampler, file); error.isNotEmpty() && devicePanel.onNotice != nullptr)
            devicePanel.onNotice (error);
    }

    /** A plugin the other person doesn't own still shows, with its settings kept in the song. */
    juce::String displayName() const { return (plugin->isMissing() ? "Missing: " : "") + plugin->getName(); }

    int textWidth (const juce::String& text, TextStyle style) const
    {
        return juce::roundToInt (ThemeText::width (ThemeLookAndFeel::theme (*this), style, text));
    }

    int readoutWidth() const
    {
        return readout.getText().isEmpty() ? 0 : textWidth (readout.getText(), TextStyle::readout) + ThemeLookAndFeel::theme (*this).space.s;
    }

    /** One knob: a name line above it and a value line below, each a row less its padding. */
    int cellHeight() const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        return t.size.knob + 2 * (t.size.row - t.space.s);
    }

    int bodyHeight (int height) const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        return height - 2 * inset() - t.size.row - t.space.xs;
    }

    void rebuildKnobs()
    {
        knobs.clear();
        for (auto* param : shownParameters (*plugin))
            addAndMakeVisible (*knobs.emplace_back (std::make_unique<Knob> (*param)));
        resized();
    }
};

//==============================================================================
/** A MIDI track with no instrument: "Choose an instrument" opens the list, and a sound dropped on it makes a Sampler. */
class DevicePanel::InstrumentSlot final : public juce::TextButton,
                                          public SoundDropTarget
{
public:
    explicit InstrumentSlot (DevicePanel& p) : juce::TextButton ("Choose an instrument"), panel (p)
    {
        setTooltip ("This MIDI track has no instrument yet. Click to pick one, or drop a sound here to play it with a Sampler.");
        setWantsKeyboardFocus (false);
        onClick = [this] { panel.instrumentMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this)); };
    }

private:
    DevicePanel& panel;

    bool wantsSounds (const juce::Array<juce::File>&) override { return true; }
    bool soundsOver (const juce::Array<juce::File>&, juce::Point<int>) override { setToggleState (true, juce::dontSendNotification); return true; }
    void soundsGone() override { setToggleState (false, juce::dontSendNotification); }
    void dropSounds (const juce::Array<juce::File>& files, juce::Point<int>) override
    {
        auto& target = *panel.track;
        target.edit.getUndoManager().beginNewTransaction();
        if (auto* sampler = dynamic_cast<SamplerPlugin*> (setInstrument (target, target.edit.getPluginCache().createNewPlugin (SamplerPlugin::xmlTypeName, {}))))
            if (const auto error = loadSample (*sampler, files[0]); error.isNotEmpty() && panel.onNotice != nullptr)
                panel.onNotice (error);
    }
};

//==============================================================================
DevicePanel::DevicePanel (Selection& s, SongWatcher& w) : selection (s), watcher (w)
{
    viewport.setViewedComponent (&content, false);
    viewport.setScrollBarsShown (false, true);
    addAndMakeVisible (viewport);
    hint.setJustificationType (juce::Justification::centredLeft);
    hint.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (hint);
    addDevice.setWantsKeyboardFocus (false);
    addDevice.onClick = [this] { showAddMenu(); };
    content.addAndMakeVisible (addDevice);
    lookAndFeelChanged();
    selection.addChangeListener (this);
    setTrack (selection.getTrack());
    watcher.add (*this);
}

DevicePanel::~DevicePanel()
{
    watcher.remove (*this);
    selection.removeChangeListener (this);
}

void DevicePanel::setTrack (te::Track* newTrack)
{
    if (newTrack == track.get())
        return;

    track = newTrack;
    cards.clear();
    refresh();
}

void DevicePanel::highlight (te::Plugin* plugin)
{
    highlighted = plugin;
    for (auto& card : cards)
    {
        card->repaint();
        if (&card->getPlugin() == plugin)
            viewport.setViewPosition (std::max (0, card->getX() - ThemeLookAndFeel::theme (*this).space.m), 0);
    }
}

void DevicePanel::songChanged()
{
    refresh();
    for (auto& card : cards)
        card->songChanged();
}

void DevicePanel::refresh()
{
    const auto chain = track != nullptr ? deviceChain (*track) : juce::Array<te::Plugin*>();
    if (chain.size() != (int) cards.size()
        || ! std::equal (cards.begin(), cards.end(), chain.begin(), [] (auto& c, auto* p) { return &c->getPlugin() == p; }))
    {
        cards.clear();
        for (auto* plugin : chain)
            content.addAndMakeVisible (*cards.emplace_back (std::make_unique<Card> (*this, *plugin)));
        layoutCards();
    }

    const auto wantsInstrument = track != nullptr && kindOf (*track) == TrackKind::midi
                              && std::none_of (chain.begin(), chain.end(), [] (auto* p) { return isInstrument (*p); });
    if (wantsInstrument != (instrumentSlot != nullptr))
    {
        instrumentSlot = wantsInstrument ? std::make_unique<InstrumentSlot> (*this) : nullptr;
        if (instrumentSlot != nullptr)
            content.addAndMakeVisible (*instrumentSlot);
        layoutCards();
    }

    const auto text = track == nullptr ? juce::String ("Select a track to see its devices")
                                       : "No devices on " + displayName (*track) + juce::String (juce::CharPointer_UTF8 (" \xc2\xb7"));
    const auto emptyChanged = std::exchange (wasEmpty, isEmpty()) != isEmpty();
    if (text != hint.getText() || emptyChanged)
    {
        hint.setText (text, juce::dontSendNotification);
        hint.setVisible (isEmpty());
        resized();   // + Device follows the hint
    }
    addDevice.setEnabled (track != nullptr);
    if (emptyChanged && onEmptyChanged != nullptr)
        onEmptyChanged();

    bool relayout = false;
    for (auto& card : cards)
        relayout = card->refresh() || relayout;
    if (relayout)
        layoutCards();
}

void DevicePanel::layoutCards()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    // Empty: one line, + Device after the hint.
    const auto height = viewport.getHeight() - (isEmpty() ? 0 : viewport.getScrollBarThickness());
    int x = isEmpty() ? hint.getRight() + t.space.s : t.space.m;
    if (instrumentSlot != nullptr)
    {
        instrumentSlot->setBounds (x, 0, t.size.knobCell * 3, height);
        x = instrumentSlot->getRight() + t.space.m;
    }
    for (auto& card : cards)
    {
        card->setBounds (x, 0, card->widthFor (height), height);
        x = card->getRight() + t.space.m;
    }
    addDevice.setBounds (x, 0, t.size.button * 3 / 2, t.size.row);
    content.setSize (addDevice.getRight() + t.space.m, height);
}

juce::PopupMenu DevicePanel::instrumentMenu()
{
    const auto kind = kindOf (*track);
    const auto pick = [t = track, kind] (std::function<te::Plugin::Ptr()> make)
    {
        t->edit.getUndoManager().beginNewTransaction();
        if (kind == TrackKind::beat)
            addRow (*t);
        else
            setInstrument (*t, make());
    };

    juce::PopupMenu menu;
    const auto onTrack = kind == TrackKind::midi;
    menu.addItem (SamplerPlugin::getPluginName(), onTrack || (kind == TrackKind::beat && rowsOf (*track).size() < maxRows), false,
                  [pick, t = track] { pick ([t] { return t->edit.getPluginCache().createNewPlugin (SamplerPlugin::xmlTypeName, {}); }); });
    menu.addSeparator();
    for (const auto& d : availableInstruments (track->edit.engine))
        menu.addItem (d.name, onTrack, false, [pick, t = track, d] { pick ([t, d] { return createHosted (t->edit, d); }); });
    return menu;
}

void DevicePanel::showAddMenu()
{
    juce::PopupMenu effects;
    for (const auto& d : availablePlugins (track->edit.engine))
        if (! d.isInstrument)
            effects.addItem (d.name, [t = track, d]
            {
                t->edit.getUndoManager().beginNewTransaction();
                insertPlugin (*t, d);
            });

    juce::PopupMenu stock;
    for (const auto& device : stockDevices())
        stock.addItem (device.name, [t = track, type = juce::String (device.type)]
        {
            t->edit.getUndoManager().beginNewTransaction();
            insertDevice (*t, t->edit.getPluginCache().createNewPlugin (type, {}));
        });

    // On a MIDI track the instruments replace the one it has, and the menu says which.
    juce::String instrumentsName ("Instruments");
    if (kindOf (*track) == TrackKind::midi)
        for (auto* plugin : deviceChain (*track))
            if (isInstrument (*plugin))
            {
                instrumentsName = "Replace " + plugin->getName();
                break;
            }

    juce::PopupMenu menu;
    menu.addSubMenu ("Stock", stock);
    menu.addSubMenu (instrumentsName, instrumentMenu(), kindOf (*track) == TrackKind::midi || kindOf (*track) == TrackKind::beat);
    menu.addSubMenu ("Effects", effects);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (addDevice));
}

void DevicePanel::resized()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto area = getLocalBounds();
    viewport.setBounds (area);
    // The hint as wide as its text, leaving room for + Device after it.
    const auto room = area.getWidth() - t.size.button * 3 / 2 - t.space.s;   // + Device's width (layoutCards)
    hint.setBounds (area.withWidth (std::min (room, juce::roundToInt (ThemeText::width (t, TextStyle::body, hint.getText())) + 2 * t.space.m))
                        .withHeight (t.size.row));
    layoutCards();
}

void DevicePanel::lookAndFeelChanged()
{
    hint.setColour (juce::Label::textColourId, ThemeLookAndFeel::theme (*this).roles.textMuted);   // as every empty-state hint
    resized();
}
} // namespace wwd
