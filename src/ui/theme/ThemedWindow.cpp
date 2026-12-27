#include "ThemedWindow.h"
#include "ThemeLookAndFeel.h"
#include "KeepingUp.h"
#include "platform/Platform.h"

namespace wwd
{
ThemedWindow::ThemedWindow (const juce::String& title, int requiredButtons)
    : DocumentWindow (title, juce::Colours::transparentBlack, requiredButtons)
{
    setUsingNativeTitleBar (true);
    lookAndFeelChanged();
}

void ThemedWindow::fitToScreen()
{
    auto* peer = getPeer();
    const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds());
    if (peer == nullptr || display == nullptr)
        return;

    // JUCE applies limits to the whole native window, so add the title bar and borders.
    const auto frame = peer->getFrameSize();
    const auto area = display->userArea;
    const auto minimum = minimumContentSize();
    setResizeLimits (std::min (minimum.x + frame.getLeftAndRight(), area.getWidth()),
                     std::min (minimum.y + frame.getTopAndBottom(), area.getHeight()),
                     std::numeric_limits<int>::max(), std::numeric_limits<int>::max());

    // A maximised window's frame hangs past the work area by design: moving it would un-maximise it.
    const auto outer = frame.addedTo (getBounds());
    if (! isFullScreen() && ! isMinimised() && ! area.contains (outer))
        setBounds (frame.subtractedFrom (outer.constrainedWithin (area)));
}

void ThemedWindow::lookAndFeelChanged()
{
    DocumentWindow::lookAndFeelChanged();
    // The backdrop paints the background; its base is what Windows shows before the first paint. Always opaque: a
    // see-through colour makes JUCE rebuild this native window as a slow layered one (Orbit's window role is clear).
    setBackgroundColour (ThemeLookAndFeel::theme (*this).background.base.withAlpha (1.0f));
    backdrop.setBackground (ThemeLookAndFeel::theme (*this).background, ThemeLookAndFeel::theme (*this).post);
    applyTitleBar();
    fitToScreen();
}

void ThemedWindow::paint (juce::Graphics& g)
{
    paintStarted = juce::Time::getHighResolutionTicks();
    backdrop.paint (g);
}

void ThemedWindow::paintOverChildren (juce::Graphics&)
{
    // JUCE skips paint(), but not this, when something opaque (a list) covers all there is to draw: then nothing was timed.
    if (const auto started = std::exchange (paintStarted, 0); started != 0)
        frameTimes::add (juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - started) * 1000.0);
}

void ThemedWindow::moved()
{
    DocumentWindow::moved();
    backdrop.moved();
}

void ThemedWindow::resized()
{
    DocumentWindow::resized();
    backdrop.moved();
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

    platform::setDarkTitleBar (*peer, ThemeLookAndFeel::theme (*this).titleBar == TitleBar::dark);
}
} // namespace wwd
