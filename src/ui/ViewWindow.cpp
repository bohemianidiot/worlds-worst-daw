#include "ViewWindow.h"
#include "theme/ThemeLookAndFeel.h"

namespace wwd
{
ViewWindow::ViewWindow (const juce::String& title, const juce::String& k, Panel& panel, AppPropertyStorage& s,
                        juce::KeyListener* shortcuts)
    : ThemedWindow (title, closeButton), key (k), storage (s)
{
    panel.setDividers ({});   // alone in its window
    setContentNonOwned (&panel, false);
    panel.setVisible (true);
    if (shortcuts != nullptr)
        addKeyListener (shortcuts);   // the menu bar's commands answer from here too
    setResizable (true, false);

    const auto& t = ThemeLookAndFeel::theme (*this);
    if (const auto state = storage.getWindowState (key); state.isEmpty() || ! restoreWindowStateFromString (state))
        centreWithSize (t.size.windowMinWidth, t.size.windowMinHeight);   // DRAFT default size
    setVisible (true);
    fitToScreen();
}

ViewWindow::~ViewWindow()
{
    storage.setWindowState (key, getWindowStateAsString());
    clearContentComponent();
}

void ViewWindow::closeButtonPressed()
{
    if (onClose != nullptr)
        onClose();
}
} // namespace wwd
