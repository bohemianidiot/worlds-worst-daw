#include "PopOutWindow.h"

namespace wwd
{
PopOutWindow::PopOutWindow (Panel& p, juce::Rectangle<int> screenBounds, std::initializer_list<juce::KeyListener*> keys)
    : ThemedWindow (p.getTitle(), 0), panel (p)
{
    setUsingNativeTitleBar (false);
    setTitleBarHeight (0);
    setResizable (true, false);   // a border for the edges and corners, no corner grip
    panel.setDividers ({});       // alone in its window
    panel.setFloating (false);
    setContentNonOwned (&panel, false);
    panel.setVisible (true);
    for (auto* key : keys)
        if (key != nullptr)   // the app's shortcuts are given after a saved layout's windows open
            addKeyListener (key);   // the menu bar's commands and Esc answer from here too
    place (screenBounds);
    setVisible (true);
    fitToScreen();
    placing = false;
}

PopOutWindow::~PopOutWindow()
{
    clearContentComponent();
}

void PopOutWindow::place (juce::Rectangle<int> screenBounds)
{
    const juce::ScopedValueSetter<bool> quiet (placing, true);
    setBounds (screenBounds);
}

void PopOutWindow::closeButtonPressed()
{
    if (onClose != nullptr)
        onClose();
}

void PopOutWindow::moved()
{
    ThemedWindow::moved();
    if (! placing && onMoved != nullptr)
        onMoved (getBounds());
}

void PopOutWindow::resized()
{
    ThemedWindow::resized();
    if (! placing && onMoved != nullptr)
        onMoved (getBounds());
}
} // namespace wwd
