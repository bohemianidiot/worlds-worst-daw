#pragma once

#include "AudioEngine.h"

namespace wwd
{
/** Play/stop for one Edit, with the Stop-behaviour preference:
    - returnToPlayStart: Stop goes back to where Play began.
    - stayWhereStopped:  Stop stays put; Stop again while stopped goes to the start.
    - returnToStart:     Stop goes to the song's start.
    Message thread only. */
class Transport
{
public:
    Transport (te::Edit&, AppPropertyStorage&);

    void play();
    void stop();
    void togglePlay()               { isPlaying() ? stop() : play(); }
    bool isPlaying() const          { return edit.getTransport().isPlaying(); }

    /** Home: the playhead to the start of the song; playing carries on from there (and Stop returns there). Does
        nothing while recording. */
    void toStart();

    /** Records onto armed tracks from the playhead (beat tracks too); while recording, stops (keeping the takes). */
    void toggleRecord();
    bool isRecording() const        { return edit.getTransport().isRecording(); }

private:
    te::Edit& edit;
    AppPropertyStorage& storage;
    te::TimePosition playStart;
};

/** The song's loop (docs/systems/arrangement.md, "Loop"): on or off. Turning it on with no range yet sets 4 bars from
    the bar the playhead is in. Not undoable: it's a playback setting, like the playhead; but it marks the song changed,
    so it's saved (timeline.md "The loop"). Neither this nor setLoop does
    anything while recording (Rec turns Loop off). */
void toggleLoop (te::Edit&);

/** Sets the loop range and turns Loop on. */
void setLoop (te::Edit&, te::TimeRange);
} // namespace wwd
