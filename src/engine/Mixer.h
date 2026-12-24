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

//==============================================================================
// Mute and solo (docs/systems/mixer.md, "Solo"). The user's mute and solo are our track properties `muted` and
// `soloed`; who is heard is worked out here, not by Tracktion's solo (which never sets a flag of its own). Tracktion's
// mute is written as the result: a track is silenced when the user muted it, or when something is soloed and it isn't
// heard. Mute and solo aren't undoable, as in every DAW.

bool isMuted (te::Track&);
bool isSoloed (te::Track&);
/** Solo-safe: soloing other tracks never silences this one (a reverb return, a click). */
bool isSoloSafe (te::Track&);
void setSoloSafe (te::Track&, bool);
void toggleMute (te::Track&);
/** For a change that mutes a track along with something undoable (a bounce): undo unmutes it too. */
void setMuted (te::Track&, bool, juce::UndoManager*);
void toggleSolo (te::Track&);

/** The tracks solo lets through, or every track when nothing is soloed: each soloed track; everything downstream of
    one (its output, its sends, and on through buses); and everything that outputs into a soloed bus, directly or
    through other buses (a bus's own tracks). A track that only sends to a soloed bus isn't heard: its dry signal would
    come too (as in Pro Tools). Mute isn't counted here. */
juce::Array<te::Track*> heardBySolo (te::Edit&);

/** Writes Tracktion's mute from the user's mute and heardBySolo(); writes only what changed. The Song runs it on every
    change to the song (AudibilityWatcher); mute and solo clicks run it at once. */
void updateAudibility (te::Edit&);

/** Songs from before 9.0 kept the user's mute and solo in Tracktion's own flags: they move to ours, once (the song is
    marked). */
void adoptMuteAndSolo (te::Edit&);

/** Keeps a song's audibility current: on any change to the song (routing, tracks, mute, solo), once per message loop
    pass. */
class AudibilityWatcher final : private juce::ValueTree::Listener,
                                private juce::AsyncUpdater
{
public:
    explicit AudibilityWatcher (te::Edit&);
    ~AudibilityWatcher() override;

private:
    te::Edit& edit;
    void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override;
    void valueTreeChildAdded (juce::ValueTree&, juce::ValueTree&) override          { triggerAsyncUpdate(); }
    void valueTreeChildRemoved (juce::ValueTree&, juce::ValueTree&, int) override   { triggerAsyncUpdate(); }
    void handleAsyncUpdate() override                                               { updateAudibility (edit); }
};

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
/** The same, joining the caller's undo step. Every output change goes through this: Tracktion saves an output as a track
    number, which goes stale when tracks move, so the track's id is kept beside it. */
void routeTo (te::AudioTrack&, te::AudioTrack* bus);
/** Points outputs back at the tracks their ids name, after an undo or redo brought back an old number. Not undoable. */
void restoreOutputs (te::Edit&);
/** Tracktion saves an output as the bus's number among the tracks: writes the numbers of now, outside undo, for a save. */
void numberOutputs (te::Edit&);
/** Songs from before the ids: takes them from where the outputs go. Run on every song open. */
void adoptOutputs (te::Edit&);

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
/** Whether the user picked it. A picked colour is drawn in every theme; one nobody picked only where the theme colours
    tracks (Graphite colours them by kind). */
bool hasPickedColour (te::Track&);
/** One track's colour, picked or not, for another made from it. Joins the caller's undo step. */
void copyColour (te::Track& to, te::Track& from);
void ensureTrackColours (te::Edit&);
} // namespace wwd
