#include "Transport.h"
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
    transport.play (false);
}

void Transport::jumpTo (te::TimePosition time)
{
    auto& transport = edit.getTransport();
    if (transport.isRecording())
        return;
    playStart = time;
    transport.setPosition (playStart);
}

void Transport::toggleRecord()
{
    if (isRecording())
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

    switch (storage.getStopBehaviour())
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
    if (transport.isRecording())   // the passes are being counted round it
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

void setLoop (te::Edit& edit, te::TimeRange range)
{
    if (edit.getTransport().isRecording())
        return;
    edit.getTransport().setLoopRange (range);
    edit.getTransport().looping = true;
    edit.markAsChanged();
}
} // namespace wwd
