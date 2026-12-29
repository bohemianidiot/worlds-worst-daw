#pragma once

#include "theme/Elements.h"
#include "theme/Register.h"

namespace wwd
{
/** A part of the app under the mouse, as the Look panel edits it (graphics.md "Clicking a part"). */
struct StyleTarget
{
    const look::Thing* thing = nullptr;   // the most specific one there; nullptr: nothing a theme styles
    juce::String panel;                   // the panel it was found in, as `in` names it
    juce::Rectangle<int> area;            // where it is in the component that was asked
};

namespace styleMenu
{
    /** What a registered element is in the language ("mixer/strip": the mixer's strips). */
    const look::Thing* thingOf (const ElementInfo&);

    /** What's under `where` in `clicked`. Nothing in the Look panel, which has no style of its own. */
    StyleTarget targetAt (juce::Component& clicked, juce::Point<int> where);

    /** Shows a right-click menu with one Style item added, for the most specific thing under the mouse (the Look panel
        has the wider ones). */
    void show (juce::PopupMenu);

    /** Where a Style item goes. */
    inline std::function<void (const StyleTarget&)> open;

    /** From now on, a right-click on anything that opens no menu of its own opens the Style item alone (outside text
        fields and plugin windows). Call once, after `open` is set. */
    void installFallback();

    /** Until the next click, what's under the mouse lights up, in every window; the click goes to `onPicked` and does
        nothing else. A click where nothing is styled, and stopPicking(), give it a target without a thing. */
    void pick (std::function<void (const StyleTarget&)> onPicked);
    /** Whether it was on. */
    bool stopPicking();
} // namespace styleMenu
} // namespace wwd
