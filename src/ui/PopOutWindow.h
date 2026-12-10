#pragma once

#include "Panel.h"
#include "theme/ThemedWindow.h"

namespace wwd
{
/** A popped-out panel's window (docs/systems/docking.md "Popping out"): no OS frame, title bar or buttons, just the
    panel on its slice of the background. The panel's header moves it (the docking host does that), its edges and
    corners resize it, and the OS still lists it (Alt+Tab, Mission Control). It shows a panel it doesn't own and hands
    it back when it goes. Its place is the layout's: it reports moves, and the docking host keeps them. */
class PopOutWindow final : public ThemedWindow
{
public:
    PopOutWindow (Panel&, juce::Rectangle<int> screenBounds, std::initializer_list<juce::KeyListener*> keys);
    ~PopOutWindow() override;   // the panel is left without a parent

    /** The OS asked it to close (Alt+F4): dock the panel back. The window is deleted by whoever holds it. */
    std::function<void()> onClose;
    /** Moved or resized by the user: its new screen bounds. */
    std::function<void (juce::Rectangle<int>)> onMoved;

    /** Puts it where the layout says, reporting nothing. */
    void place (juce::Rectangle<int> screenBounds);

    void closeButtonPressed() override;
    void moved() override;
    void resized() override;

private:
    Panel& panel;
    bool placing = true;

    juce::Point<int> minimumContentSize() const override { return panel.minimumSize(); }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PopOutWindow)
};
} // namespace wwd
