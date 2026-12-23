#include "Session.h"
#include "Beat.h"
#include "Clips.h"
#include "Editing.h"
#include "Song.h"
#include "Tracks.h"

namespace wwd
{
namespace
{
const juce::Identifier launchModeID ("wwdLaunch");   // our property on a clip

juce::Array<te::AudioTrack*> cellTracks (te::Edit& edit)
{
    auto tracks = te::getAudioTracks (edit);
    tracks.removeIf ([] (auto* track) { return ! hasCells (*track); });
    return tracks;
}

te::ClipSlot* slotOf (te::AudioTrack& track, int scene) { return track.getClipSlotList().getClipSlots()[scene]; }

template <typename Function>
void forEachCell (te::AudioTrack& track, Function&& function)
{
    for (auto* slot : track.getClipSlotList().getClipSlots())
        if (auto* clip = slot->getClip())
            function (*clip);
}

/** Where a launch lands on the beat count that never goes back. Always a place, never Tracktion's "at once": its
    playback reads the place of a queued launch without checking there is one. */
struct LaunchPoint
{
    te::MonotonicBeat beat;
    te::BeatDuration wait;
};
LaunchPoint launchPoint (te::Clip& clip)
{
    auto& edit = clip.edit;
    auto& transport = edit.getTransport();
    auto* own = clip.usesGlobalLaunchQuatisation() ? nullptr : clip.getLaunchQuantisation();
    const auto& quantise = own != nullptr ? *own : edit.getLaunchQuantisation();
    auto* context = transport.getCurrentPlaybackContext();
    const auto sync = context != nullptr ? context->getSyncPoint() : std::nullopt;
    if (! sync)
        return {};
    if (! transport.isPlaying() || quantise.type.get() == te::LaunchQType::none)
        return { sync->monotonicBeat, {} };

    const auto after = [&quantise] (te::BeatPosition beat) { return quantise.getNext (beat); };
    auto wait = after (sync->beat) - sync->beat;
    if (transport.looping)
    {
        const auto loop = edit.tempoSequence.toBeats (transport.getLoopRange());
        if (loop.contains (sync->beat) && sync->beat + wait >= loop.getEnd())   // the song goes round first
        {
            auto next = after (loop.getStart());
            if (! loop.contains (next))
                next = loop.getStart();
            wait = (loop.getEnd() - sync->beat) + (next - loop.getStart());
        }
    }
    return { te::MonotonicBeat { sync->monotonicBeat.v + wait }, wait };
}

/** Gives a track to its cells as one starts. Tracktion sees to it itself, but up to 0.1 s late, and until then both sound:
    a doubled downbeat. So the arrangement goes quiet just before. */
void takeOver (te::AudioTrack& track, te::Clip& clip, const LaunchPoint& point)
{
    if (track.playSlotClips.get())
        return;
    const auto& tempo = track.edit.tempoSequence;
    const auto now = track.edit.getTransport().getPosition();
    const auto wait = (tempo.toTime (tempo.toBeats (now) + point.wait) - now).inSeconds() * 1000.0;
    constexpr double early = 15.0;   // ms: a timer's lateness and a block
    if (wait <= early)
    {
        track.playSlotClips = true;
        return;
    }
    juce::Timer::callAfterDelay ((int) (wait - early), [cell = te::makeSafeRef (clip)]
    {
        if (auto* c = cell.get(); c != nullptr && cellState (*c) != CellState::stopped)   // not called off since
            if (auto* owner = dynamic_cast<te::AudioTrack*> (c->getTrack()))
                owner->playSlotClips = true;
    });
}

/** Starts a cell and stops its track's others at the same point. */
void queue (te::Clip& clip)
{
    auto* track = dynamic_cast<te::AudioTrack*> (clip.getTrack());
    if (track == nullptr)
        return;
    const auto point = launchPoint (clip);
    forEachCell (*track, [&] (te::Clip& other)
    {
        if (&other != &clip)
            other.getLaunchHandle()->stop (point.beat);
    });
    clip.getLaunchHandle()->play (point.beat);
    takeOver (*track, clip, point);
}

/** Runs a launch, and starts the song if it's stopped: from the start of the bar the playhead is in, so what's launched
    is on the beat. The playback has to be there before anything is queued, or it would start where it was. */
template <typename Function>
void withSongPlaying (te::Edit& edit, Function&& launch)
{
    auto& transport = edit.getTransport();
    const auto stopped = ! transport.isPlaying();
    if (stopped)
    {
        const auto bar = edit.tempoSequence.toBarsAndBeats (transport.getPosition()).bars;
        transport.setPosition (edit.tempoSequence.toTime (te::tempo::BarsAndBeats { .bars = bar }));
        if (auto* context = transport.getCurrentPlaybackContext())
            context->blockUntilSyncPointChange();
    }
    launch();
    if (stopped)
        transport.play (false);
}

te::Clip* insertInCell (te::AudioTrack& track, int scene, juce::ValueTree state)
{
    ensureScenes (track.edit, scene + 1);
    auto* slot = slotOf (track, scene);
    if (slot == nullptr)
        return nullptr;
    if (auto* old = slot->getClip())
        old->removeFromParent();
    te::EditItemID::remapIDs (state, nullptr, track.edit);
    auto* clip = te::insertClipWithState (*slot, state);
    if (clip == nullptr)
        return nullptr;
    clip->setStart (te::TimePosition(), false, true);
    if (dynamic_cast<te::MidiClip*> (clip) != nullptr && ! loops (*clip))
        setLooping (*clip, true);
    if (isBeatTrack (track))
        addRowsForNotes (track);
    return clip;
}
} // namespace

bool hasCells (te::Track& track)
{
    if (dynamic_cast<te::AudioTrack*> (&track) == nullptr)
        return false;
    const auto kind = kindOf (track);
    return kind == TrackKind::audio || kind == TrackKind::midi || kind == TrackKind::beat;
}

bool isCell (te::Clip& clip) { return clip.getClipSlot() != nullptr; }

void openSession (te::Edit& edit)
{
    edit.getSceneList();
    for (auto* track : te::getAudioTracks (edit))
    {
        track->getClipSlotList();
        track->playSlotClips = false;
    }
}

//==============================================================================
int numScenes (te::Edit& edit)                    { return edit.getSceneList().getNumScenes(); }
void ensureScenes (te::Edit& edit, int count)     { edit.getSceneList().ensureNumberOfScenes (count); }

juce::String sceneName (te::Edit& edit, int scene)
{
    auto* s = edit.getSceneList().getScenes()[scene];
    return s != nullptr ? s->name.get() : juce::String();
}

void setSceneName (te::Edit& edit, int scene, const juce::String& name)
{
    ensureScenes (edit, scene + 1);
    edit.getSceneList().getScenes()[scene]->name = name.trim();
}

void insertScene (te::Edit& edit, int scene)
{
    ensureScenes (edit, scene);
    edit.getSceneList().insertScene (scene);
}

void duplicateScene (te::Edit& edit, int scene)
{
    if (scene >= numScenes (edit))
        return;
    insertScene (edit, scene + 1);
    setSceneName (edit, scene + 1, sceneName (edit, scene));
    for (auto* track : cellTracks (edit))
        if (auto* clip = cellClip (*track, scene))
            copyToCell (*clip, *track, scene + 1);
}

void deleteScene (te::Edit& edit, int scene)
{
    if (auto* s = edit.getSceneList().getScenes()[scene])
        edit.getSceneList().deleteScene (*s);
}

//==============================================================================
te::Clip* cellClip (te::AudioTrack& track, int scene)
{
    auto* slot = slotOf (track, scene);
    return slot != nullptr ? slot->getClip() : nullptr;
}

int sceneOf (te::Clip& clip)
{
    auto* slot = clip.getClipSlot();
    return slot != nullptr ? slot->getIndex() : -1;
}

te::MidiClip* addCell (te::AudioTrack& track, int scene)
{
    if (! hasCells (track) || ! takesNewClips (track))
        return nullptr;
    ensureScenes (track.edit, scene + 1);
    auto* slot = slotOf (track, scene);
    if (slot == nullptr)
        return nullptr;
    if (auto* old = slot->getClip())
        old->removeFromParent();
    const auto clip = te::insertMIDIClip (*slot, track.getName() + " " + juce::String (scene + 1), newClipRange (track.edit, te::TimePosition()));
    if (clip != nullptr)
        setLooping (*clip, true);
    return clip.get();
}

te::Clip* copyToCell (te::Clip& clip, te::AudioTrack& track, int scene)
{
    return hasCells (track) && takesClip (track, clip.state) ? insertInCell (track, scene, clip.state.createCopy()) : nullptr;
}

te::Clip* copyToTimeline (te::Clip& cell, te::AudioTrack& track, te::TimePosition time)
{
    if (! takesClip (track, cell.state))
        return nullptr;
    const auto beats = cell.getLengthInBeats();
    auto state = cell.state.createCopy();
    te::EditItemID::remapIDs (state, nullptr, track.edit);
    auto* clip = te::insertClipWithState (track, state);
    if (clip == nullptr)
        return nullptr;
    clip->setStart (time, false, true);
    if (const auto& tempo = track.edit.tempoSequence; dynamic_cast<te::MidiClip*> (clip) != nullptr)
        clip->setLength (tempo.toTime (tempo.toBeats (time) + beats) - time, true);
    overwriteUnder (*clip);
    if (isBeatTrack (track))
        addRowsForNotes (track);
    return clip;
}

//==============================================================================
LaunchMode launchMode (te::Clip& clip) { return (LaunchMode) juce::jlimit (0, 2, (int) clip.state[launchModeID]); }
void setLaunchMode (te::Clip& clip, LaunchMode mode) { clip.state.setProperty (launchModeID, (int) mode, &clip.edit.getUndoManager()); }

CellState cellState (te::Clip& clip)
{
    const auto handle = clip.getLaunchHandle();
    if (handle == nullptr)
        return CellState::stopped;
    const auto queued = handle->getQueuedStatus();
    const auto playing = handle->getPlayingStatus() == te::LaunchHandle::PlayState::playing;
    if (playing)
        return queued == te::LaunchHandle::QueueState::stopQueued ? CellState::stopping : CellState::playing;
    return queued == te::LaunchHandle::QueueState::playQueued ? CellState::waiting : CellState::stopped;
}

double cellProgress (te::Clip& clip)
{
    const auto handle = clip.getLaunchHandle();
    const auto played = handle != nullptr ? handle->getPlayedRange() : std::nullopt;
    const auto round = (loops (clip) ? clip.getLoopLengthBeats() : clip.getLengthInBeats()).inBeats();
    if (! played || round <= 0.0)
        return 0.0;
    return std::fmod (std::max (0.0, played->getLength().inBeats()), round) / round;
}

void pressCell (te::Clip& clip)
{
    const auto state = cellState (clip);
    auto* track = dynamic_cast<te::AudioTrack*> (clip.getTrack());
    if (launchMode (clip) == LaunchMode::toggle && track != nullptr && (state == CellState::playing || state == CellState::waiting))
        stopCells (*track);
    else
        launchCell (clip);
}

void releaseCell (te::Clip& clip)
{
    if (auto* track = dynamic_cast<te::AudioTrack*> (clip.getTrack()); track != nullptr && launchMode (clip) == LaunchMode::gate)
        stopCells (*track);
}

void launchCell (te::Clip& clip)
{
    withSongPlaying (clip.edit, [&clip] { queue (clip); });
}

void launchScene (te::Edit& edit, int scene, te::AudioTrack* group)
{
    auto tracks = cellTracks (edit);
    if (group != nullptr)
        tracks.removeIf ([inside = everythingIn (*group)] (auto* track) { return ! inside.contains (track); });
    const auto launch = [&tracks, scene]
    {
        for (auto* track : tracks)
            if (auto* clip = cellClip (*track, scene))
                queue (*clip);
            else
                stopCells (*track);
    };
    if (std::any_of (tracks.begin(), tracks.end(), [scene] (auto* track) { return cellClip (*track, scene) != nullptr; }))
        withSongPlaying (edit, launch);
    else
        launch();
}

void stopCells (te::AudioTrack& track)
{
    forEachCell (track, [] (te::Clip& clip) { clip.getLaunchHandle()->stop (launchPoint (clip).beat); });
}

void stopAllCells (te::Edit& edit)
{
    for (auto* track : cellTracks (edit))
        stopCells (*track);
}

bool playsCells (te::AudioTrack& track) { return track.playSlotClips.get(); }

bool anyPlaysCells (te::Edit& edit)
{
    const auto tracks = te::getAudioTracks (edit);
    return std::any_of (tracks.begin(), tracks.end(), [] (auto* track) { return playsCells (*track); });
}

void backToArrangement (te::AudioTrack& track)
{
    bool sounding = false;
    forEachCell (track, [&sounding] (te::Clip& clip)
    {
        sounding = sounding || clip.getLaunchHandle()->getPlayingStatus() == te::LaunchHandle::PlayState::playing;
        clip.getLaunchHandle()->stop ({});
    });
    // Until they've stopped, Tracktion's timer would give the track straight back to them.
    if (auto* context = track.edit.getTransport().getCurrentPlaybackContext(); sounding && context != nullptr && track.edit.getTransport().isPlaying())
        for (int blocks = 0; blocks < 2; ++blocks)
            context->blockUntilSyncPointChange();
    track.playSlotClips = false;
}

void backToArrangement (te::Edit& edit)
{
    for (auto* track : te::getAudioTracks (edit))
        backToArrangement (*track);
}

//==============================================================================
void JamRecorder::start()
{
    runs.clear();
    lastSeen.clear();
    recording = true;
    from = now = edit.tempoSequence.toBeats (edit.getTransport().getPosition()).inBeats();
    for (auto* track : cellTracks (edit))
        forEachCell (*track, [this] (te::Clip& clip) { lastSeen[clip.itemID] = clip.getLaunchHandle()->getLastPlayedRange(); });
}

void JamRecorder::cancel()
{
    recording = false;
    runs.clear();
}

void JamRecorder::saw (te::AudioTrack& track, te::Clip& clip, te::BeatRange range)
{
    const auto start = range.getStart().inBeats(), end = range.getEnd().inBeats();
    if (end <= from)
        return;
    for (auto& run : runs)
        if (run.clip == clip.itemID && std::abs (run.start - start) < 1.0e-3)
        {
            run.end = std::max (run.end, end);
            return;
        }
    runs.push_back ({ track.itemID, clip.itemID, clip.state.createCopy(), start, end });
}

void JamRecorder::look()
{
    if (! recording)
        return;
    if (edit.getTransport().isPlaying())
        now = std::max (now, edit.tempoSequence.toBeats (edit.getTransport().getPosition()).inBeats());
    for (auto* track : cellTracks (edit))
        forEachCell (*track, [&] (te::Clip& clip)
        {
            const auto handle = clip.getLaunchHandle();
            if (const auto last = handle->getLastPlayedRange(); last && last != lastSeen[clip.itemID])   // it has stopped, or started again
            {
                lastSeen[clip.itemID] = last;
                saw (*track, clip, *last);
            }
            if (handle->getPlayingStatus() == te::LaunchHandle::PlayState::playing)
                if (const auto range = handle->getPlayedRange())
                    saw (*track, clip, *range);
        });
}

juce::Array<te::Clip*> JamRecorder::finish()
{
    look();
    recording = false;
    juce::Array<te::Clip*> made;
    const auto& tempo = edit.tempoSequence;
    const auto at = [&tempo] (double beat) { return tempo.toTime (te::BeatPosition::fromBeats (beat)); };
    std::stable_sort (runs.begin(), runs.end(), [] (auto& a, auto& b) { return a.start < b.start; });

    for (auto* track : cellTracks (edit))
    {
        std::vector<Run*> own;
        for (auto& run : runs)
            if (run.track == track->itemID)
                own.push_back (&run);
        if (own.empty())
            continue;
        for (size_t i = 0; i + 1 < own.size(); ++i)   // the next one cut it off
            own[i]->end = std::min (own[i]->end, own[i + 1]->start);
        const auto start = std::max (from, own.front()->start), end = std::max (now, own.back()->end);
        clearRange ({ track }, { at (start), at (end) });   // what lay there wasn't heard

        for (auto* run : own)
        {
            if (run->end - std::max (from, run->start) < 1.0e-3)
                continue;
            auto state = run->state.createCopy();
            te::EditItemID::remapIDs (state, nullptr, edit);
            auto* clip = te::insertClipWithState (*track, state);
            if (clip == nullptr)
                continue;
            clip->setStart (at (run->start), false, true);
            const auto length = at (run->end) - at (run->start);
            clip->setLength (loops (*clip) ? length : std::min (length, clip->getPosition().getLength()), true);
            if (run->start < from)   // it was already going: from where the jam began, still in time
                clip->setStart (at (from), true, false);
            made.add (clip);
        }
    }
    runs.clear();
    backToArrangement (edit);
    return made;
}
} // namespace wwd
