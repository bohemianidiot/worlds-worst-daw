#include "platform/Platform.h"
#include "../PluginCheck.h"

#import <Cocoa/Cocoa.h>

void pumpMessages (int milliseconds)
{
    const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) milliseconds;
    while (juce::Time::getMillisecondCounter() < end)
    {
        @autoreleasepool
        {
            CFRunLoopRunInMode (kCFRunLoopDefaultMode, 0.001, true);
            if (NSEvent* event = [NSApp nextEventMatchingMask: NSEventMaskAny untilDate: nil inMode: NSDefaultRunLoopMode dequeue: YES])
                [NSApp sendEvent: event];
        }
    }
}
