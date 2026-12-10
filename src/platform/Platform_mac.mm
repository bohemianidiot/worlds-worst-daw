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
} // namespace wwd::platform
