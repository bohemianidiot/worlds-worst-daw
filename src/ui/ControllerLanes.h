#pragma once

#include "engine/Controllers.h"
#include "CurveLaneEditor.h"

namespace wwd
{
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
    /** Where it goes: `headers` at the keys' side, `lanes` under the grid; `velocityHeader` is the velocity lane's
        header, whose second row holds its +. */
    void setBounds (juce::Rectangle<int> headers, juce::Rectangle<int> lanes, juce::Rectangle<int> velocityHeader);
    juce::Rectangle<int> area() const { return lanesArea; }

    /** The headers and wells, then (over the panel's grid lines) the curves and a box being drawn. */
    void paintWells (juce::Graphics&) const;
    void paintCurves (juce::Graphics&) const;

    /** The Draw tool's shape (session state; the Draw button's right-click chooses). */
    PenShape pen = PenShape::free;
    void showPenMenu (juce::Component& target);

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

    enum class Drag { none, draw, erase };
    Drag drag = Drag::none;
    std::shared_ptr<const ControllerLane> drawing;
    CurvePoints path;                   // the Draw drag's (beat, value) samples
    juce::int64 seed = 0;
    double eraseFrom = 0.0;

    int laneHeight() const;
    juce::Rectangle<int> laneArea (int index) const;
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
