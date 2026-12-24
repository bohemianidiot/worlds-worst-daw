#include "CellRecorder.h"
#include "AudioEngine.h"
#include "Beat.h"
#include "Bounce.h"
#include "Clips.h"
#include "ClipTime.h"
#include "Controllers.h"
#include "Editing.h"
#include "Notes.h"
#include "Song.h"

namespace wwd
{
namespace
{
const juce::Identifier noteTag ("note"), controlTag ("control"), startAttr ("b"), lengthAttr ("l"), pitchAttr ("p"), velocityAttr ("v"), typeAttr ("t"), beatsAttr ("beats");
const juce::String undoName ("record into a cell");
constexpr double earlySeconds = 0.15;   // a note played this much before the start still counts, at the start
constexpr double leadSeconds = 0.25;    // notes are put in the cell this long before it comes round, so its first beat sounds
constexpr double readySeconds = 0.06;   // an input needs this long to be ready
constexpr double lateSeconds = 0.05;    // and what's still on its way is waited for

std::map<te::Edit*, CellRecorder*>& all() { static std::map<te::Edit*, CellRecorder*> m; return m; }

std::optional<te::SyncPoint> syncOf (te::Edit& edit)
{
    auto* context = edit.getTransport().getCurrentPlaybackContext();
    return context != nullptr ? context->getSyncPoint() : std::nullopt;
}

/** When a place on the beat count comes, on the clock recordings use: the song's time as if it had never looped. */
te::TimePosition unloopedAt (te::Edit& edit, const te::SyncPoint& sync, double count)
{
    const auto& tempo = edit.tempoSequence;
    auto left = count - sync.monotonicBeat.v.inBeats();
    auto beat = sync.beat;
    auto time = sync.unloopedTime;
    const auto on = [&] (double beats)
    {
        const auto to = beat + te::BeatDuration::fromBeats (beats);
        time = time + (tempo.toTime (to) - tempo.toTime (beat));
        beat = to;
        left -= beats;
    };
    if (auto& transport = edit.getTransport(); transport.looping)
        if (const auto loop = tempo.toBeats (transport.getLoopRange()); loop.contains (beat) && loop.getLength().inBeats() > 0.01)
            while (left > (loop.getEnd() - beat).inBeats())
            {
                on ((loop.getEnd() - beat).inBeats());
                beat = loop.getStart();
            }
    on (left);
    return time;
}

double barAt (te::Edit& edit, double beat)
{
    const auto& tempo = edit.tempoSequence;
    return (double) tempo.getTimeSigAt (tempo.toTime (te::BeatPosition::fromBeats (std::max (0.0, beat)))).numerator.get();
}

/** What loops of a take that ended anywhere: its whole bars, or all of it if it hasn't one. */
double wholeBars (te::Edit& edit, double beats)
{
    const auto bar = barAt (edit, 0.0), whole = std::floor (beats / bar + 0.02) * bar;
    return whole > 0.0 ? whole : beats;
}

int emptyFrom (te::AudioTrack& track, int scene)
{
    while (cellClip (track, scene) != nullptr)
        ++scene;
    return scene;
}

void setRound (te::Clip& clip, double beats)
{
    clip.setLength (clip.edit.tempoSequence.toTime (te::BeatPosition::fromBeats (beats)) - te::TimePosition(), true);
    setLooping (clip, true);
    clip.setLoopRangeBeats ({ te::BeatPosition(), te::BeatDuration::fromBeats (beats) });
}
/** Notes as they're kept become a clip's, input quantize as set, and nothing past its end. */
void fillWithNotes (te::MidiClip& clip, const juce::ValueTree& kept, double beats)
{
    auto& edit = clip.edit;
    clip.getSequence().clear (&edit.getUndoManager());
    ClipNotes notes (clip);
    const auto settings = notesSettingsOf (edit);
    const auto step = settings.quantizeInput ? recordQuantizeBeats (edit, clip.getPosition().getStart()) : 0.0;
    for (const auto& child : kept)
    {
        const auto at = (double) child[startAttr];
        if (child.hasType (controlTag))
        {
            if (at < beats)
                clip.getSequence().addControllerEvent (te::BeatPosition::fromBeats (at), child[typeAttr], child[velocityAttr], &edit.getUndoManager());
            continue;
        }
        Note note;
        note.start = at + (step > 0.0 ? (std::round (at / step) * step - at) * settings.recordAmount : 0.0);
        if (note.start >= beats - 1.0e-6)   // quantized to the end is its first beat
            note.start = 0.0;
        note.length = std::min (std::max (1.0 / 64.0, (double) child[lengthAttr]), beats - note.start);
        note.pitch = child[pitchAttr];
        note.velocity = juce::jlimit (1, 127, (int) child[velocityAttr]);
        notes.add (note);
    }
    thinControllers (clip);
    if (auto* track = clip.getTrack(); track != nullptr && isBeatTrack (*track))
        addRowsForNotes (*track);
}
} // namespace

CellRecorder::CellRecorder (te::Edit& e) : edit (e) { all()[&edit] = this; }
CellRecorder::~CellRecorder() { all().erase (&edit); }

CellRecorder* CellRecorder::of (te::Edit& edit)
{
    const auto it = all().find (&edit);
    return it != all().end() ? it->second : nullptr;
}

bool isAnythingRecording (te::Edit& edit)
{
    auto* cells = CellRecorder::of (edit);
    return edit.getTransport().isRecording() || (cells != nullptr && cells->isRecording());
}

CellRecorder::Take* CellRecorder::find (te::EditItemID slot) const
{
    for (const auto& take : takes)
        if (take->slot == slot)
            return take.get();
    return nullptr;
}

CellRecorder::Take* CellRecorder::takeOn (te::AudioTrack& track) const
{
    for (const auto& take : takes)
        if (take->track == track.itemID)
            return take.get();
    return nullptr;
}

bool CellRecorder::isRecording (te::AudioTrack& track) const { return takeOn (track) != nullptr; }

std::optional<CellRecorder::Progress> CellRecorder::progress (te::AudioTrack& track, int scene) const
{
    const auto* take = takeOn (track);
    auto* slot = track.getClipSlotList().getClipSlots()[scene];
    const auto sync = syncOf (edit);
    if (take == nullptr || slot == nullptr || slot->itemID != take->slot || ! sync)
        return {};
    return Progress { sync->monotonicBeat.v.inBeats() - take->start, take->end ? *take->end - take->start : 0.0 };
}

//==============================================================================
juce::String CellRecorder::start (te::AudioTrack& track, int scene, int bars)
{
    auto& transport = edit.getTransport();
    if (! hasCells (track) || isFrozen (track) || ! isArmed (track))
        return "Arm the track first (its record button), then press the cell.";
    if (transport.isRecording())
        return "The arrangement is recording: stop that first.";
    if (isRecording (track) || cellClip (track, scene) != nullptr)
        return {};

    edit.getUndoManager().beginNewTransaction (undoName);
    ensureScenes (edit, scene + 1);
    auto* slot = track.getClipSlotList().getClipSlots()[scene];
    if (slot == nullptr)
        return {};
    // Saved now, not in the middle of the playing: it stops the sound for a moment. (A sound's take does it by itself.)
    const auto& inputs = edit.getAllInputDevices();
    if (onKeep != nullptr && std::any_of (inputs.begin(), inputs.end(), [&] (auto* input) { return input->getInputDevice().isMidi() && input->isRecordingEnabled (track.itemID); }))
        onKeep (slot->itemID, juce::ValueTree ("notes"));
    const auto wasStopped = playFromBar (edit);
    const auto point = nextLaunchPoint (edit, readySeconds, wasStopped);   // from stopped, the wait is your count-in
    const auto sync = syncOf (edit);
    if (! sync)
        return "There's no audio device to record from.";

    auto take = std::make_unique<Take>();
    take->track = track.itemID;
    take->slot = slot->itemID;
    take->start = point.beat.v.inBeats();
    take->place = point.place.inBeats();
    if (bars > 0)
        take->end = take->start + bars * barAt (edit, take->place);

    const te::TimeRange range (unloopedAt (edit, *sync, take->start), te::Edit::getMaximumEditEnd());
    std::vector<std::pair<te::InputDeviceInstance*, std::vector<std::unique_ptr<te::InputDeviceInstance::RecordingContext>>>> ready;
    juce::String problem;
    for (auto* input : edit.getAllInputDevices())
        if (input->isRecordingEnabled (track.itemID) && (ready.empty() || input->getInputDevice().isMidi()))
        {
            auto [contexts, errors] = te::extract (input->prepareToRecord ({ range, { slot->itemID } }));
            if (errors.isEmpty())
                ready.emplace_back (input, std::move (contexts));
            else
                problem = errors[0];
        }
    if (ready.empty())
        return problem.isNotEmpty() ? problem : "Its input isn't there.";
    take->notes = ready.front().first->getInputDevice().isMidi();
    for (const auto& one : ready)
        take->inputs.push_back (one.first);

    edit.engine.getDeviceManager().setMidiDeviceScanIntervalSeconds (0);   // off until the last take is done, as Recorder does
    if (oneUndoStep == nullptr)
        oneUndoStep = std::make_unique<te::Edit::UndoTransactionInhibitor> (edit);
    if (takes.empty())
        ahead.reset();
    stopCellsAt (track, take->start);
    takes.push_back (std::move (take));   // before the inputs start: they say so to the song
    for (auto& [input, contexts] : ready)
        input->startRecording (std::move (contexts));
    startTimerHz (50);
    return {};
}

void CellRecorder::press (te::AudioTrack& track)
{
    auto* take = takeOn (track);
    if (take == nullptr)
        return;
    const auto point = nextLaunchPoint (edit).beat.v.inBeats();
    if (! take->end || point < *take->end)
        endTake (*take, point);
}

void CellRecorder::end (te::AudioTrack& track, double count)
{
    auto* take = takeOn (track);
    if (take == nullptr)
        return;
    take->plays = false;
    if (! take->end || count < *take->end - 1.0e-3)
        endTake (*take, count);
}

void CellRecorder::endHere (Take& take)
{
    const auto sync = syncOf (edit);
    const auto now = sync ? sync->monotonicBeat.v.inBeats() : lastCount;
    if (take.end && now >= *take.end - 1.0e-3)
        return;
    take.end = now;
    take.cutOff = true;
}

void CellRecorder::endNow (te::AudioTrack* track)
{
    std::vector<te::EditItemID> slots;
    for (const auto& take : takes)
        if (track == nullptr || take->track == track->itemID)
            slots.push_back (take->slot);
    for (const auto slot : slots)
        if (auto* take = find (slot))
        {
            take->plays = false;
            aboutToFinish (slot);
            endHere (*take);
            if (take->notes)
                land (*take);
            stopInputs (*take, take->notes || *take->end <= take->start);
        }
}

void CellRecorder::endTake (Take& take, double count)
{
    if (count <= take.start + 1.0e-3)   // it hadn't begun
        return stopInputs (take, true);
    take.end = count;
}

void CellRecorder::stopInputs (Take& take, bool discard)
{
    const auto slot = take.slot;
    const auto inputs = take.inputs;
    const auto sync = syncOf (edit);
    te::InputDeviceInstance::StopRecordingParameters params;
    params.targetsToStop = { slot };
    params.markedRange = { te::TimePosition(), te::Edit::getMaximumEditEnd() };
    params.unloopedTimeToEndRecording = sync ? unloopedAt (edit, *sync, take.end.value_or (sync->monotonicBeat.v.inBeats())) : te::TimePosition();
    params.discardRecordings = discard;
    for (auto* input : inputs)
        if (edit.getAllInputDevices().contains (input) && input->isRecording (slot))   // it may have gone with its device
        {
            input->prepareToStopRecording ({ slot });
            input->stopRecording (params).map_error ([this] (const auto& problem) { edit.engine.getUIBehaviour().showWarningAlert (TRANS ("Recording"), problem); });
        }
    drop (slot);   // finished() did, unless its input had gone
}

void CellRecorder::drop (te::EditItemID slot)
{
    const auto it = std::find_if (takes.begin(), takes.end(), [slot] (const auto& t) { return t->slot == slot; });
    if (it == takes.end())
        return;
    const auto take = std::move (*it);
    takes.erase (it);
    if (take->clip.isValid())
        heard.push_back ({ take->track, take->clip, take->place, take->start, *take->end });
    if (takes.empty())
    {
        stopTimer();
        oneUndoStep.reset();
        edit.engine.getDeviceManager().setMidiDeviceScanIntervalSeconds (midiScanSeconds);
    }
    if (take->notes && onKeep != nullptr)
        onKeep (slot, {});
}

//==============================================================================
void CellRecorder::look()
{
    const auto sync = syncOf (edit);
    auto& transport = edit.getTransport();
    if (! transport.isPlaying())   // stopped with no word of it
        return endNow();
    if (takes.empty() || ! sync)
        return;
    const auto now = sync->monotonicBeat.v.inBeats(), aheadNow = sync->beat.inBeats() - now;
    const auto perSecond = edit.tempoSequence.getBeatsPerSecondAt (sync->time);
    if (ahead && std::abs (aheadNow - *ahead) > 1.0e-3)
    {
        const auto round = transport.looping ? edit.tempoSequence.toBeats (transport.getLoopRange()).getLength().inBeats() : 0.0;
        const auto rounds = round > 0.0 ? (*ahead - aheadNow) / round : 0.0;   // how often it has gone round its loop since
        if (rounds < 0.5 || std::abs (rounds - std::round (rounds)) * round > 1.0e-3)   // or the playhead was moved: a take can't go on across that
            endNow();
    }
    ahead = aheadNow;
    lastCount = now;

    std::vector<te::EditItemID> slots;
    for (const auto& take : takes)
        slots.push_back (take->slot);
    for (const auto slot : slots)
    {
        auto* take = find (slot);
        if (take == nullptr)
            continue;
        auto* track = te::findAudioTrackForID (edit, take->track);
        if (track == nullptr || te::findClipSlotForID (edit, slot) == nullptr)   // deleted meanwhile
        {
            stopInputs (*take, true);
            continue;
        }
        if (! track->playSlotClips.get() && now >= take->start - 0.02 * perSecond)   // what's played is all that's heard on it
            track->playSlotClips = true;
        if (take->notes)
        {
            drain (*take, *sync);
            if (take->end && ! take->clip.isValid() && now >= *take->end - leadSeconds * perSecond)
            {
                land (*take);
                if (auto* clip = te::findClipForID (edit, take->clip); clip != nullptr && take->plays)
                    joinCell (*clip, *take->end);
            }
            if (take->end && now >= *take->end + lateSeconds * perSecond)
            {
                land (*take);
                stopInputs (*take, true);
            }
            else if (onKeep != nullptr && juce::Time::getMillisecondCounter() - take->keptAt >= 1000 && take->kept.getNumChildren() > 0 && ! take->clip.isValid())
            {
                take->keptAt = juce::Time::getMillisecondCounter();
                onKeep (slot, take->kept.createCopy().setProperty (beatsAttr, now - take->start, nullptr));
            }
        }
        else if (take->end)
        {
            // Its last moments are still in the interface's and the song's delay.
            auto late = te::TimeDuration::fromSeconds (lateSeconds);
            if (auto* wave = edit.getAllInputDevices().contains (take->inputs.front()) ? dynamic_cast<te::WaveInputDevice*> (&take->inputs.front()->getInputDevice()) : nullptr)
                late = te::TimeDuration::fromSeconds (std::max (0.0, 0.001 * (wave->getRecordAdjustmentMs() + edit.engine.getDeviceManager().getRecordAdjustmentMs())));
            if (auto* context = transport.getCurrentPlaybackContext())
                late = late + te::TimeDuration::fromSamples (context->getLatencySamples() + 2 * edit.engine.getDeviceManager().getBlockSize(), edit.engine.getDeviceManager().getSampleRate());
            if (now >= *take->end && sync->unloopedTime >= unloopedAt (edit, *sync, *take->end) + late)
                stopInputs (*take, false);
        }
    }
}

void CellRecorder::drain (Take& take, const te::SyncPoint& sync)
{
    auto* context = edit.getTransport().getCurrentPlaybackContext();
    const auto latency = te::TimeDuration::fromSamples (context->getLatencySamples(), edit.engine.getDeviceManager().getSampleRate());
    const auto now = sync.monotonicBeat.v.inBeats(), offset = sync.beat.inBeats() - now;
    const auto round = edit.getTransport().looping ? edit.tempoSequence.toBeats (edit.getTransport().getLoopRange()).getLength().inBeats() : 0.0;
    for (auto* input : take.inputs)
    {
        const auto played = edit.getAllInputDevices().contains (input) ? input->getRecordingNotes (take.slot) : nullptr;
        juce::MidiMessage m;
        while (played != nullptr && played->pop (m))
        {
            auto count = edit.tempoSequence.toBeats (te::TimePosition::fromSeconds (m.getTimeStamp()) - latency).inBeats() - offset;
            if (round > 0.0)   // its time is the song's, which may have gone round since
                count += std::round ((now - count) / round) * round;
            play (take, m, count);
        }
    }
}

void CellRecorder::play (te::AudioTrack& track, const juce::MidiMessage& m, double count)
{
    if (auto* take = takeOn (track))
        play (*take, m, count);
}

void CellRecorder::play (Take& take, const juce::MidiMessage& m, double count)
{
    const auto early = earlySeconds * edit.tempoSequence.getBeatsPerSecondAt (edit.getTransport().getPosition());
    const auto at = count - take.start;
    if (at < -early || (take.end && count >= *take.end && ! m.isNoteOff()))
        return;
    const auto beat = std::max (0.0, at);
    if (m.isNoteOn())
    {
        take.held[m.getNoteNumber()] = { beat, m.getVelocity() };
    }
    else if (m.isNoteOff())
    {
        if (const auto it = take.held.find (m.getNoteNumber()); it != take.held.end())
        {
            take.kept.appendChild ({ noteTag, { { startAttr, it->second.first }, { lengthAttr, std::max (0.0, beat - it->second.first) },
                                                { pitchAttr, it->first }, { velocityAttr, it->second.second } } }, nullptr);
            take.held.erase (it);
        }
    }
    else if (m.isController() || m.isPitchWheel())
    {
        take.kept.appendChild ({ controlTag, { { startAttr, beat }, { typeAttr, m.isPitchWheel() ? (int) te::MidiControllerEvent::pitchWheelType : m.getControllerNumber() },
                                               { velocityAttr, m.isPitchWheel() ? m.getPitchWheelValue() : m.getControllerValue() << 7 } } }, nullptr);
    }
}

void CellRecorder::land (Take& take)
{
    auto* track = te::findAudioTrackForID (edit, take.track);
    auto* slot = te::findClipSlotForID (edit, take.slot);
    if (track == nullptr || slot == nullptr || ! take.end || *take.end <= take.start)
        return;
    const auto beats = *take.end - take.start;
    auto notes = take.kept.createCopy();   // with what's still held, up to the end
    for (const auto& [pitch, from] : take.held)
        notes.appendChild ({ noteTag, { { startAttr, from.first }, { lengthAttr, beats - from.first }, { pitchAttr, pitch }, { velocityAttr, from.second } } }, nullptr);
    if (notes.getNumChildren() == 0)   // nothing was played: the cell stays empty
        return;
    if (edit.getUndoManager().getCurrentTransactionName() != undoName)
        edit.getUndoManager().beginNewTransaction (undoName);
    if (auto* there = dynamic_cast<te::MidiClip*> (te::findClipForID (edit, take.clip)))   // the last of it came after it went in
    {
        fillWithNotes (*there, notes, beats);
    }
    else
    {
        auto* clip = putNotes (*track, slot->getIndex(), notes, beats, take.cutOff);
        take.clip = clip != nullptr ? clip->itemID : te::EditItemID();
    }
}

void CellRecorder::aboutToFinish (te::EditItemID slot)
{
    auto* take = find (slot);
    if (take == nullptr)
        return;
    if (auto* cell = te::findClipSlotForID (edit, slot); cell != nullptr && cell->getClip() != nullptr)
        take->under = cell->getClip()->itemID != take->clip ? cell->getClip()->state.createCopy() : juce::ValueTree();
    if (const auto sync = syncOf (edit); sync && take->notes)
        drain (*take, *sync);
}

void CellRecorder::finished (te::EditItemID slotID, const juce::ReferenceCountedArray<te::Clip>& clips)
{
    auto* take = find (slotID);
    auto* track = te::findAudioTrackForID (edit, take->track);
    auto* slot = te::findClipSlotForID (edit, slotID);
    juce::File sound;
    for (auto* clip : clips)
    {
        if (auto* wave = dynamic_cast<te::WaveAudioClip*> (clip))
            sound = wave->getOriginalFile();
        clip->removeFromParent();   // as Tracktion made it; ours is put there instead
    }
    endHere (*take);   // the song stopped, or its input went, if it hadn't had its end
    if (slot != nullptr && slot->getClip() == nullptr && take->under.isValid())
        te::insertClipWithState (*slot, take->under.createCopy());
    if (take->notes && te::findClipForID (edit, take->clip) == nullptr)   // not yet, or Tracktion's took its place
        land (*take);
    const auto beats = *take->end - take->start;
    if (track != nullptr && slot != nullptr && sound.existsAsFile() && beats > 0.0)
    {
        if (edit.getUndoManager().getCurrentTransactionName() != undoName)
            edit.getUndoManager().beginNewTransaction (undoName);
        const auto bpm = edit.tempoSequence.getBeatsPerSecondAt (edit.tempoSequence.toTime (te::BeatPosition::fromBeats (std::max (0.0, take->place)))) * 60.0;
        if (auto* clip = putSound (*track, slot->getIndex(), sound, bpm, beats, take->cutOff))
        {
            take->clip = clip->itemID;
            if (take->plays && edit.getTransport().isPlaying())
                joinCell (*clip, *take->end);
        }
    }
    if (std::none_of (take->inputs.begin(), take->inputs.end(), [&] (auto* input) { return edit.getAllInputDevices().contains (input) && input->isRecording (slotID); }))
        drop (slotID);
}

//==============================================================================
te::Clip* CellRecorder::putSound (te::AudioTrack& track, int scene, const juce::File& file, double bpm, double beats, bool cutOff)
{
    auto& edit = track.edit;
    const auto at = spareTime (edit);
    const auto clip = te::insertWaveClip (track, track.getName() + " " + juce::String (scene + 1), file,
                                          { { at, te::TimeDuration::fromSeconds (beats * 60.0 / bpm) }, {} }, te::DeleteExistingClips::no);
    if (clip == nullptr)
        return nullptr;
    setSoundTempo (*clip, bpm);
    const auto made = moveIntoCells ({ clip.get() }, emptyFrom (track, scene));
    if (made.isEmpty())
        return nullptr;
    setRound (*made[0], cutOff ? wholeBars (edit, beats) : beats);
    return made[0];
}

te::Clip* CellRecorder::putNotes (te::AudioTrack& track, int scene, const juce::ValueTree& kept, double beats, bool cutOff)
{
    auto* clip = addCell (track, emptyFrom (track, scene));
    if (clip == nullptr)
        return nullptr;
    if (beats <= 0.0)
        beats = kept[beatsAttr];
    fillWithNotes (*clip, kept, beats);
    setRound (*clip, cutOff ? wholeBars (track.edit, beats) : beats);
    return clip;
}
} // namespace wwd
