#include "Editing.h"
#include "Beat.h"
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

bool takesClip (te::Track& track, const juce::ValueTree& clipState, te::EditItemID fromTrack)
{
    if (clipState.hasType (te::IDs::AUDIOCLIP))
        return kindOf (track) == TrackKind::audio;
    if (! clipState.hasType (te::IDs::MIDICLIP))
        return false;
    if (clipState.hasProperty ("pattern"))   // a pattern clip (beat.md)
        return track.itemID == fromTrack;
    return kindOf (track) == TrackKind::midi;
}

std::vector<ClipFrom> clipsFrom (const juce::Array<te::Clip*>& clips)
{
    std::vector<ClipFrom> from;
    for (auto* clip : clips)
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
        c.clip->setStart (c.position.getStart() + delta, false, true);

        auto* own = tracks[c.track];
        auto* target = tracks[c.track + trackOffset];
        if (target == nullptr || ! takesClip (*target, c.clip->state, own != nullptr ? own->itemID : te::EditItemID()))
            target = own;
        if (target != nullptr && target != c.clip->getTrack())
            c.clip->moveTo (*target);
    }
}

juce::Array<te::Clip*> splitClips (const juce::Array<te::Clip*>& clips, te::TimePosition time)
{
    juce::Array<te::Clip*> right;
    for (auto* clip : clips)
        if (clip->getEditTimeRange().contains (time) && clip->getEditTimeRange().getStart() != time)
            if (auto* track = clip->getClipTrack())
                if (auto* half = track->splitClip (*clip, time))
                    right.add (half);
    return right;
}

juce::Array<te::Clip*> duplicateClips (const juce::Array<te::Clip*>& clips)
{
    juce::Array<te::Clip*> copies;
    if (clips.isEmpty())
        return copies;

    auto start = clips[0]->getPosition().getStart(), end = clips[0]->getPosition().getEnd();
    for (auto* clip : clips)
    {
        start = std::min (start, clip->getPosition().getStart());
        end = std::max (end, clip->getPosition().getEnd());
    }

    for (auto* clip : clips)
    {
        if (auto copy = te::duplicateClip (*clip))
        {
            copy->setStart (clip->getPosition().getStart() + (end - start), false, true);
            copies.add (copy.get());
        }
    }
    for (auto* copy : copies)
        overwriteUnder (*copy);
    return copies;
}

void setFadeIn (te::AudioClipBase& clip, te::TimeDuration length)
{
    clip.setFadeInType (te::AudioFadeCurve::convex);
    clip.setFadeIn (std::max (te::TimeDuration(), length));
}

void setFadeOut (te::AudioClipBase& clip, te::TimeDuration length)
{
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
    const auto leftAudioEnd = left.getPosition().getStart() - left.getPosition().getOffset() + left.getSourceLength();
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

void ClipClipboard::copy (const juce::Array<te::Clip*>& clips)
{
    entries.clear();
    if (clips.isEmpty())
        return;

    auto start = clips[0]->getPosition().getStart();
    auto topTrack = trackIndex (*clips[0]);
    for (auto* clip : clips)
    {
        start = std::min (start, clip->getPosition().getStart());
        topTrack = std::min (topTrack, trackIndex (*clip));
    }

    for (auto* clip : clips)
    {
        Entry entry;
        entry.state = clip->state.createCopy();
        entry.trackOffset = trackIndex (*clip) - topTrack;
        entry.startOffset = clip->getPosition().getStart() - start;
        entry.fromTrack = clip->getTrack()->itemID;
        if (auto* audio = dynamic_cast<te::AudioClipBase*> (clip))
            entry.audio = audio->getSourceFileReference().getFile();
        entries.push_back (entry);
    }
}

juce::Array<te::Clip*> ClipClipboard::paste (te::Edit& edit, te::Track& firstTrack, te::TimePosition time) const
{
    juce::Array<te::Clip*> pasted;
    const auto tracks = te::getAudioTracks (edit);
    const auto top = tracks.indexOf (dynamic_cast<te::AudioTrack*> (&firstTrack));
    if (top < 0)
        return pasted;

    for (const auto& entry : entries)
    {
        auto* track = tracks[top + entry.trackOffset];
        if (track == nullptr || ! takesClip (*track, entry.state, entry.fromTrack))
            continue;

        juce::String assetPath;
        if (entry.audio != juce::File())
        {
            const auto imported = importSample (edit, entry.audio);   // reuses the copy when it's this song's own
            if (imported.error.isNotEmpty())
                continue;
            assetPath = imported.path;
        }

        auto state = entry.state.createCopy();
        te::EditItemID::remapIDs (state, nullptr, edit);
        if (auto* clip = te::insertClipWithState (*track, state))
        {
            if (assetPath.isNotEmpty())
                if (auto* audio = dynamic_cast<te::AudioClipBase*> (clip))
                    audio->getSourceFileReference().setToDirectFileReference (songFolder (edit).getChildFile (assetPath), true);
            clip->setStart (time + entry.startOffset, false, true);
            pasted.add (clip);
        }
    }

    for (auto* clip : pasted)
        overwriteUnder (*clip);
    return pasted;
}
} // namespace wwd
