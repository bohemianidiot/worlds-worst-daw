#pragma once

#include "DeviceControls.h"
#include "InlineName.h"
#include "LevelMeter.h"
#include "MapSpot.h"
#include "SongSlider.h"
#include "engine/Modulation.h"
#include "theme/ThemeLookAndFeel.h"

namespace wwd
{
/** The right-click menu every parameter control shares: Modulate (the track's sources), Show automation, Learn MIDI / Cancel, the mapping with
    Forget, and Unpin for a hosted plugin's pinned parameter; `extra` items (a send's Remove send) follow a separator. */
void showParameterMenu (te::AutomatableParameter&, juce::PopupMenu extra = {});

/** What a target's *Modulate* menu asks of it: whether a source moves it, whether it can, and what to do when one is picked. */
struct SourcePicker
{
    std::function<bool (const ModSource&)> moves, takes;
    std::function<void (const ModSource&, bool on)> pick;   // in an undo step of its own
    std::function<juce::String (const ModSource&)> note;    // a few words beside a source (empty: none)
};
/** The sources that reach a track, ticked where they move the target. */
void addSources (juce::PopupMenu&, te::Track&, const SourcePicker&);

/** How far a source moves something, as it reads ("+25%"), and as typed (none: not a number); -1 to 1. */
juce::String percentText (float amount);
std::optional<float> parseAmount (const juce::String&);

/** The mark a control with automation shows (automation.md, DRAFT): a dot in the automation colour at the bottom-left
    of `control`. */
void paintAutomatedMark (juce::Graphics&, const Theme&, juce::Rectangle<float> control);

/** A rotary slider that leaves right-clicks to a menu. It can wear other faces: an upright fader, a field to drag, or
    a field between two arrows that step. */
class Dial final : public SongSlider
{
public:
    Dial() : SongSlider (RotaryHorizontalVerticalDrag, NoTextBox) {}

    /** dial, fader, number or stepper. */
    void setForm (ControlForm);
    std::function<void (int by)> onStep;   // a stepper's arrow: 1 or -1
    std::function<void()> onType;          // a field double-clicked

    std::function<void()> onMenu;
    /** An Alt-drag that something else takes: true from onAltDown and the dial stays put, onAltDrag getting how far up
        the mouse has gone. */
    std::function<bool()> onAltDown;
    std::function<void (int up)> onAltDrag;

    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void paint (juce::Graphics&) override;

private:
    ControlForm form = ControlForm::dial;
    bool altDragging = false, stepping = false;
    bool isField() const { return form == ControlForm::number || form == ControlForm::stepper; }
    /** 1 or -1 over a stepper's arrows, else 0. */
    int arrowAt (float x) const;
};

/** One parameter in the form that fits it (`ControlForm`, device-kit.md): its name above the control and, where the
    control doesn't say it, the value below as the device spells it. In a low space (a row in a table) only the control
    shows. Polled with refresh(). A small
    accent dot marks a parameter mapped to a MIDI controller, and the automation mark one with automation.
    Right-click for Modulate, MIDI learn and Show automation. A modulation source dropped on it moves it: a ring outside
    the dial shows how far, in the source's colour, with a dot where it is now; Alt-drag changes how far; so does How far... in its menu. The dial and
    the value stay where the control itself is set.
    Double-click the value to type one. With the keys (takeKeys): Up and Down turn it (Ctrl finely), Left, Right and Tab go
    to the knobs beside it, a digit or Enter types a value (or opens its menu, or flips its switch), Esc gives them back. */
class Knob final : public juce::Component,
                   public juce::DragAndDropTarget
{
public:
    /** `label` replaces the parameter's own name; no `form`: the usual one for it. */
    explicit Knob (te::AutomatableParameter&, const juce::String& label = {}, std::optional<ControlForm> form = {});

    /** Beside a fader: the level it sets. */
    void setMeter (std::unique_ptr<LevelMeter>);

    /** What a dragged modulation source carries. */
    static juce::var sourceDrag (const ModSource&);

    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragEnter (const SourceDetails&) override;
    void itemDragExit (const SourceDetails&) override;
    void itemDropped (const SourceDetails&) override;

    te::AutomatableParameter& getParameter() { return *param; }
    ControlForm getForm() const { return form; }
    /** How wide it must be for the words of a two-way switch or a list to stand whole; 0 for the forms that fit anywhere. */
    int widthNeeded() const;
    void refresh();
    /** Left or Right with no control further that way (-1 or 1): a layout that shows some at a time brings the next. */
    std::function<void (int way)> onPastEnd;
    /** Gives it the keys: a click doesn't, so shortcuts keep working while you turn knobs. */
    void takeKeys();

    bool keyPressed (const juce::KeyPress&) override;
    bool keyStateChanged (bool isKeyDown) override;
    void focusLost (FocusChangeType) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override;

private:
    te::AutomatableParameter::Ptr param;
    const juce::StringArray choices;   // what its menu offers; empty for a dial or a switch
    const ControlForm form;
    Dial dial;
    ChoiceButton toggle;
    std::unique_ptr<LevelMeter> meter;
    ParameterGesture gesture;
    bool mapped = false, automated = false, sourceOver = false;
    /** What the ring shows: the source whose card is open if it moves this, else the first that does. */
    struct Ring { bool on = false, both = false; float base = 0.0f, amount = 0.0f, now = 0.0f; int colour = 0;
                  bool operator== (const Ring&) const = default; } ring;
    std::optional<Modulation> altDragged;
    float altFrom = 0.0f;
    std::optional<Modulation> shownModulation() const;
    juce::Label name, value;
    InlineName typed;
    MapSpot spot;           // lit while Map to... waits
    bool turning = false;   // Up or Down is held: one undo step until it's let go

    void stopTurning();
    void typeValue (const juce::String& start, bool byKeys);

    juce::Component& control() { return usesButton() ? static_cast<juce::Component&> (toggle) : dial; }
    bool isSwitch() const { return form == ControlForm::onOff || form == ControlForm::twoWay; }
    bool usesButton() const { return isSwitch() || ! choices.isEmpty(); }
    bool isField() const { return form == ControlForm::number || form == ControlForm::stepper; }
    /** No room for a name or a value around the control. */
    bool isLow() const;
    juce::String shownText() const;
    void choose();
};
} // namespace wwd
