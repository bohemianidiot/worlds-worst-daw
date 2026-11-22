#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace wwd
{
/** A top-level window with a native title bar that follows the theme: its background, and a dark or light
    Windows title bar (`window.titleBar`), reapplied whenever Windows recreates the native window. */
class ThemedWindow : public juce::DocumentWindow
{
public:
    ThemedWindow (const juce::String& title, int requiredButtons);

    void lookAndFeelChanged() override;
    void parentHierarchyChanged() override;   // also called when the native window is (re)created

private:
    void applyTitleBar();
};
} // namespace wwd
