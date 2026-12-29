#include "DevicePanel.h"
#include "DeviceLayout.h"
#include "Panel.h"
#include "theme/ThemeText.h"
#include "ui/theme/Elements.h"
#include "Knob.h"
#include "engine/NoteLines.h"
#include "engine/MixDevices.h"
#include "engine/Beat.h"
#include "engine/Mixer.h"
#include "engine/Sampler.h"
#include "engine/Song.h"
#include "StatusBar.h"
#include "AskForName.h"
#include "StyleMenu.h"

namespace wwd
{
//==============================================================================
/** A device: a header (on/off, name, its readout and added latency, the sidechain picker for devices that take one,
    Edit and + for plugins, Sample... for a Sampler, its presets, remove) over a grid of knobs. A Sampler's card also takes a sound
    dropped on it (from the browser or Explorer), outlined while one is over it. */
class DevicePanel::Card final : public juce::Component,
                                public SoundDropTarget,
                                public ClipDropTarget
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
        pin.setTooltip ("Pin a control to this card: click, then move it in the plugin's window (right-click a knob to unpin)");
        pin.onClick = [this] { pinByTouch(); };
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

        preset.setTooltip ("Presets: pick one for this device, or save its settings as one");
        preset.onClick = [this] { showPresets(); };
        for (auto* c : std::initializer_list<juce::Component*> { &preset, &name, &readout, &sidechain, &on, &edit, &pin, &sample, &remove })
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
        if ((layout = DeviceLayout::forPlugin (*plugin, face.get())) != nullptr)
        {
            layout->onRearrange = [this] { resized(); };
            addAndMakeVisible (*layout, 0);   // behind the picture and the controls
        }
        rebuildKnobs();
        songChanged();
        lookAndFeelChanged();
    }

    te::Plugin& getPlugin() { return *plugin; }
    std::vector<Knob*> getKnobs() const
    {
        std::vector<Knob*> all;
        for (auto& knob : knobs)
            if (knob->isVisible())   // not one its layout or a folded group has put away
                all.push_back (knob.get());
        return all;
    }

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
        const auto params = cardParameters();
        if (params.size() != (int) knobs.size()
            || ! std::equal (knobs.begin(), knobs.end(), params.begin(),
                             [] (auto& k, auto* p) { return &k->getParameter() == p; }))
        {
            rebuildKnobs();
            rebuilt = true;
        }

        if (name.getText() != displayName())
        {
            name.setText (displayName(), juce::dontSendNotification);
            resized();   // the Presets button follows it
        }
        on.setToggleState (plugin->isEnabled(), juce::dontSendNotification);
        preset.setEnabled (! plugin->isMissing());
        const auto last = presetName (*plugin);
        if (const auto wanted = last.isEmpty() ? juce::String ("Presets") : last; wanted != preset.getButtonText())
        {
            preset.setButtonText (wanted);
            rebuilt = true;
            resized();
        }
        edit.setEnabled (! plugin->isMissing());
        pin.setEnabled (! plugin->isMissing());
        pin.setToggleState (devicePanel.learn.getPurpose() == pinPurpose(), juce::dontSendNotification);
        if (const auto now = isWaiting(); now != waiting)
        {
            waiting = now;
            repaint();
        }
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
        if (layout != nullptr)
            layout->refresh();
        return rebuilt;
    }

    /** The width the card needs at `height`: enough knob columns for every parameter. */
    int widthFor (int height) const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto header = t.size.switchWidth + textWidth (displayName(), TextStyle::label) + t.space.m + readoutWidth() + presetWidth() + t.space.s
                            + (takesSidechain() ? t.size.field + t.space.s : 0)
                            + t.size.toggle + 2 * t.space.s + (isHosted (*plugin) ? t.size.button + t.size.toggle + 2 * t.space.s : 0)
                            + (sampler != nullptr ? t.size.button + t.space.s : 0);
        return 2 * inset() + std::max (header, layout != nullptr ? layout->widthFor (bodyHeight (height)) : plan (bodyHeight (height)).width);
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        PaintContext ctx { t, this };
        if (soundOver || devicePanel.getHighlighted() == plugin.get())
            ctx.outline = t.roles.accent;
        const auto& material = t.material (MaterialRole::card, "devices/card");
        paintMaterial (g, getLocalBounds().toFloat(), material, ctx);
        if (! waiting)
            return;
        // Learn mode (devices.md): the device a moved control would be taken from.
        paintLearning (g, t, getLocalBounds().toFloat(), material.radius);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            showMenu();
    }

    /** By anywhere that isn't a control: along the chain, into a rack or out of it. */
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() || ! e.mouseWasDraggedSinceMouseDown())
            return;
        if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this); container != nullptr && ! container->isDragAndDropActive())
            container->startDragging (DeviceDrag::of (*plugin), this);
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
        // Beside the name, so a wide card's presets are in sight without scrolling to its far end.
        name.setBounds (header.removeFromLeft (std::min (textWidth (name.getText(), TextStyle::label) + t.space.m, header.getWidth() - presetWidth() - t.space.s)));
        header.removeFromLeft (t.space.s);
        preset.setBounds (header.removeFromLeft (presetWidth()));

        area.removeFromTop (t.space.xs);
        if (layout != nullptr)
        {
            layout->setBounds (getLocalBounds());
            return layout->place (area, knobs);
        }
        const auto planned = plan (area.getHeight());
        if (face != nullptr)
            face->setBounds (planned.picture + area.getPosition());
        layoutKnobs (planned.controls + area.getPosition(), planned.rows, true);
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
    juce::TextButton preset { "Presets" };
    juce::TextButton remove { juce::String (juce::CharPointer_UTF8 ("\xc3\x97")) };   // ×
    std::vector<std::unique_ptr<Knob>> knobs;
    /** A group's name over its knobs: a click folds the group to it. */
    struct SectionTitle final : juce::Button
    {
        SectionTitle (Card& c, const juce::String& text) : juce::Button (text), card (c)
        {
            setWantsKeyboardFocus (false);
            setTooltip (text.isEmpty() ? juce::String() : "Click to fold or unfold these controls.");
            setInterceptsMouseClicks (text.isNotEmpty(), false);
        }
        void mouseDown (const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu())
                card.showMenu();   // as the rest of the card does
            else
                juce::Button::mouseDown (e);
        }
        void mouseUp (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) juce::Button::mouseUp (e); }
        bool folded() const { return getName().isNotEmpty() && card.stock()->isSectionFolded (getName()); }
        void clicked() override
        {
            card.stock()->setSectionFolded (getName(), ! folded());
            card.devicePanel.layoutCards();
            card.resized();
        }
        void paintButton (juce::Graphics& g, bool over, bool) override
        {
            if (getName().isEmpty())
                return;
            const auto& t = ThemeLookAndFeel::theme (*this);
            g.setColour (over ? t.roles.textPrimary : t.roles.textMuted);
            auto area = getLocalBounds().toFloat();
            paintChevron (g, t, area.removeFromLeft ((float) t.space.l).getCentre(), folded() ? Chevron::right : Chevron::down);
            ThemeText::draw (g, t, TextStyle::label, getName(), area, juce::Justification::centredLeft);
        }
        Card& card;
    };
    struct Section { size_t first; std::unique_ptr<SectionTitle> title; };   // `first`: its first knob
    StockPlugin* stock() const { return dynamic_cast<StockPlugin*> (plugin.get()); }
    std::vector<Section> sections;
    std::unique_ptr<DeviceFace> face;       // a stock device's screen, beside the knobs or over them
    std::unique_ptr<DeviceLayout> layout;   // a device that arranges its card itself (after `face`, which it holds)

    /** Clear of the card's corners, outline, bevel and decals (the panel rule), and never tighter than space.m. */
    int inset() const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        return containerInset (t, t.material (MaterialRole::card, "devices/card"));
    }

    /** The picture is three knob columns wide beside the knobs (DRAFT). */
    CardPlan plan (int height) const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        return planCard (height, face != nullptr ? 3 * t.size.knobCell : 0, t.space.m, sectionTitleHeight(), cellHeight(),
                         [this] (int rows) { return layoutKnobs ({}, rows, false); });
    }

    juce::String pinPurpose() const { return "pin " + plugin->itemID.toString(); }

public:
    /** A waiting + ends with its card: the device removed, or another track's chain shown. */
    ~Card() override
    {
        if (devicePanel.learn.getPurpose() == pinPurpose())
            devicePanel.learn.stop();
    }

private:

    /** + (devices.md): the next control moved in the plugin's window is pinned to this card; + again cancels. */
    void pinByTouch()
    {
        auto& learn = devicePanel.learn;
        if (learn.getPurpose() == pinPurpose())
        {
            learn.stop();
            devicePanel.notice ("Stopped: nothing pinned");
            return;
        }
        juce::Array<te::AutomatableParameter*> unpinned;
        for (auto* param : plugin->getAutomatableParameters())
            if (! isPinned (*param))
                unpinned.add (param);
        learn.start (pinPurpose(), unpinned, [panel = juce::Component::SafePointer<DevicePanel> (&devicePanel)] (te::AutomatableParameter& param)
        {
            param.getEdit().getUndoManager().beginNewTransaction();
            setPinned (param, true);
            if (panel != nullptr)
                panel->notice ("Pinned " + param.getParameterName());
        });
        plugin->showWindowExplicitly();
        devicePanel.notice ("Pin a control: move one in " + plugin->getName() + "'s window");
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
    bool waiting = false;   // its + or Automate a control is waiting for a move

    bool isWaiting() const
    {
        const auto purpose = devicePanel.learn.getPurpose();
        return purpose == pinPurpose() || purpose == ControlLearn::automate;
    }

    bool takesFile (const juce::File& file) const override
    {
        return isPresetFile (file) ? presetFits (*plugin, file) : isSampleFile (file);
    }
    bool wantsSounds (const juce::Array<juce::File>& files) override { return isPresetFile (files[0]) || sampler != nullptr; }
    bool soundsOver (const juce::Array<juce::File>&, juce::Point<int>) override { setSoundOver (true); return true; }
    void soundsGone() override                                                  { setSoundOver (false); }
    void dropSounds (const juce::Array<juce::File>& files, juce::Point<int>) override { load (files.getFirst()); }
    bool clipsOver (const juce::Array<te::Clip*>& clips, juce::Point<int>) override
    {
        const auto takes = sampler != nullptr && clips.size() == 1;
        setSoundOver (takes);
        return takes;
    }
    void clipsGone() override                                                   { setSoundOver (false); }
    void dropClips (const juce::Array<te::Clip*>& clips, juce::Point<int>) override { devicePanel.takeClip (*clips.getFirst(), sampler); }

    void setSoundOver (bool over)
    {
        if (over != soundOver)
        {
            soundOver = over;
            repaint();
        }
    }

    int presetWidth() const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        return juce::jlimit (t.size.button, t.size.field, textWidth (preset.getButtonText(), TextStyle::body) + 2 * t.space.m);
    }

    void showMenu()
    {
        devicePanel.pick (plugin.get());   // what the actions act on
        devicePanel.showDeviceMenu (*plugin);
    }

    /** The device's presets, stock then yours, the last one used ticked; and saving one. */
    void showPresets()
    {
        const PresetFolders folders (plugin->engine);
        juce::PopupMenu menu;
        const auto add = [&] (const juce::Array<juce::File>& files, const juce::String& heading)
        {
            if (! files.isEmpty())
                menu.addSectionHeader (heading);
            for (const auto& file : files)
                menu.addItem (file.getFileNameWithoutExtension(), true, file.getFileNameWithoutExtension() == presetName (*plugin),
                              [card = juce::Component::SafePointer<Card> (this), file] { if (card != nullptr) card->load (file); });
        };
        add (folders.stockFor (*plugin), "Stock");
        add (folders.mineFor (*plugin), "Mine");
        menu.addSeparator();
        menu.addItem (juce::String (juce::CharPointer_UTF8 ("Save as preset\xe2\x80\xa6")), [card = juce::Component::SafePointer<Card> (this)]
        {
            if (card != nullptr)
                card->savePreset();
        });
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (preset));
    }

    void savePreset()
    {
        askForName ("Name the preset", presetName (*plugin).isEmpty() ? plugin->getName() : presetName (*plugin),
                                [device = te::makeSafeRef (*plugin), panel = juce::Component::SafePointer<DevicePanel> (&devicePanel)] (const juce::String& wanted)
        {
            auto* p = device.get();
            if (p == nullptr)   // gone, or its song closed
                return;
            p->edit.getUndoManager().beginNewTransaction();
            juce::String problem;
            const auto file = saveDevicePreset (*p, wanted, problem);
            if (panel != nullptr)
                panel->notice (problem.isEmpty() ? "Saved " + file.getFileNameWithoutExtension() + " in My presets" : problem);
        });
    }

    void load (const juce::File& file)
    {
        if (isPresetFile (file))
        {
            plugin->edit.getUndoManager().beginNewTransaction();
            if (const auto error = applyPreset (*plugin, file); error.isNotEmpty())
                devicePanel.notice (error);
            return;
        }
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

    /** A device whose parameters are in groups (the Synth's Oscillators, Filter, LFO...) has their names above the knobs. */
    int sectionTitleHeight() const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        return sections.empty() ? 0 : t.size.row - t.space.s;
    }

    /** The knobs in columns of `rows`, each group starting a new column under its name. Returns the width they take;
        places them only when `place`. */
    int layoutKnobs (juce::Rectangle<int> area, int rows, bool place) const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        // Down each column in turn; `across` of them side by side count as one.
        const auto lay = [&] (int x, size_t from, size_t to, int across)
        {
            for (auto i = from; place && i < to; ++i)
            {
                const auto item = (int) (i - from) / across, within = (int) (i - from) % across;
                knobs[i]->setBounds (area.getX() + x + (item / rows * across + within) * t.size.knobCell,
                                     area.getY() + sectionTitleHeight() + item % rows * cellHeight(), t.size.knobCell, cellHeight());
            }
            const auto items = ((int) (to - from) + across - 1) / across;
            return (items + rows - 1) / rows * across * t.size.knobCell;
        };
        if (sections.empty())
            return lay (0, 0, knobs.size(), 1);

        int x = 0;
        for (size_t s = 0; s < sections.size(); ++s)
        {
            const auto end = s + 1 < sections.size() ? sections[s + 1].first : knobs.size();
            const auto folded = sections[s].title->folded();
            for (auto i = sections[s].first; place && i < end; ++i)
                knobs[i]->setVisible (! folded);
            const auto named = sections[s].title->getName().isEmpty() ? 0 : textWidth (sections[s].title->getName(), TextStyle::label) + t.space.l + t.space.m;
            const auto width = std::max (folded ? 0 : lay (x, sections[s].first, end, stock()->rowLengthOf (sections[s].title->getName())), named);
            if (place)
                sections[s].title->setBounds (area.getX() + x, area.getY(), width, sectionTitleHeight());
            x += width + (s + 1 < sections.size() ? t.space.m : 0);
        }
        return x;
    }

    int bodyHeight (int height) const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        return height - 2 * inset() - t.size.row - t.space.xs;
    }

    /** The parameters with a knob: of a pair where only one does anything (a delay's Note and Time), that one. */
    juce::Array<te::AutomatableParameter*> cardParameters() const
    {
        auto params = shownParameters (*plugin);
        if (auto* stock = dynamic_cast<StockPlugin*> (plugin.get()))
            params.removeIf ([stock] (te::AutomatableParameter* p) { return ! stock->isInUse (*p); });
        return params;
    }

    void rebuildKnobs()
    {
        knobs.clear();
        sections.clear();
        const auto params = cardParameters();
        const auto titleOf = [this] (const te::AutomatableParameter& p) { return stock() != nullptr ? stock()->sectionOf (p) : juce::String(); };
        const auto grouped = std::any_of (params.begin(), params.end(), [&] (auto* p) { return titleOf (*p).isNotEmpty(); });
        for (auto* param : params)
        {
            const auto label = stock() != nullptr ? stock()->labelOf (*param) : juce::String();
            if (layout != nullptr)
            {
                addAndMakeVisible (*knobs.emplace_back (layout->makeKnob (*param, label)));
                continue;
            }
            // The first controls may have no group of their own: they stand under an empty name.
            if (const auto title = titleOf (*param); grouped && (sections.empty() || sections.back().title->getName() != title))
            {
                sections.push_back ({ knobs.size(), std::make_unique<SectionTitle> (*this, title) });
                addAndMakeVisible (*sections.back().title);
            }
            addAndMakeVisible (*knobs.emplace_back (std::make_unique<Knob> (*param, label)));
        }
        lookAndFeelChanged();
    }
};

//==============================================================================
/** A MIDI track with no instrument: "Choose an instrument" opens the list, and a sound dropped on it makes a Sampler. */
class DevicePanel::InstrumentSlot final : public juce::TextButton,
                                          public SoundDropTarget,
                                          public ClipDropTarget
{
public:
    explicit InstrumentSlot (DevicePanel& p) : juce::TextButton ("Choose an instrument"), panel (p)
    {
        setTooltip ("This MIDI track has no instrument yet. Click to pick one, or drop a sound or a clip here to play it with a Sampler.");
        setWantsKeyboardFocus (false);
        onClick = [this] { panel.instrumentMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this)); };
    }

private:
    DevicePanel& panel;

    bool takesFile (const juce::File& file) const override { return isSampleFile (file) || (readPreset (file).hasInstrument && takesPreset (*panel.track, file)); }
    bool wantsSounds (const juce::Array<juce::File>&) override { return true; }
    bool soundsOver (const juce::Array<juce::File>&, juce::Point<int>) override { setToggleState (true, juce::dontSendNotification); return true; }
    void soundsGone() override { setToggleState (false, juce::dontSendNotification); }
    bool clipsOver (const juce::Array<te::Clip*>& clips, juce::Point<int>) override { setToggleState (clips.size() == 1, juce::dontSendNotification); return clips.size() == 1; }
    void clipsGone() override { soundsGone(); }
    void dropClips (const juce::Array<te::Clip*>& clips, juce::Point<int>) override { panel.takeClip (*clips.getFirst(), nullptr); }
    void dropSounds (const juce::Array<juce::File>& files, juce::Point<int>) override
    {
        auto& target = *panel.track;
        if (isPresetFile (files[0]))
            return panel.dropSounds (files, {});
        target.edit.getUndoManager().beginNewTransaction();
        if (auto* sampler = dynamic_cast<SamplerPlugin*> (setInstrument (target, target.edit.getPluginCache().createNewPlugin (SamplerPlugin::xmlTypeName, {}))))
            if (const auto error = loadSample (*sampler, files[0]); error.isNotEmpty() && panel.onNotice != nullptr)
                panel.onNotice (error);
    }
};

//==============================================================================
/** The row the cards stand in: draws each rack's surface under its head and devices, and takes a device or a rack
    dragged along it, with a line where it would go. */
class DevicePanel::Strip final : public juce::Component,
                                 public juce::DragAndDropTarget
{
public:
    explicit Strip (DevicePanel& p) : panel (p) {}

    struct Surface { Rack rack; juce::Rectangle<int> area; };
    std::vector<Surface> surfaces;   // outer ones first
    std::vector<juce::Rectangle<int>> emptyChains;   // where each says what goes there

private:
    struct Place { te::Plugin* before; juce::String into; int x; int chain = -1; };   // chain: where a chain goes among its rack's
    DevicePanel& panel;
    std::optional<Place> place;

    /** Where a drop at `p` would go: before the first device whose middle is to the right, in the innermost rack
        under the mouse. */
    Place placeAt (juce::Point<int> p) const
    {
        Place found { nullptr, {}, 0 };
        juce::Rectangle<int> inside;
        for (const auto& s : surfaces)
            if (p.x >= s.area.getX() && p.x < s.area.getRight())
            {
                found.into = s.rack.id();
                inside = s.area;
                if (s.rack.isFolded())   // its devices aren't showing: at its end
                {
                    found.before = deviceAfter (*panel.track, s.rack);
                    found.x = s.area.getRight();
                    return found;
                }
            }
        const auto gap = ThemeLookAndFeel::theme (*this).space.m / 2;
        found.x = (panel.cards.empty() ? 0 : panel.addDevice.getX()) - gap;
        for (auto& card : panel.cards)
        {
            const auto shown = panel.boundsShowing (card->getPlugin());
            if (p.x < shown.getCentreX())
            {
                found.before = &card->getPlugin();
                found.x = shown.getX() - gap;
                break;
            }
        }
        if (! inside.isEmpty())
            found.x = juce::jlimit (inside.getX(), inside.getRight(), found.x);
        return found;
    }

    /** A chain goes among its rack's, before the first whose middle is to the right. */
    std::optional<Place> placeOfChain (const Rack& chain, juce::Point<int> p) const
    {
        const auto areaOf = [this] (const juce::String& id)
        {
            const auto found = std::find_if (surfaces.begin(), surfaces.end(), [&] (auto& s) { return s.rack.id() == id; });
            return found != surfaces.end() ? found->area : juce::Rectangle<int>();
        };
        const auto around = areaOf (chain.parent());
        if (p.x < around.getX() || p.x >= around.getRight())
            return {};
        const auto gap = ThemeLookAndFeel::theme (*this).space.m / 2;
        Place found { nullptr, chain.parent(), areaOf (chain.id()).getX() - gap, 0 };
        for (const auto& other : chainsOf (*panel.track, findRack (*panel.track, chain.parent())))
            if (const auto area = areaOf (other.id()); ! (other == chain))
            {
                if (p.x < area.getCentreX())
                {
                    found.x = area.getX() - gap;
                    break;
                }
                ++found.chain;
                found.x = area.getRight() + gap;
            }
        return found;
    }

    std::optional<Place> placeFor (const SourceDetails& d) const
    {
        Rack rack;
        DeviceDrag::devicesIn (*panel.track, d.description, rack);
        if (isChain (rack))
            return placeOfChain (rack, d.localPosition);
        const auto p = placeAt (d.localPosition);
        return fits (d.description, p) ? std::optional<Place> (p) : std::nullopt;
    }

    bool fits (const juce::var& drag, const Place& p) const
    {
        Rack rack;
        const auto moving = DeviceDrag::devicesIn (*panel.track, drag, rack);
        return canPlaceDevices (*panel.track, moving, rack, *panel.track, { p.before, p.into }, DeviceDrag::copies());
    }

    bool isInterestedInDragSource (const SourceDetails& d) override
    {
        Rack rack;
        return panel.track != nullptr && (! DeviceDrag::devicesIn (*panel.track, d.description, rack).isEmpty() || isChain (rack));
    }
    void itemDragMove (const SourceDetails& d) override
    {
        place = placeFor (d);
        repaint();
        const auto seen = panel.viewport.getLocalPoint (this, d.localPosition);
        panel.viewport.autoScroll (seen.x, seen.y, ThemeLookAndFeel::theme (*this).size.row, ThemeLookAndFeel::theme (*this).space.m);
    }
    void itemDragExit (const SourceDetails&) override { place.reset(); repaint(); }
    void itemDropped (const SourceDetails& d) override
    {
        const auto p = panel.track != nullptr ? placeFor (d) : std::nullopt;
        place.reset();
        repaint();
        if (! p.has_value())
            return;
        Rack rack;
        const auto moving = DeviceDrag::devicesIn (*panel.track, d.description, rack);
        if (isChain (rack))
        {
            panel.track->edit.getUndoManager().beginNewTransaction();
            return moveChain (*panel.track, rack, p->chain);
        }
        panel.track->edit.getUndoManager().beginNewTransaction();
        placeDevices (*panel.track, moving, rack, *panel.track, { p->before, p->into }, DeviceDrag::copies());
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        for (const auto& s : surfaces)
        {
            PaintContext ctx { t, this };
            if (panel.rackPicked == s.rack.id() || (place.has_value() && place->into == s.rack.id()))
                ctx.outline = t.roles.accent;
            const auto element = isChain (s.rack) ? "devices/chain" : "devices/rack";
            paintMaterial (g, s.area.toFloat(), t.material (MaterialRole::panel, element), ctx);
        }
        g.setColour (textColour (t, t.material (MaterialRole::panel, "devices/chain"), t.roles.textMuted));
        for (const auto& area : emptyChains)
            ThemeText::draw (g, t, TextStyle::small, "Drop effects here", area.toFloat(), juce::Justification::centred);
    }
    void paintOverChildren (juce::Graphics& g) override
    {
        if (! place.has_value())
            return;
        const auto& t = ThemeLookAndFeel::theme (*this);
        g.setColour (t.roles.accent);
        g.fillRect (place->x - t.line, 0, 2 * t.line, getHeight());
    }
};

juce::Rectangle<int> DevicePanel::boundsShowing (te::Plugin& plugin) const
{
    for (const auto& s : content->surfaces)   // a folded rack stands for its devices
        if (s.rack.isFolded() && devicesIn (*track, s.rack).contains (&plugin))
            return s.area;
    for (const auto& card : cards)
        if (&card->getPlugin() == &plugin)
            return card->getBounds();
    return {};
}

bool DevicePanel::refreshRacks()
{
    juce::StringArray shape;
    const auto now = track != nullptr ? racksOf (*track) : std::vector<Rack>();
    for (const auto& rack : now)
        shape.add (rack.id() + rack.parent() + (rack.isFolded() ? "-" : "+") + (isChain (rack) ? "c" : ""));
    for (auto& card : cards)
        shape.add (rackOf (card->getPlugin()).id());
    if (shape == rackShape)
        return false;
    rackShape = shape;
    racks.clear();
    for (const auto& rack : now)
    {
        content->addAndMakeVisible (*racks.emplace_back (std::make_unique<RackHead> (*track, rack)));
        racks.back()->onMenu = [this, rack] { showRackMenu (rack); };
    }
    return true;
}

//==============================================================================
DevicePanel::DevicePanel (Selection& s, SongWatcher& w, ControlLearn& l, Actions& a, SongPiece& c) : learn (l), actions (a), clipboard (c), selection (s), watcher (w), content (std::make_unique<Strip> (*this))
{
    content->addMouseListener (&picker, true);
    rail.onPick = [this] (const ModSource& source) { pickSource (source); };
    rail.onMenu = [this] (const ModSource& source) { showSourceMenu (source); };
    addActions();
    viewport.setViewedComponent (content.get(), false);
    viewport.setScrollBarsShown (false, true);
    addAndMakeVisible (viewport);
    addAndMakeVisible (rail);
    addChildComponent (railEdge);
    railEdge.onDrag = [this] (int x)
    {
        railWidth = std::max (1, x - ThemeLookAndFeel::theme (*this).space.m);
        resized();
        if (onInnerLayoutChanged != nullptr)
            onInnerLayoutChanged();
    };
    hint.setJustificationType (juce::Justification::centredLeft);
    hint.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (hint);
    addDevice.setWantsKeyboardFocus (false);
    addDevice.onClick = [this] { track != nullptr ? showAddMenu() : (void) actions.run ("track.newMidi", this); };
    content->addAndMakeVisible (addDevice);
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

void DevicePanel::dropSounds (const juce::Array<juce::File>& files, juce::Point<int>)
{
    track->edit.getUndoManager().beginNewTransaction();
    if (const auto problem = dropPreset (*track, files.getFirst()); problem.isNotEmpty())
        notice (problem);
}

void DevicePanel::takeClip (te::Clip& clip, SamplerPlugin* into)
{
    if (soundsOfClips != nullptr)
        soundsOfClips ({ &clip }, [safe = juce::Component::SafePointer (this), onto = track, sampler = juce::ReferenceCountedObjectPtr<SamplerPlugin> (into)] (const std::vector<ClipSound>& sounds)
        {
            auto s = sampler;
            if (s == nullptr)
                s = dynamic_cast<SamplerPlugin*> (onto->edit.getPluginCache().createNewPlugin (SamplerPlugin::xmlTypeName, {}).get());
            const auto problem = loadClip (*s, sounds.front());
            if (sampler == nullptr && problem.isEmpty())   // a clip that can't be used leaves the track as it was
                setInstrument (*onto, s.get());
            if (safe == nullptr)
                return;
            if (problem.isNotEmpty())
                safe->notice (problem);
            safe->selection.selectTrack (onto.get());
        });
}

void DevicePanel::setTrack (te::Track* newTrack)
{
    if (newTrack == track.get())
        return;

    track = newTrack;
    rackPicked = sourcePicked = {};
    cards.clear();
    racks.clear();
    rackShape.clear();
    content->surfaces.clear();
    sourceCard = nullptr;
    refresh();
}

te::Plugin* DevicePanel::chosen() const
{
    return highlighted != nullptr && track != nullptr && deviceChain (*track).contains (highlighted.get()) ? highlighted.get() : nullptr;
}

Rack DevicePanel::chosenRack() const
{
    if (track == nullptr || rackPicked.isEmpty())
        return {};
    const auto rack = findRack (*track, rackPicked);
    return rack && ! partsIn (*track, rack).isEmpty() ? rack : Rack();
}

ModSource DevicePanel::chosenSource() const
{
    if (track == nullptr || sourcePicked.isEmpty())
        return {};
    const auto source = findSource (track->edit, sourcePicked);
    return source && (source.track() == track.get() || source.reachesSong()) ? source : ModSource();
}

juce::Array<te::Plugin*> DevicePanel::chosenDevices() const
{
    if (const auto rack = chosenRack())
        return devicesIn (*track, rack);
    auto* device = chosen();
    return device != nullptr ? juce::Array<te::Plugin*> { device } : juce::Array<te::Plugin*>();
}

std::vector<Knob*> DevicePanel::chosenKnobs() const
{
    if (sourceCard != nullptr && sourceCard->getSource() == chosenSource())
        return sourceCard->getKnobs();
    for (auto& rack : racks)
        if (rack->getRack().id() == rackPicked)
            return rack->getKnobs();
    for (auto& card : cards)
        if (&card->getPlugin() == chosen() && card->isVisible())
            return card->getKnobs();
    return {};
}

juce::Array<te::Plugin*> DevicePanel::standing() const
{
    auto found = track != nullptr ? chainParts (*track) : juce::Array<te::Plugin*>();
    found.removeIf ([this] (te::Plugin* plugin)
    {
        const auto rack = rackOf (*plugin);
        return roleOf (*plugin) == PluginRole::rack && ! (isChain (rack) && devicesIn (*track, rack).isEmpty());
    });
    return found;
}

void DevicePanel::chooseNext (int step)
{
    // As they stand: a rack, then what's in it, unless it's folded (nothing would show which one is picked).
    struct Item { Rack rack; te::Plugin* device; };
    std::vector<Item> items;
    std::vector<Rack> seen;
    for (auto* device : standing())
    {
        auto hidden = false;
        for (const auto& rack : racksAround (*device))
        {
            if (! hidden && std::find (seen.begin(), seen.end(), rack) == seen.end())
            {
                seen.push_back (rack);
                items.push_back ({ rack, nullptr });
            }
            hidden = hidden || rack.isFolded();
        }
        if (! hidden && roleOf (*device) == PluginRole::device)
            items.push_back ({ {}, device });
    }
    const auto rack = chosenRack();
    auto* device = chosen();
    const auto now = std::find_if (items.begin(), items.end(), [&] (const Item& i) { return i.device != nullptr ? i.device == device : i.rack == rack; });
    const auto next = now != items.end() ? (int) (now - items.begin()) + step : step > 0 ? 0 : (int) items.size() - 1;
    if (! juce::isPositiveAndBelow (next, (int) items.size()))
        return;
    if (const auto& to = items[(size_t) next]; to.device != nullptr)
        return highlight (to.device);
    pickRack (items[(size_t) next].rack);
    showPicked();
}

void DevicePanel::chooseNextSource (int step)
{
    const auto sources = sourcesFor (*track);
    const auto now = std::find (sources.begin(), sources.end(), chosenSource());
    const auto next = now != sources.end() ? (int) (now - sources.begin()) + step : step > 0 ? 0 : (int) sources.size() - 1;
    if (! juce::isPositiveAndBelow (next, (int) sources.size()))
        return;
    setShownSource (*track, sources[(size_t) next].id());
    pickSource (sources[(size_t) next]);
}

void DevicePanel::stepPreset (int step)
{
    auto* device = chosen();
    if (device == nullptr)
        return;
    const PresetFolders folders (device->engine);
    auto files = folders.stockFor (*device);
    files.addArray (folders.mineFor (*device));
    if (files.isEmpty())
        return notice ("No presets for " + device->getName());
    const auto isOn = [&] (const juce::File& f) { return f.getFileNameWithoutExtension() == presetName (*device); };
    auto now = isOn (lastPreset) ? files.indexOf (lastPreset) : -1;
    for (int i = 0; i < files.size() && now < 0; ++i)
        if (isOn (files[i]))
            now = i;
    if (now < 0)
        now = step > 0 ? -1 : files.size();
    const auto file = files[(now + step + files.size()) % files.size()];
    lastPreset = file;
    device->edit.getUndoManager().beginNewTransaction();
    const auto error = applyPreset (*device, file);
    notice (error.isNotEmpty() ? error : device->getName() + ": " + file.getFileNameWithoutExtension());
}

void DevicePanel::pickOnly (te::Plugin* plugin, const juce::String& rack, const juce::String& source)
{
    highlighted = plugin;
    rackPicked = rack;
    sourcePicked = rail.picked = source;
    for (auto& card : cards)
        card->repaint();
    content->repaint();
    if (actions.onRun != nullptr)
        actions.onRun();   // which commands can run now
}

void DevicePanel::pick (te::Plugin* plugin)               { pickOnly (plugin, {}, {}); }
void DevicePanel::pickRack (const Rack& rack)             { pickOnly (nullptr, rack.id(), {}); }
void DevicePanel::pickSource (const ModSource& source)    { pickOnly (nullptr, {}, source.id()); }

void DevicePanel::Picker::mouseDown (const juce::MouseEvent& e)
{
    for (auto* c = e.eventComponent; c != nullptr && c != panel.content.get(); c = c->getParentComponent())
    {
        if (auto* card = dynamic_cast<Card*> (c))
            return panel.pick (&card->getPlugin());
        if (auto* rack = dynamic_cast<RackHead*> (c))
            return panel.pickRack (rack->getRack());
        if (auto* source = dynamic_cast<SourceCard*> (c))
            return e.mods.isPopupMenu() && e.eventComponent == source ? panel.showSourceMenu (source->getSource()) : panel.pickSource (source->getSource());
    }
}

void DevicePanel::bringIntoView (juce::Rectangle<int> area)
{
    if (! area.isEmpty())
        viewport.setViewPosition (std::max (0, area.getX() - ThemeLookAndFeel::theme (*this).space.m), 0);
}

void DevicePanel::showPicked()
{
    refresh();   // a change just made isn't laid out yet
    if (auto* device = chosen())
        return bringIntoView (boundsShowing (*device));
    for (const auto& s : content->surfaces)
        if (s.rack.id() == rackPicked)
            return bringIntoView (s.area);
}

void DevicePanel::highlight (te::Plugin* plugin)
{
    pick (plugin);
    showPicked();
}

const std::vector<DevicePanel::Everywhere>& DevicePanel::everywhere()
{
    static const std::vector<Everywhere> list {
        { "device.add", true }, { "edit.paste", false }, { "device.next", true }, { "device.previous", true }, { "device.toggle", false }, { "device.remove", false },
        { "device.moveEarlier", false }, { "device.moveLater", false }, { "device.rack", false }, { "device.takeOut", false }, { "device.knobs", true },
        { "device.nextPreset", false }, { "device.previousPreset", false }, { "rack.fold", false }, { "rack.unpack", false }, { "rack.savePreset", false }, { "rack.addChain", false }, { "rack.soloChain", false },
        { "modulation.next", true }, { "modulation.previous", true }, { "modulation.map", false }, { "modulation.remove", false }, { "modulation.wholeSong", false } };
    return list;
}

void DevicePanel::addActions()
{
    const auto step = [this] (std::function<void()> change) { return [this, change] { track->edit.getUndoManager().beginNewTransaction(); change(); }; };
    const auto onDevice = [this] { return chosen() != nullptr; };
    const auto onRack = [this] { return bool (chosenRack()); };
    const auto onEither = [this] { return chosen() != nullptr || chosenRack(); };
    const auto onSource = [this] { return bool (chosenSource()); };
    const auto onSources = [this] { return track != nullptr && ! sourcesFor (*track).empty(); };

    handle ("device.add", [this] { showAddMenu(); }, [this] { return canAdd(); });
    for (const auto& [id, by] : { std::pair ("device.next", 1), std::pair ("device.previous", -1) })
        handle (id, [this, way = by] { chooseNext (way); }, [this] { return canAdd(); });
    handle ("device.toggle", [this]
    {
        if (const auto rack = chosenRack())
        {
            track->edit.getUndoManager().beginNewTransaction();
            setRackOn (*track, rack, ! isRackOn (*track, rack));
        }
        else
            setDeviceOn (*chosen(), ! chosen()->isEnabled());
    }, onEither, [this]
    {
        if (const auto rack = chosenRack())
            return isRackOn (*track, rack);
        return chosen() != nullptr && chosen()->isEnabled();
    });
    handle ("device.remove", [this]
    {
        if (const auto rack = chosenRack())
        {
            track->edit.getUndoManager().beginNewTransaction();
            removeRack (*track, rack);
        }
        else
            removeDevice (*chosen());
    }, onEither);
    for (const auto& [id, by] : { std::pair ("device.moveEarlier", -1), std::pair ("device.moveLater", 1) })
        handle (id, step ([this, way = by] { nudge (*track, chosenDevices(), way, chosenRack()); showPicked(); }),
                [this, way = by] { return track != nullptr && canNudge (*track, chosenDevices(), way, chosenRack()); });
    handle ("device.rack", step ([this]
    {
        const auto rack = chosenRack();
        pickRack (rack ? wrapRack (*track, rack) : makeRack (*track, { chosen() }));   // the new one, to name or save it
        showPicked();
    }), [this, onEither] { return onEither() && ! isChain (chosenRack()); });
    handle ("device.takeOut", step ([this] { takeOut (*track, *chosen()); }),
            [this] { return chosen() != nullptr && rackOf (*chosen()) && canTakeOut (*track, *chosen()); });
    handle ("device.knobs", [this]
    {
        if (const auto source = chosenSource(); source && ! (shownSource (*track) == source))
        {
            setShownSource (*track, source.id());
            refresh();
        }
        if (const auto knobs = chosenKnobs(); ! knobs.empty())
            knobs.front()->takeKeys();
    }, [this, onSource] { return onSource() || ! chosenKnobs().empty(); });
    for (const auto& [id, by] : { std::pair ("device.nextPreset", 1), std::pair ("device.previousPreset", -1) })
        handle (id, [this, way = by] { stepPreset (way); }, onDevice);
    handle ("rack.fold", [this] { const auto rack = chosenRack(); setFolded (rack, ! rack.isFolded()); }, onRack, [this] { return chosenRack() && chosenRack().isFolded(); });
    handle ("rack.unpack", step ([this] { unpackRack (*track, chosenRack()); }), [this] { return track != nullptr && canUnpack (*track, chosenRack()); });
    handle ("rack.addChain", step ([this] { pickRack (addChain (*track, chosenRack())); showPicked(); }), [this] { return track != nullptr && canAddChain (*track, chosenRack()); });
    const auto soloed = [this] { auto* strip = track != nullptr && isChain (chosenRack()) ? stripOf (*track, chosenRack()) : nullptr; return strip != nullptr ? strip->solo.get() : nullptr; };
    handle ("rack.soloChain", step ([soloed] { setValue (*soloed(), baseValue (*soloed()) >= 0.5f ? 0.0f : 1.0f); }),
            [soloed] { return soloed() != nullptr; }, [soloed] { return soloed() != nullptr && baseValue (*soloed()) >= 0.5f; });
    handle ("rack.savePreset", [this] { saveRack(); }, [this] { return chosenRack() && ! chosenDevices().isEmpty(); });
    for (const auto& [id, by] : { std::pair ("modulation.next", 1), std::pair ("modulation.previous", -1) })
        handle (id, [this, way = by] { chooseNextSource (way); }, onSources);
    handle ("modulation.map", [this]
    {
        const auto source = chosenSource();
        const auto waiting = learn.mapping();
        if (learn.cancelMapping() && waiting == source.id())   // the same again ends it; another waits instead
            return;
        startMapping (source, [panel = SafePointer<DevicePanel> (this)] (const ModSource& from, te::AutomatableParameter& param)
        {
            if (panel != nullptr)
                panel->notice (from.name() + " moves " + laneName (param));
        });
    }, onSource, [this] { return learn.mapping().isNotEmpty() && learn.mapping() == sourcePicked; });
    handle ("modulation.remove", step ([this] { removeSource (chosenSource()); }), onSource);
    const auto sendTo = [this] () -> te::Track* { const auto source = chosenSource(); return ! source ? nullptr : source.reachesSong() ? track.get() : &mainTrack (track->edit); };
    handle ("modulation.wholeSong", step ([this, sendTo]
    {
        const auto moved = moveSource (chosenSource(), *sendTo());
        setShownSource (*track, moved.id());
        pickSource (moved);
    }), [this, sendTo] { auto* to = sendTo(); return to != nullptr && canMoveSource (chosenSource(), *to); },
        [this] { return chosenSource().reachesSong(); }).name = [this, sendTo]
    {
        const juce::String name ("Reach the whole song");
        const auto source = chosenSource();
        auto* to = sendTo();
        return to != nullptr && source.reachesSong() && ! canMoveSource (source, *to) ? name + " (it moves things, or takes kept, on other tracks)" : name;
    };
    // The keys every panel shares act on whichever is picked.
    const auto copyable = [this] { return ! chosenDevices().isEmpty(); };
    handle ("edit.copy", [this] { clipboard.copy (*track, chosenDevices(), chosenRack()); }, copyable);
    handle ("edit.cut", [this]
    {
        clipboard.copy (*track, chosenDevices(), chosenRack());
        actions.run ("device.remove", this);
    }, copyable);
    handle ("edit.paste", [this] { paste (clipboard); }, [this] { return track != nullptr && clipboard.devicesFit (*track); });
    handle ("edit.duplicate", [this]
    {
        SongPiece copy;
        copy.copy (*track, chosenDevices(), chosenRack());
        paste (copy);
    }, [this, copyable]   // a track has one instrument, but any number of rows
    {
        const auto devices = chosenDevices();
        return copyable() && (isBeatTrack (*track) || std::none_of (devices.begin(), devices.end(), [] (auto* p) { return isInstrument (*p); }));
    });
    handle ("edit.delete", [this] { actions.run (chosenSource() ? "modulation.remove" : "device.remove", this); }, [onEither, onSource] { return onEither() || onSource(); });
    handle ("edit.rename", [this]
    {
        if (chosenRack() || chosenSource())
            rename();
        else
            actions.run ("edit.rename", nullptr);
    }, [this, onRack, onSource] { return onRack() || onSource() || actions.isEnabled ("edit.rename", nullptr); });
}

void DevicePanel::paste (const SongPiece& piece)
{
    const auto rack = chosenRack();
    const auto picked = chosenDevices();
    track->edit.getUndoManager().beginNewTransaction();
    // After what's picked, beside it; into a chain, as its last.
    const auto made = piece.pasteDevices (*track, picked.getLast(), rack ? isChain (rack) ? rack.id() : rack.parent() : picked.isEmpty() ? juce::String() : rackOf (*picked.getLast()).id());
    if (made.isEmpty())
        return notice ("This track has no room for it");
    // What was pasted is picked, a rack as one.
    const auto around = racksAround (*made.getFirst());
    const auto whole = std::find_if (around.begin(), around.end(), [&] (const Rack& r) { return devicesIn (*track, r) == made; });
    if (whole != around.end() && piece.hasRack())
        pickRack (*whole);
    else
        pick (made.getLast());
    showPicked();
}

void DevicePanel::rename()
{
    const auto rack = chosenRack();
    const auto source = chosenSource();
    askForName (rack ? "Name the rack" : "Name this source", rack ? rack.name() : source.name(),
                            [t = te::makeSafeRef (*track), rackID = rack ? rack.id() : juce::String(), sourceID = source ? source.id() : juce::String()] (const juce::String& wanted)
    {
        auto* owner = t.get();
        if (owner == nullptr || wanted.isEmpty())
            return;
        owner->edit.getUndoManager().beginNewTransaction();
        if (const auto found = findRack (*owner, rackID); rackID.isNotEmpty() && found)
            renameRack (*owner, found, wanted);
        if (const auto found = findSource (owner->edit, sourceID); sourceID.isNotEmpty() && found)
            found.setName (wanted);
    });
}

void DevicePanel::saveRack()
{
    askForName ("Name the preset", chosenRack().name(),
                            [t = te::makeSafeRef (*track), id = chosenRack().id(), panel = juce::Component::SafePointer<DevicePanel> (this)] (const juce::String& wanted)
    {
        auto* owner = t.get();
        const auto found = owner != nullptr ? findRack (*owner, id) : Rack();
        if (! found)
            return;
        juce::String problem;
        const auto file = savePreset (devicesIn (*owner, found), PresetFolders (owner->edit.engine).mine.getChildFile ("Racks"), wanted, problem);
        if (panel != nullptr)
            panel->notice (problem.isEmpty() ? "Saved " + file.getFileNameWithoutExtension() + " in My presets" : problem);
    });
}

void DevicePanel::addEdits (juce::PopupMenu& menu)
{
    for (auto* id : { "edit.cut", "edit.copy", "edit.paste", "edit.duplicate" })
        actions.addTo (menu, id, this);
}

void DevicePanel::showDeviceMenu (te::Plugin& device)
{
    const auto rack = rackOf (device);
    juce::PopupMenu menu;
    addEdits (menu);
    menu.addSeparator();
    actions.addTo (menu, "device.rack", this, rack ? "Put in a rack inside " + rack.name() : juce::String());
    if (rack)
        actions.addTo (menu, "device.takeOut", this, "Take out of " + rack.name());
    actions.addTo (menu, "device.moveEarlier", this, "Move earlier");
    actions.addTo (menu, "device.moveLater", this, "Move later");
    if (isInstrument (device) && dynamic_cast<te::ExternalPlugin*> (&device) != nullptr)
        menu.addItem ("Send pitch lines (MPE)", true, takesNoteLines (device), [p = te::Plugin::Ptr (&device)]
        {
            if (p->getOwnerTrack() == nullptr)   // no longer in the song
                return;
            p->edit.getUndoManager().beginNewTransaction();
            setTakesNoteLines (*p, ! takesNoteLines (*p));
        });
    menu.addSeparator();
    actions.addTo (menu, "device.remove", this, "Remove");
    styleMenu::show (std::move (menu));
}

void DevicePanel::showMenuFor (te::Plugin* device, const Rack& rack)
{
    if (device != nullptr)
    {
        highlight (device);
        return showDeviceMenu (*device);
    }
    pickRack (rack);
    showRackMenu (rack);
}

void DevicePanel::showRackMenu (const Rack& rack)
{
    pickRack (rack);   // what the items act on
    juce::PopupMenu menu;
    addEdits (menu);
    menu.addSeparator();
    actions.addTo (menu, "edit.rename", this);
    actions.addTo (menu, "rack.savePreset", this, juce::String (juce::CharPointer_UTF8 ("Save as preset\xe2\x80\xa6")));
    actions.addTo (menu, "rack.fold", this, "Fold");
    menu.addSeparator();
    actions.addTo (menu, "device.rack", this, "Put in another rack");
    actions.addTo (menu, "rack.addChain", this, "Add a chain beside");
    if (isChain (rack))
        actions.addTo (menu, "rack.soloChain", this, "Solo");
    actions.addTo (menu, "rack.unpack", this, "Unpack (keep the devices)");
    actions.addTo (menu, "device.moveEarlier", this, "Move earlier");
    actions.addTo (menu, "device.moveLater", this, "Move later");
    actions.addTo (menu, "device.remove", this, "Remove with its devices");
    styleMenu::show (std::move (menu));
}

void DevicePanel::showSourceMenu (const ModSource& source)
{
    pickSource (source);
    juce::PopupMenu menu;
    actions.addTo (menu, "edit.rename", this);
    actions.addTo (menu, "modulation.map", this);
    actions.addTo (menu, "modulation.wholeSong", this);
    actions.addTo (menu, "modulation.remove", this, "Remove");
    styleMenu::show (std::move (menu));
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
            content->addAndMakeVisible (*cards.emplace_back (std::make_unique<Card> (*this, *plugin)));
        if (track != nullptr)
            mapNewPlugins (track->edit);
        rackShape.clear();   // the racks' heads go with them
        racks.clear();
        content->surfaces.clear();
        content->repaint();
    }
    if (refreshRacks())
        layoutCards();

    const auto wantsInstrument = track != nullptr && kindOf (*track) == TrackKind::midi
                              && std::none_of (chain.begin(), chain.end(), [] (auto* p) { return isInstrument (*p); });
    if (wantsInstrument != (instrumentSlot != nullptr))
    {
        instrumentSlot = wantsInstrument ? std::make_unique<InstrumentSlot> (*this) : nullptr;
        if (instrumentSlot != nullptr)
            content->addAndMakeVisible (*instrumentSlot);
        layoutCards();
    }

    rail.setVisible (track != nullptr);
    if (rail.refresh (track.get()))
        resized();
    const auto shown = track != nullptr ? shownSource (*track) : ModSource();
    if (sourceCard != nullptr ? ! (sourceCard->getSource() == shown) : bool (shown))
    {
        sourceCard = shown ? std::make_unique<SourceCard> (shown) : nullptr;
        if (sourceCard != nullptr)
            content->addAndMakeVisible (*sourceCard);
        layoutCards();
        viewport.setViewPosition (0, 0);
    }

    const auto text = track == nullptr ? juce::String ("Select a track to see its devices")
                                       : "No devices on " + displayName (*track) + juce::String (juce::CharPointer_UTF8 (" \xc2\xb7"));
    if (std::exchange (wasEmpty, isEmpty()) != isEmpty() || text != hint.getText())
    {
        hint.setText (text, juce::dontSendNotification);
        hint.setVisible (isEmpty());
        resized();   // + Device follows the hint
    }
    addDevice.setButtonText (track != nullptr ? "+ Device" : "New MIDI track");   // DRAFT wording

    bool relayout = sourceCard != nullptr && sourceCard->refresh();
    for (auto& card : cards)
        relayout = card->refresh() || relayout;
    for (auto& rack : racks)
        relayout = rack->refresh() || relayout;
    if (relayout)
        layoutCards();
}

void DevicePanel::layoutCards()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    // Empty: one line, + Device after the hint.
    const auto height = viewport.getHeight() - (isEmpty() ? 0 : viewport.getScrollBarThickness());
    int x = isEmpty() ? hint.getRight() + t.space.s : t.space.m;
    if (sourceCard != nullptr)
    {
        sourceCard->setBounds (x, 0, sourceCard->widthNeeded (height), height);
        x = sourceCard->getRight() + t.space.m;
    }
    if (instrumentSlot != nullptr)
    {
        instrumentSlot->setBounds (x, 0, t.size.knobCell * 3, height);
        x = instrumentSlot->getRight() + t.space.m;
    }
    // Each rack's surface runs from its head to its last device, a little inside the rack it's in.
    content->surfaces.clear();
    content->emptyChains.clear();
    std::vector<Rack> open;   // the racks around where we are, outermost first
    const auto step = t.space.s;
    const auto closeTo = [&] (size_t depth)
    {
        for (; open.size() > depth; open.pop_back())
            for (auto& s : content->surfaces)
                if (s.rack == open.back())
                {
                    s.area.setRight (x - t.space.m + step);
                    x = s.area.getRight() + t.space.m;
                }
    };
    for (auto* plugin : standing())
    {
        const auto around = racksAround (*plugin);
        size_t same = 0;
        while (same < std::min (open.size(), around.size()) && open[same] == around[same])
            ++same;
        closeTo (same);
        auto hidden = std::any_of (open.begin(), open.end(), [] (auto& r) { return r.isFolded(); });
        for (auto d = same; d < around.size(); ++d)
        {
            const auto inset = (int) d * step;
            for (auto& head : racks)
                if (head->getRack() == around[d])
                {
                    head->setVisible (! hidden);
                    if (! hidden)
                    {
                        head->setBounds (x, inset, head->widthFor (height - 2 * inset), height - 2 * inset);
                        content->surfaces.push_back ({ around[d], head->getBounds() });
                        x = head->getRight() + t.space.m;
                    }
                }
            open.push_back (around[d]);
            hidden = hidden || around[d].isFolded();
        }
        const auto card = std::find_if (cards.begin(), cards.end(), [plugin] (auto& c) { return &c->getPlugin() == plugin; });
        if (card != cards.end())
            (*card)->setVisible (! hidden);
        if (hidden)
            continue;
        const auto inset = (int) around.size() * step;
        if (card == cards.end())   // an empty chain
        {
            content->emptyChains.push_back ({ x, inset, 2 * t.size.knobCell, height - 2 * inset });
            x += 2 * t.size.knobCell + t.space.m;
            continue;
        }
        (*card)->setBounds (x, inset, (*card)->widthFor (height - 2 * inset), height - 2 * inset);
        x = (*card)->getRight() + t.space.m;
    }
    closeTo (0);
    content->repaint();
    addDevice.setBounds (x, 0, t.size.button * 3 / 2, t.size.row);
    content->setSize (addDevice.getRight() + t.space.m, height);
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
    for (const auto& device : stockDevices())
        if (device.kind == DeviceKind::instrument)
        {
            const juce::String type (device.type);   // on a beat track a Sampler is a new row
            const auto row = kind == TrackKind::beat && type == SamplerPlugin::xmlTypeName && rowsOf (*track).size() < maxRows;
            menu.addItem (device.name, onTrack || row, false, [pick, t = track, type] { pick ([t, type] { return createStock (t->edit, type); }); });
        }
    menu.addSeparator();
    for (const auto& d : availableInstruments (track->edit.engine))
        menu.addItem (d.name, onTrack, false, [pick, t = track, d] { pick ([t, d] { return createHosted (t->edit, d); }); });
    return menu;
}

void DevicePanel::showAddMenu (juce::Component* from)
{
    juce::PopupMenu effects;
    for (const auto& d : availablePlugins (track->edit.engine))
        if (! d.isInstrument)
            effects.addItem (d.name, [t = track, d]
            {
                t->edit.getUndoManager().beginNewTransaction();
                insertPlugin (*t, d);
            });

    const auto add = [t = track] (const juce::String& type)
    {
        t->edit.getUndoManager().beginNewTransaction();
        insertDevice (*t, createStock (t->edit, type));
    };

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
    menu.addSubMenu (instrumentsName, instrumentMenu(), playsMidi (*track));
    // Ours, a submenu per category in the list's order; MIDI effects only where there are notes.
    juce::StringArray categories;
    for (const auto& device : stockDevices())
        if (device.kind != DeviceKind::instrument)
            categories.addIfNotAlreadyThere (device.category);
    for (const auto& category : categories)
    {
        juce::PopupMenu sub;
        bool forNotes = false;
        for (const auto& device : stockDevices())
            if (category == device.category)
            {
                sub.addItem (device.name, [add, type = juce::String (device.type)] { add (type); });
                forNotes = device.kind == DeviceKind::midiEffect;
            }
        menu.addSubMenu (category, sub, ! forNotes || playsMidi (*track));
    }
    menu.addSeparator();
    menu.addSubMenu ("Plugins", effects, effects.getNumItems() > 0);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (from != nullptr ? *from : addDevice));
}

int DevicePanel::widthOfRail() const
{
    const auto most = std::max (rail.widthNeeded(), getWidth() / 2);
    return railWidth > 0 ? juce::jlimit (rail.widthNeeded() * 2 / 3, most, railWidth) : rail.widthNeeded();
}

juce::String DevicePanel::innerLayout() const { return railWidth > 0 ? "{\"rail\":" + juce::String (railWidth) + "}" : juce::String(); }

void DevicePanel::setInnerLayout (const juce::String& text)
{
    if (const auto width = std::max (0, (int) juce::JSON::parse (text)["rail"]); std::exchange (railWidth, width) != width)
        resized();
}

void DevicePanel::addPanelMenu (juce::PopupMenu& menu)
{
    menu.addItem ("Add device...", track != nullptr, false, [this] { showAddMenu(); });
}

/** One row of knobs under a card's head. */
juce::Point<int> DevicePanel::minimumContent() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    return { t.size.fieldWide, 5 * t.size.row };
}

void DevicePanel::resized()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto area = getLocalBounds();
    // Empty, + Modulation sits at the one line's right; otherwise the sources are a column at the left.
    if (rail.isVisible())
        rail.setBounds (isEmpty() ? area.removeFromRight (rail.widthNeeded()).withHeight (t.size.row)
                                  : area.removeFromLeft (widthOfRail() + t.space.m).withTrimmedLeft (t.space.m));
    railEdge.setVisible (rail.isVisible() && ! isEmpty());
    railEdge.setBounds (juce::Rectangle<int> (rail.getRight(), 0, t.space.s, getHeight()));
    railEdge.toFront (false);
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
