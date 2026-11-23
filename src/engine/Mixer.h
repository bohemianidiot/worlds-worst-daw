#pragma once

#include "AudioEngine.h"

namespace wwd
{
/** The Main strip is the master track: its mastering devices, then a Volume & Pan (the Main fader) and a Level Meter,
    the same shape as every track's chain, so its meter reads after its fader. (Tracktion's own master volume runs
    after the master plugins and stays at unity, unused.) Run on every song open; it adds what's missing. */
void ensureMainChain (te::Edit&);

/** The master track: the Main strip. */
te::Track& mainTrack (te::Edit&);

/** A track's fader and pan (its first Volume & Pan) and its meter (its last Level Meter, after the fader). */
te::VolumeAndPanPlugin* faderOf (te::Track&);
te::LevelMeterPlugin* meterOf (te::Track&);

/** "Main" for the master track, else the track's name. */
juce::String displayName (te::Track&);

/** Renames a track as one undo step. (Mute and solo aren't undoable: Tracktion keeps them out of the song's undo.) */
void rename (te::Track&, const juce::String&);
} // namespace wwd
