#pragma once

#include "Export.h"

namespace wwd
{
/** Join (docs/systems/tools.md): a track's clips made into one, with the gaps between them. */
struct ClipJoin
{
    te::AudioTrack::Ptr track;
    te::TimeRange range;
    juce::ReferenceCountedArray<te::Clip> clips;   // the ones it takes; others keep playing beside it
    bool isTime = false;                           // a selected stretch: clips are cut at its ends
    bool isAudio() const;
    /** Whether its sounds can be read: with one missing, joining would write silence over it. */
    bool hasItsFiles() const;
};

/** What joining the clips would make: one on each track with two or more of them, from the first's start to the last's
    end, with whatever lies between. With a `time`: everything on its tracks inside it, exactly that long, even one clip
    or part of one. Left out: frozen tracks, and audio that's all muted (there's nothing to write). */
std::vector<ClipJoin> joinsOf (const juce::Array<te::Clip*>&);
std::vector<ClipJoin> joinsOf (const juce::Array<te::Track*>&, te::TimeRange time);

/** One MIDI clip that plays what they did: repeats, grooves and adjustments written into its notes and lanes, muted
    clips' notes muted, chance still rolled each time. Joins the caller's undo step. */
te::MidiClip* joinMidi (const ClipJoin&);

/** Audio's renders, ready for an Exporter: gain, fades, warping and gaps, before the track's devices, at the highest
    rate among the files. While it exists the tracks aren't muted; delete it when the exporter has finished. */
class JoinRender
{
public:
    explicit JoinRender (std::vector<ClipJoin>);
    ~JoinRender();

    /** The files in place of the clips. Joins the caller's undo step. */
    juce::Array<te::Clip*> place();

    std::vector<te::Renderer::Parameters> renders;   // one a join

private:
    std::vector<ClipJoin> joins;
};
} // namespace wwd
