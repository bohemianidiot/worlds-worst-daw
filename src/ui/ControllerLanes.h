#pragma once

#include "engine/Controllers.h"
#include <optional>
#include <set>
#include "CurveLaneEditor.h"

namespace wwd
{
/** A lane header's fold arrow (9.10 d): a chevron, right when the lane is folded to its header row, down when open. */
class FoldButton final : public juce::TextButton
{
public:
    FoldButton();
    bool folded = false;
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
};

/** The named action that picks a pen shape (`notes.penFree`, ...). */
const char* penActionOf (PenShape);

/** The Notes panel's controller lanes (midi-tools.md "Controller lanes", 9.4c): the stack under the velocity lane, one
    lane per controller the clip shows (pitch bend, mod wheel, any CC, channel pressure), each a curve lane edited with
    the shared CurveLaneEditor and headed at the keys' side by its chooser, + (add a lane below) and x (hide it). Not a
    component of its own: the panel lays it out and paints it between its layers (the wells under its grid lines, the
    curves over them, its range and playhead over all) and hands it the mouse over the lanes. The headers' buttons are
    a child of the panel. */
class ControllerLanes
{
public:
    /** What the panel answers, in its beats (the clip's content beats). */
    struct Host
    {
        std::function<float (double)> toX;
        std::function<double (float)> toBeat;
        /** A beat on the grid (Alt: free). */
        std::function<double (double, const juce::ModifierKeys&)> snap;
        /** The grid step in beats (0: none): what Triangle, Square and Random change on. */
        std::function<double()> step;
        /** Points were selected: the panel's note selection (and range) goes (one selection at a time). */
        std::function<void()> pointsSelected;
        /** A click on empty lane space: the playhead goes there. */
        std::function<void (double)> movePlayhead;
        /** A bar.beat for a beat, for tooltips. */
        std::function<juce::String (double)> beatText;
        /** The tool's pointer for Draw or Erase in a lane (null: the system's). */
        std::function<juce::MouseCursor (bool draw)> toolPointer;
        /** How many times the theme's lane height a lane may grow to (Settings: Tallest lane). */
        std::function<int()> tallest;
    };

    ControllerLanes (juce::Component& panel, Actions&, ActionScope&, Host);
    ~ControllerLanes();

    /** The clip whose lanes show (null: none, or a beat clip's: Velocity and Release only). */
    void show (te::MidiClip*);
    /** After any change to the song: the lanes again, the selection kept where it still points at something. */
    void refresh();

    /** How tall the stack is in a panel this tall under a velocity lane this tall: every lane, up to half the panel
        (at least one lane), scrolling beyond that. */
    int heightFor (int panelHeight, int velocityHeight) const;

    /** Lane heights (midi-tools.md "Lane heights", 9.5, 9.10 d; Premiere's track heights): Alt+wheel over a lane's header
        or a drag of the divider under it sizes that lane; Shift+Alt+wheel and *Equal heights* set every lane to one
        height. A lane can fold to its header row. Per kind of lane, for every clip, for the session (not saved). */
    int heightOfKind (int kind) const;
    void setAllHeights (int);
    int commonHeight() const;
    int heightStep (float wheelDelta) const;   // a lane's height change for a wheel move over its header
    /** The shortest a lane goes (folded: its chooser alone) and the tallest (Settings' Tallest lane, times the theme's lane height). */
    int minHeight() const;
    int maxHeight() const;
    /** Every lane (the velocity lane too) to this height: the lane right-click's *Equal heights*. The panel sets it. */
    std::function<void (int)> equalHeights;
    int count() const { return shown.size(); }   // lanes shown under velocity
    int laneHeight (int index) const;
    void setLaneHeight (int index, int height);
    /** The lane whose bottom edge (its divider) is at `p`, or -1. The last lane's edge is the panel's. */
    int dividerAt (juce::Point<int> p) const;
    /** Where it goes: `headers` at the keys' side, `lanes` under the grid; `velocityHeader` is the velocity lane's
        header, whose second row holds its +. */
    void setBounds (juce::Rectangle<int> headers, juce::Rectangle<int> lanes, juce::Rectangle<int> velocityHeader);
    juce::Rectangle<int> area() const { return lanesArea; }

    /** The headers and wells, then (over the panel's grid lines) the curves and a box being drawn. */
    void paintWells (juce::Graphics&) const;
    void paintCurves (juce::Graphics&) const;

    /** The Draw tool's shape and its step's width (session state): the pen actions, the tool options bar, and the
        wheel while drawing choose. A step is the grid's x 2^penScale; the wheel moves it by whole powers, Alt+wheel freely. */
    PenShape pen = PenShape::free;
    double penScale = 0.0;
    static constexpr int penScaleMin = -2, penScaleMax = 3;
    double penStep (double grid) const { return grid * std::pow (2.0, penScale); }
    /** "Square, 1/8 steps": the shape, and the step for shapes that have one. */
    juce::String penName (double grid) const;
    /** The wheel during a Draw drag (here or in the velocity lane): the step half or twice as wide. */
    void wheelPen (float delta, bool free);

    /** The panel's tool decides what a press in a lane does: Draw draws with the pen, Erase deletes points under its
        drag, the others are the curve-lane gestures. */
    enum class Press { edit, draw, erase };
    void mouseDown (const juce::MouseEvent&, Press);
    bool mouseDrag (const juce::MouseEvent&);
    bool mouseUp (const juce::MouseEvent&);
    /** The tooltip for what's under the mouse; sets the cursor. */
    juce::String mouseMove (const juce::MouseEvent&, Press);
    void mouseExit();
    /** A plain wheel over the stack scrolls it, when it's taller than shown. */
    bool mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&);
    bool isDragging() const { return drag != Drag::none || curves.isDragging(); }
    bool isDrawing() const { return drag == Drag::draw; }

    /** Points selected in a lane: the Edit actions act on them (the notes otherwise). */
    bool hasSelection() const { return ! selectedPoints.isEmpty(); }
    /** A lane was clicked last (with or without points): Select all and Paste act on it, as in the arrangement. */
    bool hasLane() const { return selectedLane.isNotEmpty(); }
    bool canPaste() const { return curves.canPaste(); }
    void clearSelection();
    void deleteSelected();
    void copySelected();
    void pasteAt (double beat);
    void duplicateSelected();
    void selectAll();

    /** The style element under `p` (Settings' picker), or null off the stack. */
    const char* elementAt (juce::Point<int>) const;

private:
    class Headers;
    juce::Component& panel;
    Actions& actions;
    ActionScope& scope;
    Host host;
    CurveLaneEditor curves;
    std::unique_ptr<Headers> headers;
    juce::TextButton velocityAdd;       // the velocity lane header's +: a controller lane at the top
    te::MidiClip::Ptr clip;
    juce::Array<int> shown;
    juce::Rectangle<int> headersArea, lanesArea;
    int scroll = 0;

    juce::String selectedLane;          // the lane last clicked (its id), whose points are selected, one lane at a time
    juce::Array<int> selectedPoints;

    std::map<int, int> heights;         // a lane kind's height, where the wheel or a divider set it
    std::set<int> folded;               // the kinds folded to their header row
    int allHeights = 0;                 // every other lane's (0: the theme's)

    /** A Draw or Erase drag shows what it will do and writes it once, on release (one undo step, nothing written
        meanwhile for a recording pass to join). */
    enum class Drag { none, draw, erase };
    Drag drag = Drag::none;
    std::shared_ptr<const ControllerLane> drawing;
    CurvePoints path;                   // the Draw drag's (beat, value) samples
    CurvePoints placed;                 // what the drag will write (Draw), or the points it will delete (Erase)
    bool erases (double time) const { return erasing.has_value() && time >= erasing->getStart() && time <= erasing->getEnd(); }
    std::optional<juce::Range<double>> erasing;   // an Erase drag's time span; its points are found on release
    juce::Point<int> drawnAt;           // the mouse, for the pen's readout
    juce::ModifierKeys drawMods;
    juce::int64 seed = 0;
    double eraseFrom = 0.0;
    void updateDrawing();

    int totalHeight() const;
    int laneTop (int index) const;      // from the stack's top, unscrolled
    juce::Rectangle<int> laneArea (int index) const;
    /** The lane whose header or well is at height `y`, or -1. */
    int laneAtY (int y) const;
    int laneAt (juce::Point<int>) const;
    LaneGeometry geometry (int index) const;
    std::shared_ptr<const ControllerLane> lane (int index) const;
    int indexOf (const CurveLane&) const;
    std::shared_ptr<const ControllerLane> selected() const;
    float drawnValue (int kind, float value, const juce::ModifierKeys&) const;
    void clampScroll();

    /** The menu of kinds to show in lane `index` (or to add below it, `adding`). */
    void showKindMenu (juce::Component& target, int index, bool adding);
    void setShown (juce::Array<int>);
    void laneMenuItems (juce::PopupMenu&, std::shared_ptr<const CurveLane>);
};
} // namespace wwd
