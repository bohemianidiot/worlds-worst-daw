#pragma once

#include "RenderCaches.h"

namespace wwd
{
/** A top-level window with a native title bar that follows the theme: its background (painted from the window's
    Backdrop), and a dark or light title bar (`window.titleBar`), reapplied whenever the OS recreates the
    native window. */
class ThemedWindow : public juce::DocumentWindow
{
public:
    ThemedWindow (const juce::String& title, int requiredButtons);

    /** Sets the resize limits from minimumContentSize() and moves and shrinks the window to fit its display's
        work area (unless it's maximised or minimised). Called after a theme or UI-scale change, when sizes in logical px change. A display too small
        for the minimum wins over the minimum. */
    void fitToScreen();

    void lookAndFeelChanged() override;
    void parentHierarchyChanged() override;   // also called when the native window is (re)created
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void moved() override;
    void resized() override;

    /** When the paint going on now began (high-resolution ticks), 0 if none was timed: for View → Show frame time. */
    juce::int64 paintStarted = 0;

protected:
    /** This window's area is the background field every window paints its slice of (the main window). */
    void makeBackgroundField() { backdrop.makeField(); }

    /** The smallest size of the area inside the window. None by default. */
    virtual juce::Point<int> minimumContentSize() const { return {}; }

private:
    void applyTitleBar();

    Backdrop backdrop { *this };
};
} // namespace wwd
