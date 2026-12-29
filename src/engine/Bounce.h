#pragma once

#include "Export.h"

namespace wwd
{
/** Bounce in place and freeze (docs/systems/bounce.md): a track's clips through its devices, before its fader and sends,
    written to a file in the song's assets. */

/** Not groups or buses (what they'd write is a stem), and only with something to play. */
bool canBounce (te::Track&);
bool isFrozen (te::Track&);

/** A free WAV in the song's assets for a render, not one of `taken`; adds itself to them. */
juce::File newAssetFile (te::Edit&, const juce::String& name, juce::Array<juce::File>& taken);

/** Renders ready for an Exporter. While one exists the tracks' faders and sends are out of the way and they're unmuted;
    delete it when the exporter has finished, and everything is as it was. */
class TrackRender
{
public:
    /** `part`: only that stretch (a time range); none: from each track's first clip to its last, and its tail.
        `withModulation`: a fader whose level or pan something modulates is written into the file, automation too;
        placeBounce() then sets the new track's to 0 dB and centre. A frozen track keeps its own fader, so not for that. */
    TrackRender (te::Edit&, const juce::Array<te::Track*>&, std::optional<te::TimeRange> part, double sampleRate, bool withModulation = false);
    ~TrackRender();

    std::vector<te::Renderer::Parameters> renders;   // one per track
    juce::Array<te::AudioTrack*> tracks;

private:
    te::Edit& edit;
    juce::ReferenceCountedArray<te::Plugin> silenced;
};

/** The rendered file as a clip on a new audio track under the track, at its level and pan (their automation too), playing where it did.
    The track itself is muted, or with only a part bounced, emptied there. Joins the caller's undo step. Returns the new track. */
te::AudioTrack* placeBounce (te::AudioTrack& from, const juce::File&, te::TimePosition start, std::optional<te::TimeRange> part);

/** The rendered file in place of the track's clips, and its devices off, so they cost nothing. unfreeze() brings both
    back as they were; anything added to the track meanwhile stays. Each joins the caller's undo step. */
void freeze (te::AudioTrack&, const juce::File&, te::TimePosition start);
void unfreeze (te::AudioTrack&);
/** The clips a frozen track had, as states: they follow the song (Timeline.cpp) until it's unfrozen. */
std::vector<juce::ValueTree> clipsUnderFreeze (te::Track&);
} // namespace wwd
