#include "Session.h"
#include "Transport.h"
#include "CellRecorder.h"
#include "Beat.h"
#include "Bounce.h"
#include "Clips.h"
#include "ClipTime.h"
#include "Editing.h"
#include "MidiFiles.h"
#include "NoteDrives.h"
#include "Song.h"
#include "Tracks.h"

namespace wwd
{
namespace
{
const juce::Identifier launchModeID ("wwdLaunch");   // our property on a clip
const juce::Identifier legatoID ("wwdLegato");
const juce::Identifier sceneColourID ("paletteColour");   // on a scene, as on tracks and clips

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

/** Two blocks of audio at `time`, in beats; none with no device. */
double twoBlocks (te::Edit& edit, te::TimePosition time)
{
    auto& devices = edit.engine.getDeviceManager();
    return devices.getSampleRate() > 0.0
             ? 2.0 * devices.getBlockSize() / devices.getSampleRate() * edit.tempoSequence.getBeatsPerSecondAt (time)
             : 0.0;
}

/** How soon a start can still be on time: one already past when playback gets to it would lose its first block. */
te::BeatDuration soonest (te::Edit& edit, const te::SyncPoint& sync)
{
    auto wait = te::BeatDuration::fromBeats (1.0e-4);
    if (const auto blocks = twoBlocks (edit, sync.time); edit.getTransport().isPlaying() && blocks > 0.0)
        wait = te::BeatDuration::fromBeats (blocks);
    return wait;
}

LaunchPoint atOnce (te::Edit& edit, const te::SyncPoint& sync)
{
    const auto wait = soonest (edit, sync);
    const auto place = edit.getTransport().isPlaying() ? sync.beat : edit.tempoSequence.toBeats (edit.getTransport().getPosition());
    return { te::MonotonicBeat { sync.monotonicBeat.v + wait }, wait, place + wait };
}

/** The next beat of the song a launch may land on: the one it's at counts. Tracktion's own takes a fraction of a bar for
    one of a beat, so its 1/4 is a sixteenth. A note value counts from each bar's start; the next bar line comes first. */
te::BeatPosition nextLaunch (te::Edit& edit, te::LaunchQType type, te::BeatPosition beat)
{
    if (type <= te::LaunchQType::bar)
        return te::getNext (type, edit.tempoSequence, beat);
    const auto& tempo = edit.tempoSequence;
    const auto at = tempo.toBarsAndBeats (tempo.toTime (beat));
    const auto step = te::toBarFraction (type) * tempo.getTimeSigAt (tempo.toTime (beat)).denominator.get();
    const auto bar = [&] (int number) { return tempo.toBeats (tempo.toTime (te::tempo::BarsAndBeats { .bars = number })); };
    return std::min (bar (at.bars) + te::BeatDuration::fromBeats (std::ceil (at.beats.inBeats() / step - 1.0e-6) * step), bar (at.bars + 1));
}

/** A point already known on the beat count, and where the song will be then, round its loop if that comes first. */
LaunchPoint pointAt (te::Edit& edit, const te::SyncPoint& sync, double count)
{
    auto& transport = edit.getTransport();
    const auto wait = te::BeatDuration::fromBeats (count) - toDuration (sync.monotonicBeat.v);
    auto place = sync.beat + wait;
    if (transport.looping)
    {
        const auto loop = edit.tempoSequence.toBeats (transport.getLoopRange());
        if (loop.contains (sync.beat) && place >= loop.getEnd() && loop.getLength().inBeats() > 0.0)
            place = loop.getStart() + te::BeatDuration::fromBeats (std::fmod ((place - loop.getStart()).inBeats(), loop.getLength().inBeats()));
    }
    return { te::MonotonicBeat { te::BeatPosition::fromBeats (count) }, wait, place, wait < soonest (edit, sync) };
}

/** The next point of a kind, `ahead` seconds from now or later. */
LaunchPoint launchPoint (te::Edit& edit, te::LaunchQType type, double ahead = 0.0)
{
    auto& transport = edit.getTransport();
    auto* context = transport.getCurrentPlaybackContext();
    const auto sync = context != nullptr ? context->getSyncPoint() : std::nullopt;
    if (! sync)
        return {};
    if (! transport.isPlaying() || (type == te::LaunchQType::none && ahead <= 0.0))
        return atOnce (edit, *sync);

    const auto skipped = te::BeatDuration::fromBeats (ahead * edit.tempoSequence.getBeatsPerSecondAt (sync->time));
    const auto from = pointAt (edit, *sync, (sync->monotonicBeat.v + skipped).inBeats());
    if (type == te::LaunchQType::none)
        return from;
    const auto after = [&] (te::BeatPosition beat) { return nextLaunch (edit, type, beat); };
    auto place = after (from.place);
    auto wait = place - from.place;
    if (transport.looping)
    {
        const auto loop = edit.tempoSequence.toBeats (transport.getLoopRange());
        if (loop.contains (from.place) && place >= loop.getEnd())   // the song goes round first
        {
            auto next = after (loop.getStart());
            if (! loop.contains (next))
                next = loop.getStart();
            wait = (loop.getEnd() - from.place) + (next - loop.getStart());
            place = next;
        }
    }
    wait = wait + skipped;
    return { te::MonotonicBeat { sync->monotonicBeat.v + wait }, wait, place, wait < soonest (edit, *sync) };
}

LaunchPoint launchPoint (te::Clip& clip)
{
    auto* own = clip.usesGlobalLaunchQuatisation() ? nullptr : clip.getLaunchQuantisation();
    return launchPoint (clip.edit, (own != nullptr ? *own : clip.edit.getLaunchQuantisation()).type);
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

/** Queues a cell's start. Tracktion plays nothing of it wherever the song is before the beat it was launched at, so a
    looping one would fall silent when the song goes back: round its loop, or to where Play began. So it's told it began
    whole rounds earlier, before the song's first beat, which sounds the same (and not the same as its last time, so the
    jam recorder can tell the two apart): a handle of our own is put in that place,
    and the cell starts in step with it. The same way it can start part-way through, `into` beats in. */
void playFrom (te::Clip& clip, const LaunchPoint& point, double into)
{
    const auto round = loops (clip) ? clip.getLoopLengthBeats().inBeats() : 0.0;
    // Too close to be on time for sure: a cell that's playing already would have the start ignored, so it takes
    // Tracktion's plain launch, which catches up.
    const auto unsure = point.close && clip.getLaunchHandle()->getPlayingStatus() == te::LaunchHandle::PlayState::playing;
    if (into <= 0.0 && (unsure || round <= 0.0))
        return clip.getLaunchHandle()->play (point.beat);
    const auto began = point.place.inBeats() - into;
    te::LaunchHandle earlier;
    auto start = te::BeatPosition::fromBeats (round > 0.0 ? began - std::ceil (began / round) * round : began);
    const auto taken = [&] (const std::optional<te::BeatRange>& other) { return other && std::abs ((other->getStart() - start).inBeats()) < 1.0e-3; };
    while (round > 0.0 && (taken (clip.getLaunchHandle()->getPlayedRange()) || taken (clip.getLaunchHandle()->getLastPlayedRange())))
        start = start - te::BeatDuration::fromBeats (round);
    const auto step = te::BeatDuration::fromBeats (1.0e-6);
    earlier.play (point.beat);
    earlier.advance ({ { 0, point.beat, {}, {}, start }, { 1, { point.beat.v + step }, {}, {}, start + step } });
    clip.getLaunchHandle()->playSynced (earlier, point.beat);
}

/** How far into a legato cell a launch starts: where the track's playing cell will have got to in its own round. From the
    top if none plays or it plays itself, or it's past the end of either. */
double legatoStart (te::AudioTrack& track, te::Clip& clip, const LaunchPoint& point)
{
    if (! isLegato (clip))
        return 0.0;
    auto into = 0.0;
    const auto within = [&into] (te::Clip& c)
    {
        const auto length = (loops (c) ? c.getLoopLengthBeats() : c.getLengthInBeats()).inBeats();
        if (length <= 0.0 || (! loops (c) && (into < 0.0 || into >= length)))
            into = 0.0;
        else
            into -= std::floor (into / length + 1.0e-6) * length;
        into = std::max (0.0, into);
    };
    forEachCell (track, [&] (te::Clip& playing)
    {
        if (const auto handle = playing.getLaunchHandle(); &playing != &clip && handle->getPlayingStatus() == te::LaunchHandle::PlayState::playing)
            if (const auto played = handle->getPlayedRange())
            {
                into = (point.place - played->getStart()).inBeats();
                within (playing);
            }
    });
    within (clip);
    return into;
}

/** Starts a cell and stops its track's others at the same point, a take being recorded there too. `into`: how far into it,
    if that isn't from its top or as Legato has it. */
void queue (te::Clip& clip, const LaunchPoint& point, std::optional<double> into = {})
{
    auto* track = dynamic_cast<te::AudioTrack*> (clip.getTrack());
    if (track == nullptr || isFrozen (*track) || (clip.edit.getTransport().isRecording() && isRecordingOn (*track)))   // frozen: its devices are off. Recording: the take is the arrangement's
        return;
    if (auto* cells = CellRecorder::of (clip.edit))
        cells->end (*track, point.beat.v.inBeats());
    const auto beats = into ? *into : legatoStart (*track, clip, point);
    forEachCell (*track, [&] (te::Clip& other)
    {
        if (&other != &clip)
            other.getLaunchHandle()->stop (point.beat);
    });
    playFrom (clip, point, beats);
    takeOver (*track, clip, point);
}

/** The playhead to the start of the bar it's in, playback too. */
void goToBar (te::Edit& edit)
{
    auto& transport = edit.getTransport();
    const auto bar = edit.tempoSequence.toBarsAndBeats (transport.getPosition()).bars;
    transport.setPosition (edit.tempoSequence.toTime (te::tempo::BarsAndBeats { .bars = bar }));
    if (auto* context = transport.getCurrentPlaybackContext())
        context->blockUntilSyncPointChange();
}

/** Runs a launch, and starts the song if it's stopped: from the start of the bar the playhead is in, so what's launched
    is on the beat. The playback has to be there before anything is queued, or it would start where it was. */
template <typename Function>
void withSongPlaying (te::Edit& edit, Function&& launch)
{
    auto& transport = edit.getTransport();
    const auto stopped = ! transport.isPlaying();
    if (stopped)
        goToBar (edit);
    launch();
    if (stopped)
        transport.play (false);
}

/** A cell's clip on a timeline, as long in beats as the cell is (at the song's first tempo, where cells are). */
te::Clip* insertOnTimeline (te::AudioTrack& track, const juce::ValueTree& cell, te::TimePosition time)
{
    auto state = cell.createCopy();
    te::EditItemID::remapIDs (state, nullptr, track.edit);
    auto* clip = te::insertClipWithState (track, state);
    if (clip == nullptr)
        return nullptr;
    const auto beats = clip->getLengthInBeats();
    clip->setStart (time, false, true);
    keepBeats (*clip, beats);
    if (auto* audio = dynamic_cast<te::AudioClipBase*> (clip))
        settleStretch (*audio);
    return clip;
}

/** Tracktion writes a cell's entry for follow actions when playback first picks it up, which can be late enough to be an
    undo step of its own. Asked for as the cell is made, it's part of that step. */
void writeFollowEntry (te::Clip& clip) { clip.getFollowActions(); }

/** It comes in looping, unless it was a cell whose loop was off. */
te::Clip* insertInCell (te::AudioTrack& track, int scene, juce::ValueTree state, bool looping)
{
    ensureScenes (track.edit, scene + 1);
    auto* slot = slotOf (track, scene);
    if (slot == nullptr)
        return nullptr;
    if (auto* old = slot->getClip())
        old->removeFromParent();
    te::EditItemID::remapIDs (state, nullptr, track.edit);
    const auto before = state.createCopy();
    auto* clip = te::insertClipWithState (*slot, state);
    if (clip == nullptr)
        return nullptr;
    clip->setStart (te::TimePosition(), false, true);
    if (auto* audio = dynamic_cast<te::AudioClipBase*> (clip))
        settleInCell (*audio, before);
    setLooping (*clip, looping);   // Tracktion turns it on
    writeFollowEntry (*clip);
    if (isBeatTrack (track))
        addRowsForNotes (track);
    return clip;
}

bool loopsAsCell (te::Clip& clip) { return ! isCell (clip) || loops (clip); }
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

juce::String sceneTitle (te::Edit& edit, int scene)
{
    const auto name = sceneName (edit, scene);
    return name.isNotEmpty() ? name : "Scene " + juce::String (scene + 1);
}

void setSceneName (te::Edit& edit, int scene, const juce::String& name)
{
    ensureScenes (edit, scene + 1);
    edit.getSceneList().getScenes()[scene]->name = name.trim();
}

int launchChoiceOf (te::LaunchQType type)
{
    for (int i = 0; i < (int) std::size (launchChoices); ++i)
        if (launchChoices[i].type == type)
            return i;
    return -1;
}

int launchAt (te::Clip& clip) { return clip.usesGlobalLaunchQuatisation() ? -1 : launchChoiceOf (clip.getLaunchQuantisation()->type); }

void setLaunchAt (te::Clip& clip, int choice)
{
    clip.setUsesGlobalLaunchQuatisation (choice < 0);
    if (choice >= 0)
        clip.getLaunchQuantisation()->type = launchChoices[choice].type;
}

int sceneColour (te::Edit& edit, int scene)
{
    auto* s = edit.getSceneList().getScenes()[scene];
    return s != nullptr ? (int) s->state.getProperty (sceneColourID, -1) : -1;
}

void setSceneColour (te::Edit& edit, int scene, int index)
{
    ensureScenes (edit, scene + 1);
    auto& state = edit.getSceneList().getScenes()[scene]->state;
    if (index < 0)
        state.removeProperty (sceneColourID, &edit.getUndoManager());
    else
        state.setProperty (sceneColourID, index, &edit.getUndoManager());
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
    setSceneColour (edit, scene + 1, sceneColour (edit, scene));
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
    if (clip == nullptr)
        return nullptr;
    setLooping (*clip, true);
    writeFollowEntry (*clip);
    return clip.get();
}

te::Clip* copyToCell (te::Clip& clip, te::AudioTrack& track, int scene)
{
    return hasCells (track) && fitsTrack (track, clip.state) ? insertInCell (track, scene, clip.state.createCopy(), loopsAsCell (clip)) : nullptr;
}

juce::Array<te::Clip*> moveCells (const juce::Array<te::Clip*>& clips, const std::vector<CellPlace>& places, bool copy)
{
    std::vector<juce::ValueTree> states;
    std::vector<bool> looping;
    for (auto* clip : clips)
    {
        states.push_back (clip->state.createCopy());
        looping.push_back (loopsAsCell (*clip));
    }
    if (! copy)
        for (te::Clip::Ptr clip : clips)
            clip->removeFromParent();
    juce::Array<te::Clip*> made;
    for (size_t i = 0; i < std::min (states.size(), places.size()); ++i)
        if (auto* track = places[i].track; track != nullptr && hasCells (*track) && fitsTrack (*track, states[i]))
            if (auto* clip = insertInCell (*track, places[i].scene, states[i], looping[i]))
                made.add (clip);
    return made;
}

te::Clip* copyToTimeline (te::Clip& cell, te::AudioTrack& track, te::TimePosition time)
{
    auto* clip = takesClip (track, cell.state) ? insertOnTimeline (track, cell.state, time) : nullptr;
    if (clip == nullptr)
        return nullptr;
    overwriteUnder (*clip);
    if (isBeatTrack (track))
        addRowsForNotes (track);
    return clip;
}

te::TimePosition spareTime (te::Edit& edit)
{
    auto end = te::TimePosition();
    for (auto* track : te::getAudioTracks (edit))
        for (auto* clip : track->getClips())
            end = std::max (end, clip->getPosition().getEnd());
    auto bar = edit.tempoSequence.toBarsAndBeats (end);
    return edit.tempoSequence.toTime (te::tempo::BarsAndBeats { .bars = bar.bars + 1 });
}

juce::Array<te::Clip*> moveIntoCells (const juce::Array<te::Clip*>& clips, int scene, const std::vector<int>& scenes)
{
    juce::Array<te::Clip*> made;
    std::map<te::AudioTrack*, int> next;
    auto index = (size_t) 0;
    for (te::Clip::Ptr clip : clips)
    {
        const auto was = index < scenes.size() ? scenes[index] : -1;
        ++index;
        if (auto* track = dynamic_cast<te::AudioTrack*> (clip->getClipTrack()); track != nullptr && ! isCell (*clip))
            if (auto* cell = was < 0 ? copyToCell (*clip, *track, scene + next[track]++)
                                     : insertInCell (*track, scene + was, clip->state.createCopy(), loops (*clip)))
            {
                clip->removeFromParent();
                made.add (cell);
            }
    }
    return made;
}

juce::Array<te::Clip*> filesToCells (te::AudioTrack& track, int scene, const juce::Array<juce::File>& files, juce::String& problem)
{
    auto& edit = track.edit;
    const auto time = spareTime (edit);
    auto sounds = files;
    sounds.removeIf (isMidiFile);
    if (! sounds.isEmpty())
        problem = dropAudioClips (edit, &track, time, sounds);
    juce::Array<te::Clip*> placed;
    for (auto* clip : track.getClips())
        if (clip->getPosition().getStart() >= time - te::TimeDuration::fromSeconds (0.001))
            placed.add (clip);
    for (auto* clip : placed)   // unknown: the song's where the playhead is, not where it was put for a moment
        if (auto* audio = dynamic_cast<te::AudioClipBase*> (clip); audio != nullptr && soundTempo (*audio) <= 0.0)
            assumeSoundTempo (*audio, tempoNow (edit));
    auto made = moveIntoCells (placed, scene);
    for (const auto& file : files)
        if (isMidiFile (file))
        {
            const auto result = importMidiFile (edit, &track, file, time);
            juce::Array<te::Clip*> parts;
            for (auto* clip : result.clips)
                parts.add (clip);
            made.addArray (moveIntoCells (parts, scene + made.size()));
            if (problem.isEmpty())
                problem = result.problem;
        }
    return made;
}

//==============================================================================
LaunchMode launchMode (te::Clip& clip) { return (LaunchMode) juce::jlimit (0, 2, (int) clip.state[launchModeID]); }
void setLaunchMode (te::Clip& clip, LaunchMode mode) { clip.state.setProperty (launchModeID, (int) mode, &clip.edit.getUndoManager()); }

bool isLegato (te::Clip& clip) { return clip.state[legatoID]; }
void setLegato (te::Clip& clip, bool on) { clip.state.setProperty (legatoID, on, &clip.edit.getUndoManager()); }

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
    const auto played = handle != nullptr ? handle->getPlayedRange() : std::nullopt;   // its length: where it began is moved back (playFrom)
    const auto round = (loops (clip) ? clip.getLoopLengthBeats() : clip.getLengthInBeats()).inBeats();
    if (! played || round <= 0.0)
        return 0.0;
    return std::fmod (std::max (0.0, played->getLength().inBeats()), round) / round;
}

std::optional<te::BeatPosition> playheadIn (te::Clip& clip)
{
    if (! isCell (clip))
        return clip.edit.tempoSequence.toBeats (clip.edit.getTransport().getPosition());
    const auto state = cellState (clip);
    if (state != CellState::playing && state != CellState::stopping)
        return {};
    const auto round = loops (clip) ? clip.getLoopLengthBeats() : clip.getLengthInBeats();
    return clip.getStartBeat() + round * cellProgress (clip);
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
    withSongPlaying (clip.edit, [&clip] { queue (clip, launchPoint (clip)); });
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
                queue (*clip, launchPoint (*clip));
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
    if (auto* cells = CellRecorder::of (track.edit); cells != nullptr && cells->isRecording (track))
        cells->end (track, nextLaunchPoint (track.edit).beat.v.inBeats());
    forEachCell (track, [] (te::Clip& clip) { clip.getLaunchHandle()->stop (launchPoint (clip).beat); });
}

void stopAllCells (te::Edit& edit)
{
    for (auto* track : cellTracks (edit))
        stopCells (*track);
}

bool launchCellAt (te::Clip& clip, double count)
{
    auto* context = clip.edit.getTransport().getCurrentPlaybackContext();
    const auto sync = context != nullptr ? context->getSyncPoint() : std::nullopt;
    if (sync)
        queue (clip, pointAt (clip.edit, *sync, count));
    return sync.has_value();
}

void stopCellsAt (te::AudioTrack& track, double count)
{
    forEachCell (track, [count] (te::Clip& clip) { clip.getLaunchHandle()->stop (te::MonotonicBeat { te::BeatPosition::fromBeats (count) }); });
}

void joinCell (te::Clip& clip, double count)
{
    auto* context = clip.edit.getTransport().getCurrentPlaybackContext();
    const auto sync = context != nullptr ? context->getSyncPoint() : std::nullopt;
    if (! sync)
        return;
    const auto point = atOnce (clip.edit, *sync);
    const auto late = point.beat.v.inBeats() - count;
    late > 0.0 ? queue (clip, point, late) : queue (clip, pointAt (clip.edit, *sync, count));
}

LaunchPoint nextLaunchPoint (te::Edit& edit, double ahead, bool newBar)
{
    auto type = edit.getLaunchQuantisation().type.get();
    if (newBar && (type == te::LaunchQType::none || type > te::LaunchQType::bar))
        type = te::LaunchQType::bar;
    return launchPoint (edit, type, ahead);
}

bool playFromBar (te::Edit& edit)
{
    auto& transport = edit.getTransport();
    if (transport.isPlaying())
        return false;
    goToBar (edit);
    transport.play (false);
    if (auto* context = transport.getCurrentPlaybackContext())
        context->blockUntilSyncPointChange();
    return true;
}

bool playsCells (te::AudioTrack& track) { return track.playSlotClips.get(); }

bool anyPlaysCells (te::Edit& edit)
{
    const auto tracks = te::getAudioTracks (edit);
    return std::any_of (tracks.begin(), tracks.end(), [] (auto* track) { return playsCells (*track); });
}

void backToArrangement (te::AudioTrack& track)
{
    if (auto* cells = CellRecorder::of (track.edit))
        cells->endNow (&track);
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
namespace
{
const juce::Identifier jamTag ("jam"), cellTag ("cell"), runTag ("run"), heldTag ("held"), placeTag ("place"),
                       trackAttr ("track"), clipAttr ("clip"), cellAttr ("cell"), originAttr ("origin"), startAttr ("start"), endAttr ("end"),
                       fromAttr ("from"), nowAttr ("now"), aheadAttr ("ahead");
}

juce::ValueTree JamRecorder::toState() const
{
    juce::ValueTree jam (jamTag);
    jam.setProperty (fromAttr, from, nullptr).setProperty (nowAttr, now, nullptr);
    std::vector<juce::ValueTree> cells;   // each once, however often it was launched
    for (const auto& run : runs)
    {
        auto cell = std::find (cells.begin(), cells.end(), run.state);
        if (cell == cells.end())
        {
            jam.appendChild (juce::ValueTree (cellTag, {}, { run.state.createCopy() }), nullptr);
            cell = cells.insert (cells.end(), run.state);
        }
        jam.appendChild ({ runTag, { { trackAttr, run.track.toString() }, { clipAttr, run.clip.toString() }, { cellAttr, (int) (cell - cells.begin()) },
                                     { originAttr, run.origin }, { startAttr, run.start }, { endAttr, run.end } } }, nullptr);
    }
    for (const auto& h : held)
    {
        juce::ValueTree stretch (heldTag, { { trackAttr, h.track.toString() }, { startAttr, h.start } });
        if (h.end)
            stretch.setProperty (endAttr, *h.end, nullptr);
        jam.appendChild (stretch, nullptr);
    }
    for (const auto& [start, ahead] : places)
        jam.appendChild ({ placeTag, { { startAttr, start }, { aheadAttr, ahead } } }, nullptr);
    return jam;
}

juce::Array<te::Clip*> JamRecorder::recover (te::Edit& edit, const juce::ValueTree& kept)
{
    if (! kept.hasType (jamTag))
        return {};
    JamRecorder jam (edit);
    jam.from = kept[fromAttr];
    jam.now = kept[nowAttr];
    std::vector<juce::ValueTree> cells;
    for (const auto& child : kept)
    {
        const auto track = te::EditItemID::fromString (child[trackAttr].toString());
        if (child.hasType (cellTag))
            cells.push_back (child.getChild (0));
        else if (child.hasType (runTag) && juce::isPositiveAndBelow ((int) child[cellAttr], (int) cells.size()))
            jam.runs.push_back ({ track, te::EditItemID::fromString (child[clipAttr].toString()), cells[(size_t) (int) child[cellAttr]],
                                  child[originAttr], child[startAttr], child[endAttr] });
        else if (child.hasType (heldTag))
            jam.held.push_back ({ track, child[startAttr], child.hasProperty (endAttr) ? std::optional<double> ((double) child[endAttr]) : std::nullopt });
        else if (child.hasType (placeTag))
            jam.places.emplace_back ((double) child[startAttr], (double) child[aheadAttr]);
    }
    return jam.finish();
}

juce::StringArray JamRecorder::tracksIn (const juce::ValueTree& kept)
{
    juce::StringArray tracks;
    for (const auto& child : kept)
        if (child.hasType (heldTag))
            tracks.addIfNotAlreadyThere (child[trackAttr].toString());
    return tracks;
}

void JamRecorder::keep()
{
    keptAt = juce::Time::getMillisecondCounter();
    if (onKeep != nullptr)
        onKeep (held.empty() ? juce::ValueTree() : toState());
}

void JamRecorder::start (bool fromPlay)
{
    finish();
    if (isOwed())   // a take is being recorded, and the last jam waits for it
        return;
    runs.clear();
    places.clear();
    lastSeen.clear();
    recording = true;
    if (auto* cells = CellRecorder::of (edit))
        cells->takeHeard();   // before it began
    seePlace();
    const auto& transport = edit.getTransport();
    if (! places.empty())
        from = now = edit.tempoSequence.toBeats (fromPlay ? transport.getTimeWhenStarted() : transport.getPosition()).inBeats() - places.back().second;
    for (auto* track : cellTracks (edit))
        forEachCell (*track, [this] (te::Clip& clip) { lastSeen[clip.itemID] = clip.getLaunchHandle()->getLastPlayedRange(); });
}

void JamRecorder::seePlace()
{
    auto* context = edit.getTransport().getCurrentPlaybackContext();
    const auto sync = context != nullptr ? context->getSyncPoint() : std::nullopt;
    if (! sync)
        return;
    const auto count = sync->monotonicBeat.v.inBeats(), ahead = sync->beat.inBeats() - count;
    if (places.empty())
        places.emplace_back (count, ahead);
    else if (edit.getTransport().isPlaying() && std::abs (places.back().second - ahead) > 1.0e-3)   // the song jumped, or went round its loop, since the last look
        places.emplace_back (std::max (now, count - 1.0e-3), ahead);
    if (edit.getTransport().isPlaying())
        now = std::max (now, count);
}

void JamRecorder::saw (te::AudioTrack& track, te::Clip& clip, double origin, double start, double end)
{
    if (end <= from)
        return;
    now = std::max (now, end);
    const auto run = std::find_if (runs.rbegin(), runs.rend(), [&] (auto& r) { return r.clip == clip.itemID && std::abs (r.start - start) < 1.0e-3; });
    if (run != runs.rend())
    {
        run->end = std::max (run->end, end);
        return;
    }
    const auto before = std::find_if (runs.rbegin(), runs.rend(), [&clip] (auto& r) { return r.clip == clip.itemID; });
    const auto same = before != runs.rend() && before->state.isEquivalentTo (clip.state);   // one copy does for every go of it
    runs.push_back ({ track.itemID, clip.itemID, same ? before->state : clip.state.createCopy(), origin, start, end });
    if (std::none_of (held.begin(), held.end(), [&track] (auto& h) { return h.track == track.itemID && ! h.end; }))
        held.push_back ({ track.itemID, std::max (from, start), {} });
}

void JamRecorder::look()
{
    if (! recording)
        return;
    const auto before = now;
    seePlace();
    if (places.empty())
        return;
    // Where playback says it is runs ahead of where a cell is heard to stop (two blocks allowed), so a go that ended at
    // the last look can seem to have ended just before it.
    const auto slack = std::max (1.0e-3, twoBlocks (edit, edit.getTransport().getPosition()));
    auto* takes = CellRecorder::of (edit);
    for (const auto& take : takes != nullptr ? takes->takeHeard() : std::vector<CellRecorder::Heard>())   // recorded into a cell meanwhile, and heard as it was played
        if (auto* track = te::findAudioTrackForID (edit, take.track))
            if (auto* clip = te::findClipForID (edit, take.clip))
            {
                saw (*track, *clip, take.origin, take.start, take.end);
                for (auto& h : held)
                    if (h.track == take.track && ! h.end)
                        h.start = std::min (h.start, std::max (from, take.start));
            }
    for (auto* track : cellTracks (edit))
    {
        auto sounds = false;
        std::optional<double> tookOver;   // when the cell now playing began, if that was since the last look
        forEachCell (*track, [&] (te::Clip& clip)
        {
            const auto handle = clip.getLaunchHandle();
            if (const auto count = handle->getPlayedMonotonicRange(); count && handle->getPlayingStatus() == te::LaunchHandle::PlayState::playing)
                if (const auto began = count->v.getStart().inBeats(); began > before - slack)
                    tookOver = began;
        });
        forEachCell (*track, [&] (te::Clip& clip)
        {
            const auto handle = clip.getLaunchHandle();
            const auto last = handle->getLastPlayedRange();
            const auto ended = last && last != lastSeen[clip.itemID];
            if (ended)   // it has stopped, or started again
            {
                lastSeen[clip.itemID] = last;
                const auto origin = last->getStart().inBeats(), length = last->getLength().inBeats();
                const auto run = std::find_if (runs.rbegin(), runs.rend(), [&] (auto& r)
                {
                    return r.clip == clip.itemID && std::abs (r.origin - origin) < 1.0e-3 && r.end <= r.start + length + 1.0e-3 && r.start + length >= before - slack;
                });
                if (run != runs.rend())
                {
                    run->end = run->start + length;
                    now = std::max (now, run->end);   // the song may have stopped since the last look
                }
                else   // never seen while it played: it ended since the last look, whichever round it was told it began in
                {
                    const auto round = loops (clip) ? clip.getLoopLengthBeats().inBeats() : 0.0;
                    auto start = origin - places.back().second;
                    if (isLegato (clip))   // it needn't have begun at the top of a round
                        start = tookOver.value_or (now) - length;
                    else if (round > 0.0)
                        start += std::floor ((now - length - start) / round + 1.0e-3) * round;
                    saw (*track, clip, origin, start, start + length);
                }
            }
            if (handle->getPlayingStatus() == te::LaunchHandle::PlayState::playing)
            {
                sounds = true;
                const auto range = handle->getPlayedRange();
                const auto count = handle->getPlayedMonotonicRange();
                if (range && count && ! ended)   // launched again while it played: its last time ends where this one starts, and nothing says so
                    for (auto& run : runs)
                        if (run.clip == clip.itemID && run.end >= before - slack && run.start < count->v.getStart().inBeats() - 1.0e-3)
                            run.end = count->v.getStart().inBeats();
                if (range && count)
                    saw (*track, clip, range->getStart().inBeats(), count->v.getStart().inBeats(), count->v.getEnd().inBeats());
            }
        });
        if (sounds || playsCells (*track))
            continue;
        for (auto& h : held)   // it went back to its arrangement: from there on that's what was heard
            if (h.track == track->itemID && ! h.end)
            {
                auto heard = 0.0;   // to where its last cell stopped, if that was since the last look
                for (auto& run : runs)
                    if (run.track == h.track)
                        heard = std::max (heard, run.end);
                h.end = heard > before - slack ? std::min (now, heard) : now;
            }
    }
    if (! held.empty() && juce::Time::getMillisecondCounter() - keptAt >= 1000)
        keep();
}

juce::Array<te::Clip*> JamRecorder::finish()
{
    if (recording)
    {
        if (auto* cells = CellRecorder::of (edit))
            cells->endNow();
        look();
        recording = false;
        backToArrangement (edit);
        if (isOwed())
            keep();
    }
    if (! isOwed() || edit.getTransport().isRecording())
        return {};
    edit.getUndoManager().beginNewTransaction();
    const auto& tempo = edit.tempoSequence;
    const auto at = [&tempo] (double beat) { return tempo.toTime (te::BeatPosition::fromBeats (beat)); };
    std::stable_sort (runs.begin(), runs.end(), [] (auto& a, auto& b) { return a.start < b.start; });
    juce::ReferenceCountedArray<te::Clip> made;

    for (const auto& h : held)
    {
        auto* track = te::findAudioTrackForID (edit, h.track);
        if (track == nullptr || isFrozen (*track))
            continue;
        std::vector<Run*> own;
        for (auto& run : runs)
            if (run.track == h.track)
                own.push_back (&run);
        for (size_t i = 0; i + 1 < own.size(); ++i)   // the next one cut it off
            own[i]->end = std::min (own[i]->end, own[i + 1]->start);
        const auto heldTo = h.end.value_or (now);
        for (size_t p = 0; p < places.size(); ++p)   // each stretch the song played through without jumping
        {
            const auto ahead = places[p].second;
            const auto first = p == 0 ? h.start : std::max (h.start, places[p].first);
            const auto last = p + 1 < places.size() ? std::min (heldTo, places[p + 1].first) : heldTo;
            if (last - first < 1.0e-3)
                continue;
            clearRange ({ track }, { at (first + ahead), at (last + ahead) });   // what lay there wasn't heard
            for (auto* run : own)
                if (auto* clip = write (*track, *run, std::max (first, run->start) + ahead, std::min (last, run->end) + ahead))
                    made.add (clip);
        }
    }
    runs.clear();
    held.clear();
    keep();   // it's in the song now
    juce::Array<te::Clip*> result;
    for (auto* clip : made)
        if (clip->state.getParent().isValid())   // not covered again by a later time through
            result.add (clip);
    return result;
}

te::Clip* JamRecorder::write (te::AudioTrack& track, const Run& run, double start, double end)
{
    const auto& tempo = edit.tempoSequence;
    const auto at = [&tempo] (double beat) { return tempo.toTime (te::BeatPosition::fromBeats (beat)); };
    if (end - start < 1.0e-3)
        return nullptr;
    auto played = run.state.createCopy();
    dropLostDrives (played, edit);
    auto* clip = insertOnTimeline (track, played, at (std::max (0.0, run.origin)));
    if (clip == nullptr)
        return nullptr;
    if (auto* midi = dynamic_cast<te::MidiClip*> (clip); midi != nullptr && hasDrives (*midi))
        setKeepsOwnTime (*midi, true);   // its sources went by the cell's own time, so the clip plays as it was heard
    if (run.origin < 0.0 && ! loops (*clip))   // legato, near the song's start: what would lie before it is cut off
    {
        const auto cut = at (-run.origin);
        if (cut >= clip->getPosition().getEnd())
        {
            clip->removeFromParent();
            return nullptr;
        }
        clip->setStart (cut, true, false);
        clip->setStart (te::TimePosition(), false, true);
    }
    if (loops (*clip))   // from the round it was in, then cut to where it was heard
    {
        const auto round = clip->getLoopLengthBeats().inBeats();
        auto begins = run.origin + (round > 0.0 ? std::floor ((start - run.origin) / round + 1.0e-6) * round : 0.0);
        if (begins < 0.0)
            begins += round;   // before the song's first beat: that part is put back by the offset below
        if (begins > start)
        {
            clip->setStart (at (start), false, true);
            clip->setOffset (clip->getPosition().getOffset() + (at (start + round - (begins - start)) - at (start)));
        }
        else
            clip->setStart (at (begins), false, true);
        clip->setLength (at (end) - clip->getPosition().getStart(), true);
    }
    else if (clip->getPosition().getStart() >= at (end))   // a one-shot from later in the song, before a jump back
    {
        clip->removeFromParent();
        return nullptr;
    }
    else if (clip->getPosition().getEnd() > at (end))
        clip->setLength (at (end) - clip->getPosition().getStart(), true);
    if (at (start) >= clip->getPosition().getEnd())   // a one-shot that was over
    {
        clip->removeFromParent();
        return nullptr;
    }
    if (at (start) > clip->getPosition().getStart())   // it was already going: from there, still in time
        clip->setStart (at (start), true, false);
    return clip;
}
} // namespace wwd
