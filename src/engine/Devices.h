#pragma once

#include "AudioEngine.h"

namespace wwd
{
/** A track's devices, in chain order: its plugins, without the mixer's own Volume & Pan and Level Meter. */
juce::Array<te::Plugin*> deviceChain (te::AudioTrack&);

/** The knobs a device card shows: every parameter of a stock device, the pinned ones of a hosted plugin. */
juce::Array<te::AutomatableParameter*> shownParameters (te::Plugin&);

/** Bypass and remove, each one undo step. */
void setDeviceOn (te::Plugin&, bool on);
void removeDevice (te::Plugin&);
} // namespace wwd
