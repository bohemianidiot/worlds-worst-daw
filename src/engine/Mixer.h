#pragma once

#include "AudioEngine.h"

namespace wwd
{
class LoudnessMeterPlugin;

/** The Main strip is the master track: its mastering devices, then a Volume & Pan (the Main fader), a Level Meter and
    the loudness meter, the same shape as every track's chain, so its meters read after its fader. (Tracktion's own
    master volume runs after the master plugins and stays at unity, unused.) Run on every song open; it adds what's
    missing. */
void ensureMainChain (te::Edit&);

/** The Main strip's loudness meter (LUFS and RMS). */
LoudnessMeterPlugin* loudnessOf (te::Edit&);

/** The master track: the Main strip. */
te::Track& mainTrack (te::Edit&);

/** A track's fader and pan (its first Volume & Pan) and its meter (its last Level Meter, after the fader). */
te::VolumeAndPanPlugin* faderOf (te::Track&);
te::LevelMeterPlugin* meterOf (te::Track&);

/** What a track's devices add in latency, in seconds: the sum over its plugins, bypassed ones included. Tracktion's
    playback graph delays every other path by as much, so all tracks stay in time (delay compensation, always on). */
double trackLatency (te::Track&);

/** What delay compensation adds to playback: the largest track latency, plus Main's own devices. */
double compensatedLatency (te::Edit&);

/** Keeps the buses a soloed track sends to audible (and where those buses lead), by solo-isolating them; every other
    bus loses its isolate. Tracktion's solo already keeps a soloed track's output path audible, but not its sends.
    Called on solo clicks and the main window's timer (sends and outputs change too); writes only what changed.
    Known limit: Tracktion's isolate also makes audible every track whose output reaches an isolated bus, directly or
    through other buses (e.g. a reverb return that outputs into a group bus lets that group's other tracks through). */
void updateSoloedBuses (te::Edit&);

/** Flips a track's solo and updates the buses kept audible by it. */
void toggleSolo (te::Track&);

/** "Main" for the master track, else the track's name. */
juce::String displayName (te::Track&);

/** Renames a track as one undo step. (Mute and solo aren't undoable: Tracktion keeps them out of the song's undo.) */
void rename (te::Track&, const juce::String&);

//==============================================================================
// Buses, outputs and sends (4.4). Each change below is one undo step; the caller doesn't start one, except for
// addBus, which (like addAudioTrack) joins the caller's.

/** A bus is an audio track marked bus="1": no input or clips, and an Aux Return first in its chain that receives the
    sends to it. A new one is named "Bus N" with the lowest N no bus uses. */
bool isBus (te::Track&);
te::AudioTrack* addBus (te::Edit&);

/** Deletes a track, in one undo step with what it leaves behind: devices keyed from it lose their sidechain, and for
    a bus, the tracks that went to it go to Main and the sends to it are removed. Nothing is left pointing at a track
    that's gone. */
void deleteTrack (te::Track&);

/** True if `from` reaches `to` through its output, its sends or a sidechain it feeds, directly or through others. */
bool feeds (te::Track& from, te::Track& to);

/** The buses `source` may output or send to: every bus except itself and those that already feed it (no loops). */
juce::Array<te::AudioTrack*> busesFor (te::Track& source);

/** Where a track's output goes: a bus, or nullptr for Main. */
te::AudioTrack* outputOf (te::AudioTrack&);
void setOutput (te::AudioTrack&, te::AudioTrack* bus);

/** A track's sends, in chain order, and the bus each one feeds. */
juce::Array<te::AuxSendPlugin*> sendsOf (te::Track&);
te::AudioTrack* busOf (te::AuxSendPlugin&);

/** Adds a post-fader send at 0 dB (DRAFT). Pre-fader sends sit just before the fader, post-fader ones just before the
    meter, each new one after those already there. */
te::AuxSendPlugin* addSend (te::Track& source, te::AudioTrack& bus);
bool isPreFader (te::AuxSendPlugin&);
void setPreFader (te::AuxSendPlugin&, bool);

//==============================================================================
/** Sidechain (4.5): the track feeding a device's sidechain input, or nullptr. */
te::Track* sidechainOf (te::Plugin&);

/** Keys a device from `source` (nullptr: none), one undo step. The first time, its inputs 3 and 4 are wired to the
    source's left and right. */
void setSidechain (te::Plugin&, te::Track* source);

/** The tracks and buses a device may be keyed from: any but its own track and those its track already feeds. */
juce::Array<te::AudioTrack*> sidechainSources (te::Plugin&);

//==============================================================================
/** A track's colour, as an index into the theme's track.palette (so it follows the theme). Each track gets one when
    the song opens or the track is added: its position in the track list. */
int colourIndex (te::Track&);
void setColourIndex (te::Track&, int);
void ensureTrackColours (te::Edit&);
} // namespace wwd
