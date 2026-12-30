#pragma once

#include "LoopTempo.h"
#include "Recorder.h"

namespace wwd
{
/** When the song's beats are heard, in the device's stream time (DeviceManager::getCurrentStreamTime), for sounds played
    beside the song. The engine tells it the song's time at the start of every block, on the audio thread, where the two
    can be compared exactly. */
class BeatClock final : private te::ModifierTimer
{
public:
    explicit BeatClock (te::Edit&);
    ~BeatClock() override;

    /** The next beat's time, the song's loop and its devices' latency counted; negative while it's stopped. Message thread. */
    double nextBeatHeard() const;

private:
    te::Edit& edit;
    std::atomic<double> offset { 0.0 };   // the device's time less the song's
    double block = -1.0;                  // audio thread: the last one's start

    void updateStreamTime (te::TimePosition, int) override;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BeatClock)
};

/** Play/stop for one Edit, with the Stop-behaviour preference:
    - returnToPlayStart: Stop goes back to where Play began.
    - stayWhereStopped:  Stop stays put; Stop again while stopped goes to the start.
    - returnToStart:     Stop goes to the song's start.
    Message thread only. */
class Transport
{
public:
    Transport (te::Edit&, AppPropertyStorage&, Recorder&);

    void play();
    void stop();
    void togglePlay()               { isPlaying() ? stop() : play(); }
    /** Runs as Stop stops, once takes are in and before the playhead goes back: a jam being recorded ends here. */
    std::function<void()> onStopped;
    bool isPlaying() const          { return edit.getTransport().isPlaying(); }

    /** The playhead to `time` (Home: the song's start; a marker): playing carries on from there, and Stop returns there in
        Return-to-play-start mode. Does nothing while recording. */
    void jumpTo (te::TimePosition);

    /** Records onto armed tracks from the playhead (beat tracks too), as the Recorder does it; while recording, stops
        (keeping the takes). */
    void toggleRecord();
    bool isRecording() const        { return isAnythingRecording (edit); }

    /** One tap, at `now` in seconds (audio-engine.md "Transport and metronome"): from the fourth, the tempo at the
        playhead follows, one undo step for a run. Nothing while recording. */
    void tapTempo (double now);
    /** Taps so far in this run, 0 once they've stopped. */
    int tapCount (double now) const     { return taps.count (now); }

private:
    te::Edit& edit;
    AppPropertyStorage& storage;
    Recorder& recorder;
    te::TimePosition playStart;
    TapTempo taps;
};

/** Moves the playhead by hand: every click, drag and jump comes through here. Nothing while the timeline records. A take
    into a cell can't go on across it, so it ends first, keeping what was played: moved under one, Tracktion would take
    its sound for one that never began and delete it. */
void movePlayhead (te::Edit&, te::TimePosition);

/** A tempo from `taps`, `set` as the undo step `step`. The taps of one run are one step: each takes back the last one's first, if
    that made one and nothing was done since. */
void setTapped (te::Edit&, TapTempo& taps, double now, const juce::String& step, const std::function<void()>& set);

/** The tempo where the playhead is, in quarter notes a minute as ClipTime counts them. */
double tempoNow (te::Edit&);

/** The song's loop (docs/systems/arrangement.md, "Loop"): on or off. Turning it on with no range yet sets 4 bars from
    the bar the playhead is in. Not undoable: it's a playback setting, like the playhead; but it marks the song changed,
    so it's saved (timeline.md "The loop"). Neither this nor setLoop does
    anything while recording. */
void toggleLoop (te::Edit&);

/** What the Loop button does: on, it goes round `selected`, or with nothing selected as above. */
void toggleLoop (te::Edit&, te::TimeRange selected);

/** Sets the loop range and turns Loop on. */
void setLoop (te::Edit&, te::TimeRange);
/** "Loop playback" (timeline.md "The loop"): the loop goes round `range` and turns on; when it's there already, it turns off. */
void toggleLoopOver (te::Edit&, te::TimeRange);
bool loopsOver (te::Edit&, te::TimeRange);
} // namespace wwd
