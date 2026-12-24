#pragma once

#include "Portal.h"
#include "engine/AudioEngine.h"

namespace wwd
{
/** A value of several tracks at once, one row each, for any window that shows a track in Properties (ClipRows.h does the
    same for clips): name, colour, input, output and monitor. Input and Monitor show when none of them is a bus; Main has
    only its name, which can't change. Ids are `prefix` and the value ("arrangement.track" + ".name"). */
std::vector<PortalRow> trackRows (const juce::String& prefix, te::Edit&, std::function<juce::Array<te::Track*>()> tracks, std::function<void()> changed);

/** "Drums", or "2 tracks selected". */
juce::String tracksHeading (const juce::Array<te::Track*>&);
} // namespace wwd
