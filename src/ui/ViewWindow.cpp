#include "ViewWindow.h"
#include "theme/ThemeLookAndFeel.h"

namespace wwd
{
ViewWindow::ViewWindow (Panel& panel, juce::Rectangle<int> screenBounds, juce::KeyListener* shortcuts)
    : ThemedWindow (panel.getTitle(), closeButton)
{
    panel.setDividers ({});   // alone in its window
    setContentNonOwned (&panel, false);
    panel.setVisible (true);
    if (shortcuts != nullptr)
        addKeyListener (shortcuts);   // the menu bar's commands answer from here too
    setResizable (true, false);
    setBounds (screenBounds);
    setVisible (true);
    fitToScreen();
    placing = false;
}

ViewWindow::~ViewWindow()
{
    clearContentComponent();
}

void ViewWindow::closeButtonPressed()
{
    if (onClose != nullptr)
        onClose();
}

void ViewWindow::moved()
{
    ThemedWindow::moved();
    if (! placing && onMoved != nullptr)
        onMoved (getBounds());
}

void ViewWindow::resized()
{
    ThemedWindow::resized();
    if (! placing && onMoved != nullptr)
        onMoved (getBounds());
}
} // namespace wwd
