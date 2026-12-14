#pragma once

#include "AudioEngine.h"

namespace wwd
{
/** Track automation (docs/systems/automation.md): a lane is one parameter's curve (Tracktion's AutomationCurve,
    saved in its plugin's state), shown in a row under its track. Point values are in the parameter's own range; the
    lane draws them normalised. Every edit joins the caller's undo step. */

using AutomationPoint = te::AutomationCurve::AutomationPoint;
using AutomationPoints = std::vector<AutomationPoint>;

/** "<plugin item ID>:<parameter ID>": how a lane is named in the song (`wwdLanes`) and in the selection. */
juce::String laneIdOf (te::AutomatableParameter&);
te::AutomatableParameter* findLane (te::Edit&, const juce::String& laneId);

/** What a track's lanes can show, in the chooser's order: Volume and Pan (the fader's), sends' levels, then each
    device's shown parameters (a plugin's pinned ones) and any other parameter that has points. */
juce::Array<te::AutomatableParameter*> automatableParameters (te::Track&);

/** The lane's name as its header shows it: "Volume", "Pan", "Send: Bus 1", "Utility: Gain". */
juce::String laneName (te::AutomatableParameter&);

/** A parameter has points and its lane is on: it plays its curve (the automated mark on its control). */
bool isAutomated (te::AutomatableParameter&);

/** The lanes shown under a track, in order (not undo steps: view choices that save with the song). The first time a
    track's lanes open they're every parameter with points, or Volume. */
juce::Array<te::AutomatableParameter*> shownLanes (te::Track&);
void setShownLanes (te::Track&, const juce::Array<te::AutomatableParameter*>&);
bool lanesOpen (te::Track&);
void setLanesOpen (te::Track&, bool open);

/** Show automation: opens the parameter's track's lanes, with a lane for it. */
void showLane (te::AutomatableParameter&);

/** A lane on or off (off: kept, not played): one undo step's worth, joining the caller's. */
bool isLaneOn (te::AutomatableParameter&);
void setLaneOn (te::AutomatableParameter&, bool on);

/** A track's automation mode (automation.md, 9.2; Tracktion's own, saved on the track; Main has one too). Read plays
    its lanes; while the song plays, Touch writes a control's moves from grab to release, Latch from the first move to
    Stop, Write every control from Play (then the track drops to Latch). Setting it is one undo step. */
te::AutomationMode modeOf (te::Track&);
void setMode (te::Track&, te::AutomationMode);
juce::String modeName (te::AutomationMode);
inline bool writes (te::AutomationMode m) { return m != te::AutomationMode::read; }

/** Starts a new undo step each time the song starts playing, so what a pass records from a controller (which has no
    grab and release to start one) undoes apart from the edit before it. One per open song. */
class AutomationPasses final : private juce::ChangeListener,
                                private te::AutomatableParameter::Listener
{
public:
    explicit AutomationPasses (te::Edit&);
    ~AutomationPasses() override;

    /** Finishes passes that Stop ended; the transport calls it (public for tests, which have no message loop). */
    void playStopped();

private:
    te::Edit& edit;
    bool playing = false;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    /* Returns to the lane as it was. Tracktion holds a released Touch at its last value and ramps on to the lane's
       next point, and a pass over an empty lane keeps its last value to the song's end. Like every DAW we studied,
       ours goes back: a Touch release over touchReturn (250 ms, DRAFT), a Stop on a lane that was empty at once. Each
       parameter's curve is copied when it starts recording. Watches every parameter, refreshed at each Play so devices
       added since are covered. */
    struct Pass
    {
        juce::ValueTree before;   // the curve before the pass (no points: the lane was empty)
        te::AutomationMode mode;
        bool stopped = false;     // Stop ended it (a release didn't)
    };
    std::map<te::AutomatableParameter*, Pass> passes;
    juce::ReferenceCountedArray<te::AutomatableParameter> watched;
    static float valueBefore (te::AutomatableParameter&, const Pass&, te::TimePosition);
    void watchParameters();
    void unwatchParameters();
    void curveHasChanged (te::AutomatableParameter&) override {}
    void recordingStatusChanged (te::AutomatableParameter&) override;
};

/** "Automate a control" (automation.md, Stephen's playtest 2026-12-14): while on, the next control moved (a knob, a
    fader, a control in a plugin's own window) opens its lane, and learning ends. Like MIDI learn, it doesn't care which
    plugin or UI the control lives in. A plugin's control counts when it's grabbed (a hosted plugin also reports
    values on its own: presets, its window opening); ours also when set (a wheel, a typed value). Automation playing
    never counts. Covers the controls on the song's tracks when it starts. One per song; on/off isn't saved.
    Listeners hear on, off and each control learnt. */
class LaneLearn final : public juce::ChangeBroadcaster,
                        private te::AutomatableParameter::Listener
{
public:
    explicit LaneLearn (te::Edit&);
    ~LaneLearn() override;

    void setActive (bool);
    bool isActive() const { return ! watched.isEmpty(); }

    /** The control learnt last, if it's still there (for the UI's notice). */
    te::AutomatableParameter* getLearnt() const { return learnt.get(); }

private:
    te::Edit& edit;
    juce::ReferenceCountedArray<te::AutomatableParameter> watched;
    te::AutomatableParameter::Ptr learnt;
    void learn (te::AutomatableParameter&);
    void curveHasChanged (te::AutomatableParameter&) override {}
    void parameterChangeGestureBegin (te::AutomatableParameter& p) override { learn (p); }
    void parameterChanged (te::AutomatableParameter&, float) override;
};

/** Values as the lane draws them (0..1 over the parameter's range) and back. */
float toLane (te::AutomatableParameter&, float value);
float fromLane (te::AutomatableParameter&, float laneValue);

AutomationPoints pointsOf (te::AutomatableParameter&);

/** A new point (value in the parameter's range); returns its index. */
int addPoint (te::AutomatableParameter&, te::TimePosition, float value);

/** Removes the points at `indices`. */
void removePoints (te::AutomatableParameter&, juce::Array<int> indices);

/** Sets the points at `indices` to the parameter's default (0 dB, centre, a plugin's own default); none: unchanged. */
void resetPoints (te::AutomatableParameter&, const juce::Array<int>& indices);

/** Moves the points at `indices` (sorted) of a curve that was `from` when the drag began, by `seconds` and by
    `laneDelta` in lane units (0..1). Times move together and stop at the unselected neighbours and at 0, so the
    points keep their order and indices; each value stops at the parameter's range. */
void movePoints (te::AutomatableParameter&, const AutomationPoints& from, const juce::Array<int>& indices, double seconds, float laneDelta);

/** The bend of the segment after point `index`: -0.5..0.5, 0 straight. */
void setCurve (te::AutomatableParameter&, int index, float curve);

/** Bends the segment after point `index` from `curveFrom` by `laneDelta` (an Alt-drag): up raises its middle, down
    lowers it, whichever way the segment slopes. A flat or zero-length segment doesn't bend. */
void bendSegment (te::AutomatableParameter&, int index, float curveFrom, float laneDelta);

/** Copied points: their times from 0 (the first copied point) and values in lane units (0..1, so they paste into any
    lane), and the span they cover. */
struct AutomationClipboard
{
    AutomationPoints points;
    double length = 0.0;
    bool isEmpty() const { return points.empty(); }
};
AutomationClipboard copyPoints (te::AutomatableParameter&, const juce::Array<int>& indices);

/** Puts copied points at `at`, replacing the lane's points over the span they cover; returns their indices. */
juce::Array<int> pastePoints (te::AutomatableParameter&, const AutomationClipboard&, te::TimePosition at);
} // namespace wwd
