#pragma once

#include "Automation.h"
#include "AudioEngine.h"

namespace wwd
{
/** Clip edits on several clips at once (see docs/systems/editing.md, 7.3). Each joins the caller's undo step. They're
    for the timeline: a clip in the Session grid's cells (Session.h) among those given is left alone. */

/** Whether a clip with this state can live on `track`: audio clips on audio tracks, MIDI clips (beat clips too) on MIDI
    and beat tracks. */
bool fitsTrack (te::Track& track, const juce::ValueTree& clipState);
/** The same, for its timeline: a frozen track takes nothing new there (bounce.md). */
bool takesClip (te::Track& track, const juce::ValueTree& clipState);

/** A clip as it was when a drag began. */
struct ClipFrom
{
    te::Clip::Ptr clip;
    te::ClipPosition position;
    int track = 0;   // its index in te::getAudioTracks
};
std::vector<ClipFrom> clipsFrom (const juce::Array<te::Clip*>&);

/** Puts every clip `delta` from where it was and `trackOffset` tracks below its own; a clip whose target track doesn't
    take it stays on its own track. Call overwriteUnder on them when the drag ends. */
void moveClips (const std::vector<ClipFrom>&, te::TimeDuration delta, int trackOffset);

/** Moves a clip's end, at least `shortest` after its start; a sound that doesn't repeat stops at its own end. Call
    overwriteUnder on it when the drag ends. */
void moveEnd (te::Clip&, te::TimePosition, te::TimeDuration shortest);

/** Slip: moves what the clips play `by` later inside their ends, which stay. They go together, as far as all of them can: a
    sound that doesn't repeat stops where it starts or ends, and notes before they'd all be out of the clip. Returns how
    far they went. */
te::TimeDuration slipClips (const juce::Array<te::Clip*>&, te::TimeDuration by);

/** Stretch: moves a clip's end (or its start) to a time with all it plays spread to fit. A sound plays slower or faster at its
    own pitch (stretchSound); notes, their lines and controllers move apart. Call overwriteUnder on it when the drag ends. */
void stretchClip (te::Clip&, bool end, te::TimePosition);

/** Splits each clip that `time` falls inside; returns the right-hand halves. */
juce::Array<te::Clip*> splitClips (const juce::Array<te::Clip*>&, te::TimePosition time);

/** Removes what the tracks play inside a range, cutting clips at its ends. */
void clearRange (const juce::Array<te::Track*>&, te::TimeRange);
/** Splits every clip on the tracks at both ends of a range. */
void splitAtRange (const juce::Array<te::Track*>&, te::TimeRange);

/** Silences the clips, or if all of them are silent, brings them back (tools.md). They keep their place; frozen tracks'
    clips are left alone. Cells too. */
void toggleMuted (const juce::Array<te::Clip*>&);

/** Fades on audio clips (docs/systems/editing.md, 7.4): equal-power curves; zero length removes one. */
void setFadeIn (te::AudioClipBase&, te::TimeDuration);   // a new one is equal-power; a changed one keeps its shape
void setFadeOut (te::AudioClipBase&, te::TimeDuration);

/** The clip on the same track that ends where `right` starts (within 1 ms), or overlaps its start in a crossfade. */
te::AudioClipBase* clipBefore (te::AudioClipBase& right);

/** Where two clips join: where they touch, or the middle of the crossfade they're in. */
te::TimePosition joinOf (te::AudioClipBase& left, te::AudioClipBase& right);

/** A crossfade up to `length` long, centred on `join`: both clips grow into each other by the same amount, as far as
    both their audio goes (and never past each other), and Tracktion fades across the overlap with equal-power curves. Zero length removes
    it, the clips meeting at `join` again. */
void crossfade (te::AudioClipBase& left, te::AudioClipBase& right, te::TimePosition join, te::TimeDuration length);

} // namespace wwd
