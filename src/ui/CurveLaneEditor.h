#pragma once

#include "engine/Editing.h"
#include "engine/Automation.h"
#include "Actions.h"
#include "DragFeel.h"
#include "NoteToolOptions.h"
#include "Tools.h"

namespace wwd
{
/** Where a curve lane sits in its component: the area values are drawn in (0 at the bottom, 1 at the top), how far
    across the line runs, and time to x and back. */
struct LaneGeometry
{
    juce::Rectangle<float> area;
    float left = 0.0f, right = 0.0f;
    std::function<float (double)> toX;
    std::function<double (float)> toTime;

    float y (float value) const   { return area.getBottom() - value * area.getHeight(); }
    float value (float y) const   { return juce::jlimit (0.0f, 1.0f, (area.getBottom() - y) / std::max (1.0f, area.getHeight())); }
};

/** The curve-lane painter and gestures (automation.md "Drawing and editing points", midi-tools.md "Curves"), shared by
    the arrangement's automation lanes and the Notes panel's controller lanes, so both behave alike: double-click adds a
    point on the line (or deletes one, or straightens a bent segment), click selects, Ctrl/Shift-click adds, a drag on
    empty space boxes points, dragging moves them (Alt off the grid, Shift locks an axis, Ctrl fine), a segment drags
    up and down, Alt-drag or its bend handle bends it, right-click offers (in this order) Reset to default and the Edit
    actions on a point or a segment's Shape, then Paste and Clear lane, then the host's own items. With the Draw tool a
    drag draws with the pen, with Erase it wipes the points it crosses (tools.md); either shows what it will do and writes
    it once, on release: one undo step, and nothing meanwhile for a recording pass to join. The host hands over each lane
    as it's pressed or painted, and the tool in hand. */
class CurveLaneEditor
{
public:
    CurveLaneEditor (juce::Component& owner, Actions&, ActionScope&);

    /** What the host answers. `selectedIn`: the lane's selected points (none unless it's the selected lane).
        `select`: makes the lane the selected one with these points. `snap`: a time on the grid (the host lets Alt
        through). `snapValue`: a value as a drag puts it (pitch bend's centre), optional. `movePlayhead`: a click on
        empty lane space (`free`: with Alt, exactly there). `laneMenuItems`: the host's items at the end of a lane's right-click. */
    std::function<juce::Array<int> (const CurveLane&)> selectedIn;
    std::function<void (const CurveLane&, const juce::Array<int>&)> select;
    std::function<double (double, const juce::ModifierKeys&)> snap;
    std::function<float (const CurveLane&, float, const juce::ModifierKeys&)> snapValue;
    std::function<void (double, bool free)> movePlayhead;
    /** Whether a point added by hand holds its value until the next (a step) in this lane; empty: a straight line. */
    std::function<bool (const CurveLane&)> newPointsStep;
    std::function<void (juce::PopupMenu&, std::shared_ptr<const CurveLane>)> laneMenuItems;
    /** A lane time as the tooltip says where it is ("3.2": bar 3, beat 2). */
    std::function<juce::String (double)> timeText;

    /** The style element whose colour the curves take (null: the automation line's), and what its lanes are called in menus. */
    const char* element = nullptr;
    juce::String laneWord = "lane";
    /** A lane's own colour (its track's), where it has one; empty: the element's, or the automation line's. */
    std::function<std::optional<juce::Colour> (const CurveLane&)> colourOf;
    /** Whether the flat parts before the first point and after the last can be pressed: they move that point up and down. */
    bool flatEnds = false;

    /** The lane's curve, points (the selected in `automation.point`), bend handles on the hovered segment and the
        segments touching a selected point, and while a point moves its value beside it. */
    void paint (juce::Graphics&, const CurveLane&, const LaneGeometry&) const;
    /** Over every lane: the selection box, and the step being drawn, by the mouse. */
    void paintOver (juce::Graphics&) const;

    /** For the Draw tool: the options, whose pen it draws with; the grid step in beats (0: none), which is what Triangle,
        Square and Random change on; and the lane's time in beats and back (empty: it counts beats). */
    ToolOptions* toolOptions = nullptr;
    std::function<double()> gridStep;
    std::function<double (double)> toBeats, fromBeats;
    /** The wheel while drawing: the step half or twice as wide (`free`: a quarter of that). */
    void wheelPen (float delta, bool free);
    bool isDrawing() const { return drag == Drag::draw; }

    void mouseDown (const juce::MouseEvent&, std::shared_ptr<const CurveLane>, const LaneGeometry&, Tool = Tool::pointer);
    /** Adds a point where the mouse is (on the line, or with no points at the mouse's value), dragged from there: a double-click's. */
    void drawPoint (const juce::MouseEvent&, std::shared_ptr<const CurveLane>, const LaneGeometry&);
    /** False when no lane drag is going on (the host handles the event). */
    bool mouseDrag (const juce::MouseEvent&);
    bool mouseUp (const juce::MouseEvent&);
    /** Hover: the segment under the mouse shows its handle. Returns the tooltip for what's under it. */
    juce::String mouseMove (const juce::MouseEvent&, const CurveLane&, const LaneGeometry&, Tool = Tool::pointer);
    void mouseExit();
    juce::MouseCursor cursorAt (const CurveLane&, const LaneGeometry&, juce::Point<int>) const;
    /** The style element under `p` (Settings' picker): the bend handle, the curve (a point or segment), or null. */
    const char* elementAt (const CurveLane&, const LaneGeometry&, juce::Point<int>) const;

    bool isDragging() const { return drag != Drag::none; }
    /** The lane a drag is in (to find its geometry again as the view scrolls), or null. `geometryOf` answers an
        empty area for a lane that's gone, which ends the drag. */
    const CurveLane* draggedLane() const { return active.get(); }
    std::function<LaneGeometry (const CurveLane&)> geometryOf;

    /** The Edit actions on a lane's selected points, each one undo step (automation.md "Edit actions"). */
    void deleteSelected (const CurveLane&);
    void copySelected (const CurveLane&);
    /** Pastes at `time`, replacing the lane's points over the span. */
    void paste (const CurveLane&, double time);
    /** Repeats the selected points right after the last, on the grid. */
    void duplicateSelected (const CurveLane&);
    void selectAll (const CurveLane&);
    /** The lane's right-click away from its points (from its header). */
    void showLaneMenu (std::shared_ptr<const CurveLane> on) { showMenu (std::move (on), -1, -1); }
    bool canPaste() const { return ! copied().isEmpty(); }
    /** Copies to and pastes from this instead of a clipboard of its own. */
    ClipClipboard* shared = nullptr;
    /** A bend's readout while dragging: `Bend 40%` of the most a line bends, `Straight` at none. */
    static juce::String bendText (float curve);

private:
    const CurveClipboard& copied() const { return shared != nullptr ? shared->getPoints() : clipboard; }
    juce::Component& owner;
    Actions& actions;
    ActionScope& scope;

    enum class Drag { none, points, segment, bend, box, draw, erase };
    Drag drag = Drag::none;
    std::shared_ptr<const CurveLane> active;   // the lane a drag is in
    CurvePoints pointsFrom;            // the lane as the drag began
    juce::Array<int> moving, boxKeeps;
    int under = -1;                    // the point (or segment's first point) under the mouse
    float curveFrom = 0.0f;
    float valueDragged = 0.0f;         // the drag's value change so far, in lane units
    int lastY = 0;
    double timeFrom = 0.0;             // the mouse's time as the drag began
    juce::Rectangle<int> box;
    juce::String hoverLane;            // the lane and segment showing their handle under the mouse
    int hoverSegment = -1;
    CurveClipboard clipboard;   // unless shared

    CurvePoints path;                  // the Draw drag's samples, their times in beats
    CurvePoints placed;                // what it will write
    juce::int64 seed = 0;
    juce::ModifierKeys drawMods;
    juce::Point<int> drawnAt;          // the mouse, for the step's readout
    juce::Range<double> erasedFrom;    // where an Erase drag was pressed, a point's width of it
    std::optional<juce::Range<double>> erasing;   // an Erase drag's stretch: the points in it are found on release
    juce::Range<double> wiped (const juce::MouseEvent&, const LaneGeometry&) const;   // a point's width at the mouse
    void startTool (const juce::MouseEvent&, const LaneGeometry&, Tool);
    void dragTool (const juce::MouseEvent&, const LaneGeometry&);
    void updateDrawing();
    void finishTool();
    float valueAt (const LaneGeometry&, const juce::MouseEvent&) const;   // the mouse's, as the lane snaps it
    bool erases (const CurvePoint& p) const { return erasing.has_value() && p.time >= erasing->getStart() && p.time <= erasing->getEnd(); }

    float reach() const;
    int pointAt (const CurvePoints&, const LaneGeometry&, juce::Point<int>) const;
    int segmentAt (const CurveLane&, const CurvePoints&, const LaneGeometry&, juce::Point<int>) const;
    /** The first or last point, if `p` is on the flat part beyond it (flatEnds). */
    int flatEndAt (const CurvePoints&, const LaneGeometry&, juce::Point<int>) const;
    int handleAt (const CurveLane&, const CurvePoints&, const LaneGeometry&, juce::Point<int>) const;
    bool hasHandle (const CurvePoints&, int segment) const;
    bool canBend (const CurvePoints&, int segment) const;   // has a handle and isn't a step
    void showMenu (std::shared_ptr<const CurveLane>, int point, int segment);
    void startDrag (Drag, const juce::MouseEvent&, const juce::Array<int>& points, int pointUnder);
    void endDrag();
    void changed() { owner.repaint(); }
};
} // namespace wwd
