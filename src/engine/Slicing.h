#pragma once

#include "ClipTime.h"

namespace wwd
{
/** Where a loop is cut: at its hits, its warp markers, or every so many beats. */
enum class SliceBy { hits, markers, quarters, eighths, sixteenths };

/** Where to cut a clip's sound: every `beats` of the song, over what the clip plays, as moments of the sound in seconds. */
std::vector<double> cutsEvery (te::AudioClipBase&, double beats);

/** Makes a beat track of an audio clip (docs/systems/beat.md "Slicing a loop"): cut at `cuts` (moments of its sound, in
    seconds: its hits, or cutsEvery), each piece on a row of its own, and a clip over the same time whose notes play them
    as the clip did. The clip itself is muted. More pieces than a beat track has rows: the shortest join the one before. Not
    for Session cells. Joins the caller's undo step. nullptr, and why in `problem`, if the sound can't be loaded in a row. */
te::AudioTrack* sliceToBeat (te::WaveAudioClip&, const std::vector<double>& cuts, juce::String& problem);
} // namespace wwd
