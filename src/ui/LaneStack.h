#pragma once

#include "engine/AppSettings.h"
#include "engine/Controllers.h"
#include <optional>
#include <set>
#include "CurveLaneEditor.h"
#include "NoteToolOptions.h"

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

/** The lanes under the Notes panel's notes (midi-tools.md "Controller lanes", properties-portal.md "The lane stack"):
    Velocity and Release (each note's values, stalks the panel draws and edits) and the clip's controllers (pitch bend,
    mod wheel, any CC, channel pressure: curve lanes, edited here with the shared CurveLaneEditor), in any order. At the
    left each lane's header: its fold arrow, full title and chooser; click it to select the lane (Delete hides it), drag
    it to move the lane. A row at the bottom adds lanes, folds them all, and is the stack's grip. Not a component of its
    own: the panel lays it out and paints it between its layers (the wells under its grid lines, the curves over them,
    its span and playhead over all) and hands it the mouse over the lanes; the headers and the bottom row are children
    of the panel. */
class LaneStack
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
        /** Points or a lane were selected: the panel's note selection (and range) goes (one selection at a time). */
        std::function<void()> selected;
        /** What's selected here may have changed: Properties shows it. */
        std::function<void()> selectionChanged;
        /** A click on empty lane space: the playhead goes there (`free`: exactly, off the grid). */
        std::function<void (double, bool free)> movePlayhead;
        /** A bar.beat for a beat, for tooltips. */
        std::function<juce::String (double)> beatText;
        /** The tool's pointer for Draw or Erase in a lane. */
        std::function<juce::MouseCursor (bool draw)> toolPointer;
        /** The Draw tool's pen (its shape and step width: the tool's options, the panel's). */
        std::function<NoteToolOptions&()> tools;
        /** Velocity's or Release's own items for its right-click (Reset). */
        std::function<void (juce::PopupMenu&, int kind)> stalkItems;
        /** A height, the lanes or the folding changed: the panel lays out again. */
        std::function<void()> relayout;
        /** Every lane folded to its header, or not; the headers' width (0: the titles fit). The panel's layout keeps both. */
        std::function<void (bool)> setFolded;
        std::function<void (int)> setHeaderWidth;
        /** The bottom row dragged by its grip: the panel docks the stack. */
        std::function<void (const juce::MouseEvent&)> gripDrag;
        std::function<void()> gripDrop;
    };

    LaneStack (juce::Component& panel, Actions&, ActionScope&, Host);
    ~LaneStack();

    /** The clip whose lanes show (null: none). A beat clip's are Velocity and Release only (`stalksOnly`). */
    void show (te::MidiClip*, bool stalksOnly);
    /** After any change to the song: the lanes again, the selection kept where it still points at something. */
    void refresh();

    /** How tall the stack is in a panel this tall: every lane, up to half the panel (at least one lane), scrolling beyond
        that, and its bottom row. */
    int heightFor (int panelHeight) const;
    /** The headers' width at which every lane's whole title shows. */
    int fittingHeaderWidth() const;

    /** Lane heights (midi-tools.md "Lane heights", 9.5, 9.10 d; Premiere's track heights): Alt+wheel over a lane's header
        or a drag of the edge under it sizes that lane; Shift+Alt+wheel and *Match all lanes to this height* set every lane
        to one height. A lane can fold to its header row. Per kind of lane, for every clip, for the session (not saved). */
    int heightOfKind (int kind) const;
    void setHeightOfKind (int kind, int height);
    void setAllHeights (int);                  // 0: back to the theme's
    int minHeight() const;
    int maxHeight() const;
    /** Every lane folded to its header (the panel's layout keeps it); each opens as it was. */
    void setFolded (bool);

    /** The lanes shown, top to bottom, and changing them (kept with the clip). */
    const juce::Array<int>& kinds() const { return shown; }
    void setShown (juce::Array<int> kinds);
    /** Lane `from` shows `to` instead; one `to` already shows in swaps with it. */
    void changeKind (int from, int to);
    /** The menu of kinds to show in the lane showing `kind`. */
    void showKindMenu (juce::Component& target, int kind);

    /** Where it goes: the whole stack, its headers' width, and whether it's over the notes (its lower edge sizes it). */
    void setBounds (juce::Rectangle<int> stack, int headerWidth, bool overNotes);
    juce::Rectangle<int> area() const          { return lanesArea; }     // the lanes, right of their headers
    juce::Rectangle<int> headerArea() const    { return headersArea; }
    juce::Rectangle<int> addRowArea() const    { return stackArea.withTop (lanesArea.getBottom()); }

    /** Velocity or Release as the panel draws and edits it: the one under `p`, and where a kind's lane is (empty when it
        doesn't show; it may reach past `area`, scrolled). */
    std::optional<int> stalkLaneAt (juce::Point<int> p) const;
    juce::Rectangle<int> areaOf (int kind) const;

    /** The wells, then (over the panel's grid lines) the curves and a box being drawn. */
    void paintWells (juce::Graphics&) const;
    void paintCurves (juce::Graphics&) const;

    /** "Square, 1/8 steps": the shape, and the step for shapes that have one. */
    juce::String penName (double grid) const;
    /** The wheel during a Draw drag (here or in the velocity lane): the step half or twice as wide. */
    void wheelPen (float delta, bool free);

    /** A press on an edge: the stack's (every lane), one between two lanes (those two), or the headers' right. Takes the
        drag from there; false when `p` isn't on one. */
    bool pressEdge (const juce::MouseEvent&);
    /** The pointer and tooltip over an edge; false when not on one. */
    bool hoverEdge (juce::Point<int>, juce::String& tip);

    /** The panel's tool decides what a press in a curve lane does: Draw draws with the pen, Erase deletes points under its
        drag, the others are the curve-lane gestures. */
    enum class Press { edit, draw, erase };
    void mouseDown (const juce::MouseEvent&, Press);
    bool mouseDrag (const juce::MouseEvent&);
    bool mouseUp (const juce::MouseEvent&);
    /** The tooltip for what's under the mouse; sets the cursor. */
    juce::String mouseMove (const juce::MouseEvent&, Press);
    void mouseExit();
    /** Over the headers with Alt, lane heights; a plain wheel over the stack scrolls it, when it's taller than shown. */
    bool mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&);
    /** Esc while a header is dragged: its lane stays where it was. False when none is. */
    bool cancelMove();
    bool isDragging() const { return drag != Drag::none || curves.isDragging(); }
    bool isDrawing() const { return drag == Drag::draw; }

    /** The lane last clicked: in it (Select all and Paste act on it, as in the arrangement) or by its header (then Delete
        hides it). Its points selected: the Edit actions act on them (the notes otherwise). */
    std::optional<int> selectedKind() const { return chosen; }
    bool isLaneSelected() const { return chosen.has_value() && byHeader; }
    bool hasSelection() const { return ! selectedPoints.isEmpty(); }
    /** The selected lane as a curve (null: none, or Velocity or Release), and its selected points. */
    std::shared_ptr<const ControllerLane> selectedCurve() const;
    const juce::Array<int>& points() const { return selectedPoints; }
    bool canPaste() const { return curves.canPaste() && selectedCurve() != nullptr; }
    void selectLane (int kind);
    void clearSelection();
    void deleteSelected();   // the points, else the lane (hidden; its data stays)
    void copySelected();
    void pasteAt (double beat);
    void duplicateSelected();
    void selectAll();

    /** Velocity's or Release's right-click; the curve lanes' is the editor's. */
    void showStalkMenu (int kind);

    /** The style element under `p` (Settings' picker), or null off the stack. */
    const char* elementAt (juce::Point<int>) const;

private:
    class Headers;
    class BottomRow;
    juce::Component& panel;
    Actions& actions;
    ActionScope& scope;
    Host host;
    CurveLaneEditor curves;
    std::unique_ptr<Headers> headers;
    std::unique_ptr<BottomRow> bottomRow;
    te::MidiClip::Ptr clip;
    /** An app setting on how lanes open and behave. */
    template <typename T> T setting (const AppSetting<T>& s) const { return clip != nullptr ? settingOf (clip->edit.engine, s) : AppSetting<T>::from (s.usual); }
    bool stalksOnly = false;
    juce::Array<int> shown;
    juce::Rectangle<int> stackArea, headersArea, lanesArea;
    bool overNotes = false;
    int scroll = 0;

    std::optional<int> chosen;          // the lane last clicked, whose points are selected, one lane at a time
    bool byHeader = false;
    juce::Array<int> selectedPoints;

    std::map<int, int> heights;         // a lane kind's height, where the wheel or an edge set it
    std::set<int> folded;               // the kinds folded to their header row
    bool allFolded = false;
    int allHeights = 0;                 // every other lane's (0: the theme's)

    /** The stack's own edges. `above`: the lane over an edge between two. */
    struct Edge { enum class Kind { none, stack, between, headers } kind = Kind::none; int above = -1; };
    Edge edgeAt (juce::Point<int>) const;
    Edge edge;                          // the one being dragged
    std::vector<int> startSizes;      // the lanes' heights (or the headers' width) as its drag began
    void dragEdge (const juce::MouseEvent&);

    /** A Draw or Erase drag shows what it will do and writes it once, on release (one undo step, nothing written
        meanwhile for a recording pass to join). */
    enum class Drag { none, draw, erase, edge };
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

    int laneHeight (int index) const;
    int heightStep (float wheelDelta) const;   // a lane's height change for a wheel move over its header
    int totalHeight() const { return laneTop (shown.size()); }
    int laneTop (int index) const;      // from the stack's top, unscrolled
    juce::Rectangle<int> laneArea (int index) const;
    /** The lane whose header or well is at height `y`, or -1. */
    int laneAtY (int y) const;
    int laneAt (juce::Point<int>) const;
    LaneGeometry geometry (int index) const;
    /** The curve at `index`; null for Velocity and Release. */
    std::shared_ptr<const ControllerLane> lane (int index) const;
    int indexOf (const CurveLane&) const;
    float drawnValue (int kind, float value, const juce::ModifierKeys&) const;
    float centreReach() const;
    void clampScroll();
    void toggleFold (int kind);

    /** Every kind, in the choosers' order, `item` adding each (CCs by number in a submenu). */
    void addKinds (juce::PopupMenu&, const std::function<void (juce::PopupMenu&, int kind)>& item) const;
    void showAddMenu (juce::Component& target);
    void showHeaderMenu (int kind);
    /** A lane's own items at the end of its right-click, the same for every lane. */
    void laneMenuItems (juce::PopupMenu&, int kind);
};
} // namespace wwd
