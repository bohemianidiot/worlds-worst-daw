#include "DevicePanel.h"

namespace wwd
{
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
        dial.getProperties().set ("bipolar", range.getStart() < 0.0f && range.getEnd() > 0.0f);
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
        addAndMakeVisible (dial);
        lookAndFeelChanged();
        refresh();
    }

    te::AutomatableParameter& getParameter() { return *param; }

    void refresh()
    {
        if (! dial.isMouseButtonDown())
            dial.setValue (param->getCurrentNormalisedValue(), juce::dontSendNotification);
        value.setText (param->getCurrentValueAsStringWithLabel(), juce::dontSendNotification);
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
    juce::Slider dial { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox };
    bool dragging = false;
    juce::Label name, value;
};

//==============================================================================
/** A device: a header (on/off, name, remove) over a grid of knobs. */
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

        for (auto* c : std::initializer_list<juce::Component*> { &name, &on, &remove })
        {
            c->setWantsKeyboardFocus (false);
            addAndMakeVisible (c);
        }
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

        name.setText (plugin->getName(), juce::dontSendNotification);
        on.setToggleState (plugin->isEnabled(), juce::dontSendNotification);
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
        const auto nameWidth = juce::roundToInt (juce::GlyphArrangement::getStringWidth (t.font (TextStyle::label), plugin->getName()));
        const auto header = t.size.switchWidth + nameWidth + t.size.toggle + 2 * t.space.s;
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
        name.setBounds (header);

        area.removeFromTop (t.space.xs);
        const auto rows = std::max (1, area.getHeight() / cellHeight());
        for (int i = 0; i < (int) knobs.size(); ++i)
            knobs[(size_t) i]->setBounds (area.getX() + (i / rows) * t.size.knobCell, area.getY() + (i % rows) * cellHeight(),
                                          t.size.knobCell, cellHeight());
    }

    void lookAndFeelChanged() override
    {
        name.setColour (juce::Label::textColourId, ThemeLookAndFeel::theme (*this).roles.textPrimary);
        resized();
    }

private:
    te::Plugin::Ptr plugin;
    juce::Label name;
    juce::ToggleButton on;
    juce::TextButton remove { juce::String (juce::CharPointer_UTF8 ("\xc3\x97")) };   // ×
    std::vector<std::unique_ptr<Knob>> knobs;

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
    content.setSize (x, height);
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
