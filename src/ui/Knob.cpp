#include "Knob.h"
#include "engine/MidiLearn.h"

namespace wwd
{
void showParameterMenu (te::AutomatableParameter& parameter)
{
    te::AutomatableParameter::Ptr param (&parameter);
    juce::PopupMenu menu;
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
    menu.showMenuAsync ({});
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

//==============================================================================
Knob::Knob (te::AutomatableParameter& p) : param (&p), gesture (p)
{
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
        ThemeLookAndFeel::setTextStyle (*label, TextStyle::small);
        addAndMakeVisible (*label);
    }
    name.setText (param->getParameterName(), juce::dontSendNotification);
    addAndMakeVisible (dial);
    lookAndFeelChanged();
    refresh();
}

void Knob::refresh()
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

void Knob::paintOverChildren (juce::Graphics& g)
{
    if (! mapped)
        return;

    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto d = (float) t.size.knobArc * 2.0f;   // twice the arc's weight: reads as part of the knob
    g.setColour (t.roles.accent);
    g.fillEllipse (juce::Rectangle<float> (d, d).withPosition (dial.getBounds().toFloat().getTopRight().translated (-d, 0.0f)));
}

void Knob::resized()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto area = getLocalBounds();
    const auto textHeight = (area.getHeight() - t.size.knob) / 2;
    name.setBounds (area.removeFromTop (textHeight));
    value.setBounds (area.removeFromBottom (textHeight));
    dial.setBounds (area);
}

void Knob::lookAndFeelChanged()
{
    const auto& r = ThemeLookAndFeel::theme (*this).roles;
    name.setColour (juce::Label::textColourId, r.textMuted);
    value.setColour (juce::Label::textColourId, r.textPrimary);
    resized();
}
} // namespace wwd
