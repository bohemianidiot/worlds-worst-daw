#pragma once

#include "engine/Devices.h"
#include "theme/Icons.h"

namespace wwd
{
/** What a setting looks like, chosen for what it is (device-kit.md "Each control's form fits its job"). `Knob` is the
    control underneath every one of them. */
enum class ControlForm
{
    dial,       // an amount you ride
    onOff,      // a pill
    twoWay,     // one of two named things, both in sight
    pictures,   // a wave, a filter's type: small drawings
    list,       // named things without a picture: a button that opens them
    stepper,    // whole steps, between two arrows
    number,     // a field you drag: for what a picture already turns
    fader       // a level, upright
};

/** The form a setting takes unless its device's layout names another. */
ControlForm usualForm (te::AutomatableParameter&);

/** The icon (theme/Icons.h) that draws a choice: "saw" for Saw, "lowPass" for Low 24; empty when there's none. */
juce::String pictureOf (const juce::String& choice);

/** What a two-way switch says on its halves: the two values without the unit they share ("12" and "24" for dB/oct). */
juce::StringArray twoWayWords (te::AutomatableParameter&);

/** The button behind the forms you click: a switch's pill, two words side by side, a row of pictures, or, when those
    don't fit, a button that says or draws the one in use. Leaves right-clicks to a menu. */
class ChoiceButton final : public juce::TextButton
{
public:
    std::function<void()> onMenu;

    /** `parts`: the words of a two-way switch, or the icons' names of a row of pictures. */
    void setForm (ControlForm, juce::StringArray parts);
    void setChosen (int);
    /** Which part a click just landed on; none from the keys, or when it's one button. */
    std::optional<int> clickedPart() const { return part; }
    /** True while every part shows, so one click takes any of them. */
    bool showsAll() const;
    /** True while it draws the one in use, which then needs its name beside it. */
    bool showsOnePicture() const { return form == ControlForm::pictures && ! showsAll(); }

    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    ControlForm form = ControlForm::list;
    juce::StringArray parts;
    int chosen = 0;
    std::optional<int> part;
    juce::Rectangle<float> partArea (int) const;
};

/** A group's name over its controls: a click folds the group to it. */
class GroupTitle final : public juce::Button
{
public:
    explicit GroupTitle (const juce::String& text);
    void setFolded (bool);
    // A right-click is the card's, as on the rest of it.
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) Button::mouseUp (e); }
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

private:
    bool folded = false;
};

/** A square button with an icon, lit while it's picked and faint while what it stands for is off. */
class PictureButton final : public juce::Button
{
public:
    PictureButton (const juce::String& name, const juce::String& iconName);
    void setFaint (bool);
    // A right-click is what it stands on's, not a press.
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) Button::mouseUp (e); }
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

private:
    juce::String icon;
    bool faint = false;
};
} // namespace wwd
