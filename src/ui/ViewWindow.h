#pragma once

#include "Panel.h"
#include "theme/ThemedWindow.h"

namespace wwd
{
/** A popped-out panel's window (docs/systems/docking.md "Popping out"). It shows a panel it doesn't own and hands it
    back when it goes. Its place is the layout's: it reports moves, and the docking host keeps them. */
class ViewWindow final : public ThemedWindow
{
public:
    ViewWindow (Panel&, juce::Rectangle<int> screenBounds, juce::KeyListener* shortcuts);
    ~ViewWindow() override;   // the panel is left without a parent

    /** The close button: dock the panel back. Called once; the window is deleted by whoever holds it. */
    std::function<void()> onClose;
    /** Moved or resized by the user: its new screen bounds. */
    std::function<void (juce::Rectangle<int>)> onMoved;

    void closeButtonPressed() override;
    void moved() override;
    void resized() override;

private:
    bool placing = true;   // while it puts itself where the layout says, it reports nothing

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ViewWindow)
};
} // namespace wwd
