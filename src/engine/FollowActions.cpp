#include "FollowActions.h"
#include "Clips.h"

namespace wwd
{
namespace
{
const juce::Identifier actionID ("wwdFollow"), afterID ("wwdFollowAfter"), chanceID ("wwdFollowChance");   // our properties on a clip
constexpr double ahead = 0.5;   // seconds: how long the message thread may be held up before one is missed

double beatsFor (te::Clip& clip, te::BeatPosition now)
{
    const auto& after = followAfters[followAfter (clip)];
    if (after.rounds > 0)
        return after.rounds * (loops (clip) ? clip.getLoopLengthBeats() : clip.getLengthInBeats()).inBeats();
    const auto& tempo = clip.edit.tempoSequence;
    return after.bars * (double) tempo.getTimeSigAt (tempo.toTime (now)).numerator.get();
}
} // namespace

FollowAction followAction (te::Clip& clip) { return (FollowAction) juce::jlimit (0, (int) std::size (followNames) - 1, (int) clip.state[actionID]); }
void setFollowAction (te::Clip& clip, FollowAction action) { clip.state.setProperty (actionID, (int) action, &clip.edit.getUndoManager()); }

int followAfter (te::Clip& clip)
{
    const auto name = clip.state[afterID].toString();
    for (int i = 0; i < (int) std::size (followAfters); ++i)
        if (name == followAfters[i].name)
            return i;
    return 0;
}
void setFollowAfter (te::Clip& clip, int i) { clip.state.setProperty (afterID, followAfters[i].name, &clip.edit.getUndoManager()); }

int followChance (te::Clip& clip) { return juce::jlimit (1, 100, (int) clip.state.getProperty (chanceID, 100)); }
void setFollowChance (te::Clip& clip, int percent) { clip.state.setProperty (chanceID, juce::jlimit (1, 100, percent), &clip.edit.getUndoManager()); }

juce::String describeFollow (te::Clip& clip)
{
    const auto chance = followChance (clip);
    const juce::String length (followAfters[followAfter (clip)].name);
    return juce::String (followNames[(int) followAction (clip)]) + (followAfter (clip) == 0 ? " once it has played through" : " after " + length)
           + (chance < 100 ? ", " + juce::String (chance) + "% of the time" : juce::String());
}

//==============================================================================
CellFollower::CellFollower (te::Edit& e) : edit (e) { startTimerHz (30); }

void CellFollower::look()
{
    auto& transport = edit.getTransport();
    auto* context = transport.getCurrentPlaybackContext();
    const auto sync = context != nullptr && transport.isPlaying() ? context->getSyncPoint() : std::nullopt;
    if (! sync)
        return;
    const auto now = sync->monotonicBeat.v.inBeats();
    const auto beatsAhead = ahead * edit.tempoSequence.getBeatsPerSecondAt (sync->time);
    for (auto* track : te::getAudioTracks (edit))
    {
        te::Clip* playing = nullptr;
        bool pressed = false;   // something is waiting already: what you press comes first
        for (auto* slot : track->getClipSlotList().getClipSlots())
            if (auto* clip = slot->getClip())
            {
                const auto handle = clip->getLaunchHandle();
                pressed = pressed || handle->getQueuedStatus().has_value();
                if (handle->getPlayingStatus() == te::LaunchHandle::PlayState::playing)
                    playing = clip;
            }
        if (playing == nullptr || pressed || followAction (*playing) == FollowAction::none)
            continue;
        const auto played = playing->getLaunchHandle()->getPlayedMonotonicRange();
        const auto length = beatsFor (*playing, sync->beat);
        if (! played || length <= 0.0)
            continue;
        const auto began = played->v.getStart().inBeats();
        const auto time = (int) std::floor ((now - began) / length + 1.0e-6) + 1;
        const auto due = began + time * length;
        auto& last = decided[playing->itemID];
        if (due - now > beatsAhead || (std::abs (last.began - began) < 1.0e-3 && last.time == time))
            continue;
        last = { began, time };
        if (random.nextInt (100) < followChance (*playing))
            follow (*track, *playing, due);
    }
}

void CellFollower::follow (te::AudioTrack& track, te::Clip& from, double count)
{
    // Its group: the cells next to each other round it.
    juce::Array<te::Clip*> group { &from };
    for (int scene = sceneOf (from) - 1; auto* clip = cellClip (track, scene); --scene)
        group.insert (0, clip);
    for (int scene = sceneOf (from) + 1; auto* clip = cellClip (track, scene); ++scene)
        group.add (clip);
    const auto at = group.indexOf (&from), size = group.size();
    switch (followAction (from))
    {
        case FollowAction::next:      launchCellAt (*group[(at + 1) % size], count); break;
        case FollowAction::previous:  launchCellAt (*group[(at + size - 1) % size], count); break;
        case FollowAction::random:    launchCellAt (*group[size > 1 ? (at + 1 + random.nextInt (size - 1)) % size : 0], count); break;
        case FollowAction::again:     launchCellAt (from, count); break;
        case FollowAction::stop:      stopCellsAt (track, count); break;
        case FollowAction::none:      break;
    }
}
} // namespace wwd
