#pragma once

#include "NoteToolOptions.h"
#include "Actions.h"
#include "PortalRows.h"

namespace wwd
{
/** A length in any of `units`, dragged or typed. */
PortalRow lengthRow (const juce::String& id, const juce::String& label, const juce::String& tip, TimeValue& value, const std::vector<TimeUnit>& units,
                     std::function<TimeScale()> scale, std::function<void()> changed);

/** The Draw tool's pen in Properties, the same in every window that draws lanes: its shape, and its step's width, which
    shows when the shape has steps or `alsoStep` says so (`alsoFor`: what else it's for). */
std::vector<PortalRow> penRows (const juce::String& id, ToolOptions&, Actions&, ActionScope&, std::function<TimeScale()> scale,
                                const juce::String& alsoFor = {}, std::function<bool()> alsoStep = [] { return false; });

/** The actions that pick the pen's shape (the palette, a key), and the one that goes through them. */
void handlePens (ActionScope&, ToolOptions&, std::function<bool()> enabled);
} // namespace wwd
