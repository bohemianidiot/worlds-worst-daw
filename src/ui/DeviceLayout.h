#pragma once

#include "DeviceFace.h"
#include "Knob.h"

namespace wwd
{
/** Where a card's picture and its controls go, for the height there is (device-kit.md "Layout: the room it has"). */
struct CardPlan
{
    int width = 0;   // what the card's inside needs
    int rows = 1;    // of controls
    juce::Rectangle<int> picture;
    juce::Rectangle<int> controls;
};

/** The tallest a picture goes over its controls: three fifths of its width (DRAFT). */
inline int tallestPicture (int width) { return width * 3 / 5; }

/** Low: the picture beside the controls. Tall: on top of them, in sensible proportions. `pictureWidth` 0: no picture.
    `controlsWidth`: how wide the controls are in that many rows, `row` high under a line of titles. */
CardPlan planCard (int height, int pictureWidth, int gap, int titles, int row, const std::function<int (int rows)>& controlsWidth);

/** A device that arranges its own card: which form each control takes, and where it goes. It sits behind the picture
    and the controls, which stay the card's, and holds what it needs besides them. Every control must be in reach in one
    click. Message thread only. */
class DeviceLayout : public juce::Component
{
public:
    /** The layout of a stock device that has one, else nullptr. */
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
    virtual void place (juce::Rectangle<int> area, const std::vector<std::unique_ptr<Knob>>&) = 0;
    /** Polled with the controls. */
    virtual void refresh() {}

    std::function<void()> onRearrange;   // it wants placing again
};
} // namespace wwd
