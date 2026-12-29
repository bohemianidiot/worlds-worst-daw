#pragma once

#include "Beat.h"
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

//==============================================================================
/** A clip on its way into a Sampler (beat.md "Clips on rows"): an audio clip as it is, or a MIDI clip with the sound it
    makes already written to `written`. */
struct ClipSound { te::Clip::Ptr clip; juce::File written; };
/** Finds the clips' sounds, then hands them on in the caller's undo step, or in one of its own if they had to be written first. */
using ClipSoundsOf = std::function<void (const juce::Array<te::Clip*>&, std::function<void (const std::vector<ClipSound>&)>)>;

/** Why a clip has no sound to give a Sampler, in plain words, or empty. */
juce::String whyNoSound (te::Clip&);

/** The clip's sound in a Sampler: the part it plays once through, at its level and pitch. Returns a problem or empty.
    Joins the caller's undo step. */
juce::String loadClip (SamplerPlugin&, const ClipSound&);
/** Clips dropped on a beat track, on rows as dropSamples puts files. */
juce::String dropClips (te::Track&, const std::vector<ClipSound>&, SamplerPlugin* onto);
} // namespace wwd
