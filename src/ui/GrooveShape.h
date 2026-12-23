#pragma once

#include "engine/Groove.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace wwd
{
/** Shape groove (midi-tools.md "Groove"): a card with the clip's groove as bars, a bar per step: how early or late it
    plays, and how loud or soft. A Swing slider sets the timing at once. A built-in template isn't changed: the first
    move gives the clip its own copy, which sounds the same. Every clip on the groove follows. */
void showGrooveShape (std::function<te::MidiClip*()> clipOf, juce::Rectangle<int> screenArea);
} // namespace wwd
