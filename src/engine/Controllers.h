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
/** "Pitch bend", "Mod wheel", "CC 74: Sound Controller 5". */
juce::String laneKindName (int kind);
/** The lane choosers' items, in order (DRAFT): Velocity, Release (the stalk lane's), then Pitch bend, Mod wheel,
    Expression, Sustain, Channel pressure; then any CC by number. */
const std::vector<int>& mainLaneKinds();

/** The controller kinds this clip has events of (no aftertouch or program changes: not lanes). */
juce::Array<int> controllerKindsIn (te::MidiClip&);

/** Velocity or Release: each note's own value, drawn as stalks. */
bool isStalkLane (int kind);

/** The lanes a clip opens with until its own are chosen (Properties, Settings ▸ View). */
struct LaneDefaults { bool velocity = true, withData = true; };
/** The lanes under the clip's notes, top to bottom, Velocity and Release among them (a view choice saved on the clip,
    `wwdLaneOrder`, not an undo step). A clip that never chose: Velocity, then every controller it has, by `LaneDefaults`.
    A song from before 9.14 kept its controller lanes alone (`wwdControllerLanes`): they open under Velocity. */
juce::Array<int> shownLanes (te::MidiClip&, LaneDefaults = {});
void setShownLanes (te::MidiClip&, const juce::Array<int>&);
/** Whether the clip has its own list (else `LaneDefaults` decide). */
bool hasChosenLanes (const te::MidiClip&);

/** How one controller lane behaves in this clip (properties-portal.md "A lane"), saved with it (`wwdLane<kind>`); each
    change joins the caller's undo step. */
struct LaneOptions
{
    bool resetAtEnd = false;       // its value goes back to the default just before the clip ends
    bool newLinesStep = false;     // a point added by hand holds its value until the next (else a straight line)
    enum class Values { number, percent, onOff } values = Values::number;   // how its values read (pitch bend: always semitones)
    bool operator== (const LaneOptions&) const = default;
};
/** A kind's usual options: pitch bend, mod wheel, expression and sustain reset; sustain reads On or Off. */
LaneOptions usualLaneOptions (int kind);
LaneOptions laneOptions (const te::MidiClip&, int kind);
void setLaneOptions (te::MidiClip&, int kind, LaneOptions);
/** Whether a clip property is a lane's options (playback restarts when they change, as for a groove). */
bool isLaneOptionsProperty (const juce::Identifier&);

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
    /** A typed value as `text` reads it (semitones, 0-127, a percentage, On or Off) in lane units; nothing when it isn't one. */
    std::optional<float> parse (const juce::String&) const;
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

/** Pitch bend's snap to centre while drawing: a value `within` this much of the lane's height (0: off) goes to centre. */
float snapToCentre (int kind, float value, float within);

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

/** Each controller lane as the clip plays it inside `song` (song beats), as points counted from its start, to write into
    another clip: once per repeat, and back to its default at the end if it resets. */
std::map<int, CurvePoints> controllersAsPlayed (te::MidiClip&, juce::Range<double> song);

/** What playback sends for the clip's controllers (midi-tools.md "Playback"), written into `played`, a copy of the
    list that plays (its looped sequence when it loops), whose `shown` beats are what the clip shows: each lane starts
    at its value where the clip (or each repeat of its loop) starts, ramps between points along their curves (a value
    every 1/64 beat or per value change, whichever is fewer), and those that reset (LaneOptions) go back to their
    defaults just before the clip ends. Message thread. */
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
