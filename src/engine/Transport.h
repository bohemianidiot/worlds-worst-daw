#pragma once

#include "AudioEngine.h"

namespace wwd
{
/** Play/stop for one Edit, with the Stop-behaviour preference:
    - returnToPlayStart: Stop goes back to where Play began.
    - stayWhereStopped:  Stop stays put; Stop again while stopped goes to the start.
    Message thread only. */
class Transport
{
public:
    Transport (te::Edit&, AppPropertyStorage&);

    void play();
    void stop();
    void togglePlay()               { isPlaying() ? stop() : play(); }
    bool isPlaying() const          { return edit.getTransport().isPlaying(); }

private:
    te::Edit& edit;
    AppPropertyStorage& storage;
    te::TimePosition playStart;
};
} // namespace wwd
