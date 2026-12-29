#include "Recorder.h"
#include "AudioEngine.h"
#include "Beat.h"
#include "Clips.h"
#include "Controllers.h"
#include "Notes.h"
#include "Session.h"
#include "Song.h"
#include "TakeJournal.h"
#include <tracktion_graph/tracktion_graph.h>

namespace wwd
{
namespace
{
const juce::Identifier addingID ("wwdRecordAdds");
constexpr double overlapSeconds = 0.01;
constexpr auto punchLeadIn = te::TimeDuration::fromSeconds (1.0);   // DRAFT: how far before the range a punch from past it starts

bool overlapping (te::TimeRange a, te::TimeRange b)
{
    return a.getIntersectionWith (b).getLength().inSeconds() > overlapSeconds;
}

/** Trims a recorded clip to the part of `range` it has anything for: Tracktion starts it at the range though recording
    began later, and makes it half a second long however short the recording. False if nothing is left. */
bool keepInside (te::Clip& clip, te::TimeRange range)
{
    auto wanted = clip.getEditTimeRange().getIntersectionWith (range);
    if (auto* audio = dynamic_cast<te::WaveAudioClip*> (&clip))
    {
        const auto start = clip.getPosition().getStartOfSource();
        wanted = wanted.getIntersectionWith ({ start, te::TimeDuration::fromSeconds (te::AudioFile (clip.edit.engine, audio->getCurrentSourceFile()).getLength()) });
    }
    if (wanted.getLength().inSeconds() <= overlapSeconds)
        return false;
    clip.setStart (wanted.getStart(), true, false);
    clip.setEnd (wanted.getEnd(), true);
    return true;
}
} // namespace

Recorder::Recorder (te::Edit& e) : edit (e) {}
Recorder::~Recorder() { edit.engine.getDeviceManager().setMidiDeviceScanIntervalSeconds (midiScanSeconds); }

bool Recorder::isPunchOn() const { return edit.recordingPunchInOut; }
void Recorder::setPunch (bool on)
{
    if (edit.getTransport().isRecording())
        return;
    if (on && edit.getTransport().getLoopRange().getLength() <= te::TimeDuration())   // a range to punch: the bar on from the playhead
        edit.getTransport().setLoopRange (newClipRange (edit, edit.getTransport().getPosition()));
    edit.recordingPunchInOut = on;
    edit.markAsChanged();
}

bool Recorder::isAdding() const { return edit.getTransport().state[addingID]; }
void Recorder::setAdding (bool on)
{
    if (edit.getTransport().isRecording())
        return;
    edit.getTransport().state.setProperty (addingID, on, nullptr);
    edit.markAsChanged();
}

bool Recorder::isAddingTo (te::EditItemID track) const
{
    return std::any_of (adding.begin(), adding.end(), [track] (const Adding& a) { return a.track == track; });
}

/** Tracktion silences a track's clips the whole time MIDI records onto it. With this on they play: while adding, and
    while punching, up to the range and through it. */
void Recorder::setHearClipsUnder (bool hear)
{
    for (auto& device : edit.engine.getDeviceManager().getMidiInDevices())
        device->mergeRecordings = hear;
}

/** Whether audio already on a track is silent while a punch records over it. At the end of the recording it would mean
    "clear the whole range before the clip lands", however little was recorded: finished() clears what the clip covers. */
void Recorder::setSilencesUnder (bool silence)
{
    for (auto* device : edit.engine.getDeviceManager().getWaveInputDevices())
        device->setMergeMode (device->getMergeModes()[silence ? 1 : 0]);
}

void Recorder::start()
{
    auto& transport = edit.getTransport();
    cells.endNow();
    ended();

    const auto range = transport.getLoopRange();
    const auto punch = isPunchOn() && range.getLength() > te::TimeDuration();
    if (transport.looping.get() && ! punch)
        loop = range;

    // Which tracks take notes straight into their clips. Decided before starting, as it decides whether they're heard.
    bool addsAny = false;
    for (auto* input : edit.getAllInputDevices())
        if (input->getInputDevice().isMidi())
            for (const auto id : input->getTargets())
                if (auto* track = te::findAudioTrackForID (edit, id); track != nullptr && input->isRecordingEnabled (id) && (isAdding() || isBeatTrack (*track)))
                {
                    adding.push_back ({ input, id, {} });
                    addsAny = true;
                }
    setHearClipsUnder (addsAny || punch);
    setSilencesUnder (punch);

    edit.engine.getDeviceManager().setMidiDeviceScanIntervalSeconds (0);   // off until ended()
    edit.getUndoManager().beginNewTransaction();
    const auto playing = transport.isPlaying();
    auto from = transport.getPosition();
    if (auto* context = transport.getCurrentPlaybackContext(); playing && context != nullptr)
        from = context->getPosition();   // the transport's own is a moment old
    if (punch)
    {
        loopWasOn = transport.looping.get();
        const auto past = from >= range.getEnd() - te::TimeDuration::fromSeconds (0.5);   // Tracktion's shortest punch
        if (past)
            from = std::max (te::TimePosition(), range.getStart() - punchLeadIn);
        // Tracktion waits for the range in time that runs on as a loop goes round, so after one round it never comes:
        // playing begins again, straight through.
        const auto again = playing && (past || loopWasOn);
        if (again)
            transport.stop (false, false);
        if (loopWasOn)
            transport.looping = false;
        if (past || again)
            transport.setPosition (from);
        if (again)
            transport.play (false);
        punched = te::TimeRange (std::max (from, range.getStart()), range.getEnd());
    }
    applyInputQuantize (edit, from);
    if (loop.has_value() && (transport.isPlaying() || range.getLength() < te::TimeDuration::fromSeconds (2.0)))
    {
        // Tracktion won't start a recording round a loop under 2 s, but it will join one that plays; and it counts the
        // passes from where playing began, so that has to be now.
        transport.stop (false, false);
        transport.setPosition (range.contains (from) ? from : range.getStart());
        transport.play (false);
    }
    // Tracktion would put the take in the playing cell; ours go in the arrangement (session.md).
    for (auto* track : te::getAudioTracks (edit))
        if (playsCells (*track))
            for (auto* input : edit.getAllInputDevices())
                if (input->isRecordingEnabled (track->itemID))
                {
                    backToArrangement (*track);
                    break;
                }
    const auto joins = transport.isPlaying();
    const auto rolled = loop.has_value() && ! joins && rollInToLoop();
    transport.record (false);
    if (rolled && ! transport.isRecording())
        transport.getCurrentPlaybackContext()->postPosition (from);   // the transport itself never left
    if (transport.isRecording() && ! joins && ! punch)
    {
        recordCountIn();
        setHearClipsUnder (addsAny);
    }
    if (! transport.isRecording())
    {
        ended();
        if (! playing)
            transport.stop (false, false);
        return;
    }
    oneUndoStep = std::make_unique<te::Edit::UndoTransactionInhibitor> (edit);
    if (addsAny)
        startTimerHz (50);
}

te::TimeRange Recorder::keeps() const
{
    return punched.value_or (TakeJournal::anywhere().withStart (countedInTo.value_or (te::TimePosition())));
}

/** Puts the playhead ahead of the loop, rolling in to it, and waits until that holds. Tracktion does the same as it starts
    recording, but in two steps: a block of sound falling between them, or a jump still on its way, sees the playhead inside
    the loop and calls the roll-in off, so the take began with no count-in. Already ahead of the loop, neither can. */
bool Recorder::rollInToLoop()
{
    if (edit.getNumCountInBeats() <= 0)
        return false;
    auto& transport = edit.getTransport();
    transport.ensureContextAllocated();
    auto* context = transport.getCurrentPlaybackContext();
    auto* playHead = context != nullptr ? context->getNodePlayHead() : nullptr;
    if (playHead == nullptr)
        return false;
    const auto rate = context->getSampleRate();
    const auto range = te::toSamples (*loop, rate);
    const auto start = edit.tempoSequence.toBeats (loop->getStart()) - te::BeatDuration::fromBeats (edit.getNumCountInBeats() + 0.5);   // as Tracktion's
    playHead->setLoopRange (true, range);
    for (int tries = 0; tries < 5; ++tries)
    {
        playHead->setRollInToLoop (te::toSamples (edit.tempoSequence.toTime (start), rate));
        const auto asked = juce::Time::getMillisecondCounter();
        for (int blocks = 0; blocks < 2; ++blocks)   // one may be under way; the next has seen where the playhead is
            context->blockUntilSyncPointChange();
        if (juce::Time::getMillisecondCounter() - asked >= 200)   // the sound card has stopped asking
            break;
        if (playHead->isRollingIntoLoop() && playHead->getPosition() < range.getStart())
            break;
    }
    return true;
}

/** Tracktion records from the end of the count-in. So that a pickup played in it is kept, its recordings are swapped, as
    the count-in begins, for ones that start now. */
void Recorder::recordCountIn()
{
    auto* context = edit.getTransport().getCurrentPlaybackContext();
    if (context == nullptr || edit.getNumCountInBeats() <= 0)
        return;
    const auto start = loop.has_value() ? loop->getStart() : edit.getTransport().getTimeWhenStarted();
    const auto now = std::max (te::TimePosition(), edit.getTransport().getPosition());   // where the count-in starts
    if ((start - now).inSeconds() < takes::earlySeconds)   // nothing before the song's start
        return;
    countedInTo = start;
    for (auto* input : edit.getAllInputDevices())
        for (const auto id : input->getTargets())
        {
            if (isAddingTo (id) || ! input->isRecording (id))
                continue;
            te::InputDeviceInstance::StopRecordingParameters params;
            params.targetsToStop = { id };
            params.unloopedTimeToEndRecording = context->getUnloopedPosition();
            params.discardRecordings = true;
            input->prepareToStopRecording ({ id });
            [[maybe_unused]] const auto none = input->stopRecording (params);
            auto [earlier, errors] = te::extract (input->prepareToRecord ({ { now, te::Edit::getMaximumEditEnd() }, { id } }));
            if (errors.isEmpty())
                input->startRecording (std::move (earlier));
            else   // its file was opened a moment ago, so only a disk that has just gone gets here
                edit.engine.getUIBehaviour().showWarningAlert (TRANS ("Recording"), errors[0]);
        }
}

void Recorder::stop()
{
    auto& transport = edit.getTransport();
    if (! transport.isRecording())
        return;
    if (isTimerRunning())
        timerCallback();   // the last notes

    if (adding.empty())   // the take is a step of its own, whatever was edited while it ran (notes added live are in theirs already)
        edit.getUndoManager().beginNewTransaction ("Record");

    auto* context = transport.getCurrentPlaybackContext();
    if (context != nullptr)
    {
        // Keys still down end here.
        const auto now = transport.getPosition();
        for (auto& a : adding)
            if (auto* track = te::findAudioTrackForID (edit, a.track))
                for (const auto& [note, from] : a.held)
                    addNote (*track, note, from.second, from.first, now);

        // One long recording per input, whatever the loop did: cutting it into passes is ours (Tracktion would write
        // every pass out as a file of its own).
        te::InputDeviceInstance::StopRecordingParameters all;
        all.unloopedTimeToEndRecording = context->getUnloopedPosition();
        all.markedRange = isPunchOn() ? transport.getLoopRange() : te::TimeRange (te::TimePosition(), te::Edit::getMaximumEditEnd());
        for (auto* input : edit.getAllInputDevices())
            input->prepareToStopRecording ({});
        for (const auto& a : adding)   // its notes are in the clips already
        {
            auto params = all;
            params.targetsToStop = { a.track };
            params.discardRecordings = true;
            if (edit.getAllInputDevices().contains (a.input))   // it may have gone with its device
                [[maybe_unused]] const auto none = a.input->stopRecording (params);
        }
        for (auto* input : edit.getAllInputDevices())
            input->stopRecording (all).map_error ([this] (const auto& problem)
            {
                edit.engine.getUIBehaviour().showWarningAlert (TRANS ("Recording"), problem);
            });
    }
    ended();
}

void Recorder::ended()
{
    stopTimer();
    edit.engine.getDeviceManager().setMidiDeviceScanIntervalSeconds (midiScanSeconds);
    for (const auto& a : adding)
        if (auto* track = te::findAudioTrackForID (edit, a.track))
            for (auto* clip : track->getClips())
                if (auto* midi = dynamic_cast<te::MidiClip*> (clip))
                    thinControllers (*midi);
    adding.clear();
    loop.reset();
    punched.reset();
    countedInTo.reset();
    before.clear();
    setHearClipsUnder (false);
    setSilencesUnder (false);
    if (std::exchange (loopWasOn, false))
        edit.getTransport().looping = true;
    oneUndoStep.reset();
}

void Recorder::aboutToFinish (te::EditItemID id)
{
    if (cells.owns (id))
        return cells.aboutToFinish (id);
    setHearClipsUnder (false);   // from here it would mean "merge into the clip"
    setSilencesUnder (false);
    auto& states = before[id];
    states.clear();
    if (auto* track = te::findAudioTrackForID (edit, id))
        for (auto* clip : track->getClips())
            states.push_back (clip->state.createCopy());
}

juce::Array<te::Clip*> Recorder::finished (te::EditItemID id, const juce::ReferenceCountedArray<te::Clip>& clips)
{
    juce::Array<te::Clip*> result;
    if (cells.owns (id))
    {
        cells.finished (id, clips);
        return result;
    }
    auto* track = te::findAudioTrackForID (edit, id);
    juce::ReferenceCountedArray<te::Clip> done;   // Tracktion lists a clip once for each time round
    for (auto* clip : clips)
    {
        if (track == nullptr)
            break;
        if (done.contains (clip))
            continue;
        done.add (clip);
        if (isAddingTo (id))   // its notes are in the clips already
        {
            clip->removeFromParent();
            continue;
        }
        if (countedInTo.has_value() && clip->getPosition().getEnd() <= *countedInTo)   // stopped in the count-in: nothing was recorded
        {
            clip->removeFromParent();
            continue;
        }
        if (punched.has_value() && ! keepInside (*clip, *punched))
        {
            clip->removeFromParent();
            continue;
        }
        if (auto* midi = dynamic_cast<te::MidiClip*> (clip))
            thinControllers (*midi);   // dense recorded bends and CCs, as automation passes are (midi-tools.md)

        auto passes = loop.has_value() ? takes::passesInside (*clip, *loop) : std::vector<juce::ValueTree>();
        const auto inParts = ! passes.empty();   // stopped by Tracktion: cut each loop length from where recording began, so a time round may be in two
        if (! inParts)
        {
            if (countedInTo.has_value())
                takes::trimCountIn (*clip, *countedInTo);
            passes = loop.has_value() ? takes::splitIntoPasses (*clip, *loop) : std::vector { clip->state.createCopy() };
        }
        auto range = takes::pieceOf (passes.front()).range;
        for (const auto& state : passes)
            range = range.getUnionWith (takes::pieceOf (state).range);
        // A pickup plays only where nothing did: it never replaces what comes before the take. It's all in the lane.
        if (countedInTo.has_value() && range.getStart() < *countedInTo)
        {
            auto free = range.getStart();
            for (const auto& state : before[id])
                if (const auto there = takes::pieceOf (state).range; there.getStart() < *countedInTo)
                    free = std::max (free, std::min (there.getEnd(), *countedInTo));
            range = range.withStart (free);
        }

        // What was there and no take holds, which this would replace.
        std::vector<juce::ValueTree> under;
        for (const auto& state : before[id])
            if (overlapping (takes::pieceOf (state).range, range) && ! takes::holds (*track, state))
                under.push_back (state);
        bool besideTakes = false;
        for (const auto& lane : takes::lanesOf (*track))
            for (const auto& piece : takes::piecesOf (lane))
                besideTakes = besideTakes || overlapping (piece.range, range);

        if (passes.size() == 1 && under.empty() && ! besideTakes)   // just a clip
        {
            if (loop.has_value())   // cut at the loop's end
                clip->setEnd (range.getEnd(), true);
            clip->setStart (range.getStart(), true, false);
            overwriteUnder (*clip);
            result.add (clip);
            continue;
        }

        clip->removeFromParent();
        for (const auto& state : under)
            takes::keep (*track, state);
        // The one you hear: the last pass that got (nearly) all the way round, else the last.
        std::vector<takes::Lane> lanes;
        for (const auto& state : passes)
            lanes.push_back (takes::keep (*track, state));
        const auto whole = (loop.has_value() ? *loop : range).getLength().inSeconds();
        auto best = passes.size() - 1;
        for (size_t i = passes.size(); i-- > 0;)
            if (takes::pieceOf (passes[i]).range.getLength().inSeconds() >= 0.9 * whole)
            {
                best = i;
                break;
            }
        for (size_t i = 0; inParts && i < best; ++i)
            takes::use (*track, lanes[i], takes::pieceOf (passes[i]).range);
        result.addArray (takes::use (*track, lanes[best], takes::pieceOf (passes[best]).range.getIntersectionWith (range)));
        if (best != 0 && countedInTo.has_value() && range.getStart() < *countedInTo)   // the pickup, from the pass it was played in
            result.addArray (takes::use (*track, lanes.front(), range.withEnd (*countedInTo)));
        if (passes.size() > 1)
            takes::setShown (*track, true);
    }
    return result;
}

//==============================================================================
te::MidiClip* Recorder::clipFor (te::AudioTrack& track, te::TimePosition time)
{
    te::MidiClip* touching = nullptr;
    auto bar = newClipRange (edit, time);
    for (auto* clip : track.getClips())   // only the gap it's in, so nothing beside it is cut
    {
        const auto there = clip->getEditTimeRange();
        if (there.getEnd() <= time)
            bar = bar.withStart (std::max (bar.getStart(), there.getEnd()));
        else if (there.getStart() > time)
            bar = bar.withEnd (std::min (bar.getEnd(), there.getStart()));
    }
    for (auto* clip : track.getClips())
        if (auto* midi = dynamic_cast<te::MidiClip*> (clip))
        {
            if (midi->getEditTimeRange().contains (time))
            {
                if (midi->isMuted())   // played into: heard
                    midi->setMuted (false);
                return midi;
            }
            if (std::abs ((midi->getEditTimeRange().getEnd() - bar.getStart()).inSeconds()) < 0.001 && ! loops (*midi) && ! midi->isMuted())
                touching = midi;
        }
    if (touching == nullptr)
        return addClip (track, bar);
    touching->setEnd (bar.getEnd(), true);   // the clip grows bar by bar as you play on
    return touching;
}

double Recorder::contentBeat (te::MidiClip& clip, te::TimePosition time)
{
    const auto beat = clip.edit.tempoSequence.toBeats (time).inBeats() - contentOffsetBeats (clip);
    const auto range = loopBeats (clip);
    if (range.isEmpty())
        return beat;
    const auto into = std::fmod (beat - range.getStart(), range.getLength());
    return range.getStart() + (into < 0.0 ? into + range.getLength() : into);
}

void Recorder::addNote (te::AudioTrack& track, int pitch, int velocity, te::TimePosition from, te::TimePosition to)
{
    const auto& tempo = edit.tempoSequence;
    auto length = (tempo.toBeats (to) - tempo.toBeats (from)).inBeats();
    if (loop.has_value() && to < from)   // held over the loop's end: up to it
    {
        const auto end = edit.getTransport().getLoopRange().getEnd();
        length = end > from ? (tempo.toBeats (end) - tempo.toBeats (from)).inBeats() : 0.0;
    }

    auto start = tempo.toBeats (from).inBeats();
    if (const auto settings = notesSettingsOf (edit); settings.quantizeInput)
        if (const auto step = recordQuantizeBeats (edit, from); step > 0.0)
            start += (std::round (start / step) * step - start) * settings.recordAmount;
    // Quantized past the loop's end is its first beat.
    auto time = tempo.toTime (te::BeatPosition::fromBeats (std::max (0.0, start)));
    if (const auto round = edit.getTransport().getLoopRange(); loop.has_value() && time >= round.getEnd())
        time = round.getStart();

    auto* clip = clipFor (track, time);
    if (clip == nullptr)
        return;
    ClipNotes notes (*clip);
    Note note;
    note.start = contentBeat (*clip, time);
    note.length = std::max (1.0 / 64.0, length);
    if (const auto range = loopBeats (*clip); ! range.isEmpty())
        note.length = std::min (note.length, std::max (1.0 / 64.0, range.getEnd() - note.start));
    note.pitch = pitch;
    note.velocity = juce::jlimit (1, 127, velocity);

    std::vector<NoteId> same;   // the same hit again replaces the last
    for (const auto& other : notes.notes())
        if (other.pitch == pitch && std::abs (other.start - note.start) < 1.0 / 64.0)
            same.push_back (other.id);
    if (! same.empty())
        notes.remove (same);
    notes.add (note);
    if (isBeatTrack (track))
        addRowsForNotes (track);
}

void Recorder::add (te::AudioTrack& track, const juce::MidiMessage& m, te::TimePosition time)
{
    auto found = std::find_if (adding.begin(), adding.end(), [&track] (const Adding& a) { return a.track == track.itemID; });
    if (found == adding.end())
        found = adding.insert (adding.end(), Adding { nullptr, track.itemID, {} });
    auto& held = found->held;

    if (m.isNoteOn())
    {
        held[m.getNoteNumber()] = { time, m.getVelocity() };
    }
    else if (m.isNoteOff())
    {
        if (const auto it = held.find (m.getNoteNumber()); it != held.end())
        {
            const auto [from, velocity] = it->second;
            held.erase (it);
            addNote (track, m.getNoteNumber(), velocity, from, time);
        }
    }
    else if (m.isController() || m.isPitchWheel())
    {
        if (auto* clip = clipFor (track, time))
            clip->getSequence().addControllerEvent (te::BeatPosition::fromBeats (contentBeat (*clip, time)),
                                                    m.isPitchWheel() ? (int) te::MidiControllerEvent::pitchWheelType : m.getControllerNumber(),
                                                    m.isPitchWheel() ? m.getPitchWheelValue() : m.getControllerValue() << 7,
                                                    &edit.getUndoManager());
    }
}

void Recorder::timerCallback()
{
    auto* context = edit.getTransport().getCurrentPlaybackContext();
    if (context == nullptr)
        return;
    const auto range = edit.getTransport().getLoopRange();
    const auto latency = te::TimeDuration::fromSamples (context->getLatencySamples(), edit.engine.getDeviceManager().getSampleRate());
    const auto start = isPunchOn() || loop.has_value() ? range.getStart() : edit.getTransport().getTimeWhenStarted();
    for (size_t i = 0; i < adding.size(); ++i)   // by index: add() looks the track up in the same list
    {
        auto* track = te::findAudioTrackForID (edit, adding[i].track);
        // The input may have gone with its device.
        const auto played = adding[i].input != nullptr && edit.getAllInputDevices().contains (adding[i].input) ? adding[i].input->getRecordingNotes (adding[i].track) : nullptr;
        juce::MidiMessage m;
        while (played != nullptr && played->pop (m))
        {
            auto time = te::TimePosition::fromSeconds (m.getTimeStamp()) - latency;
            const auto early = (start - time).inSeconds();
            if (track == nullptr || early > takes::earlySeconds)   // in the count-in, or before the punch
                continue;
            time = std::max (time, start);
            if (isPunchOn() && ! m.isNoteOff() && time >= range.getEnd())
                continue;
            add (*track, m, isPunchOn() ? std::min (time, range.getEnd()) : time);
        }
    }
}

//==============================================================================
juce::Array<te::Clip*> Recorder::addToPattern (te::AudioTrack& track, te::MidiClip& played)
{
    struct Hit { int pitch, velocity; te::TimeRange time; };
    std::vector<Hit> hits;
    for (const auto* note : played.getSequence().getNotes())
        hits.push_back ({ note->getNoteNumber(), note->getVelocity(), note->getEditTimeRange (played) });
    played.removeFromParent();
    juce::Array<te::Clip*> into;
    if (hits.empty())
        return into;

    const auto& transport = edit.getTransport();
    const auto round = transport.getLoopRange();
    auto first = hits.front().time.getStart();
    for (const auto& hit : hits)
        first = std::min (first, hit.time.getStart());
    for (const auto& hit : hits)
    {
        auto shift = te::TimeDuration();
        if (! transport.isPlaying())   // no beat to place it by: from the playhead on (DRAFT)
            shift = transport.getPosition() - first;
        else if (transport.looping.get() && hit.time.getStart() < round.getStart() && round.getLength() > te::TimeDuration())   // played a round or more ago
            shift = round.getLength() * std::ceil ((round.getStart() - hit.time.getStart()) / round.getLength());
        const auto from = hit.time.getStart() + shift;
        if (from < te::TimePosition())
            continue;
        addNote (track, hit.pitch, hit.velocity, from, hit.time.getEnd() + shift);
        if (auto* clip = clipFor (track, from))
            into.addIfNotAlreadyThere (clip);
    }
    return into;
}

juce::Array<te::Clip*> Recorder::capture()
{
    juce::Array<te::Clip*> made;
    if (isAnythingRecording (edit))
        return made;
    edit.getUndoManager().beginNewTransaction();
    loop.reset();
    for (auto* input : edit.getAllInputDevices())
    {
        if (! input->getInputDevice().isMidi())   // Tracktion keeps played audio too, but can't place it without its own project files
            continue;
        for (const auto id : input->getTargets())
            aboutToFinish (id);
        for (auto* clip : input->applyRetrospectiveRecord (true))
            if (auto* track = clip != nullptr ? dynamic_cast<te::AudioTrack*> (clip->getTrack()) : nullptr)
            {
                // Stopped near the song's start, Tracktion puts it as far on as it has been listening.
                if (const auto playhead = edit.getTransport().getPosition(); ! edit.getTransport().isPlaying() && clip->getPosition().getStart() > playhead)
                    clip->setStart (playhead, false, true);
                if (auto* midi = dynamic_cast<te::MidiClip*> (clip); midi != nullptr && isBeatTrack (*track))
                {
                    made.addArray (addToPattern (*track, *midi));
                    continue;
                }
                juce::ReferenceCountedArray<te::Clip> one;
                one.add (clip);
                made.addArray (finished (track->itemID, one));
            }
    }
    before.clear();
    return made;
}
} // namespace wwd
