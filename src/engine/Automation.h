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
        /* For a control with modulation, which Tracktion writes as played: what the hand set, and when, to write
           instead (modulation.md: a lane sets the knob and modulation adds to it). */
        std::map<double, float> hand;
        double last = 0.0;
        float rest = 0.0f;        // its setting before the pass
    };
    std::map<te::AutomatableParameter*, Pass> passes;
    std::map<te::AutomatableParameter*, float> settings;   // each modulated control's own, for `rest`
    juce::ReferenceCountedArray<te::AutomatableParameter> watched;
    static float valueBefore (te::AutomatableParameter&, const Pass&, te::TimePosition);
    void watchParameters();
    void unwatchParameters();
    void curveHasChanged (te::AutomatableParameter&) override {}
    void recordingStatusChanged (te::AutomatableParameter&) override;
    void parameterChanged (te::AutomatableParameter&, float) override;
    static void writeHand (te::AutomatableParameter&, const Pass&);
};

/** The controls a lane can automate: every parameter of a device in a track's own chain (not a clip's plugins or
    a macro), for "Automate a control" (automation.md). */
juce::Array<te::AutomatableParameter*> laneControls (te::Edit&);

/** Values as the lane draws them (0..1 over the parameter's range) and back. */
float toLane (te::AutomatableParameter&, float value);
float fromLane (te::AutomatableParameter&, float laneValue);

/** The parameter's points as Tracktion keeps them (times in seconds, values in the parameter's range). */
AutomationPoints pointsOf (te::AutomatableParameter&);

/** A new point (value in the parameter's range); returns its index. */
int addPoint (te::AutomatableParameter&, te::TimePosition, float value);

//==============================================================================
// Curve lanes (automation.md "The lane shape", midi-tools.md "Curves"): one set of point edits over any lane.

/** How far apart two points nearly at one time go (a Step shape's held point before the next, a duplicate's gap with
    the grid off): 1 ms on automation, 1/1000 beat on a controller lane. */
constexpr double laneHair = 0.001;

/** A point on a curve lane: time in the lane's own unit (seconds for track automation, the clip's content beats for a
    controller lane), value in lane units (0..1), and the bend of the segment after it (-0.5..0.5, Tracktion's
    one-handle Bezier). `step`: the segment after it holds this value and jumps at the next point (recorded controller
    data; automation curves have no steps). */
struct CurvePoint
{
    double time = 0.0;
    float value = 0.0f, curve = 0.0f;
    bool step = false;
    bool operator== (const CurvePoint&) const = default;
};
using CurvePoints = std::vector<CurvePoint>;

/** A handle to one lane's points. Its methods are const because they edit what it points at (a parameter's curve, a
    clip's events), not the handle, so a lane made on the spot (`ParameterLane (gain)`) can be passed to the edits below. Every edit joins the
    caller's undo step. Points are kept in time order. */
class CurveLane
{
public:
    virtual ~CurveLane() = default;
    virtual CurvePoints points() const = 0;
    /** Adds a point; returns its index. */
    virtual int add (CurvePoint) const = 0;
    virtual void remove (juce::Array<int> indices) const = 0;
    /** Sets a point (its time kept between its neighbours by the caller, so indices stay). */
    virtual void set (int index, CurvePoint) const = 0;
    /** The value as the lane's control spells it: "-6.0 dB", "64", "+1.5 st". */
    virtual juce::String text (float value) const = 0;
    /** What "Reset to default" sets (lane units); none: the item is off. */
    virtual std::optional<float> defaultValue() const = 0;
    /** What the right-click's reset is called ("Reset to centre" for pitch bend). */
    virtual juce::String resetName() const { return "Reset to default"; }
    /** Whether a point's `step` is stored (controller lanes). Without it, a Step shape adds a point `laneHair` before the next. */
    virtual bool holdsSteps() const { return false; }
    /** The lane's value at `time` (lane units): what plays (its default with no points). */
    virtual float valueAt (double time) const;
    /** A segment's value at `time`: segmentValue's maths, or the parameter's own curve. */
    virtual float segmentAt (const CurvePoint& from, const CurvePoint& to, double time) const;
    virtual bool isOn() const { return true; }
    /** Where the lane stops: moved points stop there and pasted ones past it are left out (a note's line ends with its note). */
    virtual double endTime() const { return std::numeric_limits<double>::max(); }
    virtual juce::UndoManager& undo() const = 0;
    /** Names the lane (the same for every handle to it), so a view can tell which lane it last worked in. */
    virtual juce::String id() const = 0;
};

/** Track automation: a parameter's curve, in seconds. Made from a parameter wherever a lane is asked for. */
class ParameterLane final : public CurveLane
{
public:
    explicit ParameterLane (te::AutomatableParameter& p) : param (&p) {}
    te::AutomatableParameter& parameter() const { return *param; }

    CurvePoints points() const override;
    int add (CurvePoint) const override;
    void remove (juce::Array<int>) const override;
    void set (int, CurvePoint) const override;
    juce::String text (float) const override;
    std::optional<float> defaultValue() const override;
    float valueAt (double) const override;   // Tracktion's own curve, in the parameter's units
    float segmentAt (const CurvePoint&, const CurvePoint&, double time) const override { return valueAt (time); }
    bool isOn() const override;
    juce::UndoManager& undo() const override;
    juce::String id() const override { return laneIdOf (*param); }

private:
    te::AutomatableParameter::Ptr param;
};

/** How far a segment bends, either way (Tracktion's curve: 0 straight, 0.5 the corner as the Bezier's control point,
    past it the ends pull in towards a hard corner at 1, which is Stephen's call, 9.9 i: "allow it to go 100%"). */
inline constexpr float maxCurve = 1.0f;

/** A straight or bent segment's value at `time` (lane units), with Tracktion's curve maths; flat outside it. */
float segmentValue (const CurvePoint& from, const CurvePoint& to, double time);
/** The points' value at `time`: the first's before it, the last's after it. */
float valueAt (const CurvePoints&, double time);
/** Where a segment's bend handle sits: its curve's middle (the Bezier at half way). */
CurvePoint handleOf (const CurveLane&, const CurvePoints&, int index);

/** Sets the points at `indices` to the lane's default (0 dB, centre, a plugin's own); no default: unchanged. */
void resetPoints (const CurveLane&, const juce::Array<int>& indices);

/** Moves the points at `indices` (sorted) of a lane that was `from` when the drag began, by `time` and by `laneDelta`
    (0..1). Times move together and stop at the unselected neighbours and at 0, so the points keep their order and
    indices; each value stops at 0..1. */
void movePoints (const CurveLane&, const CurvePoints& from, const juce::Array<int>& indices, double time, float laneDelta);

/** The bend of the segment after point `index`: -0.5..0.5, 0 straight (a step becomes a bend). */
void setCurve (const CurveLane&, int index, float curve);

/** Bends the segment after point `index` from `curveFrom` by `laneDelta` (an Alt-drag or the bend handle): up raises
    its middle, down lowers it, whichever way the segment slopes. A flat or zero-length segment doesn't bend. */
void bendSegment (const CurveLane&, int index, float curveFrom, float laneDelta);

/** A segment's shape (right-click a segment, midi-tools.md): built from points and bends, nothing new stored.
    Straight: no bend. Bend: bent up (as a drag up on the handle would). S-curve: a point at the middle, the halves bent
    opposite ways. Step: holds the first value until the next point (a stored step, or a point 1 ms before it). */
enum class Shape { straight, bend, sCurve, step };
void setShape (const CurveLane&, int index, Shape);

/** Copied points: times from 0 (the first copied point), values in lane units, and the span they cover. Each lane
    editor keeps its own (automation lanes count seconds, controller lanes beats), so points paste between lanes of one kind. */
struct CurveClipboard
{
    CurvePoints points;
    double length = 0.0;
    bool isEmpty() const { return points.empty(); }
};
CurveClipboard copyPoints (const CurveLane&, const juce::Array<int>& indices);

/** Puts copied points at `at`, replacing the lane's points over the span they cover; returns their indices. */
juce::Array<int> pastePoints (const CurveLane&, const CurveClipboard&, double at);
/** Replaces the lane's points over the span `placed` covers with them (in time order); returns their indices. On a lane
    that can't hold a step, one becomes a point `laneHair` before the next, as a Step shape does. */
juce::Array<int> replacePoints (const CurveLane&, const CurvePoints& placed);
/** What replacePoints would leave, without touching the lane: `lane`'s points outside `placed`'s span, and `placed`,
    in time order (a Draw drag's preview). */
CurvePoints replacedPoints (const CurvePoints& lane, const CurvePoints& placed);
} // namespace wwd
