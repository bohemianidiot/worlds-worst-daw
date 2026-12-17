#include "ControllerLanes.h"
#include "GridMenu.h"
#include "StyleMenu.h"
#include "theme/Material.h"
#include "theme/ThemeLookAndFeel.h"
#include "theme/ThemeText.h"

namespace wwd
{
namespace
{
const juce::String chooserArrow = juce::CharPointer_UTF8 (" \xe2\x96\xbe");

/** A lane as a Draw or Erase drag will leave it: its points replaced by `shown`, everything else the lane's. */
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
    bool holdsSteps() const override                            { return lane.holdsSteps(); }
    float segmentAt (const CurvePoint& a, const CurvePoint& b, double t) const override { return lane.segmentAt (a, b, t); }
    bool isOn() const override                                  { return lane.isOn(); }
    juce::UndoManager& undo() const override                    { return lane.undo(); }
    juce::String id() const override                            { return lane.id(); }

private:
    const CurveLane& lane;
    CurvePoints shown;
};

/** A step in beats as a note value ("1/16", "1/8 triplet" is never asked for: steps are the grid's x 2^n). */
juce::String stepName (double beats)
{
    if (beats >= 4.0 - 1.0e-9)
        return juce::String (juce::roundToInt (beats / 4.0)) + " bar" + (beats >= 8.0 - 1.0e-9 ? "s" : "");
    const auto per = 4.0 / beats;
    if (std::abs (per - std::round (per)) < 1.0e-6)
        return "1/" + juce::String (juce::roundToInt (per));
    return juce::String (beats, 3) + " beats";
}
} // namespace

FoldButton::FoldButton()
{
    setWantsKeyboardFocus (false);
    setTooltip ("Fold this lane to its header row, or open it again.");
}

void FoldButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    if (highlighted || down)
        getLookAndFeel().drawButtonBackground (g, *this, findColour (buttonColourId), highlighted, down);
    paintChevron (g, t, getLocalBounds().toFloat().getCentre().translated (down ? (float) t.line : 0.0f, 0.0f), folded ? Chevron::right : Chevron::down);
}

/** The lanes' headers at the keys' side: per lane its fold arrow, chooser, + and x, scrolled with the lanes and clipped
    to the stack (each a header button, `arrangement/header`'s). */
class ControllerLanes::Headers final : public juce::Component
{
public:
    explicit Headers (ControllerLanes& o) : owner (o) { setInterceptsMouseClicks (false, true); }

    void rebuild (const juce::Array<int>& kinds)
    {
        choosers.clear();
        folds.clear();
        adds.clear();
        hides.clear();
        for (int i = 0; i < kinds.size(); ++i)
        {
            auto* chooser = choosers.add (new juce::TextButton (laneShortName (kinds[i]) + chooserArrow));
            chooser->setTooltip (laneKindName (kinds[i]) + ": click to show another controller in this lane. The wheel here makes the lane "
                                 "taller or shorter with Alt held; Shift+Alt+wheel sets every lane alike.");
            chooser->onClick = [this, i] { owner.showKindMenu (*choosers[i], i, false); };
            auto* fold = folds.add (new FoldButton());
            fold->folded = owner.folded.count (kinds[i]) > 0;
            fold->onClick = [this, i]
            {
                const auto kind = owner.shown[i];
                if (! owner.folded.erase (kind))
                    owner.folded.insert (kind);
                folds[i]->folded = owner.folded.count (kind) > 0;
                owner.clampScroll();
                owner.panel.resized();
                owner.panel.repaint();
            };
            auto* add = adds.add (new juce::TextButton ("+"));
            add->setTooltip ("Add a controller lane below this one.");
            add->onClick = [this, i] { owner.showKindMenu (*adds[i], i, true); };
            auto* hide = hides.add (new juce::TextButton (juce::CharPointer_UTF8 ("\xc3\x97")));
            hide->setTooltip ("Hide this lane (its points stay in the clip).");
            hide->onClick = [this, i]
            {
                auto kinds = owner.shown;
                kinds.remove (i);
                owner.setShown (kinds);
            };
            for (auto* b : std::initializer_list<juce::Component*> { chooser, fold, add, hide })
            {
                b->setWantsKeyboardFocus (false);
                addAndMakeVisible (b);
            }
        }
        resized();
    }

    void resized() override
    {
        // Two rows per lane: the chooser, then + and x side by side; a folded lane shows its chooser alone.
        const auto& t = ThemeLookAndFeel::theme (*this);
        for (int i = 0; i < choosers.size(); ++i)
        {
            auto r = juce::Rectangle<int> (0, owner.laneTop (i) - owner.scroll, getWidth(), owner.laneHeight (i)).withTrimmedTop (t.line);
            auto first = r.removeFromTop (t.size.ruler).reduced (t.space.xxs);
            folds[i]->folded = owner.folded.count (owner.shown[i]) > 0;
            folds[i]->setBounds (first.removeFromLeft (first.getHeight()));
            choosers[i]->setBounds (first);
            const auto roomy = r.getHeight() >= t.size.ruler;
            auto second = r.removeFromTop (t.size.ruler).reduced (t.space.xxs);
            adds[i]->setVisible (roomy);
            hides[i]->setVisible (roomy);
            adds[i]->setBounds (second.removeFromLeft (second.getWidth() / 2).withTrimmedRight (t.space.xxs / 2));
            hides[i]->setBounds (second.withTrimmedLeft (t.space.xxs / 2));
        }
    }

private:
    ControllerLanes& owner;
    juce::OwnedArray<juce::TextButton> choosers, adds, hides;
    juce::OwnedArray<FoldButton> folds;
};

const char* penActionOf (PenShape shape)
{
    switch (shape)
    {
        case PenShape::free:     return "notes.penFree";
        case PenShape::line:     return "notes.penLine";
        case PenShape::sine:     return "notes.penSine";
        case PenShape::triangle: return "notes.penTriangle";
        case PenShape::square:   return "notes.penSquare";
        case PenShape::random:   return "notes.penRandom";
    }
    return "notes.penFree";
}

ControllerLanes::ControllerLanes (juce::Component& p, Actions& a, ActionScope& s, Host h)
    : panel (p), actions (a), scope (s), host (std::move (h)), curves (p, a, s), headers (std::make_unique<Headers> (*this))
{
    panel.addChildComponent (*headers);
    velocityAdd.setButtonText ("+");
    velocityAdd.setWantsKeyboardFocus (false);
    velocityAdd.setTooltip ("Add a controller lane under the notes: pitch bend, the mod wheel or any CC.");
    velocityAdd.onClick = [this] { showKindMenu (velocityAdd, -1, true); };
    panel.addChildComponent (velocityAdd);

    curves.selectedIn = [this] (const CurveLane& l) { return l.id() == selectedLane ? selectedPoints : juce::Array<int>(); };
    curves.select = [this] (const CurveLane& l, const juce::Array<int>& points)
    {
        selectedLane = l.id();
        selectedPoints = points;
        if (! points.isEmpty() && host.pointsSelected != nullptr)
            host.pointsSelected();
        panel.repaint();
    };
    curves.snap = host.snap;
    curves.snapValue = [] (const CurveLane& l, float value, const juce::ModifierKeys& mods)
    {
        const auto* c = dynamic_cast<const ControllerLane*> (&l);
        return c != nullptr && ! mods.isAltDown() ? snapToCentre (c->kind(), value) : value;
    };
    curves.movePlayhead = host.movePlayhead;
    curves.timeText = host.beatText;
    curves.laneMenuItems = [this] (juce::PopupMenu& menu, std::shared_ptr<const CurveLane> l) { laneMenuItems (menu, std::move (l)); };
    curves.geometryOf = [this] (const CurveLane& l) { const auto i = indexOf (l); return i >= 0 ? geometry (i) : LaneGeometry(); };
}

ControllerLanes::~ControllerLanes() = default;

//==============================================================================
// What shows

void ControllerLanes::show (te::MidiClip* c)
{
    if (c != clip.get())
    {
        clip = c;
        scroll = 0;
        clearSelection();
    }
    refresh();
}

void ControllerLanes::refresh()
{
    const auto now = clip != nullptr ? shownControllerLanes (*clip) : juce::Array<int>();
    if (now != shown)
    {
        shown = now;
        headers->rebuild (shown);
    }
    headers->setVisible (! shown.isEmpty());
    // The selection stays only where it still points at a lane's points.
    if (const auto on = selected())
    {
        const auto count = (int) on->points().size();
        selectedPoints.removeIf ([count] (int i) { return i >= count; });
    }
    else
    {
        clearSelection();
    }
    clampScroll();
}

void ControllerLanes::setShown (juce::Array<int> kinds)
{
    if (clip == nullptr)
        return;
    setShownControllerLanes (*clip, kinds);
    refresh();
    panel.resized();
    panel.repaint();
}

int ControllerLanes::commonHeight() const   { return juce::jlimit (minHeight(), maxHeight(), allHeights > 0 ? allHeights : ThemeLookAndFeel::theme (panel).size.notesLane); }
int ControllerLanes::minHeight() const      { const auto& t = ThemeLookAndFeel::theme (panel); return t.size.ruler + 2 * t.line; }
int ControllerLanes::maxHeight() const      { return std::max (minHeight(), (host.tallest != nullptr ? host.tallest() : 4) * ThemeLookAndFeel::theme (panel).size.notesLane); }   // Settings: Tallest lane

int ControllerLanes::heightOfKind (int kind) const
{
    const auto it = heights.find (kind);
    return it != heights.end() ? juce::jlimit (minHeight(), maxHeight(), it->second) : commonHeight();
}

void ControllerLanes::setAllHeights (int h)
{
    heights.clear();
    folded.clear();
    allHeights = h;
    clampScroll();
    headers->resized();
}

int ControllerLanes::laneHeight (int index) const
{
    if (! juce::isPositiveAndBelow (index, shown.size()))
        return commonHeight();
    return folded.count (shown[index]) > 0 ? minHeight() : heightOfKind (shown[index]);
}

void ControllerLanes::setLaneHeight (int index, int height)
{
    if (! juce::isPositiveAndBelow (index, shown.size()))
        return;
    folded.erase (shown[index]);   // sized by hand: open
    heights[shown[index]] = juce::jlimit (minHeight(), maxHeight(), height);
    clampScroll();
    headers->resized();
}

int ControllerLanes::dividerAt (juce::Point<int> p) const
{
    if (! lanesArea.contains (p.withY (lanesArea.getY())) && ! headersArea.contains (p.withY (headersArea.getY())))
        return -1;
    const auto grab = ThemeLookAndFeel::theme (panel).size.edgeGrab / 2;
    for (int i = 0; i + 1 < shown.size(); ++i)
        if (std::abs (p.y - (lanesArea.getY() + laneTop (i + 1) - scroll)) <= grab && lanesArea.getY() + laneTop (i + 1) - scroll < lanesArea.getBottom())
            return i;
    return -1;
}

int ControllerLanes::laneTop (int index) const
{
    auto top = 0;
    for (int i = 0; i < index; ++i)
        top += laneHeight (i);
    return top;
}

int ControllerLanes::totalHeight() const   { return laneTop (shown.size()); }

int ControllerLanes::heightFor (int panelHeight, int velocityHeight) const
{
    if (shown.isEmpty())
        return 0;
    // With the velocity lane, half the panel; a short panel still gets a quarter of itself for one lane.
    return std::min (totalHeight(), std::max (panelHeight / 2 - velocityHeight, std::min (laneHeight (0), panelHeight / 4)));
}

void ControllerLanes::setBounds (juce::Rectangle<int> h, juce::Rectangle<int> l, juce::Rectangle<int> velocityHeader)
{
    headersArea = h;
    lanesArea = l;
    const auto& t = ThemeLookAndFeel::theme (panel);
    auto second = velocityHeader.withTrimmedTop (t.size.ruler).withHeight (t.size.ruler).reduced (t.space.xxs);
    velocityAdd.setVisible (clip != nullptr && velocityHeader.getHeight() >= 2 * t.size.ruler);   // a folded velocity lane: no room
    velocityAdd.setBounds (second.withWidth (second.getWidth() / 2));
    clampScroll();
    headers->setBounds (headersArea);
    headers->resized();
}

void ControllerLanes::clampScroll()
{
    scroll = juce::jlimit (0, std::max (0, totalHeight() - lanesArea.getHeight()), scroll);
}

juce::Rectangle<int> ControllerLanes::laneArea (int index) const
{
    return { lanesArea.getX(), lanesArea.getY() + laneTop (index) - scroll, lanesArea.getWidth(), laneHeight (index) };
}

int ControllerLanes::laneAtY (int y) const
{
    if (y < lanesArea.getY() || y >= lanesArea.getBottom())
        return -1;
    for (int i = 0; i < shown.size(); ++i)
        if (const auto r = laneArea (i); y >= r.getY() && y < r.getBottom())
            return i;
    return -1;
}

int ControllerLanes::laneAt (juce::Point<int> p) const
{
    return lanesArea.contains (p) ? laneAtY (p.y) : -1;
}

LaneGeometry ControllerLanes::geometry (int index) const
{
    const auto& t = ThemeLookAndFeel::theme (panel);
    LaneGeometry geo;
    geo.area = laneArea (index).toFloat().reduced (0.0f, (float) t.space.xs);
    geo.left = (float) lanesArea.getX();
    geo.right = (float) lanesArea.getRight();
    geo.toX = host.toX;
    geo.toTime = host.toBeat;
    return geo;
}

std::shared_ptr<const ControllerLane> ControllerLanes::lane (int index) const
{
    if (clip == nullptr || ! juce::isPositiveAndBelow (index, shown.size()))
        return nullptr;
    return std::make_shared<const ControllerLane> (*clip, shown[index]);
}

int ControllerLanes::indexOf (const CurveLane& l) const
{
    for (int i = 0; i < shown.size(); ++i)
        if (lane (i)->id() == l.id())
            return i;
    return -1;
}

std::shared_ptr<const ControllerLane> ControllerLanes::selected() const
{
    for (int i = 0; i < shown.size(); ++i)
        if (auto l = lane (i); l->id() == selectedLane)
            return l;
    return nullptr;
}

//==============================================================================
// Painting

void ControllerLanes::paintWells (juce::Graphics& g) const
{
    // Each lane: its header at the keys' side, its well (the velocity lane's), a divider above, and its name faint
    // inside at the left (the header has room only for the short one).
    const auto& t = ThemeLookAndFeel::theme (panel);
    for (int i = 0; i < shown.size(); ++i)
    {
        const auto r = laneArea (i);
        if (r.getBottom() <= lanesArea.getY() || r.getY() >= lanesArea.getBottom())
            continue;
        {
            juce::Graphics::ScopedSaveState keep (g);
            g.reduceClipRegion (headersArea);
            paintHeader (g, panel, t, r.withX (headersArea.getX()).withWidth (headersArea.getWidth()).toFloat(), "arrangement/header", Side::right);
        }
        juce::Graphics::ScopedSaveState keep (g);
        g.reduceClipRegion (lanesArea);
        paintRuler (g, panel, t, r.toFloat(), "arrangement/notes/velocity");
        paintDivider (g, panel, t, r.toFloat(), Side::top);
        g.setColour (t.roles.textMuted);
        ThemeText::draw (g, t, TextStyle::small, laneKindName (shown[i]),
                         r.toFloat().reduced ((float) t.space.s, (float) t.space.xs).withHeight ((float) t.size.row), juce::Justification::topLeft);
    }
}

void ControllerLanes::paintCurves (juce::Graphics& g) const
{
    const auto& t = ThemeLookAndFeel::theme (panel);
    juce::Graphics::ScopedSaveState keep (g);
    g.reduceClipRegion (lanesArea);
    for (int i = 0; i < shown.size(); ++i)
    {
        const auto r = laneArea (i);
        if (r.getBottom() <= lanesArea.getY() || r.getY() >= lanesArea.getBottom())
            continue;
        const auto geo = geometry (i);
        if (shown[i] == lanes::pitchBend)   // centre: no bend
        {
            g.setColour (t.roles.gridBar);
            g.fillRect (geo.left, geo.y (laneDefault (lanes::pitchBend)), geo.right - geo.left, (float) t.line);
        }
        juce::Graphics::ScopedSaveState inLane (g);
        g.reduceClipRegion (r);
        const auto l = lane (i);
        if (drag != Drag::none && drawing != nullptr && drawing->id() == l->id())   // a drag's preview
        {
            auto points = l->points();
            if (drag == Drag::draw)
                points = replacedPoints (points, placed);
            else if (erasing.has_value())
                points.erase (std::remove_if (points.begin(), points.end(), [this] (auto& p) { return erases (p.time); }),
                              points.end());
            curves.paint (g, PreviewLane (*l, std::move (points)), geo);
        }
        else
        {
            curves.paint (g, *l, geo);
        }
    }
    if (drag == Drag::draw && pen != PenShape::free && pen != PenShape::line)   // the step being drawn, by the mouse
    {
        g.setColour (t.roles.textPrimary);
        ThemeText::draw (g, t, TextStyle::readout, penName (host.step != nullptr ? host.step() : 0.0),
                         juce::Rectangle<float> ((float) drawnAt.x + (float) t.space.m, (float) drawnAt.y - (float) t.size.row,
                                                 (float) t.size.rulerStep * 3, (float) t.size.row), juce::Justification::centredLeft);
    }
    if (const auto box = curves.boxBeingDrawn(); ! box.isEmpty())
    {
        g.setColour (t.roles.selectionBox);
        g.fillRect (box);
        g.setColour (t.roles.accent);
        g.drawRect (box.toFloat(), (float) t.line);
    }
}

//==============================================================================
// Mouse

float ControllerLanes::drawnValue (int kind, float value, const juce::ModifierKeys& mods) const
{
    value = juce::jlimit (0.0f, 1.0f, value);
    return mods.isAltDown() ? value : snapToCentre (kind, value);
}

void ControllerLanes::mouseDown (const juce::MouseEvent& e, Press press)
{
    const auto index = laneAt (e.getPosition());
    if (index < 0)
        return;
    const auto geo = geometry (index);
    if (press == Press::edit || e.mods.isPopupMenu())
    {
        curves.mouseDown (e, lane (index), geo);
        return;
    }
    drawing = lane (index);
    const auto beat = std::max (0.0, host.toBeat ((float) e.x));
    if (press == Press::erase)
    {
        drag = Drag::erase;
        eraseFrom = beat;
    }
    else
    {
        drag = Drag::draw;
        seed = juce::Time::currentTimeMillis();
        path = { { std::max (0.0, host.snap (beat, e.mods)), drawnValue (drawing->kind(), geo.value ((float) e.y), e.mods), 0.0f, false } };
    }
    mouseDrag (e);
}

bool ControllerLanes::mouseDrag (const juce::MouseEvent& e)
{
    if (drag == Drag::none || drawing == nullptr)
        return curves.mouseDrag (e);
    if (indexOf (*drawing) < 0)   // its lane was hidden mid-drag: nothing is written
    {
        drag = Drag::none;
        drawing = nullptr;
        return true;
    }
    drawnAt = e.getPosition();
    drawMods = e.mods;
    const auto beat = std::max (0.0, host.toBeat ((float) e.x));
    if (drag == Drag::erase)
    {
        erasing = juce::Range<double>::between (eraseFrom, beat);
    }
    else
    {
        if (e.mouseWasDraggedSinceMouseDown())
            path.push_back ({ beat, drawnValue (drawing->kind(), geometry (indexOf (*drawing)).value ((float) e.y), e.mods), 0.0f, false });
        updateDrawing();
    }
    clearSelection();
    panel.repaint();
    return true;
}

void ControllerLanes::updateDrawing()
{
    auto drawn = path;
    if (pen != PenShape::free && drawn.size() > 1)   // the shapes run between grid lines (Alt: free)
        drawn.back().time = std::max (0.0, host.snap (drawn.back().time, drawMods));
    placed = penPoints (pen, drawn, penStep (host.step != nullptr ? host.step() : 0.0), seed);
}

void ControllerLanes::wheelPen (float delta, bool free)
{
    if (delta == 0.0f)
        return;
    const auto sign = delta > 0.0f ? 1.0 : -1.0;
    // A whole power of two a notch (from where it stands, to the next whole one); Alt: a quarter of a power, off the list's steps.
    penScale = free ? juce::jlimit ((double) penScaleMin, (double) penScaleMax, penScale + 0.25 * sign)
                    : juce::jlimit ((double) penScaleMin, (double) penScaleMax, sign > 0 ? std::floor (penScale + 1.0 + 1.0e-9) : std::ceil (penScale - 1.0 - 1.0e-9));
    if (drag == Drag::draw && drawing != nullptr)
        updateDrawing();
    panel.repaint();
}

bool ControllerLanes::mouseUp (const juce::MouseEvent& e)
{
    if (drag == Drag::none)
        return curves.mouseUp (e);
    // Written once, as one undo step.
    if (drawing != nullptr && indexOf (*drawing) >= 0)
    {
        if (drag == Drag::draw && ! placed.empty())
        {
            drawing->undo().beginNewTransaction();
            replacePoints (*drawing, placed);
        }
        else if (drag == Drag::erase && erasing.has_value())
        {
            // The points in the span as the lane is now (it may have changed since the drag began).
            const auto points = drawing->points();
            juce::Array<int> erased;
            for (int i = 0; i < (int) points.size(); ++i)
                if (erases (points[(size_t) i].time))
                    erased.add (i);
            if (! erased.isEmpty())
            {
                drawing->undo().beginNewTransaction();
                drawing->remove (erased);
            }
        }
    }
    drag = Drag::none;
    drawing = nullptr;
    path.clear();
    placed.clear();
    erasing.reset();
    panel.repaint();
    return true;
}

juce::String ControllerLanes::mouseMove (const juce::MouseEvent& e, Press press)
{
    const auto index = laneAt (e.getPosition());
    if (index < 0)
    {
        curves.mouseExit();
        return {};
    }
    if (press == Press::draw)
    {
        panel.setMouseCursor (host.toolPointer != nullptr ? host.toolPointer (true) : juce::MouseCursor (juce::MouseCursor::CrosshairCursor));
        for (const auto& [shape, name] : penShapes())
            if (shape == pen)
                return juce::String ("Draw (") + name + "): drag to draw " + laneKindName (shown[index])
                     + " values; the wheel while drawing makes each step wider or narrower (Alt and the wheel: freely). The shapes are in the tool row; Shift+P cycles them.";
    }
    if (press == Press::erase)
    {
        panel.setMouseCursor (host.toolPointer != nullptr ? host.toolPointer (false) : juce::MouseCursor (juce::MouseCursor::PointingHandCursor));
        return "Erase: drag across points to delete them.";
    }
    const auto l = lane (index);
    const auto geo = geometry (index);
    panel.setMouseCursor (curves.cursorAt (*l, geo, e.getPosition()));
    return laneKindName (shown[index]) + ": " + curves.mouseMove (e, *l, geo);
}

void ControllerLanes::mouseExit()   { curves.mouseExit(); }

int ControllerLanes::heightStep (float delta) const
{
    // A wheel notch is a fair step; a trackpad's small deltas still move it by a pixel rather than nothing.
    const auto step = juce::roundToInt (delta * 2.5f * (float) commonHeight());
    return step != 0 || delta == 0.0f ? step : (delta > 0.0f ? 1 : -1);
}

bool ControllerLanes::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    // Over a lane's header: that lane taller or shorter (Premiere's track heights).
    if (const auto index = headersArea.contains (e.getPosition()) ? laneAtY (e.y) : -1;
        index >= 0 && e.mods.isAltDown() && ! e.mods.isShiftDown())   // Alt+wheel, as Alt+wheel sizes note rows
    {
        setLaneHeight (index, laneHeight (index) + heightStep (wheel.deltaY));
        panel.resized();
        panel.repaint();
        return true;
    }
    if ((! lanesArea.contains (e.getPosition()) && ! headersArea.contains (e.getPosition())) || e.mods.isAnyModifierKeyDown() || totalHeight() <= lanesArea.getHeight())
        return false;
    scroll -= juce::roundToInt (wheel.deltaY * (float) commonHeight());
    clampScroll();
    headers->resized();
    panel.repaint();
    return true;
}

const char* ControllerLanes::elementAt (juce::Point<int> p) const
{
    if (headersArea.contains (p))
        return "arrangement/header";
    if (const auto index = laneAt (p); index >= 0)   // the bend handle or the curve under the mouse, else the lane's well
        if (const auto* under = curves.elementAt (*lane (index), geometry (index), p))
            return under;
    return lanesArea.contains (p) ? "arrangement/notes/velocity" : nullptr;
}

//==============================================================================
// Menus

juce::String ControllerLanes::penName (double grid) const
{
    juce::String name;
    for (const auto& [shape, n] : penShapes())
        if (shape == pen)
            name = n;
    if (pen == PenShape::free || pen == PenShape::line || grid <= 0.0)
        return name;
    return name + ", " + stepName (penStep (grid)) + " steps";
}

void ControllerLanes::showKindMenu (juce::Component& target, int index, bool adding)
{
    // The controllers (Velocity and Release are the stalk lane's chooser's), those with data in the clip ticked.
    if (clip == nullptr)
        return;
    const auto withData = controllerKindsIn (*clip);
    const auto choose = [this, index, adding] (int kind)
    {
        return [this, index, adding, kind]
        {
            auto kinds = shown;
            if (adding)
                kinds.insert (index + 1, kind);
            else if (juce::isPositiveAndBelow (index, kinds.size()))
            {
                if (const auto elsewhere = kinds.indexOf (kind); elsewhere >= 0)   // shown in another lane: they swap
                    kinds.set (elsewhere, kinds[index]);
                kinds.set (index, kind);
            }
            setShown (kinds);
        };
    };
    const auto item = [&] (juce::PopupMenu& m, int kind, const juce::String& name)
    {
        m.addItem (name, ! adding || ! shown.contains (kind), withData.contains (kind), choose (kind));
    };
    juce::PopupMenu menu;
    menu.addSectionHeader (adding ? "Add a lane" : "Show in this lane");
    for (auto kind : mainLaneKinds())
        if (isControllerLane (kind))
            item (menu, kind, laneKindName (kind));
    juce::PopupMenu other;
    for (int from = 0; from < 128; from += 16)
    {
        juce::PopupMenu group;
        for (int cc = from; cc < from + 16; ++cc)
            item (group, cc, laneKindName (cc));
        other.addSubMenu ("CC " + juce::String (from) + juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x93")) + juce::String (from + 15), group);
    }
    menu.addSubMenu ("Other controller", other);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target));
}

void ControllerLanes::laneMenuItems (juce::PopupMenu& menu, std::shared_ptr<const CurveLane> on)
{
    const auto* c = dynamic_cast<const ControllerLane*> (on.get());
    if (c == nullptr || clip == nullptr)
        return;
    menu.addSeparator();
    if (c->kind() == lanes::pitchBend)
    {
        // A display only: what the lane's top means in semitones (the synth sets its own range).
        juce::PopupMenu range;
        const auto now = bendRange (*clip);
        for (auto semitones : { 1, 2, 3, 4, 5, 7, 12, 24, 48 })
            range.addItem (juce::String (juce::CharPointer_UTF8 ("\xc2\xb1")) + juce::String (semitones) + " semitones", true, semitones == now,
                           [this, semitones, keep = clip]
                           {
                               keep->edit.getUndoManager().beginNewTransaction();
                               setBendRange (*keep, semitones);
                               panel.repaint();
                           });
        menu.addSubMenu ("Bend range", range);
    }
    const auto kind = c->kind();
    menu.addItem ("Equal heights", [this, kind]
    {
        if (equalHeights != nullptr)
            equalHeights (heightOfKind (kind));
    });
    menu.addItem ("Hide lane", [this, kind]
    {
        auto kinds = shown;
        kinds.removeFirstMatchingValue (kind);
        setShown (kinds);
    });
    menu.addSeparator();   // the panel's: the grid
    menu.addSubMenu ("Grid", gridMenu (clip->edit));
}

//==============================================================================
// The Edit actions on selected points

void ControllerLanes::clearSelection()
{
    if (selectedPoints.isEmpty() && selectedLane.isEmpty())
        return;
    selectedLane = {};
    selectedPoints.clear();
    panel.repaint();
}

void ControllerLanes::deleteSelected()       { if (const auto l = selected()) curves.deleteSelected (*l); }
void ControllerLanes::copySelected()         { if (const auto l = selected()) curves.copySelected (*l); }
void ControllerLanes::pasteAt (double beat)  { if (const auto l = selected()) curves.paste (*l, beat); }
void ControllerLanes::duplicateSelected()    { if (const auto l = selected()) curves.duplicateSelected (*l); }
void ControllerLanes::selectAll()            { if (const auto l = selected()) curves.selectAll (*l); }
} // namespace wwd
