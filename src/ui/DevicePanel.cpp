#include "DevicePanel.h"
#include "engine/MidiLearn.h"

namespace wwd
{
namespace
{
/** A rotary slider that leaves right-clicks to its owner's menu. */
class Dial final : public juce::Slider
{
public:
    Dial() : juce::Slider (RotaryHorizontalVerticalDrag, NoTextBox) {}

    std::function<void()> onMenu;

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (! e.mods.isPopupMenu())
            Slider::mouseDown (e);
        else if (onMenu != nullptr)
            onMenu();
    }
    void mouseDrag (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) Slider::mouseDrag (e); }
    void mouseUp (const juce::MouseEvent& e) override   { if (! e.mods.isPopupMenu()) Slider::mouseUp (e); }
};

/** A searchable list of a plugin's unpinned parameters; clicking one pins it (the list stays open for more). */
class PinPicker final : public juce::Component,
                        private juce::ListBoxModel
{
public:
    explicit PinPicker (te::Plugin& p) : plugin (&p)
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        search.setTextToShowWhenEmpty ("Search parameters", t.roles.textFaint);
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
        g.setFont (t.font (TextStyle::body));
        g.drawText (matches[row]->getParameterName(), juce::Rectangle<int> (width, height).reduced (t.space.s, 0),
                    juce::Justification::centredLeft, true);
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
/** One parameter: its name, a dial and the value as the device spells it. */
class DevicePanel::Knob final : public juce::Component
{
public:
    explicit Knob (te::AutomatableParameter& p) : param (&p)
    {
        dial.setRange (0.0, 1.0);
        dial.setWantsKeyboardFocus (false);
        const auto range = param->getValueRange();
        if (range.getStart() < 0.0f && range.getEnd() > 0.0f)   // the value arc grows from zero (Pan, Gain in dB)
            dial.getProperties().set ("arcOrigin", -range.getStart() / range.getLength());
        if (const auto initial = param->getDefaultValue())
            dial.setDoubleClickReturnValue (true, range.getLength() > 0.0f ? (*initial - range.getStart()) / range.getLength() : 0.0);

        // A drag is one undo step; so is each wheel move or double-click reset.
        dial.onDragStart = [this]
        {
            dragging = true;
            param->getEdit().getUndoManager().beginNewTransaction();
            param->parameterChangeGestureBegin();
        };
        dial.onValueChange = [this]
        {
            if (! dragging)
                param->getEdit().getUndoManager().beginNewTransaction();
            param->setNormalisedParameter ((float) dial.getValue(), juce::sendNotification);
        };
        dial.onDragEnd = [this]
        {
            param->parameterChangeGestureEnd();
            dragging = false;
        };

        for (auto* label : { &name, &value })
        {
            label->setJustificationType (juce::Justification::centred);
            label->setInterceptsMouseClicks (false, false);
            ThemeLookAndFeel::setTextStyle (*label, TextStyle::small);
            addAndMakeVisible (*label);
        }
        name.setText (param->getParameterName(), juce::dontSendNotification);
        dial.onMenu = [this] { showMenu(); };
        addAndMakeVisible (dial);
        lookAndFeelChanged();
        refresh();
    }

    te::AutomatableParameter& getParameter() { return *param; }

    void refresh()
    {
        if (! dial.isMouseButtonDown())
            dial.setValue (param->getCurrentNormalisedValue(), juce::dontSendNotification);
        value.setText (MidiLearn::isLearning (*param) ? "Move a control" : param->getCurrentValueAsStringWithLabel(),
                       juce::dontSendNotification);
        if (const bool nowMapped = MidiLearn::isMapped (*param); nowMapped != mapped)
        {
            mapped = nowMapped;
            repaint();
        }
    }

    /** A small accent dot beside the dial marks a parameter mapped to a MIDI controller. */
    void paintOverChildren (juce::Graphics& g) override
    {
        if (! mapped)
            return;

        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto d = (float) t.size.knobArc * 2.0f;   // twice the arc's weight: reads as part of the knob
        g.setColour (t.roles.accent);
        g.fillEllipse (juce::Rectangle<float> (d, d).withPosition (dial.getBounds().toFloat().getTopRight()
                                                                       .translated (-d, 0.0f)));
    }

    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        auto area = getLocalBounds();
        const auto textHeight = (area.getHeight() - t.size.knob) / 2;
        name.setBounds (area.removeFromTop (textHeight));
        value.setBounds (area.removeFromBottom (textHeight));
        dial.setBounds (area);
    }

    void lookAndFeelChanged() override
    {
        const auto& r = ThemeLookAndFeel::theme (*this).roles;
        name.setColour (juce::Label::textColourId, r.textMuted);
        value.setColour (juce::Label::textColourId, r.textPrimary);
        resized();
    }

private:
    te::AutomatableParameter::Ptr param;
    Dial dial;
    bool dragging = false, mapped = false;

    void showMenu()
    {
        juce::PopupMenu menu;
        if (MidiLearn::isLearning (*param))
            menu.addItem ("Cancel MIDI learn", [p = param] { MidiLearn::cancel (p->getEdit().engine); });
        else
            menu.addItem ("Learn MIDI", [p = param] { MidiLearn::learn (*p); });
        if (const auto mapping = MidiLearn::describeMapping (*param); mapping.isNotEmpty())
            menu.addItem (mapping + juce::String (juce::CharPointer_UTF8 (" \xe2\x80\x94 Forget")), [p = param] { MidiLearn::forget (*p); });
        if (param->getPlugin() != nullptr && isHosted (*param->getPlugin()))
            menu.addItem ("Unpin", [p = param]
            {
                p->getEdit().getUndoManager().beginNewTransaction();
                setPinned (*p, false);
            });
        if (menu.getNumItems() > 0)
            menu.showMenuAsync ({});
    }
    juce::Label name, value;
};

//==============================================================================
/** A device: a header (on/off, name, added latency, Edit and + for plugins, remove) over a grid of knobs. */
class DevicePanel::Card final : public juce::Component
{
public:
    explicit Card (te::Plugin& p) : plugin (&p)
    {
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
        latency.setInterceptsMouseClicks (false, false);
        ThemeLookAndFeel::setTextStyle (latency, TextStyle::small);

        for (auto* c : std::initializer_list<juce::Component*> { &name, &latency, &on, &edit, &pin, &remove })
        {
            c->setWantsKeyboardFocus (false);
            addAndMakeVisible (c);
        }
        edit.setVisible (isHosted (*plugin));
        pin.setVisible (isHosted (*plugin));
        rebuildKnobs();
        lookAndFeelChanged();
    }

    te::Plugin& getPlugin() { return *plugin; }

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
        const auto ms = plugin->getLatencySeconds() * 1000.0;
        if (const auto text = ms > 0.0 ? "+" + juce::String (ms, 1) + " ms" : juce::String(); text != latency.getText())
        {
            latency.setText (text, juce::dontSendNotification);
            rebuilt = true;   // the header's width changed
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
        const auto header = t.size.switchWidth + textWidth (displayName(), TextStyle::label) + latencyWidth()
                            + t.size.toggle + 2 * t.space.s + (isHosted (*plugin) ? t.size.button + t.size.toggle + 2 * t.space.s : 0);
        return 2 * t.space.m + std::max (header, columns * t.size.knobCell);
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const Surface panel { t.roles.surfacePanel, t.roles.surfacePanel, 0.0f, 0.0f };
        ThemeLookAndFeel::drawSurface (g, *this, t, getLocalBounds().toFloat(), panel, ThemeLookAndFeel::Edge::raised,
                                       (float) t.radius.m, t.roles.edge);
    }

    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        auto area = getLocalBounds().reduced (t.space.m);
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
        latency.setBounds (header.removeFromRight (latencyWidth()));
        name.setBounds (header);

        area.removeFromTop (t.space.xs);
        const auto rows = std::max (1, area.getHeight() / cellHeight());
        for (int i = 0; i < (int) knobs.size(); ++i)
            knobs[(size_t) i]->setBounds (area.getX() + (i / rows) * t.size.knobCell, area.getY() + (i % rows) * cellHeight(),
                                          t.size.knobCell, cellHeight());
    }

    void lookAndFeelChanged() override
    {
        const auto& r = ThemeLookAndFeel::theme (*this).roles;
        name.setColour (juce::Label::textColourId, plugin->isMissing() ? r.stateWarning : r.textPrimary);
        latency.setColour (juce::Label::textColourId, r.textMuted);
        resized();
    }

private:
    te::Plugin::Ptr plugin;
    juce::Label name, latency;
    juce::ToggleButton on;
    juce::TextButton edit { "Edit" }, pin { "+" };
    juce::TextButton remove { juce::String (juce::CharPointer_UTF8 ("\xc3\x97")) };   // ×
    std::vector<std::unique_ptr<Knob>> knobs;

    /** A plugin the other person doesn't own still shows, with its settings kept in the song. */
    juce::String displayName() const { return (plugin->isMissing() ? "Missing: " : "") + plugin->getName(); }

    int textWidth (const juce::String& text, TextStyle style) const
    {
        return juce::roundToInt (juce::GlyphArrangement::getStringWidth (ThemeLookAndFeel::theme (*this).font (style), text));
    }

    int latencyWidth() const
    {
        return latency.getText().isEmpty() ? 0 : textWidth (latency.getText(), TextStyle::small) + ThemeLookAndFeel::theme (*this).space.s;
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
        return height - 2 * t.space.m - t.size.row - t.space.xs;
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
DevicePanel::DevicePanel()
{
    viewport.setViewedComponent (&content, false);
    viewport.setScrollBarsShown (false, true);
    addAndMakeVisible (viewport);
    hint.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (hint);
    addDevice.setWantsKeyboardFocus (false);
    addDevice.onClick = [this] { showAddMenu(); };
    content.addAndMakeVisible (addDevice);
    lookAndFeelChanged();
    startTimerHz (30);
}

DevicePanel::~DevicePanel() = default;

void DevicePanel::setTrack (te::AudioTrack* newTrack)
{
    if (newTrack == track.get())
        return;

    track = newTrack;
    cards.clear();
    timerCallback();
}

void DevicePanel::timerCallback()
{
    const auto chain = track != nullptr ? deviceChain (*track) : juce::Array<te::Plugin*>();
    if (chain.size() != (int) cards.size()
        || ! std::equal (cards.begin(), cards.end(), chain.begin(), [] (auto& c, auto* p) { return &c->getPlugin() == p; }))
    {
        cards.clear();
        for (auto* plugin : chain)
            content.addAndMakeVisible (*cards.emplace_back (std::make_unique<Card> (*plugin)));
        layoutCards();
    }

    hint.setText (track == nullptr ? "Select a track to see its devices" : "No devices on " + track->getName(),
                  juce::dontSendNotification);
    hint.setVisible (cards.empty());
    addDevice.setEnabled (track != nullptr);

    bool relayout = false;
    for (auto& card : cards)
        relayout = card->refresh() || relayout;
    if (relayout)
        layoutCards();
}

void DevicePanel::layoutCards()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto height = viewport.getHeight() - viewport.getScrollBarThickness();
    int x = t.space.m;
    for (auto& card : cards)
    {
        card->setBounds (x, 0, card->widthFor (height), height);
        x = card->getRight() + t.space.m;
    }
    addDevice.setBounds (x, 0, t.size.button * 3 / 2, t.size.row);
    content.setSize (addDevice.getRight() + t.space.m, height);
}

void DevicePanel::showAddMenu()
{
    juce::PopupMenu instruments, effects;
    for (const auto& d : availablePlugins (track->edit.engine))
        (d.isInstrument ? instruments : effects).addItem (d.name, [t = track, d]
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

    juce::PopupMenu menu;
    menu.addSubMenu ("Stock", stock);
    menu.addSubMenu ("Instruments", instruments);
    menu.addSubMenu ("Effects", effects);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (addDevice));
}

void DevicePanel::paint (juce::Graphics& g)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    g.fillAll (t.roles.surfaceStrip);
    ThemeLookAndFeel::drawDivider (g, *this, t, getLocalBounds().toFloat(), true);
}

void DevicePanel::resized()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto area = getLocalBounds().withTrimmedTop (t.space.m);
    viewport.setBounds (area);
    hint.setBounds (area);
    layoutCards();
}

void DevicePanel::lookAndFeelChanged()
{
    hint.setColour (juce::Label::textColourId, ThemeLookAndFeel::theme (*this).roles.textFaint);
    resized();
}
} // namespace wwd
