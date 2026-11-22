#include "ThemedWindow.h"
#include "ThemeLookAndFeel.h"

#include <dwmapi.h>

namespace wwd
{
ThemedWindow::ThemedWindow (const juce::String& title, int requiredButtons)
    : DocumentWindow (title, juce::Colours::transparentBlack, requiredButtons)
{
    setUsingNativeTitleBar (true);
    lookAndFeelChanged();
}

void ThemedWindow::lookAndFeelChanged()
{
    DocumentWindow::lookAndFeelChanged();
    setBackgroundColour (ThemeLookAndFeel::theme (*this).roles.surfaceWindow);
    applyTitleBar();
}

void ThemedWindow::parentHierarchyChanged()
{
    DocumentWindow::parentHierarchyChanged();
    applyTitleBar();
}

void ThemedWindow::applyTitleBar()
{
    auto* peer = getPeer();
    if (peer == nullptr)
        return;

    // Windows 10 20H1+ and 11. Older builds reject the attribute and keep the light title bar.
    const BOOL dark = ThemeLookAndFeel::theme (*this).titleBar == TitleBar::dark;
    DwmSetWindowAttribute ((HWND) peer->getNativeHandle(), DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof (dark));
}
} // namespace wwd
