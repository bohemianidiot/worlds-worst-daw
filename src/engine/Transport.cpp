#include "Transport.h"
#include "Timeline.h"
#include "AppSettings.h"
#include "Beat.h"

namespace wwd
{
Transport::Transport (te::Edit& e, AppPropertyStorage& s, Recorder& r) : edit (e), storage (s), recorder (r) {}

void Transport::play()
{
    if (edit.isRendering())   // an export has the song's devices (export.md)
        return;
    auto& transport = edit.getTransport();
    playStart = transport.getPosition();
    if (const auto from = storage.get (settings::playFrom); from != PlayFrom::playhead && ! transport.isPlaying())
    {
        auto line = edit.tempoSequence.toBarsAndBeats (playStart + te::TimeDuration::fromSeconds (1.0e-6));   // on a line already: that one
        line.beats = te::BeatDuration::fromBeats (from == PlayFrom::bar ? 0.0 : std::floor (line.beats.inBeats()));
        playStart = std::max (te::TimePosition(), edit.tempoSequence.toTime (line));
        transport.setPosition (playStart);
    }
    transport.play (false);
}

void Transport::jumpTo (te::TimePosition time)
{
    if (edit.getTransport().isRecording())
        return;
    playStart = time;
    movePlayhead (edit, time);
}

void movePlayhead (te::Edit& edit, te::TimePosition time)
{
    if (edit.getTransport().isRecording())
        return;
    if (auto* cells = CellRecorder::of (edit))
        cells->endNow();
    edit.getTransport().setPosition (time);
}

void Transport::tapTempo (double now)
{
    if (isRecording())
        return;
    const auto bpm = taps.tap (now);
    if (! bpm)
        return;
    setTapped (edit, taps, now, "Tap tempo", [&] { setTempoAt (edit, edit.getTransport().getPosition(), std::round (*bpm * 10.0) / 10.0); });
}

void setTapped (te::Edit& edit, TapTempo& taps, double now, const juce::String& step, const std::function<void()>& set)
{
    auto& um = edit.getUndoManager();
    if (taps.count (now) > TapTempo::enough && taps.changedSong && um.getUndoDescription() == step)
        um.undo();
    um.beginNewTransaction (step);
    set();
    taps.changedSong = um.getNumActionsInCurrentTransaction() > 0;
}

void Transport::toggleRecord()
{
    if (edit.getTransport().isRecording())   // a take into a cell ends as this begins
    {
        stop();
        return;
    }
    if (edit.isRendering())
        return;

    playStart = edit.getTransport().getPosition();
    recorder.start();
}

void Transport::stop()
{
    auto& transport = edit.getTransport();
    const bool wasPlaying = transport.isPlaying();
    recorder.stop();   // first, so a loop's passes are cut into takes
    transport.stop (false, false);
    if (onStopped != nullptr)
        onStopped();

    switch (storage.get (settings::stopBehaviour))
    {
        case StopBehaviour::returnToPlayStart:
            if (wasPlaying)
                transport.setPosition (playStart);
            break;
        case StopBehaviour::stayWhereStopped:
            if (! wasPlaying)
                transport.setPosition (te::TimePosition());
            break;
        case StopBehaviour::returnToStart:
            transport.setPosition (te::TimePosition());
            break;
    }
}
//==============================================================================
void toggleLoop (te::Edit& edit)
{
    auto& transport = edit.getTransport();
    if (isAnythingRecording (edit))   // the passes are being counted round it
        return;
    if (! transport.looping.get() && transport.getLoopRange().getLength() <= te::TimeDuration())
    {
        auto& tempo = edit.tempoSequence;
        auto bar = tempo.toBarsAndBeats (transport.getPosition());
        bar.beats = {};
        const auto start = tempo.toTime (bar);
        bar.bars += 4;   // DRAFT
        transport.setLoopRange ({ start, tempo.toTime (bar) });
    }
    transport.looping = ! transport.looping.get();
    edit.markAsChanged();   // not an undo step, but saved with the song (timeline.md "The loop")
}

void toggleLoop (te::Edit& edit, te::TimeRange selected)
{
    edit.getTransport().looping.get() || selected.isEmpty() ? toggleLoop (edit) : setLoop (edit, selected);
}

void setLoop (te::Edit& edit, te::TimeRange range)
{
    if (isAnythingRecording (edit))
        return;
    edit.getTransport().setLoopRange (range);
    edit.getTransport().looping = true;
    edit.markAsChanged();
}

bool loopsOver (te::Edit& edit, te::TimeRange range)
{
    const auto now = edit.getTransport().getLoopRange();
    return edit.getTransport().looping.get() && ! range.isEmpty() && std::abs ((now.getStart() - range.getStart()).inSeconds()) < 0.001
           && std::abs ((now.getEnd() - range.getEnd()).inSeconds()) < 0.001;
}

void toggleLoopOver (te::Edit& edit, te::TimeRange range)
{
    loopsOver (edit, range) ? toggleLoop (edit) : setLoop (edit, range);
}

double tempoNow (te::Edit& edit) { return edit.tempoSequence.getBeatsPerSecondAt (edit.getTransport().getPosition()) * 60.0; }

BeatClock::BeatClock (te::Edit& e) : edit (e) { edit.addModifierTimer (*this); }
BeatClock::~BeatClock()                         { edit.removeModifierTimer (*this); }

void BeatClock::updateStreamTime (te::TimePosition songTime, int)
{
    const auto now = edit.engine.getDeviceManager().getCurrentStreamTime();   // this block's start: it moves on at the end
    if (std::exchange (block, now) != now)   // a block the loop goes round in comes in two parts
        offset = now - songTime.inSeconds();
}

double BeatClock::nextBeatHeard() const
{
    auto& transport = edit.getTransport();
    const auto* context = transport.getCurrentPlaybackContext();
    if (! transport.isPlaying() || context == nullptr)
        return -1.0;
    constexpr auto margin = 0.03;   // the player hears of it a block or two from now
    const auto now = edit.engine.getDeviceManager().getCurrentStreamTime();
    const auto beatAfter = [this] (double time)
    {
        const auto beat = edit.tempoSequence.toBeats (te::TimePosition::fromSeconds (time)).inBeats();
        return edit.tempoSequence.toTime (te::BeatPosition::fromBeats (std::ceil (beat - 1.0e-6))).inSeconds();
    };
    auto heard = now - offset - context->getLatencySamples() / context->getSampleRate();   // of the song, now
    const auto loop = transport.getLoopRange();
    const auto start = loop.getStart().inSeconds(), end = loop.getEnd().inSeconds();
    const auto looping = transport.looping && end > start;
    if (looping && heard >= end && heard - (end - start) >= start)
        heard -= end - start;
    auto wait = beatAfter (heard + margin) - heard;
    if (looping && heard < end && wait >= end - heard)
        wait = end - heard + beatAfter (start) - start;
    return now + wait;
}
} // namespace wwd
