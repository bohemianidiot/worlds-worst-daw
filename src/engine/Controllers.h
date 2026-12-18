#pragma once

#include "Automation.h"

namespace wwd
{
/** Controller lanes (docs/systems/midi-tools.md "Controller lanes", 9.4c): a MIDI clip's pitch bend, mod wheel, CCs
    and channel pressure as curve lanes under its notes. Points are Tracktion's controller events in the clip's
    sequence (CONTROL), in content beats, with our `wwdCurve` property for the segment after each (absent: a step, so
    recorded and older data play as before). Playback ramps between them in the playback sequence. No UI here. */

/** What a lane under the notes shows: Velocity and Release are each note's values (stalks), every other kind a
    controller type as Tracktion numbers them (a CC 0-127, pitchWheelType, channelPressureType). */
namespace lanes
{
constexpr int velocity = -1, release = -2;
constexpr int pitchBend = te::MidiControllerEvent::pitchWheelType;
constexpr int pressure = te::MidiControllerEvent::channelPressureType;
constexpr int modWheel = 1, expression = 11, sustain = 64;
} // namespace lanes

bool isControllerLane (int kind);
/** "Pitch bend", "Mod wheel", "CC 74: Sound Controller 5"; `shortName` for the narrow header: "Bend", "Mod", "CC 74". */
juce::String laneKindName (int kind);
juce::String laneShortName (int kind);
/** The lane choosers' items, in order (DRAFT): Velocity, Release (the stalk lane's), then Pitch bend, Mod wheel,
    Expression, Sustain, Channel pressure; then any CC by number. */
const std::vector<int>& mainLaneKinds();

/** The controller kinds this clip has events of (no aftertouch or program changes: not lanes). */
juce::Array<int> controllerKindsIn (te::MidiClip&);

/** The controller lanes shown under the clip's notes and its velocity lane, top to bottom (a view choice saved on the
    clip, `wwdControllerLanes`, not an undo step). A clip that never chose: every controller it has. */
juce::Array<int> shownControllerLanes (te::MidiClip&, bool openThoseWithData = true);
void setShownControllerLanes (te::MidiClip&, const juce::Array<int>&);

/** The semitones a pitch-bend lane shows at its top (a display only: the synth sets its own range). DRAFT 2. One undo
    step's worth, joining the caller's. */
int bendRange (const te::MidiClip&);
void setBendRange (te::MidiClip&, int semitones);

/** A controller's raw value (Tracktion's: 14-bit pitch bend, a CC's value << 7) in lane units (0..1) and back. */
float toLaneValue (int kind, int raw);
int fromLaneValue (int kind, float value);
/** Where a value starts and returns to: pitch bend's centre, expression full, the rest 0 (lane units). */
float laneDefault (int kind);

/** One controller kind of a clip as a curve lane. Times are the clip's content beats. */
class ControllerLane final : public CurveLane
{
public:
    ControllerLane (te::MidiClip&, int kind);
    int kind() const { return type; }

    CurvePoints points() const override;
    int add (CurvePoint) const override;
    void remove (juce::Array<int>) const override;
    void set (int, CurvePoint) const override;
    juce::String text (float) const override;
    std::optional<float> defaultValue() const override { return laneDefault (type); }
    juce::String resetName() const override { return type == lanes::pitchBend ? "Reset to centre" : "Reset to default"; }
    bool holdsSteps() const override { return true; }
    juce::UndoManager& undo() const override;
    juce::String id() const override { return clip->itemID.toString() + "/" + juce::String (type); }

private:
    te::MidiClip::Ptr clip;
    int type;
    std::vector<te::MidiControllerEvent*> events() const;   // this kind's, in time order
};

/** Pitch bend's snap to centre while drawing: within 3% of the lane (DRAFT), a value goes to centre. */
float snapToCentre (int kind, float value);

/** The Draw tool's shapes in a lane (midi-tools.md, DRAFT list; Pro Tools' Pencil): Free follows the mouse, Line runs
    straight from the press to the mouse, Sine eases from one end's value to the other's each grid step and back the next, Triangle, Square and Random change value once per grid step. */
enum class PenShape { free, line, sine, triangle, square, random };
const std::vector<std::pair<PenShape, const char*>>& penShapes();
/** Whether the shape's points depend on the step width: Sine, Triangle, Square and Random; Free and Line do not. */
bool penUsesStep (PenShape);

/** The points a Draw drag lays from the press to the mouse now: `path` is the mouse's (time, value) samples in the
    order it moved (Free uses them all, thinned; the others its first and last); `step` the grid step (0: off, a 1/16). Triangle alternates the two ends' values with straight segments, Square with steps, Random picks
    a value between them at each step (the same for the same `seed`). In time order, spanning the drag. */
CurvePoints penPoints (PenShape, const CurvePoints& path, double step, juce::int64 seed);

/** What playback sends for the clip's controllers (midi-tools.md "Playback"), written into `played`, a copy of the
    list that plays (its looped sequence when it loops), whose `shown` beats are what the clip shows: each lane starts
    at its value where the clip (or each repeat of its loop) starts, ramps between points along their curves (a value
    every 1/64 beat or per value change, whichever is fewer), and pitch bend, mod wheel and expression go back to their
    defaults (and sustain lifts) just before the clip ends. Message thread. */
void writeControllerPlayback (te::MidiList& played, te::MidiClip&, juce::Range<double> shown);

/** After a take: each controller's dense recorded events thinned (values that barely move dropped; held values,
    the last one and returns to the default kept). Returns how many went. Joins the caller's undo step. */
int thinControllers (te::MidiClip&);

/** A time selection carries the clip's controller points (midi-tools.md "One selection"), each joining the
    caller's undo step. Beats are content beats. */
using ControllerClipboard = std::map<int, CurveClipboard>;
void deleteControllers (te::MidiClip&, juce::Range<double>);
ControllerClipboard copyControllers (te::MidiClip&, juce::Range<double>);
void pasteControllers (te::MidiClip&, const ControllerClipboard&, double at);
/** Scales the points in `from` to `to`, holding the edge that doesn't move (as stretchSpan does notes). */
void stretchControllers (te::MidiClip&, juce::Range<double> from, juce::Range<double> to);
/** A time selection's points moved by `beats` (midi-tools.md 9.6), replacing what was where they land. */
void moveControllers (te::MidiClip&, juce::Range<double> from, double beats);
} // namespace wwd
