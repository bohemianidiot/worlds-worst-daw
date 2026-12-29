#pragma once

#include "DeviceFace.h"
#include "Knob.h"

namespace wwd
{
/** Where a card's picture and its controls go, for the height there is (device-kit.md "Layout: the room it has"). */
struct CardPlan
{
    int width = 0;   // what the card's inside needs
    bool tall = false;
    juce::Rectangle<int> picture;
    juce::Rectangle<int> controls;
};

/** The tallest a picture goes over its controls: three fifths of its width (DRAFT). */
inline int tallestPicture (int width) { return width * 3 / 5; }

/** Low: the picture beside the controls. Tall: on top of them, in sensible proportions. `pictureWidth` 0: no picture.
    `controlsWidth`: how wide the controls are in that much height, beside the picture or under it. `least`: how wide
    the card is anyway, for a tall picture to fill. */
CardPlan planCard (int height, int pictureWidth, int gap, const std::function<int (int height, bool tall)>& controlsWidth, int least = 0);

/** How a card is arranged: which form each control takes, and where it goes. It sits behind the picture and the
    controls, which stay the card's, and holds what it needs besides them (groups' names, a band's button). Every
    control must be in reach in one click. Message thread only. */
class DeviceLayout : public juce::Component
{
public:
    /** Its own (the EQ), else blocks of controls: as the device's table in DeviceLayout.cpp has them, or by its groups. */
    static std::unique_ptr<DeviceLayout> forPlugin (te::Plugin&, DeviceFace*);

    DeviceLayout() { setInterceptsMouseClicks (false, true); }
    /** A right-click on something it holds: the card's menu. */
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (auto* card = getParentComponent())
            card->mouseDown (e.getEventRelativeTo (card));
    }

    virtual std::unique_ptr<Knob> makeKnob (te::AutomatableParameter&, const juce::String& label) = 0;
    virtual int widthFor (int height) const = 0;
    /** Places the picture and the controls (in its own coordinates, which are the card's), and shows those that belong. */
    virtual void place (juce::Rectangle<int> area) = 0;
    /** Polled with the controls. */
    virtual void refresh() {}

    std::function<void()> onRearrange;   // it wants placing again, and may want another width

protected:
    /** Every control it has made and the card still has, in order. */
    std::vector<Knob*> made() const;
    Knob* knobFor (const te::AutomatableParameter::Ptr&) const;
    std::unique_ptr<Knob> keep (std::unique_ptr<Knob>);
    /** A fader beside a meter of what the device puts out. */
    static std::unique_ptr<Knob> levelFader (te::AutomatableParameter&, const juce::String& label);

private:
    std::vector<juce::Component::SafePointer<Knob>> knobs;
};
} // namespace wwd
