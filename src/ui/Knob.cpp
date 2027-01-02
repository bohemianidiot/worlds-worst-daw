#include "Knob.h"
#include "DragFeel.h"
#include "AskForName.h"
#include "ModulationRail.h"
#include "ParameterRows.h"
#include "StyleMenu.h"
#include "theme/Material.h"
#include "theme/ThemeText.h"
#include "engine/MidiLearn.h"
#include "engine/Automation.h"

namespace wwd
{
namespace { const juce::String howFarItem { "How far " }; }

juce::String percentText (float amount)
{
    const auto percent = juce::roundToInt (amount * 100.0f);
    return (percent > 0 ? "+" : "") + juce::String (percent) + "%";
}

std::optional<float> parseAmount (const juce::String& typed)
{
    const auto number = typed.removeCharacters ("% ").replace (juce::String::fromUTF8 ("\xe2\x88\x92"), "-").trimCharactersAtStart ("+");
    if (! number.containsAnyOf ("0123456789") || ! number.containsOnly ("-.0123456789"))
        return std::nullopt;
    return juce::jlimit (-1.0f, 1.0f, number.getFloatValue() / 100.0f);
}

void addSources (juce::PopupMenu& menu, te::Track& track, const SourcePicker& target)
{
    const te::Track* under = &track;
    for (const auto& source : sourcesFor (track))
    {
        if (std::exchange (under, source.track()) != source.track())
            menu.addSectionHeader ("Whole song");
        const auto ticked = target.moves (source);
        juce::PopupMenu::Item item (source.name());
        item.isEnabled = ticked || target.takes (source);
        item.isTicked = ticked;
        if (target.note != nullptr)
            item.shortcutKeyDescription = target.note (source);
        item.action = [pick = target.pick, source, ticked]
        {
            source.edit().getUndoManager().beginNewTransaction();
            pick (source, ! ticked);
        };
        menu.addItem (std::move (item));
    }
}

void showParameterMenu (te::AutomatableParameter& parameter, juce::PopupMenu extra)
{
    te::AutomatableParameter::Ptr param (&parameter);
    juce::PopupMenu menu;
    if (auto* track = param->getTrack())
    {
        juce::PopupMenu sources;
        addSources (sources, *track, { [param] (const ModSource& source)
                                       {
                                           const auto moving = modulationsOf (*param);
                                           return std::any_of (moving.begin(), moving.end(), [&] (auto& m) { return m.source == source; });
                                       },
                                       [param] (const ModSource& source) { return canModulate (source, *param); },
                                       [param] (const ModSource& source, bool on) { on ? modulate (source, *param) : stopModulating (source, *param); },
                                       {} });
        if (sources.getNumItems() > 0)
            sources.addSeparator();
        for (const auto& m : modulationsOf (*param))
            sources.addItem (howFarItem + m.source.name() + juce::String (juce::CharPointer_UTF8 (" moves it\xe2\x80\xa6")), [param, source = m.source, now = percentText (m.amount())]
            {
                askForName ("How far " + source.name() + " moves " + laneName (*param) + ", from -100% to 100%", now, [param, source] (const juce::String& typed)
                {
                    const auto amount = parseAmount (typed);
                    for (const auto& moving : modulationsOf (*param))
                        if (amount && moving.source == source)
                        {
                            param->getEdit().getUndoManager().beginNewTransaction();
                            setAmount (moving, *amount);
                        }
                });
            });
        sources.addSubMenu ("New", newSourceMenu (*track, [param] (const ModSource& made) { modulate (made, *param); }));
        menu.addSubMenu ("Modulate", sources);
    }
    menu.addItem ("Show automation", [param] { showLane (*param); });
    if (const auto usual = param->getDefaultValue(); usual.has_value() && param->valueToString (*usual) != baseText (*param))
        menu.addItem ("Put back to " + param->valueToString (*usual), [param, usual] { ParameterGesture (*param).set (param->valueRange.convertTo0to1 (*usual)); });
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
    altDragging = e.mods.isAltDown() && ! e.mods.isPopupMenu() && onAltDown != nullptr && onAltDown();
    if (altDragging)
        return;
    const auto arrow = e.mods.isPopupMenu() ? 0 : arrowAt (e.position.x);
    stepping = arrow != 0;
    if (stepping)
        onStep (arrow);
    else if (! e.mods.isPopupMenu())
        Slider::mouseDown (e);
    else if (onMenu != nullptr)
        onMenu();
}

void Dial::mouseDrag (const juce::MouseEvent& e)
{
    if (altDragging)
        onAltDrag (-e.getDistanceFromDragStartY());
    else if (! stepping && ! e.mods.isPopupMenu())
        Slider::mouseDrag (e);
}

void Dial::mouseUp (const juce::MouseEvent& e)
{
    const auto stepped = std::exchange (stepping, false);
    if (! std::exchange (altDragging, false) && ! stepped && ! e.mods.isPopupMenu())
        Slider::mouseUp (e);
}

void Dial::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! isField())
        Slider::mouseDoubleClick (e);
    else if (arrowAt (e.position.x) == 0 && onType != nullptr)
        onType();
}

void Dial::setForm (ControlForm f)
{
    form = f;
    if (form == ControlForm::fader)
    {
        setSliderStyle (LinearVertical);
        setSliderSnapsToMousePosition (false);   // a press never jumps the level
    }
    else if (isField())
    {
        setSliderStyle (RotaryVerticalDrag);
        tagElement (*this, "devices/field");
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    }
}

int Dial::arrowAt (float x) const
{
    const auto arrow = (float) getHeight() * 0.75f;
    return form != ControlForm::stepper ? 0 : x < arrow ? -1 : x >= (float) getWidth() - arrow ? 1 : 0;
}

void Dial::paint (juce::Graphics& g)
{
    if (! isField())
        return Slider::paint (g);
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto area = getLocalBounds().toFloat();
    paintMaterial (g, area, t.material (MaterialRole::inset, "devices/field"), { t, this, isMouseOverOrDragging() });
    if (form != ControlForm::stepper)
        return;
    g.setColour (t.roles.textMuted);
    const auto in = area.getHeight() * 0.375f, length = (float) t.space.s, thin = (float) t.line * t.partsOf ("window/icon").icon.weight;
    const auto stroke = [&] (float x, float w, float h) { g.fillRect (juce::Rectangle<float> (w, h).withCentre ({ x, area.getCentreY() })); };
    stroke (area.getX() + in, length, thin);   // a minus
    stroke (area.getRight() - in, length, thin);   // and a plus
    stroke (area.getRight() - in, thin, length);
}

//==============================================================================
Knob::Knob (te::AutomatableParameter& p, const juce::String& label, std::optional<ControlForm> wanted)
    : param (&p), choices (choicesOf (p)), form (wanted.value_or (usualForm (p))), gesture (p), spot (p)
{
    addChildComponent (spot);
    if (! choices.isEmpty())
    {
        toggle.setWantsKeyboardFocus (false);
        toggle.setTriggeredOnMouseDown (true);   // as every drop-down opens
        juce::StringArray pictures;
        for (auto& choice : choices)
            pictures.add (pictureOf (choice));
        toggle.setForm (form, form == ControlForm::pictures ? pictures : juce::StringArray());
        toggle.onClick = [this]
        {
            if (const auto part = toggle.clickedPart())
                gesture.set ((float) *part / (float) (choices.size() - 1));
            else
                choose();
        };
        toggle.onMenu = [this] { showParameterMenu (*param); };
        addAndMakeVisible (toggle);
        addAndMakeVisible (value);
    }
    else if (isSwitch())
    {
        toggle.setWantsKeyboardFocus (false);
        toggle.setForm (form, form == ControlForm::twoWay ? twoWayWords (p) : juce::StringArray());
        toggle.onClick = [this]
        {
            const auto now = baseNormalised (*param) >= 0.5f ? 1 : 0, to = toggle.clickedPart().value_or (1 - now);
            if (to != now)
                gesture.set ((float) to);
        };
        toggle.onMenu = [this] { showParameterMenu (*param); };
        addAndMakeVisible (toggle);
    }
    else
    {
        addAndMakeVisible (dial);
        addAndMakeVisible (value);
    }

    dial.setForm (form);
    const auto range = param->getValueRange();
    const auto steps = form == ControlForm::stepper ? juce::roundToInt (range.getLength() / param->valueRange.interval) : 0;
    dial.setRange (0.0, 1.0, steps > 0 ? 1.0 / steps : 0.0);
    if (steps > 0)
        dial.setMouseDragSensitivity (juce::jlimit (60, 250, steps * 12));   // a few pixels a step, however many there are
    dial.onStep = [this, steps] (int by) { gesture.set (juce::jlimit (0.0f, 1.0f, baseNormalised (*param) + (float) by / (float) steps)); refresh(); };
    dial.onType = [this] { typeValue ({}, false); };
    dial.setWantsKeyboardFocus (false);
    if (range.getStart() < 0.0f && range.getEnd() > 0.0f)   // the value arc grows from zero (Pan, Gain in dB)
        dial.getProperties().set ("arcOrigin", -range.getStart() / range.getLength());
    if (const auto initial = param->getDefaultValue())
        dial.setDoubleClickReturnValue (true, param->valueRange.convertTo0to1 (range.clipValue (*initial)));

    dial.editOf = [this] { return &param->getEdit(); };
    dial.onDragStart = [this] { gesture.begin (! dial.wheeling()); };
    dial.onValueChange = [this] { gesture.set ((float) dial.getValue()); };
    dial.onDragEnd = [this] { gesture.end(); };
    dial.onAltDown = [this]
    {
        altDragged = shownModulation();
        if (altDragged.has_value())
        {
            altFrom = altDragged->amount();
            param->getEdit().getUndoManager().beginNewTransaction();
        }
        return altDragged.has_value();
    };
    dial.onAltDrag = [this] (int up) { setAmount (*altDragged, altFrom + (float) (up / dial.getMouseDragSensitivity())); };   // as far as turning the knob itself
    dial.onMenu = [this] { showParameterMenu (*param); };

    for (auto* text : { &name, &value })
    {
        text->setJustificationType (juce::Justification::centred);
        text->setInterceptsMouseClicks (false, false);
        ThemeLookAndFeel::setTextStyle (*text, text == &value ? TextStyle::readout : TextStyle::small);   // a value is a number: never cased
    }
    name.setText (label.isNotEmpty() ? label : param->getParameterName(), juce::dontSendNotification);
    addAndMakeVisible (name);
    for (auto* client : std::initializer_list<juce::SettableTooltipClient*> { &dial, &toggle })
        client->setTooltip (parameterTooltip (*param) + " Right-click to modulate it, learn MIDI or show its automation.");
    lookAndFeelChanged();
    refresh();
}

void Knob::setMeter (std::unique_ptr<LevelMeter> m)
{
    meter = std::move (m);
    addAndMakeVisible (*meter);
    resized();
}

/** Less than a name over a field. */
bool Knob::isLow() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    return getHeight() < 2 * t.size.row - t.space.s;
}

int Knob::widthNeeded() const
{
    if (form != ControlForm::twoWay && form != ControlForm::list)
        return 0;
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto widest = 0.0f;
    for (const auto& word : form == ControlForm::list ? choices : twoWayWords (*param))
        widest = std::max (widest, ThemeText::width (t, form == ControlForm::list ? TextStyle::body : TextStyle::small, word));
    return juce::roundToInt (std::ceil (form == ControlForm::list ? widest + (float) (2 * t.space.s) : 2.0f * (widest + (float) t.space.xxs))) + 2 * t.space.xxs;
}

juce::String Knob::shownText() const
{
    if (MidiLearn::isLearning (*param))
        return "Move a control";
    const auto text = baseText (*param);
    if (form == ControlForm::stepper)   // the unit would run into the minus and the plus: a step is a semitone or one of what it's named after
        return text.upToFirstOccurrenceOf (" ", false, false);
    // Alone in a row, a bare number says what it is: "Q 0.71".
    const auto bare = text.containsOnly ("+-0123456789.");
    return form == ControlForm::number && bare && isLow() ? name.getText() + " " + text : text;
}

void Knob::choose()
{
    juce::PopupMenu menu;
    const auto now = juce::roundToInt (baseNormalised (*param) * (float) (choices.size() - 1));
    const auto& t = ThemeLookAndFeel::theme (*this);
    for (int i = 0; i < choices.size(); ++i)
    {
        juce::PopupMenu::Item item (choices[i]);
        item.isTicked = i == now;
        if (form == ControlForm::pictures)
            item.image = iconImage (t, iconNamed (t, pictureOf (choices[i])), i == now ? t.roles.accent : t.roles.textPrimary);
        item.action = [knob = SafePointer (this), i]
        {
            if (knob != nullptr)
                knob->gesture.set ((float) i / (float) (knob->choices.size() - 1));
        };
        menu.addItem (std::move (item));
    }
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (toggle).withMinimumWidth (toggle.getWidth()).withInitiallySelectedItem (now + 1));
}

void Knob::refresh()
{
    if (meter != nullptr)
        meter->refresh();
    const auto text = shownText();
    const auto position = baseNormalised (*param);
    if (! choices.isEmpty())
    {
        toggle.setButtonText (text);
        toggle.setChosen (juce::roundToInt (position * (float) (choices.size() - 1)));
        value.setText (toggle.showsOnePicture() ? text : juce::String(), juce::dontSendNotification);
    }
    else if (isSwitch())
    {
        toggle.setToggleState (position >= 0.5f, juce::dontSendNotification);
        toggle.setChosen (position >= 0.5f ? 1 : 0);
        toggle.setButtonText (text);
    }
    else
    {
        if (! dial.isMouseButtonDown())
            dial.setValue (position, juce::dontSendNotification);
        value.setText (text, juce::dontSendNotification);
    }
    if (const bool nowMapped = MidiLearn::isMapped (*param), nowAutomated = isAutomated (*param); nowMapped != mapped || nowAutomated != automated)
    {
        mapped = nowMapped;
        automated = nowAutomated;
        repaint();
    }

    spot.refresh();

    Ring now;
    if (const auto m = shownModulation())
        now = { true, m->source.goesBothWays(), position, m->amount(), param->getCurrentNormalisedValue(), m->source.colour() };
    if (! (now == ring))
    {
        ring = now;
        repaint();
    }
}

std::optional<Modulation> Knob::shownModulation() const
{
    if (! param->hasActiveModifierAssignments())
        return std::nullopt;
    const auto all = modulationsOf (*param);
    if (all.empty())
        return std::nullopt;
    if (auto* track = param->getTrack())
        if (const auto shown = shownSource (*track))
            for (const auto& m : all)
                if (m.source == shown)
                    return m;
    return all.front();
}

//==============================================================================
void Knob::takeKeys()
{
    setWantsKeyboardFocus (true);
    setMouseClickGrabsKeyboardFocus (false);
    grabKeyboardFocus();
    for (auto* c = getParentComponent(); c != nullptr; c = c->getParentComponent())
        if (auto* scrolled = dynamic_cast<juce::Viewport*> (c))
        {
            const auto at = scrolled->getViewedComponent()->getLocalArea (this, getLocalBounds());
            const auto seen = scrolled->getViewArea();
            if (! seen.contains (at))
                scrolled->setViewPosition (at.getX() < seen.getX() ? at.getX() : at.getRight() - seen.getWidth(), seen.getY());
            break;
        }
    repaint();
}

void Knob::focusLost (FocusChangeType)
{
    stopTurning();
    setWantsKeyboardFocus (false);
    repaint();
}

void Knob::stopTurning()
{
    if (std::exchange (turning, false))
        gesture.end();
}

bool Knob::keyStateChanged (bool)
{
    if (turning && ! juce::KeyPress::isKeyCurrentlyDown (juce::KeyPress::upKey) && ! juce::KeyPress::isKeyCurrentlyDown (juce::KeyPress::downKey))
        stopTurning();
    return false;
}

bool Knob::keyPressed (const juce::KeyPress& key)
{
    const auto is = [&] (int code) { return key.isKeyCode (code); };
    const auto tab = is (juce::KeyPress::tabKey);
    if (is (juce::KeyPress::escapeKey))
    {
        if (auto* learn = ControlLearn::of (param->getEdit()); learn == nullptr || ! learn->cancelMapping())
            giveAwayKeyboardFocus();
    }
    else if (is (juce::KeyPress::returnKey) && spot.choose (key.getModifiers().isShiftDown()))
    {
    }
    else if (tab || is (juce::KeyPress::leftKey) || is (juce::KeyPress::rightKey))
    {
        std::vector<Knob*> beside;
        for (auto* c : getParentComponent()->getChildren())
            if (auto* knob = dynamic_cast<Knob*> (c); knob != nullptr && knob->isVisible())
                beside.push_back (knob);
        const auto back = is (juce::KeyPress::leftKey) || (tab && key.getModifiers().isShiftDown());
        const auto to = (int) (std::find (beside.begin(), beside.end(), this) - beside.begin()) + (back ? -1 : 1);
        if (juce::isPositiveAndBelow (to, (int) beside.size()))
            beside[(size_t) to]->takeKeys();
        else if (onPastEnd != nullptr)
            onPastEnd (back ? -1 : 1);
    }
    else if (is (juce::KeyPress::upKey) || is (juce::KeyPress::downKey))
    {
        const auto step = ! choices.isEmpty() ? 1.0f / (float) std::max (1, choices.size() - 1) : isSwitch() ? 1.0f
                        : form == ControlForm::stepper ? (float) dial.getInterval()
                        : 0.01f * (key.getModifiers().isCommandDown() ? fineDrag : 1.0f);
        if (! std::exchange (turning, true))
            gesture.begin();
        gesture.set (juce::jlimit (0.0f, 1.0f, baseNormalised (*param) + (is (juce::KeyPress::upKey) ? step : -step)));
        refresh();
    }
    else if (is (juce::KeyPress::returnKey))
    {
        if (usesButton())
            toggle.onClick();
        else
            typeValue ({}, true);
    }
    else if (const auto c = key.getTextCharacter(); ! usesButton() && ! key.getModifiers().isCommandDown() && (juce::CharacterFunctions::isDigit (c) || c == '-' || c == '.'))
    {
        typeValue (juce::String::charToString (c), true);
    }
    else   // Delete is the device's when the panel has the keys: not from in here
        return is (juce::KeyPress::deleteKey) || is (juce::KeyPress::backspaceKey);
    return true;
}

void Knob::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! usesButton() && value.getBounds().contains (e.getPosition()))
        typeValue ({}, false);
}

/** `start`: what's typed so far; nothing: the value as it is, to type over. */
void Knob::typeValue (const juce::String& start, bool byKeys)
{
    stopTurning();
    const auto shown = baseText (*param);
    typed.open (*this, value.getBounds().withSizeKeepingCentre (getWidth(), ThemeLookAndFeel::theme (*this).size.row), start.isEmpty() ? shown : start,
                [this, shown] (const juce::String& text)
                {
                    if (const auto to = text != shown ? parseParameter (*param, text) : std::nullopt)   // what it shows is rounded: left alone, so is the knob
                        gesture.set ((float) *to);
                    refresh();
                },
                [knob = SafePointer (this), byKeys]
                {
                    if (byKeys)
                        juce::MessageManager::callAsync ([knob] { if (knob != nullptr) knob->takeKeys(); });
                }, start.isEmpty());
}

juce::var Knob::sourceDrag (const ModSource& source) { return "modulation:" + source.id(); }

namespace
{
ModSource draggedSource (te::AutomatableParameter& param, const juce::var& drag)
{
    const auto text = drag.toString();
    return text.startsWith ("modulation:") ? findSource (param.getEdit(), text.fromFirstOccurrenceOf (":", false, false)) : ModSource();
}
} // namespace

bool Knob::isInterestedInDragSource (const SourceDetails& d) { return ! d.description.isArray() && canModulate (draggedSource (*param, d.description), *param); }
void Knob::itemDragEnter (const SourceDetails&) { sourceOver = true; repaint(); }
void Knob::itemDragExit (const SourceDetails&)  { sourceOver = false; repaint(); }

void Knob::itemDropped (const SourceDetails& d)
{
    itemDragExit (d);
    param->getEdit().getUndoManager().beginNewTransaction();
    const auto source = draggedSource (*param, d.description);
    const auto all = modulationsOf (*param);
    if (std::none_of (all.begin(), all.end(), [&] (auto& m) { return m.source == source; }))
        modulate (source, *param);
}

void Knob::paintOverChildren (juce::Graphics& g)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    if (hasKeyboardFocus (false))
        paintSelection (g, t, getLocalBounds().toFloat(), (float) t.radius.s, "devices/card");
    if (automated)
        paintAutomatedMark (g, t, control().getBounds().toFloat());
    if (! choices.isEmpty() && ! isLow() && ! toggle.showsAll())   // after its name: a button that opens a menu, not a switch
    {
        const auto at = name.getBounds().toFloat();
        const auto text = (float) ThemeText::fitWidth (t, TextStyle::small, name.getText());
        g.setColour (t.roles.textMuted);
        paintChevron (g, t, { std::min (at.getRight() - (float) t.space.xs, at.getCentreX() + text / 2.0f + (float) t.space.s), at.getCentreY() }, Chevron::down);
    }

    // How far a source moves it, on a ring just outside the dial's own.
    const auto& part = t.partsOf ("devices/modulation").knobArc;
    if (sourceOver || (ring.on && part.show))
    {
        const auto area = control().getBounds().toFloat();
        const auto colour = sourceOver ? t.roles.accent : t.trackColour (ring.colour);
        g.setColour (colour);
        if (usesButton())
            g.drawRoundedRectangle (area, (float) t.radius.s, (float) t.line);
        else if (form != ControlForm::dial)
        {
            // Along a field's bottom edge, or up a fader's left.
            const auto upright = form == ControlForm::fader;
            const auto at = [&] (float place)
            {
                place = juce::jlimit (0.0f, 1.0f, place);
                return upright ? juce::Point<float> (area.getX() + part.width / 2.0f, area.getBottom() - place * area.getHeight())
                               : juce::Point<float> (area.getX() + place * area.getWidth(), area.getBottom() - part.width / 2.0f);
            };
            const auto from = sourceOver ? 0.0f : ring.both ? ring.base - ring.amount : ring.base;
            g.drawLine ({ at (from), at (sourceOver ? 1.0f : ring.base + ring.amount) }, part.width);
            if (! sourceOver)
            {
                g.setColour (t.roles.textPrimary);
                g.fillEllipse (juce::Rectangle<float> (part.width * 2.0f, part.width * 2.0f).withCentre (at (ring.now)));
            }
        }
        else
        {
            const auto angles = dial.getRotaryParameters();
            const auto angle = [&] (float at) { return angles.startAngleRadians + juce::jlimit (0.0f, 1.0f, at) * (angles.endAngleRadians - angles.startAngleRadians); };
            const auto radius = std::min (area.getWidth(), area.getHeight()) / 2.0f + part.width / 2.0f + (float) t.line;
            const auto from = sourceOver ? 0.0f : ring.both ? ring.base - ring.amount : ring.base;
            const auto to = sourceOver ? 1.0f : ring.base + ring.amount;
            juce::Path arc;
            arc.addCentredArc (area.getCentreX(), area.getCentreY(), radius, radius, 0.0f, angle (std::min (from, to)), angle (std::max (from, to)), true);
            g.strokePath (arc, juce::PathStrokeType (part.width));
            if (! sourceOver)
            {
                const auto d = part.width * 2.0f;
                g.setColour (t.roles.textPrimary);
                g.fillEllipse (juce::Rectangle<float> (d, d).withCentre (area.getCentre().getPointOnCircumference (radius, angle (ring.now))));
            }
        }
    }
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
    spot.setBounds (area);
    const auto low = isLow();
    name.setVisible (! low);
    if (low || form == ControlForm::fader)
    {
        const auto line = low ? 0 : t.size.row - t.space.s;
        name.setBounds (area.removeFromTop (line));
        value.setBounds (low ? area.reduced (t.space.xs, 0) : area.removeFromBottom (line));
        value.setVisible (! usesButton());
        if (meter != nullptr)
        {
            // The two side by side in the middle.
            auto both = area.withSizeKeepingCentre (std::min (area.getWidth(), t.size.toggle + t.space.xs + meter->widthNeeded()), area.getHeight());
            meter->setBounds (both.removeFromRight (meter->widthNeeded()));
            both.removeFromRight (t.space.xs);
            area = both;
        }
        dial.setBounds (area);
        toggle.setBounds (area);
        return;
    }
    // Its name above and its value below; with no height for both, only its name. The dial has what's left, so a large
    // cell has a large dial.
    const auto line = t.size.row - t.space.s;
    const auto roomy = area.getHeight() >= t.size.knob + 2 * line, dialled = ! isField() && ! usesButton();
    const auto textHeight = roomy || ! dialled ? line : (area.getHeight() - t.size.knob) / 2;
    name.setBounds (area.removeFromTop (textHeight));
    value.setBounds (area.removeFromBottom (roomy || dialled ? textHeight : 0));
    const auto field = area.withSizeKeepingCentre (area.getWidth() - 2 * t.space.xxs, t.size.row);
    dial.setBounds (isField() ? field : area);
    toggle.setBounds (field);
    if (isField())
        value.setBounds (field);
    value.setVisible (true);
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
