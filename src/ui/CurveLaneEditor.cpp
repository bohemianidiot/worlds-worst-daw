#include "CurveLaneEditor.h"
#include "DragFeel.h"
#include "StyleMenu.h"
#include "theme/Material.h"
#include "theme/ThemeLookAndFeel.h"
#include "theme/ThemeText.h"

namespace wwd
{
namespace
{
constexpr const char* handleElement = "arrangement/automation/handle";

/** A diamond centred on `c`, `size` across. */
juce::Path diamond (juce::Point<float> c, float size)
{
    juce::Path p;
    const auto r = size / 2.0f;
    p.addQuadrilateral (c.x, c.y - r, c.x + r, c.y, c.x, c.y + r, c.x - r, c.y);
    return p;
}

/** A lane as a Draw or Erase drag will leave it: its points replaced by `shown`, everything else the lane's. Only for the
    curve's own maths: the host is asked about the lane itself, whose type it knows. */
class PreviewLane final : public CurveLane
{
public:
    PreviewLane (const CurveLane& l, CurvePoints p) : lane (l), shown (std::move (p)) {}
    CurvePoints points() const override                         { return shown; }
    int add (CurvePoint) const override                         { return -1; }
    void remove (juce::Array<int>) const override               {}
    void set (int, CurvePoint) const override                   {}
    juce::String text (float v) const override                  { return lane.text (v); }
    std::optional<float> defaultValue() const override          { return lane.defaultValue(); }
    bool isOn() const override                                  { return lane.isOn(); }
    juce::UndoManager& undo() const override                    { return lane.undo(); }
    juce::String id() const override                            { return lane.id(); }

private:
    const CurveLane& lane;
    CurvePoints shown;
};
} // namespace

CurveLaneEditor::CurveLaneEditor (juce::Component& o, Actions& a, ActionScope& s) : owner (o), actions (a), scope (s) {}

float CurveLaneEditor::reach() const   { return (float) ThemeLookAndFeel::theme (owner).size.fadeHandle; }

bool CurveLaneEditor::canBend (const CurvePoints& points, int segment) const
{
    return hasHandle (points, segment) && ! points[(size_t) segment].step;
}

bool CurveLaneEditor::hasHandle (const CurvePoints& points, int segment) const
{
    // A segment that can bend: it goes somewhere (a flat or zero-length one has no bend to show).
    return segment >= 0 && segment + 1 < (int) points.size() && points[(size_t) segment].value != points[(size_t) segment + 1].value
           && points[(size_t) segment].time < points[(size_t) segment + 1].time;
}

void CurveLaneEditor::paint (juce::Graphics& g, const CurveLane& given, const LaneGeometry& geo) const
{
    std::optional<PreviewLane> preview;
    if ((drag == Drag::draw || drag == Drag::erase) && active->id() == given.id())
    {
        auto left = given.points();
        if (drag == Drag::draw)
            left = replacedPoints (left, placed);
        else
            left.erase (std::remove_if (left.begin(), left.end(), [this] (const auto& p) { return erases (p); }), left.end());
        preview.emplace (given, std::move (left));
    }
    const auto& lane = preview.has_value() ? *preview : given;

    // The curve from the first point to the last, flat before and after; with no points a faint line at the value the
    // lane has. Points are squares in the line's colour, the selected ones `automation.point` (automation.md).
    const auto& t = ThemeLookAndFeel::theme (owner);
    const auto lw = (float) t.line;
    const auto& look = t.partsOf ("arrangement/automation").curve;
    const auto points = lane.points();
    const auto on = lane.isOn();
    const auto count = (int) points.size();
    const auto usual = element != nullptr ? t.partsOf (element).selection.colour.value_or (t.roles.automationLine) : t.roles.automationLine;
    const auto lineColour = colourOf != nullptr ? colourOf (given).value_or (usual) : usual;
    juce::Path line;
    if (count == 0)
    {
        const auto y = geo.y (lane.valueAt (0.0));
        line.startNewSubPath (geo.left, y);
        line.lineTo (geo.right, y);
        g.setColour (t.roles.automationOff);
        g.strokePath (line, juce::PathStrokeType (lw));
        return;
    }

    line.startNewSubPath (geo.left, geo.y (points.front().value));
    for (int i = 0; i < count; ++i)
    {
        const auto& a = points[(size_t) i];
        const auto x = geo.toX (a.time);
        line.lineTo (x, geo.y (a.value));
        if (i + 1 == count)
            break;
        const auto& b = points[(size_t) i + 1];
        if (a.step)   // holds, then jumps at the next point
            line.lineTo (geo.toX (b.time), geo.y (a.value));
        else if (a.curve != 0.0f)   // a bent segment: follow it
        {
            const auto steps = juce::jlimit (2, 256, juce::roundToInt ((geo.toX (b.time) - x) / 2.0f));   // fine enough for a strong bend's corner
            for (int s = 1; s < steps; ++s)
            {
                const auto at = a.time + (b.time - a.time) * s / steps;
                line.lineTo (geo.toX (at), geo.y (lane.segmentAt (a, b, at)));
            }
        }
    }
    line.lineTo (std::max (geo.right, geo.toX (points.back().time)), geo.y (points.back().value));
    {
        const juce::Graphics::ScopedSaveState saved (g);   // points past the end wait there, unseen
        g.reduceClipRegion (juce::Rectangle<float>::leftTopRightBottom (geo.left, geo.area.getY(), geo.right, geo.area.getBottom()).expanded (lw, lw * 2.0f).getSmallestIntegerContainer());
        const auto ink = on ? lineColour : t.roles.automationOff;
        if (look.fill > 0.0f)
        {
            auto under = line;
            under.lineTo (under.getCurrentPosition().x, geo.area.getBottom());
            under.lineTo (geo.left, geo.area.getBottom());
            under.closeSubPath();
            g.setColour (ink.withMultipliedAlpha (look.fill));
            g.fillPath (under);
        }
        if (on && look.glow > 0.0f)
        {
            g.setColour (ink.withMultipliedAlpha (0.25f));
            g.strokePath (line, juce::PathStrokeType (lw * look.width + look.glow, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        g.setColour (ink);
        g.strokePath (line, juce::PathStrokeType (lw * look.width));
    }

    const auto size = look.point > 0.0f ? look.point : (float) t.size.fadeHandle;
    const auto selected = selectedIn != nullptr ? selectedIn (given) : juce::Array<int>();
    for (int i = 0; i < count; ++i)
    {
        const auto x = geo.toX (points[(size_t) i].time);
        if (x < geo.left - size || x > geo.right + size)
            continue;
        g.setColour (selected.contains (i) ? t.roles.automationPoint : on ? lineColour : t.roles.automationOff);
        g.fillRect (juce::Rectangle<float> (size, size).withCentre ({ x, geo.y (points[(size_t) i].value) }));
    }

    // Bend handles (midi-tools.md "Curves"): on the segment under the mouse and those touching a selected point.
    const auto& part = t.partsOf (handleElement).handle;
    const auto handleSize = part.size > 0.0f ? part.size : size;
    const auto bending = drag == Drag::bend && active != nullptr && lane.id() == active->id() ? under : -1;
    for (int i = 0; i + 1 < count; ++i)
    {
        const auto shown = i == bending || (lane.id() == hoverLane && i == hoverSegment) || selected.contains (i) || selected.contains (i + 1);
        if (! shown || ! hasHandle (points, i))
            continue;
        const auto h = handleOf (lane, points, i);
        const auto c = juce::Point<float> (geo.toX (h.time), geo.y (h.value));
        if (c.x > geo.right)
            continue;
        if (part.glow > 0.0f)
            paintGlow (g, juce::Rectangle<float> (handleSize, handleSize).withCentre (c), handleSize / 2.0f, t.roles.automationPoint, part.glow);
        g.setColour (t.roles.automationPoint);
        g.fillPath (diamond (c, handleSize));
    }

    // While a point moves, its value beside it, as the lane spells it; while a line bends, how far (of the most it can).
    const auto readout = [&] (juce::String text, juce::Point<float> at)
    {
        g.setColour (t.roles.textPrimary);
        const auto width = (float) ThemeText::fitWidth (t, TextStyle::readout, text);
        const auto x = at.x + size + width > geo.right ? std::max (0.0f, at.x - size - width) : at.x + size;   // before the point, at the edge
        ThemeText::draw (g, t, TextStyle::readout, text,
                         juce::Rectangle<float> (x, juce::jlimit (geo.area.getY(), std::max (geo.area.getY(), geo.area.getBottom() - (float) t.size.row),
                                                                            at.y - (float) t.size.row),
                                             width, (float) t.size.row),
                         juce::Justification::centredLeft);
    };
    if (active == nullptr || lane.id() != active->id())
        return;
    if ((drag == Drag::points || drag == Drag::segment) && juce::isPositiveAndBelow (under, count))
        readout (lane.text (points[(size_t) under].value), { geo.toX (points[(size_t) under].time), geo.y (points[(size_t) under].value) });
    else if (drag == Drag::bend && under >= 0 && under + 1 < count && hasHandle (points, under))
    {
        const auto h = handleOf (lane, points, under);
        readout (bendText (points[(size_t) under].curve), { geo.toX (h.time), geo.y (h.value) });
    }
}

void CurveLaneEditor::paintOver (juce::Graphics& g) const
{
    const auto& t = ThemeLookAndFeel::theme (owner);
    if (drag == Drag::draw && penUsesStep (toolOptions->options.pen))
    {
        g.setColour (t.roles.textPrimary);
        ThemeText::draw (g, t, TextStyle::readout, toolOptions->options.penName (gridStep()),
                         juce::Rectangle<float> ((float) drawnAt.x + (float) t.space.m, (float) drawnAt.y - (float) t.size.row,
                                                 (float) t.size.rulerStep * 3, (float) t.size.row), juce::Justification::centredLeft);
    }
    if (drag == Drag::box && ! box.isEmpty())
    {
        g.setColour (t.roles.selectionBox);
        g.fillRect (box);
        g.setColour (t.roles.accent);
        g.drawRect (box.toFloat(), (float) t.line);
    }
}

juce::String CurveLaneEditor::bendText (float curve)
{
    const auto percent = juce::roundToInt (std::abs (curve) / maxCurve * 100.0f);
    return percent == 0 ? juce::String ("Straight") : "Bend " + juce::String (percent) + "%";
}

int CurveLaneEditor::pointAt (const CurvePoints& points, const LaneGeometry& geo, juce::Point<int> p) const
{
    for (int i = (int) points.size(); --i >= 0;)
        if (geo.toX (points[(size_t) i].time) <= geo.right + 1.0f && juce::Point<float> (geo.toX (points[(size_t) i].time), geo.y (points[(size_t) i].value)).getDistanceFrom (p.toFloat()) <= reach())
            return i;
    return -1;
}

int CurveLaneEditor::handleAt (const CurveLane& lane, const CurvePoints& points, const LaneGeometry& geo, juce::Point<int> p) const
{
    for (int i = 0; i + 1 < (int) points.size(); ++i)
        if (hasHandle (points, i))
            if (const auto h = handleOf (lane, points, i); geo.toX (h.time) <= geo.right && juce::Point<float> (geo.toX (h.time), geo.y (h.value)).getDistanceFrom (p.toFloat()) <= reach())
                return i;
    return -1;
}

int CurveLaneEditor::segmentAt (const CurveLane& lane, const CurvePoints& points, const LaneGeometry& geo, juce::Point<int> p) const
{
    if ((float) p.x > geo.right + 1.0f)
        return -1;
    const auto time = geo.toTime ((float) p.x);
    const auto next = std::upper_bound (points.begin(), points.end(), time, [] (double t, const CurvePoint& q) { return t < q.time; });
    if (next == points.begin() || next == points.end())
        return -1;
    const auto index = (int) (next - points.begin()) - 1;
    const auto y = geo.y (lane.segmentAt (points[(size_t) index], *next, time));
    return std::abs (y - (float) p.y) <= (float) ThemeLookAndFeel::theme (owner).size.edgeGrab ? index : -1;
}

int CurveLaneEditor::flatEndAt (const CurvePoints& points, const LaneGeometry& geo, juce::Point<int> p) const
{
    const auto x = (float) p.x;
    if (! flatEnds || points.empty() || x < geo.left || x > geo.right)
        return -1;
    const auto end = x < geo.toX (points.front().time) ? 0 : x > geo.toX (points.back().time) ? (int) points.size() - 1 : -1;
    return end >= 0 && std::abs (geo.y (points[(size_t) end].value) - (float) p.y) <= (float) ThemeLookAndFeel::theme (owner).size.edgeGrab ? end : -1;
}

const char* CurveLaneEditor::elementAt (const CurveLane& lane, const LaneGeometry& geo, juce::Point<int> p) const
{
    const auto points = lane.points();
    if (pointAt (points, geo, p) < 0 && handleAt (lane, points, geo, p) >= 0)
        return handleElement;
    return pointAt (points, geo, p) >= 0 || segmentAt (lane, points, geo, p) >= 0 || flatEndAt (points, geo, p) >= 0 ? "arrangement/automation" : nullptr;
}

juce::MouseCursor CurveLaneEditor::cursorAt (const CurveLane& lane, const LaneGeometry& geo, juce::Point<int> p) const
{
    const auto points = lane.points();
    if (pointAt (points, geo, p) >= 0)
        return juce::MouseCursor::DraggingHandCursor;
    return handleAt (lane, points, geo, p) >= 0 || segmentAt (lane, points, geo, p) >= 0 || flatEndAt (points, geo, p) >= 0
                                                                                       ? juce::MouseCursor::UpDownResizeCursor
                                                                                       : juce::MouseCursor::NormalCursor;
}

juce::String CurveLaneEditor::mouseMove (const juce::MouseEvent& e, const CurveLane& lane, const LaneGeometry& geo, Tool tool)
{
    if (tool == Tool::draw || tool == Tool::erase)
    {
        mouseExit();   // no bend handle: these tools don't take it
        return tool == Tool::erase ? juce::String ("Drag across points to delete them.")
                                   : "Drag to draw values (" + toolOptions->options.penName (gridStep()) + "). The wheel while drawing makes each step wider or narrower (Alt and the wheel: freely). The shapes are in Properties; Shift+P cycles them.";
    }
    const auto points = lane.points();
    const auto point = pointAt (points, geo, e.getPosition());
    const auto handle = point < 0 ? handleAt (lane, points, geo, e.getPosition()) : -1;
    const auto segment = point < 0 && handle < 0 ? segmentAt (lane, points, geo, e.getPosition()) : -1;
    if (const auto showing = handle >= 0 ? handle : segment; lane.id() != hoverLane || showing != hoverSegment)
    {
        hoverLane = lane.id();
        hoverSegment = showing;
        changed();
    }
    const auto where = [this] (double time) { return timeText != nullptr ? " at " + timeText (time) : juce::String(); };
    if (point >= 0)
        return lane.text (points[(size_t) point].value) + where (points[(size_t) point].time)
             + ". Drag to move (" + commandKey() + ": fine, Alt: off the grid), Shift-click to add to the selection, double-click to delete.";
    if (handle >= 0)
        return "Drag up or down to bend this segment (Alt: move it). Right-click for its shape.";
    if (segment >= 0)
    {
        const auto time = geo.toTime ((float) e.x);
        return lane.text (lane.valueAt (time)) + where (time)
             + (canBend (points, segment) ? ". Drag up or down to bend this segment (Alt: move it)" : ". Drag up or down to move this segment")
             + "; double-click to add a point; right-click for its shape.";
    }
    if (const auto end = flatEndAt (points, geo, e.getPosition()); end >= 0)
        return lane.text (points[(size_t) end].value) + where (geo.toTime ((float) e.x)) + ". Drag up or down to move this end; double-click to add a point.";
    return "Double-click to add a point. Click to select, drag to select points with a box.";
}

void CurveLaneEditor::mouseExit()
{
    if (hoverSegment >= 0)
    {
        hoverSegment = -1;
        changed();
    }
}

void CurveLaneEditor::startDrag (Drag mode, const juce::MouseEvent& e, const juce::Array<int>& points, int pointUnder)
{
    drag = mode;
    pointsFrom = active->points();
    moving = points;
    under = pointUnder;
    valueDragged = 0.0f;
    lastY = e.y;
    timeFrom = geometryOf (*active).toTime ((float) e.x);
}

void CurveLaneEditor::mouseDown (const juce::MouseEvent& e, std::shared_ptr<const CurveLane> pressed, const LaneGeometry& geo, Tool tool)
{
    active = std::move (pressed);
    if ((tool == Tool::draw || tool == Tool::erase) && ! e.mods.isPopupMenu())
        return startTool (e, geo, tool);
    // Click selects, double-click draws (automation.md "Drawing and editing points").
    const auto points = active->points();
    const auto point = pointAt (points, geo, e.getPosition());
    const auto handle = point < 0 ? handleAt (*active, points, geo, e.getPosition()) : -1;
    const auto segment = point < 0 && handle < 0 ? segmentAt (*active, points, geo, e.getPosition()) : -1;
    if (e.mods.isPopupMenu())
    {
        showMenu (active, point, handle >= 0 ? handle : segment);
        active = nullptr;
        return;
    }

    auto& undo = active->undo();
    const auto here = selectedIn (*active);
    if (e.getNumberOfClicks() == 2)
    {
        if (point < 0)   // anywhere else, a segment or its handle included, adds one; keep dragging to move it
            return drawPoint (e, active, geo);
        undo.beginNewTransaction();
        active->remove ({ point });
        select (*active, {});
        changed();
        active = nullptr;
        return;
    }

    if (point >= 0)
    {
        if (addsToSelection (e.mods))   // adds or removes; no drag
        {
            auto chosen = here;
            if (chosen.contains (point))
                chosen.removeFirstMatchingValue (point);
            else
                chosen.add (point);
            select (*active, chosen);
            active = nullptr;
            return;
        }
        if (! here.contains (point))
            select (*active, { point });
        undo.beginNewTransaction();
        auto chosen = selectedIn (*active);
        chosen.sort();
        startDrag (Drag::points, e, chosen, point);
        return;
    }

    if (handle >= 0 || segment >= 0)   // a segment (or its handle) bends; Alt moves it up and down, as does a plain drag on one that can't bend
    {
        const auto index = handle >= 0 ? handle : segment;
        undo.beginNewTransaction();
        startDrag (canBend (points, index) != e.mods.isAltDown() ? Drag::bend : Drag::segment, e, { index, index + 1 }, index);
        curveFrom = points[(size_t) index].step ? 0.0f : points[(size_t) index].curve;
        return;
    }

    if (const auto end = flatEndAt (points, geo, e.getPosition()); end >= 0)
    {
        select (*active, { end });
        undo.beginNewTransaction();
        startDrag (Drag::segment, e, { end }, end);
        return;
    }

    // Empty lane space: a press moves the playhead; a drag draws a box over points (Shift keeps what's selected).
    boxKeeps = addsToSelection (e.mods) ? here : juce::Array<int>();
    select (*active, boxKeeps);
    startDrag (Drag::box, e, {}, -1);
    box = { e.x, e.y, 0, 0 };
}

void CurveLaneEditor::drawPoint (const juce::MouseEvent& e, std::shared_ptr<const CurveLane> on, const LaneGeometry& geo)
{
    active = std::move (on);
    active->undo().beginNewTransaction();
    const auto time = snap (std::max (0.0, geo.toTime ((float) e.x)), e.mods);
    auto value = active->points().empty() ? geo.value ((float) e.y) : active->valueAt (time);
    if (snapValue != nullptr)
        value = snapValue (*active, value, e.mods);
    const auto index = active->add ({ time, value, 0.0f, newPointsStep != nullptr && newPointsStep (*active) });
    select (*active, { index });
    startDrag (Drag::points, e, { index }, index);
    changed();
}

bool CurveLaneEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (drag == Drag::none || active == nullptr)
        return false;
    const auto geo = geometryOf (*active);
    if (geo.area.isEmpty())   // the lane was hidden or removed mid-drag: the drag ends where it is
    {
        endDrag();
        return true;
    }
    if (drag == Drag::draw || drag == Drag::erase)
    {
        dragTool (e, geo);
        return true;
    }
    // Each move adds its own step, a tenth of it while Ctrl is held (fine), so pressing Ctrl mid-drag doesn't jump.
    valueDragged += (float) (lastY - e.y) / std::max (1.0f, geo.area.getHeight()) * (e.mods.isCommandDown() ? fineDrag : 1.0f);
    lastY = e.y;

    if (drag == Drag::box)
    {
        box = juce::Rectangle<int> (e.getMouseDownPosition(), e.getPosition());
        auto chosen = boxKeeps;
        for (int i = 0; i < (int) pointsFrom.size(); ++i)
            if (box.toFloat().expanded (reach() / 2).contains (geo.toX (pointsFrom[(size_t) i].time), geo.y (pointsFrom[(size_t) i].value)))
                chosen.addIfNotAlreadyThere (i);
        select (*active, chosen);
    }
    else if (drag == Drag::bend && e.mouseWasDraggedSinceMouseDown())
    {
        bendSegment (*active, under, curveFrom, valueDragged);
    }
    else if (juce::isPositiveAndBelow (under, (int) pointsFrom.size()) && e.mouseWasDraggedSinceMouseDown())
    {
        // The point under the mouse snaps to the grid (Alt: free); the others keep their distance from it. Shift locks
        // the drag to time or to value, whichever way it has gone further.
        const auto across = std::abs (e.getDistanceFromDragStartX()) >= std::abs (e.getDistanceFromDragStartY());
        const auto from = pointsFrom[(size_t) under].time;
        const auto time = drag == Drag::segment || (e.mods.isShiftDown() && ! across) ? 0.0
                        : snap (std::max (0.0, from + geo.toTime ((float) e.x) - timeFrom), e.mods) - from;
        auto delta = e.mods.isShiftDown() && across && drag == Drag::points ? 0.0f : valueDragged;
        if (snapValue != nullptr && drag == Drag::points)   // the point under the mouse lands where the lane snaps it
        {
            const auto was = pointsFrom[(size_t) under].value;
            delta = snapValue (*active, juce::jlimit (0.0f, 1.0f, was + delta), e.mods) - was;
        }
        movePoints (*active, pointsFrom, moving, time, delta);
    }
    changed();
    return true;
}

bool CurveLaneEditor::mouseUp (const juce::MouseEvent& e)
{
    if (drag == Drag::none || active == nullptr)
        return false;
    if ((drag == Drag::draw || drag == Drag::erase) && ! geometryOf (*active).area.isEmpty())
        finishTool();
    if (drag == Drag::box && ! e.mouseWasDraggedSinceMouseDown() && movePlayhead != nullptr)   // a click: the playhead goes there
        movePlayhead (std::max (0.0, geometryOf (*active).toTime ((float) e.x)), e.mods.isAltDown());
    if (drag == Drag::points && ! e.mouseWasDraggedSinceMouseDown())   // a plain click on one of several: just it
        select (*active, { under });
    endDrag();
    return true;
}

void CurveLaneEditor::endDrag()
{
    drag = Drag::none;
    active = nullptr;
    pointsFrom.clear();
    moving.clear();
    boxKeeps.clear();
    path.clear();
    placed.clear();
    erasing.reset();
    under = -1;
    changed();
}

//==============================================================================
// Draw and Erase

float CurveLaneEditor::valueAt (const LaneGeometry& geo, const juce::MouseEvent& e) const
{
    const auto value = geo.value ((float) e.y);
    return snapValue != nullptr ? snapValue (*active, value, e.mods) : value;
}

void CurveLaneEditor::startTool (const juce::MouseEvent& e, const LaneGeometry& geo, Tool tool)
{
    select (*active, {});
    if (tool == Tool::erase)
    {
        drag = Drag::erase;
        erasedFrom = wiped (e, geo);   // so a click on a point deletes it, and a drag from it too
    }
    else
    {
        drag = Drag::draw;
        seed = juce::Time::currentTimeMillis();
        const auto time = std::max (0.0, snap (std::max (0.0, geo.toTime ((float) e.x)), e.mods));
        path = { { toBeats != nullptr ? toBeats (time) : time, valueAt (geo, e), 0.0f, false } };
    }
    dragTool (e, geo);
}

juce::Range<double> CurveLaneEditor::wiped (const juce::MouseEvent& e, const LaneGeometry& geo) const
{
    const auto half = reach() / 2.0f;
    return { geo.toTime ((float) e.x - half), geo.toTime ((float) e.x + half) };
}

void CurveLaneEditor::dragTool (const juce::MouseEvent& e, const LaneGeometry& geo)
{
    if (drag == Drag::erase)
    {
        erasing = wiped (e, geo).getUnionWith (erasedFrom);
    }
    else
    {
        const auto time = std::max (0.0, geo.toTime ((float) e.x));
        drawnAt = e.getPosition();
        drawMods = e.mods;
        if (e.mouseWasDraggedSinceMouseDown())
            path.push_back ({ toBeats != nullptr ? toBeats (time) : time, valueAt (geo, e), 0.0f, false });
        updateDrawing();
    }
    changed();
}

void CurveLaneEditor::updateDrawing()
{
    const auto& tools = toolOptions->options;
    auto drawn = path;
    if (tools.pen != PenShape::free && drawn.size() > 1)   // the shapes run between grid lines (Alt: free)
    {
        auto& last = drawn.back().time;
        const auto time = std::max (0.0, snap (fromBeats != nullptr ? fromBeats (last) : last, drawMods));
        last = toBeats != nullptr ? toBeats (time) : time;
    }
    placed = penPoints (tools.pen, drawn, tools.penStepBeats (gridStep()), seed);
    const auto steps = ! penUsesStep (tools.pen) && newPointsStep != nullptr && newPointsStep (*active);   // the lane's own way
    for (auto& p : placed)
    {
        p.step |= steps;
        if (fromBeats != nullptr)
            p.time = fromBeats (p.time);
    }
}

void CurveLaneEditor::wheelPen (float delta, bool free)
{
    if (delta == 0.0f)
        return;
    toolOptions->options.wheelPenStep (delta > 0.0f ? 1.0 : -1.0, free);
    if (drag == Drag::draw)
        updateDrawing();
    toolOptions->changed();
    changed();
}

void CurveLaneEditor::finishTool()
{
    if (drag == Drag::draw)
    {
        active->undo().beginNewTransaction();
        replacePoints (*active, placed);
        return;
    }
    // The points in the stretch as the lane is now: it may have changed since the drag began.
    const auto points = active->points();
    juce::Array<int> erased;
    for (int i = 0; i < (int) points.size(); ++i)
        if (erases (points[(size_t) i]))
            erased.add (i);
    if (! erased.isEmpty())
    {
        active->undo().beginNewTransaction();
        active->remove (erased);
    }
}

void CurveLaneEditor::showMenu (std::shared_ptr<const CurveLane> on, int point, int segment)
{
    // One order on every lane (midi-tools.md "Lane right-clicks", 9.5): what's under the mouse (a point and the other
    // selected, or a segment's shape), then Paste and Clear lane, then the host's: the lane's own, then the panel's.
    juce::PopupMenu menu;
    const juce::Component::SafePointer<juce::Component> safe (&owner);
    const auto edit = [safe, on] (std::function<void()> f)
    {
        return [safe, on, f]
        {
            on->undo().beginNewTransaction();
            f();
            if (safe != nullptr)
                safe->repaint();
        };
    };
    if (point >= 0)
    {
        if (! selectedIn (*on).contains (point))
            select (*on, { point });
        menu.addItem (on->resetName(), on->defaultValue().has_value(), false, edit ([this, on] { resetPoints (*on, selectedIn (*on)); }));
        for (auto* id : { "edit.cut", "edit.copy", "edit.duplicate", "edit.delete" })
            actions.addTo (menu, id, &scope);
        menu.addSeparator();
    }
    else
    {
        select (*on, {});
    }
    if (segment >= 0 && point < 0)
    {
        juce::PopupMenu shapes;
        for (auto [shape, name] : { std::pair { Shape::straight, "Straight" }, { Shape::bend, "Bend" }, { Shape::sCurve, "S-curve" }, { Shape::step, "Step" } })
            shapes.addItem (name, edit ([on, segment, shape = shape] { setShape (*on, segment, shape); }));
        menu.addSubMenu ("Shape", shapes);
        menu.addSeparator();
    }
    const auto count = (int) on->points().size();
    if (point < 0)   // the whole lane, as a point's item does the selected ones
        menu.addItem (on->resetName() + " (every point)", count > 0 && on->defaultValue().has_value(), false, edit ([on, count]
        {
            juce::Array<int> all;
            for (int i = 0; i < count; ++i)
                all.add (i);
            resetPoints (*on, all);
        }));
    actions.addTo (menu, "edit.paste", &scope);
    menu.addItem ("Clear " + laneWord, count > 0, false, edit ([this, on, count]
    {
        juce::Array<int> all;
        for (int i = 0; i < count; ++i)
            all.add (i);
        on->remove (all);
        select (*on, {});
    }));
    if (laneMenuItems != nullptr)
        laneMenuItems (menu, on);
    styleMenu::show (std::move (menu));
}

void CurveLaneEditor::deleteSelected (const CurveLane& on)
{
    const auto chosen = selectedIn (on);
    if (chosen.isEmpty())
        return;
    on.undo().beginNewTransaction();
    on.remove (chosen);
    select (on, {});
    changed();
}

void CurveLaneEditor::copySelected (const CurveLane& on)
{
    if (const auto chosen = selectedIn (on); ! chosen.isEmpty())
        shared != nullptr ? shared->copyPoints (copyPoints (on, chosen)) : (void) (clipboard = copyPoints (on, chosen));
}

void CurveLaneEditor::paste (const CurveLane& on, double time)
{
    if (! canPaste())
        return;
    on.undo().beginNewTransaction();
    select (on, pastePoints (on, copied(), time));
    changed();
}

void CurveLaneEditor::duplicateSelected (const CurveLane& on)
{
    const auto chosen = selectedIn (on);
    if (chosen.isEmpty())
        return;
    const auto chosenPoints = copyPoints (on, chosen);
    const auto points = on.points();
    auto after = 0.0;
    for (auto i : chosen)
        if (juce::isPositiveAndBelow (i, (int) points.size()))
            after = std::max (after, points[(size_t) i].time);
    const auto gap = std::max (snap (after + laneHair, {}) - after, laneHair);   // right after the last, on the grid
    on.undo().beginNewTransaction();
    select (on, pastePoints (on, chosenPoints, after + gap));
    changed();
}

void CurveLaneEditor::selectAll (const CurveLane& on)
{
    juce::Array<int> all;
    for (int i = 0; i < (int) on.points().size(); ++i)
        all.add (i);
    select (on, all);
    changed();
}
} // namespace wwd
