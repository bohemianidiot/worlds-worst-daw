#include "Editing.h"
#include "ClipTime.h"
#include "Clips.h"
#include "NoteDrives.h"
#include "NoteLayers.h"
#include "Session.h"
#include "Beat.h"
#include "Bounce.h"
#include "Sampler.h"
#include "Song.h"

namespace wwd
{
namespace
{
int trackIndex (te::Clip& clip)
{
    return te::getAudioTracks (clip.edit).indexOf (dynamic_cast<te::AudioTrack*> (clip.getTrack()));
}
} // namespace

bool fitsTrack (te::Track& track, const juce::ValueTree& clipState)
{
    if (clipState.hasType (te::IDs::AUDIOCLIP))
        return kindOf (track) == TrackKind::audio;
    auto* audioTrack = dynamic_cast<te::AudioTrack*> (&track);
    return clipState.hasType (te::IDs::MIDICLIP) && audioTrack != nullptr && playsMidi (*audioTrack);
}

bool takesClip (te::Track& track, const juce::ValueTree& clipState)
{
    return ! isFrozen (track) && fitsTrack (track, clipState);   // it would play over the clips unfreezing brings back
}

namespace
{
/** Puts a clip at `start` with the length it had at `was`: as many beats if it lasts in beats, else as many seconds. */
void putAt (te::Clip& clip, te::TimePosition start, te::TimeRange was)
{
    clip.setStart (start, false, true);
    if (lastsInBeats (clip))
        keepBeats (clip, clip.edit.tempoSequence.toBeats (was).getLength());
}
} // namespace

std::vector<ClipFrom> clipsFrom (const juce::Array<te::Clip*>& clips)
{
    std::vector<ClipFrom> from;
    for (auto* clip : clips)
        if (! isCell (*clip))
            from.push_back ({ clip, clip->getPosition(), trackIndex (*clip) });
    return from;
}

void moveClips (const std::vector<ClipFrom>& clips, te::TimeDuration delta, int trackOffset)
{
    if (clips.empty())
        return;
    // Not before 0: the earliest clip stops there and the rest keep their spacing.
    for (const auto& c : clips)
        delta = std::max (delta, te::TimePosition() - c.position.getStart());

    const auto tracks = te::getAudioTracks (clips.front().clip->edit);
    for (const auto& c : clips)
    {
        if (c.clip->getTrack() == nullptr)   // deleted while it was dragged
            continue;
        putAt (*c.clip, c.position.getStart() + delta, c.position.time);

        auto* own = tracks[c.track];
        auto* target = tracks[c.track + trackOffset];
        if (target == nullptr || ! takesClip (*target, c.clip->state))
            target = own;
        if (target != nullptr && target != c.clip->getTrack())
            c.clip->moveTo (*target);
    }
}

void moveEnd (te::Clip& clip, te::TimePosition end, te::TimeDuration shortest)
{
    auto sourceLength = std::numeric_limits<double>::max() / 2;
    if (auto* wave = dynamic_cast<te::WaveAudioClip*> (&clip); wave != nullptr && ! loops (clip))   // a loop repeats
        sourceLength = wholeLength (*wave).inSeconds();
    clip.setEnd (te::TimePosition::fromSeconds (trimmedEnd (end.inSeconds(), clip.getPosition(), sourceLength, shortest.inSeconds())), true);
}

namespace
{
te::BeatDuration beatsFrom (te::Clip& clip, te::TimeDuration time)
{
    const auto& tempo = clip.edit.tempoSequence;
    const auto start = clip.getPosition().getStart();
    return time < te::TimeDuration() ? -tempo.toBeats (te::TimeRange (start, -time)).getLength() : tempo.toBeats (te::TimeRange (start, time)).getLength();
}

/** How far earlier (below 0) and later a clip's content can slip. */
juce::Range<double> slipRoom (te::Clip& clip)
{
    constexpr auto free = std::numeric_limits<double>::max() / 4;
    const auto position = clip.getPosition();
    if (loops (clip))
        return { -free, free };
    if (auto* audio = dynamic_cast<te::AudioClipBase*> (&clip))
        return { -std::max (0.0, (wholeLength (*audio) - position.getLength() - position.getOffset()).inSeconds()), position.getOffset().inSeconds() };
    auto* midi = dynamic_cast<te::MidiClip*> (&clip);
    if (midi == nullptr)
        return {};
    auto first = free, last = -free;
    for (auto* note : midi->getSequence().getNotes())
    {
        first = std::min (first, note->getStartBeat().inBeats());
        last = std::max (last, note->getEndBeat().inBeats());
    }
    if (last < first)   // nothing in it to lose
        return { -free, free };
    const auto shown = extentBeats (*midi);
    const auto perBeat = 1.0 / clip.edit.tempoSequence.getBeatsPerSecondAt (position.getStart());
    return { std::min (0.0, shown.getStart() - last) * perBeat, std::max (0.0, shown.getEnd() - first) * perBeat };
}

void slip (te::Clip& clip, te::TimeDuration by)
{
    const auto round = [] (double at, double length) { return length > 0.0 ? at - length * std::floor (at / length) : at; };
    if (auto* midi = dynamic_cast<te::MidiClip*> (&clip))
    {
        auto from = (midi->getOffsetInBeats() - beatsFrom (clip, by)).inBeats();
        if (loops (clip))
            from = round (from, midi->getLoopLengthBeats().inBeats());
        else if (from < 0.0)   // nothing can be written before a clip's first beat: the notes move on instead
            spreadContent (*midi, 1.0, -std::exchange (from, 0.0));
        midi->setOffset (midi->getTimeOfRelativeBeat (te::BeatDuration::fromBeats (from)) - midi->getPosition().getStart());
        return updateNotes (*midi);
    }
    const auto from = (clip.getPosition().getOffset() - by).inSeconds();
    clip.setOffset (te::TimeDuration::fromSeconds (loops (clip) ? round (from, clip.getLoopLength().inSeconds()) : from));
}
} // namespace

te::TimeDuration slipClips (const juce::Array<te::Clip*>& clips, te::TimeDuration by)
{
    auto seconds = by.inSeconds();
    for (auto* clip : clips)
        seconds = slipRoom (*clip).clipValue (seconds);
    if (seconds != 0.0)
        for (auto* clip : clips)
            slip (*clip, te::TimeDuration::fromSeconds (seconds));
    return te::TimeDuration::fromSeconds (seconds);
}

void stretchClip (te::Clip& clip, bool end, te::TimePosition to)
{
    if (auto* audio = dynamic_cast<te::AudioClipBase*> (&clip))
        return stretchSound (*audio, end, to);
    auto* midi = dynamic_cast<te::MidiClip*> (&clip);
    const auto was = clip.getEditTimeRange();
    const te::TimeRange now (end ? was.getStart() : std::min (to, was.getEnd()), end ? std::max (to, was.getStart()) : was.getEnd());
    if (midi == nullptr || was.isEmpty() || now.isEmpty() || now == was)
        return;
    const auto& tempo = clip.edit.tempoSequence;
    const auto k = tempo.toBeats (now).getLength() / tempo.toBeats (was).getLength();
    const auto offset = midi->getOffsetInBeats() * k;
    spreadContent (*midi, k, 0.0);
    if (loops (clip))
        midi->setLoopRangeBeats ({ te::BeatPosition::fromBeats (midi->getLoopStartBeats().inBeats() * k), midi->getLoopLengthBeats() * k });
    clip.setPosition ({ now, tempo.toTime (tempo.toBeats (now.getStart()) + offset) - now.getStart() });
    updateNotes (*midi);
}

juce::Array<te::Clip*> splitClips (const juce::Array<te::Clip*>& clips, te::TimePosition time)
{
    juce::Array<te::Clip*> right;
    for (auto* clip : clips)
        if (! isCell (*clip) && clip->getEditTimeRange().contains (time) && clip->getEditTimeRange().getStart() != time)
            if (auto* track = clip->getClipTrack())
                if (auto* half = track->splitClip (*clip, time))
                    right.add (half);
    return right;
}

void clearRange (const juce::Array<te::Track*>& tracks, te::TimeRange range)
{
    for (auto* track : tracks)
        if (auto* owner = dynamic_cast<te::ClipTrack*> (track))
        {
            juce::ReferenceCountedArray<te::Clip> under;
            for (auto* clip : owner->getClips())
                if (clip->getEditTimeRange().getIntersectionWith (range).getLength().inSeconds() > 0.001)
                    under.add (clip);
            for (auto* clip : under)
                te::deleteRegion (*clip, range);
        }
}

void splitAtRange (const juce::Array<te::Track*>& tracks, te::TimeRange range)
{
    for (const auto time : { range.getStart(), range.getEnd() })
        for (auto* track : tracks)
            if (auto* owner = dynamic_cast<te::ClipTrack*> (track))
            {
                juce::Array<te::Clip*> clips;
                for (auto* clip : owner->getClips())
                    clips.add (clip);
                splitClips (clips, time);
            }
}

void toggleMuted (const juce::Array<te::Clip*>& chosen)
{
    auto clips = chosen;
    clips.removeIf ([] (te::Clip* c) { return ! isCell (*c) && isFrozen (*c->getTrack()); });
    const auto silence = std::any_of (clips.begin(), clips.end(), [] (te::Clip* c) { return ! c->isMuted(); });
    for (auto* clip : clips)
        clip->setMuted (silence);
}

void setFadeIn (te::AudioClipBase& clip, te::TimeDuration length)
{
    if (clip.getFadeIn() <= te::TimeDuration())
        clip.setFadeInType (te::AudioFadeCurve::convex);
    clip.setFadeIn (std::max (te::TimeDuration(), length));
}

void setFadeOut (te::AudioClipBase& clip, te::TimeDuration length)
{
    if (clip.getFadeOut() <= te::TimeDuration())
        clip.setFadeOutType (te::AudioFadeCurve::convex);
    clip.setFadeOut (std::max (te::TimeDuration(), length));
}

te::AudioClipBase* clipBefore (te::AudioClipBase& right)
{
    const auto start = right.getPosition().getStart();
    for (auto* other : right.getClipTrack()->getClips())
    {
        auto* left = dynamic_cast<te::AudioClipBase*> (other);
        if (left == nullptr || left == &right)
            continue;
        const auto end = left->getPosition().getEnd();
        const auto touching = std::abs ((end - start).inSeconds()) < 0.001;
        const auto crossfaded = left->getAutoCrossfade() && right.getAutoCrossfade()
                                && left->getPosition().getStart() < start && end > start && end < right.getPosition().getEnd();
        if (touching || crossfaded)
            return left;
    }
    return nullptr;
}

te::TimePosition joinOf (te::AudioClipBase& left, te::AudioClipBase& right)
{
    const auto rightStart = right.getPosition().getStart();
    return rightStart + (left.getPosition().getEnd() - rightStart) * 0.5;
}

void crossfade (te::AudioClipBase& left, te::AudioClipBase& right, te::TimePosition join, te::TimeDuration length)
{
    // The same half on both sides, so the join stays put: no further than either clip's audio goes (the left clip
    // can't run past its file's end, the right can't start before its file's), and never past each other.
    const auto leftAudioEnd = left.getPosition().getStart() - left.getPosition().getOffset() + wholeLength (left);
    const auto rightAudioStart = right.getPosition().getStart() - right.getPosition().getOffset();
    const auto room = std::min ({ leftAudioEnd - join, join - rightAudioStart,
                                  join - left.getPosition().getStart(), right.getPosition().getEnd() - join })
                      - te::TimeDuration::fromSeconds (0.001);
    const auto half = juce::jlimit (te::TimeDuration(), std::max (te::TimeDuration(), room), length * 0.5);
    left.setEnd (join + half, true);
    right.setStart (join - half, true, false);

    const auto on = half > te::TimeDuration();
    left.setFadeOutType (te::AudioFadeCurve::convex);
    right.setFadeInType (te::AudioFadeCurve::convex);
    left.setAutoCrossfade (on);
    right.setAutoCrossfade (on);
}

} // namespace wwd
