#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace wwd::platform
{
/** The few things the OS answers that JUCE doesn't. Each has one implementation per OS (Platform_win.cpp,
    Platform_mac.mm), so nothing else in the app includes an OS header (docs/systems/build.md "Two operating systems"). */

/** The OS's "animation effects" setting: false when the user asked for reduced motion. */
bool animationsOn();

/** The OS's "transparency effects" setting: false when the user asked for solid windows. */
bool transparencyOn();

/** The computer is saving its battery (Windows' energy saver, the Mac's Low Power Mode). */
bool savingBattery();

/** Another app is fullscreen (a game, a presentation), so moving backgrounds needn't run. Always false on macOS,
    which has no such query. */
bool otherAppFullscreen();

/** A picture drawn to the window is read after paint() has returned, straight from its own memory (the Mac's layers draw
    in the background, and JUCE hands them the pixels uncopied). So one that will be changed has to be drawn from a copy. */
bool readsPicturesLater();

/** Makes the window's native title bar dark or light, whatever the OS theme is. */
void setDarkTitleBar (juce::ComponentPeer& peer, bool dark);

/** Keeps a window (a plugin's) above the app's main one when that is clicked, but not above other apps, and minimised
    with it. */
void keepAbove (juce::ComponentPeer& window, juce::ComponentPeer& main);

#if JUCE_MAC
/** For the tests: tells everything listening for a change to an audio device that there was one, as Core Audio would,
    from the thread it's called on (DeviceChanges_mac.mm). */
void pretendDevicesChanged();
#endif
} // namespace wwd::platform
