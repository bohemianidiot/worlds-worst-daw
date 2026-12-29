#include "Platform.h"

#import <Cocoa/Cocoa.h>

namespace wwd::platform
{
bool animationsOn()
{
    return ! [[NSWorkspace sharedWorkspace] accessibilityDisplayShouldReduceMotion];
}

bool transparencyOn()
{
    return ! [[NSWorkspace sharedWorkspace] accessibilityDisplayShouldReduceTransparency];
}

bool savingBattery()
{
    if (@available (macOS 12.0, *))
        return [[NSProcessInfo processInfo] isLowPowerModeEnabled];
    return false;
}

bool readsPicturesLater() { return true; }

bool otherAppFullscreen()
{
    return false;
}

void setDarkTitleBar (juce::ComponentPeer& peer, bool dark)
{
    auto* view = (NSView*) peer.getNativeHandle();
    [[view window] setAppearance: [NSAppearance appearanceNamed: dark ? NSAppearanceNameDarkAqua : NSAppearanceNameAqua]];
}

void keepAbove (juce::ComponentPeer& window, juce::ComponentPeer&)
{
    // A palette: above the app's windows, hidden while another app is in front.
    // Raised by JUCE rather than by its level alone, so JUCE knows to raise a dialog above it.
    window.getComponent().setAlwaysOnTop (true);
    [[(NSView*) window.getNativeHandle() window] setHidesOnDeactivate: YES];
}
} // namespace wwd::platform
