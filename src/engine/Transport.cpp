#include "Transport.h"
#include "Beat.h"

namespace wwd
{
Transport::Transport (te::Edit& e, AppPropertyStorage& s) : edit (e), storage (s) {}

void Transport::play()
{
    auto& transport = edit.getTransport();
    playStart = transport.getPosition();
    transport.play (false);
}

void Transport::toggleRecord()
{
    if (isRecording())
    {
        stop();
        return;
    }

    auto& transport = edit.getTransport();
    playStart = transport.getPosition();
    setBeatTracksArmed (edit, false);   // beat tracks don't record (yet); Stop arms them again for the keys
    transport.record (false);
}

void Transport::stop()
{
    auto& transport = edit.getTransport();
    const bool wasPlaying = transport.isPlaying();
    transport.stop (false, false);
    setBeatTracksArmed (edit, true);

    if (storage.getStopBehaviour() == StopBehaviour::returnToPlayStart)
    {
        if (wasPlaying)
            transport.setPosition (playStart);
    }
    else if (! wasPlaying)
    {
        transport.setPosition (te::TimePosition());
    }
}
} // namespace wwd
