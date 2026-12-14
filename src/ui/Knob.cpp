#include "Knob.h"
#include "StyleMenu.h"
#include "engine/MidiLearn.h"
#include "engine/Automation.h"

namespace wwd
{
void showParameterMenu (te::AutomatableParameter& parameter, juce::PopupMenu extra)
{
    te::AutomatableParameter::Ptr param (&parameter);
    juce::PopupMenu menu;
    menu.addItem ("Show automation", [param] { showLane (*param); });
    if (MidiLearn::isLearning (*param))
        menu.addItem ("Cancel MIDI learn", [param] { MidiLearn::cancel (param->getEdit().engine); });
    else
        menu.addItem ("Learn MIDI", [param] { MidiLearn::learn (*param); });
    if (const auto mapping = MidiLearn::describeMapping (*param); mapping.isNotEmpty())
        menu.addItem (mapping + juce::String (juce::CharPointer_UTF8 (" \xe2\x80\x94 Forget")), [param] { MidiLearn::forget (*param); });
    if (param->getPlugin() != nullptr && isHosted (*param->getPlugin()))
        menu.addItem ("Unpin", [param]
        {
            param->getEdit().getUndoManager().beginNewTransaction();
            setPinned (*param, false);
        });
    if (extra.getNumItems() > 0)
    {
        menu.addSeparator();
        for (juce::PopupMenu::MenuItemIterator item (extra); item.next();)
            menu.addItem (item.getItem());
    }
    styleMenu::show (std::move (menu));
}

void paintAutomatedMark (juce::Graphics& g, const Theme& t, juce::Rectangle<float> control)
{
    const auto d = (float) t.size.knobArc * 2.0f;   // as the MIDI-learn dot
    g.setColour (t.roles.automationLine);
    g.fillEllipse (juce::Rectangle<float> (d, d).withPosition (control.getBottomLeft().translated (0.0f, -d)));
}

void Dial::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu())
        Slider::mouseDown (e);
    else if (onMenu != nullptr)
        onMenu();
}

void Dial::mouseDrag (const juce::MouseEvent& e) { if (! e.mods.isPopupMenu()) Slider::mouseDrag (e); }
void Dial::mouseUp (const juce::MouseEvent& e)   { if (! e.mods.isPopupMenu()) Slider::mouseUp (e); }

void SwitchButton::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu())
        TextButton::mouseDown (e);
    else if (onMenu != nullptr)
        onMenu();
}

void SwitchButton::mouseUp (const juce::MouseEvent& e) { if (! e.mods.isPopupMenu()) TextButton::mouseUp (e); }

//==============================================================================
namespace
{
/** On/off, or one of two choices: a click, not a drag, should change it. */
bool hasTwoStates (te::AutomatableParameter& param)
{
    const auto& range = param.valueRange;
    return param.getNumberOfStates() == 2
           || (range.interval > 0.0f && juce::roundToInt (range.getRange().getLength() / range.interval) == 1);
}
} // namespace

Knob::Knob (te::AutomatableParameter& p) : param (&p), isSwitch (hasTwoStates (p)), gesture (p)
{
    if (isSwitch)
    {
        toggle.setWantsKeyboardFocus (false);
        toggle.onClick = [this] { gesture.set (param->getCurrentNormalisedValue() >= 0.5f ? 0.0f : 1.0f); };
        toggle.onMenu = [this] { showParameterMenu (*param); };
        addAndMakeVisible (toggle);
    }
    else
    {
        addAndMakeVisible (dial);
        addAndMakeVisible (value);
    }

    dial.setRange (0.0, 1.0);
    dial.setWantsKeyboardFocus (false);
    const auto range = param->getValueRange();
    if (range.getStart() < 0.0f && range.getEnd() > 0.0f)   // the value arc grows from zero (Pan, Gain in dB)
        dial.getProperties().set ("arcOrigin", -range.getStart() / range.getLength());
    if (const auto initial = param->getDefaultValue())
        dial.setDoubleClickReturnValue (true, range.getLength() > 0.0f ? (*initial - range.getStart()) / range.getLength() : 0.0);

    dial.onDragStart = [this] { gesture.begin(); };
    dial.onValueChange = [this] { gesture.set ((float) dial.getValue()); };
    dial.onDragEnd = [this] { gesture.end(); };
    dial.onMenu = [this] { showParameterMenu (*param); };

    for (auto* label : { &name, &value })
    {
        label->setJustificationType (juce::Justification::centred);
        label->setInterceptsMouseClicks (false, false);
        ThemeLookAndFeel::setTextStyle (*label, label == &value ? TextStyle::readout : TextStyle::small);   // a value is a number: never cased
    }
    name.setText (param->getParameterName(), juce::dontSendNotification);
    addAndMakeVisible (name);
    for (auto* client : std::initializer_list<juce::SettableTooltipClient*> { &dial, &toggle })
        client->setTooltip (parameterTooltip (*param) + " Right-click to learn MIDI or show its automation.");
    lookAndFeelChanged();
    refresh();
}

void Knob::refresh()
{
    const auto text = MidiLearn::isLearning (*param) ? juce::String ("Move a control") : param->getCurrentValueAsStringWithLabel();
    if (isSwitch)
    {
        toggle.setToggleState (param->getCurrentNormalisedValue() >= 0.5f, juce::dontSendNotification);
        toggle.setButtonText (text);
    }
    else
    {
        if (! dial.isMouseButtonDown())
            dial.setValue (param->getCurrentNormalisedValue(), juce::dontSendNotification);
        value.setText (text, juce::dontSendNotification);
    }
    if (const bool nowMapped = MidiLearn::isMapped (*param), nowAutomated = isAutomated (*param); nowMapped != mapped || nowAutomated != automated)
    {
        mapped = nowMapped;
        automated = nowAutomated;
        repaint();
    }
}

void Knob::paintOverChildren (juce::Graphics& g)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    if (automated)
        paintAutomatedMark (g, t, control().getBounds().toFloat());
    if (! mapped)
        return;

    const auto d = (float) t.size.knobArc * 2.0f;   // twice the arc's weight: reads as part of the knob
    g.setColour (t.roles.accent);
    g.fillEllipse (juce::Rectangle<float> (d, d).withPosition (control().getBounds().toFloat().getTopRight().translated (-d, 0.0f)));
}

void Knob::resized()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto area = getLocalBounds();
    const auto textHeight = (area.getHeight() - t.size.knob) / 2;
    name.setBounds (area.removeFromTop (textHeight));
    value.setBounds (area.removeFromBottom (textHeight));
    dial.setBounds (area);
    toggle.setBounds (area.withSizeKeepingCentre (area.getWidth() - 2 * t.space.xs, t.size.row));
}

void Knob::lookAndFeelChanged()
{
    const auto& r = ThemeLookAndFeel::theme (*this).roles;
    name.setColour (juce::Label::textColourId, r.textMuted);
    value.setColour (juce::Label::textColourId, r.textPrimary);
    toggle.setColour (juce::TextButton::textColourOnId, r.accent);
    resized();
}
} // namespace wwd
