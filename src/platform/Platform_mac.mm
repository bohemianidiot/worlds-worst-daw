#include "Platform.h"

#import <Cocoa/Cocoa.h>

namespace wwd::platform
{
bool animationsOn()
{
    return ! [[NSWorkspace sharedWorkspace] accessibilityDisplayShouldReduceMotion];
}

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
    auto* w = [(NSView*) window.getNativeHandle() window];
    [w setLevel: NSFloatingWindowLevel];
    [w setHidesOnDeactivate: YES];
}
} // namespace wwd::platform
