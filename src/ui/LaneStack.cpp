#include "LaneStack.h"
#include "GridMenu.h"
#include "StyleMenu.h"
#include "theme/Material.h"
#include "theme/ThemeLookAndFeel.h"
#include "theme/ThemeText.h"
#include "Panel.h"
#include <numeric>

namespace wwd
{
namespace
{
const juce::String chooserArrow = juce::CharPointer_UTF8 ("\xe2\x96\xbe");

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

/** The lanes' headers at the keys' side, scrolled with the lanes and clipped to the stack: each a header with the lane's
    fold arrow, its title and its chooser. A click selects the lane, a drag moves it up or down the stack, a right-click
    has its items. The edges that size lanes and the column are the panel's (`hitTest` leaves them to it). */
class LaneStack::Headers final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit Headers (LaneStack& o) : owner (o) {}

    void rebuild()
    {
        choosers.clear();
        folds.clear();
        if (moving.has_value() && ! owner.shown.contains (*moving))   // it went mid-drag
            cancelMove();
        for (auto kind : owner.shown)
        {
            auto* fold = folds.add (new FoldButton());
            fold->onClick = [this, kind] { owner.toggleFold (kind); };
            auto* chooser = choosers.add (new juce::TextButton (chooserArrow));
            chooser->setTooltip ("Show something else in this lane: velocity, release, pitch bend, the mod wheel or any CC.");
            chooser->onClick = [this, kind, chooser] { owner.showKindMenu (*chooser, kind); };
            for (auto* b : std::initializer_list<juce::Button*> { fold, chooser })
            {
                b->setWantsKeyboardFocus (false);
                addAndMakeVisible (b);
            }
        }
        resized();
    }

    void resized() override
    {
        for (int i = 0; i < folds.size(); ++i)
        {
            auto row = titleRow (i);
            folds[i]->folded = owner.allFolded || owner.folded.count (owner.shown[i]) > 0;
            folds[i]->setBounds (row.removeFromLeft (row.getHeight()));
            choosers[i]->setBounds (row.removeFromRight (row.getHeight()));
        }
        repaint();
    }

    bool hitTest (int x, int y) override { return owner.edgeAt (juce::Point<int> (x, y) + getPosition()).kind == Edge::Kind::none; }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        for (int i = 0; i < owner.shown.size(); ++i)
        {
            const auto r = laneRow (i).toFloat();
            paintHeader (g, *this, t, r, "arrangement/header", Side::right);
            paintDivider (g, *this, t, r, Side::top);
            auto title = titleRow (i);
            title = title.withTrimmedLeft (title.getHeight() + t.space.xs).withTrimmedRight (title.getHeight());
            g.setColour (t.roles.textPrimary);
            ThemeText::draw (g, t, TextStyle::small, laneKindName (owner.shown[i]), title.toFloat(), juce::Justification::centredLeft);
            if (owner.byHeader && owner.chosen == owner.shown[i])
                paintSelection (g, t, r.reduced ((float) t.line), 0.0f, "arrangement/header");
        }
        if (dropAt >= 0)   // where a dragged lane lands
        {
            g.setColour (t.roles.accent);
            const auto y = owner.laneTop (dropAt) - owner.scroll;
            g.fillRect (0, juce::jlimit (0, std::max (0, getHeight() - 2 * t.line), y - t.line), getWidth(), 2 * t.line);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const auto i = owner.laneAtY (e.y + getY());
        setTooltip (i < 0 ? juce::String() : laneKindName (owner.shown[i]) + ": click to select the lane (Delete then hides it, its data stays), drag to move it up or down. "
                                                 "Alt+wheel makes it taller or shorter; Shift+Alt+wheel sets every lane alike.");
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        owner.panel.grabKeyboardFocus();
        const auto i = owner.laneAtY (e.y + getY());
        dropAt = -1;
        moving = i >= 0 && ! e.mods.isPopupMenu() ? std::optional (owner.shown[i]) : std::nullopt;
        if (i < 0)
            return;
        owner.selectLane (owner.shown[i]);
        if (e.mods.isPopupMenu())
            owner.showHeaderMenu (owner.shown[i]);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! moving.has_value() || (dropAt < 0 && e.getDistanceFromDragStart() < dragSlop))
            return;
        dropAt = 0;
        while (dropAt < owner.shown.size() && e.y > owner.laneTop (dropAt) - owner.scroll + owner.laneHeight (dropAt) / 2)
            ++dropAt;
        repaint();
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        const auto from = moving.has_value() ? owner.shown.indexOf (*moving) : -1, to = std::min (dropAt, owner.shown.size());
        cancelMove();
        if (from < 0 || to < 0)
            return;
        auto kinds = owner.shown;
        kinds.move (from, to > from ? to - 1 : to);
        owner.setShown (kinds);
    }

    /** Esc, or the lane went: the rest of the drag does nothing. False when no lane was moving. */
    bool cancelMove()
    {
        const auto was = std::exchange (dropAt, -1) >= 0;
        moving.reset();
        repaint();
        return was;
    }

private:
    LaneStack& owner;
    juce::OwnedArray<juce::TextButton> choosers;
    juce::OwnedArray<FoldButton> folds;
    std::optional<int> moving;      // the lane being dragged (its kind)
    int dropAt = -1;                // the lane it would go above

    juce::Rectangle<int> laneRow (int i) const { return { 0, owner.laneTop (i) - owner.scroll, getWidth(), owner.laneHeight (i) }; }
    juce::Rectangle<int> titleRow (int i) const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        return laneRow (i).withTrimmedTop (t.line).removeFromTop (t.size.ruler).reduced (t.space.xxs);
    }
};

/** The row at the bottom of the stack: its grip (drag it to dock the stack over or under the notes), the arrow that folds
    every lane, and *+ Add lane*. */
class LaneStack::BottomRow final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit BottomRow (LaneStack& o) : owner (o)
    {
        setTooltip ("Drag to move the lanes over or under the notes; double-click folds them all.");
        fold.setTooltip ("Fold every lane to its header, or open them again.");
        fold.onClick = [this] { owner.host.setFolded (! owner.allFolded); };
        add.setWantsKeyboardFocus (false);
        add.setTooltip ("Show another lane: velocity, release, pitch bend, the mod wheel or any CC. A dot marks one that holds data in this clip.");
        add.onClick = [this] { owner.showAddMenu (add); };
        addAndMakeVisible (fold);
        addAndMakeVisible (add);
    }

    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        auto row = getLocalBounds().withTrimmedTop (t.line).reduced (t.space.xxs);
        fold.folded = owner.allFolded;
        fold.setBounds (row.removeFromLeft (row.getHeight()));
        row.removeFromLeft (t.space.xs);
        grip = row.removeFromLeft (row.getHeight() + t.space.s);
        row.removeFromLeft (t.space.xs);
        add.setBounds (row.removeFromLeft (ThemeText::fitWidth (t, TextStyle::button, add.getButtonText())));
        repaint();
    }

    bool hitTest (int x, int y) override { return owner.edgeAt (juce::Point<int> (x, y) + getPosition()).kind == Edge::Kind::none; }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        paintHeader (g, *this, t, getLocalBounds().toFloat(), "arrangement/header", Side::top);
        paintGrip (g, t, grip.toFloat().withSizeKeepingCentre ((float) grip.getWidth(), (float) t.space.s), t.roles.textFaint);
    }

    void mouseDrag (const juce::MouseEvent& e) override        { owner.host.gripDrag (e); }
    void mouseUp (const juce::MouseEvent&) override            { owner.host.gripDrop(); }
    void mouseDoubleClick (const juce::MouseEvent&) override   { owner.host.setFolded (! owner.allFolded); }

private:
    LaneStack& owner;
    FoldButton fold;
    juce::TextButton add { "+ Add lane" };
    juce::Rectangle<int> grip;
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

LaneStack::LaneStack (juce::Component& p, Actions& a, ActionScope& s, Host h)
    : panel (p), actions (a), scope (s), host (std::move (h)), curves (p, a, s), headers (std::make_unique<Headers> (*this)), bottomRow (std::make_unique<BottomRow> (*this))
{
    panel.addChildComponent (*headers);
    panel.addChildComponent (*bottomRow);

    const auto kindOf = [] (const CurveLane& l) { return static_cast<const ControllerLane&> (l).kind(); };   // the only lanes it's given
    curves.selectedIn = [this, kindOf] (const CurveLane& l) { return chosen == kindOf (l) ? selectedPoints : juce::Array<int>(); };
    curves.select = [this, kindOf] (const CurveLane& l, const juce::Array<int>& points)
    {
        chosen = kindOf (l);
        byHeader = false;
        selectedPoints = points;
        if (! points.isEmpty())
            host.selected();
        host.selectionChanged();
        headers->repaint();
        panel.repaint();
    };
    curves.snap = host.snap;
    curves.snapValue = [this, kindOf] (const CurveLane& l, float value, const juce::ModifierKeys& mods)
    {
        return mods.isAltDown() ? value : snapToCentre (kindOf (l), value, centreReach());
    };
    curves.newPointsStep = [this, kindOf] (const CurveLane& l) { return clip != nullptr && laneOptions (*clip, kindOf (l)).newLinesStep; };
    curves.movePlayhead = host.movePlayhead;
    curves.timeText = host.beatText;
    curves.laneMenuItems = [this, kindOf] (juce::PopupMenu& menu, std::shared_ptr<const CurveLane> l) { laneMenuItems (menu, kindOf (*l)); };
    curves.geometryOf = [this] (const CurveLane& l) { const auto i = indexOf (l); return i >= 0 ? geometry (i) : LaneGeometry(); };
}

LaneStack::~LaneStack() = default;

bool LaneStack::cancelMove()   { return headers->cancelMove(); }

//==============================================================================
// What shows

void LaneStack::show (te::MidiClip* c, bool onlyStalks)
{
    stalksOnly = onlyStalks;
    if (c != clip.get())
    {
        clip = c;
        scroll = 0;
        shown.clear();
        headers->rebuild();
        clearSelection();
    }
    refresh();
}

void LaneStack::refresh()
{
    auto now = clip != nullptr ? shownLanes (*clip, { setting (settings::notesVelocityLane), setting (settings::notesDataLanes) }) : juce::Array<int>();
    // A clip that shows what it holds: a lane emptied while it's open stays open, where it was.
    if (clip != nullptr && setting (settings::notesDataLanes) && ! hasChosenLanes (*clip))
        for (int i = 0; i < shown.size(); ++i)
            if (! isStalkLane (shown[i]) && ! now.contains (shown[i]))
                now.insert (std::min (i, now.size()), shown[i]);
    if (stalksOnly)
        now.removeIf ([] (int kind) { return ! isStalkLane (kind); });
    if (now != shown)
    {
        shown = now;
        headers->rebuild();
    }
    headers->setVisible (! shown.isEmpty());
    bottomRow->setVisible (clip != nullptr);
    // The selection stays only where it still points at something.
    if (chosen.has_value() && ! shown.contains (*chosen))
        clearSelection();
    else if (const auto on = selectedCurve())
    {
        const auto count = (int) on->points().size();
        selectedPoints.removeIf ([count] (int i) { return i >= count; });
    }
    clampScroll();
}

void LaneStack::setShown (juce::Array<int> kinds)
{
    if (clip == nullptr)
        return;
    if (stalksOnly)   // a beat clip's own controllers, if it has any chosen, aren't these lanes' to drop
        for (auto kind : shownLanes (*clip, {}))
            if (! isStalkLane (kind))
                kinds.add (kind);
    setShownLanes (*clip, kinds);
    refresh();
    host.relayout();
}

void LaneStack::changeKind (int from, int to)
{
    const auto index = shown.indexOf (from);
    if (index < 0)
        return;
    auto kinds = shown;
    if (const auto elsewhere = kinds.indexOf (to); elsewhere >= 0)
        kinds.set (elsewhere, from);
    kinds.set (index, to);
    const auto wasChosen = chosen == from;
    setShown (kinds);
    if (wasChosen)
        selectLane (to);
}

int LaneStack::minHeight() const      { const auto& t = ThemeLookAndFeel::theme (panel); return t.size.ruler + 2 * t.line; }
int LaneStack::maxHeight() const      { return std::max (minHeight(), setting (settings::notesTallestLane) * ThemeLookAndFeel::theme (panel).size.notesLane); }

int LaneStack::heightOfKind (int kind) const
{
    const auto& size = ThemeLookAndFeel::theme (panel).size;
    const auto it = heights.find (kind);
    const auto wanted = it != heights.end() ? it->second : allHeights > 0 ? allHeights : kind == lanes::velocity ? size.notesVelocity : size.notesLane;
    return juce::jlimit (minHeight(), maxHeight(), wanted);
}

void LaneStack::setHeightOfKind (int kind, int height)
{
    folded.erase (kind);   // sized by hand: open
    heights[kind] = juce::jlimit (minHeight(), maxHeight(), height);
    if (allFolded)
        host.setFolded (false);
    clampScroll();
    headers->resized();
    host.relayout();
}

void LaneStack::setAllHeights (int h)
{
    heights.clear();
    folded.clear();
    allHeights = h > 0 ? juce::jlimit (minHeight(), maxHeight(), h) : 0;
    if (allFolded)
        host.setFolded (false);
    clampScroll();
    headers->resized();
    host.relayout();
}

void LaneStack::setFolded (bool f)
{
    allFolded = f;
    clampScroll();
    headers->resized();
    bottomRow->resized();
}

void LaneStack::toggleFold (int kind)
{
    if (allFolded)   // this one opens, the others stay folded
    {
        for (auto k : shown)
            folded.insert (k);
        folded.erase (kind);
        host.setFolded (false);
    }
    else if (folded.erase (kind) == 0)
        folded.insert (kind);
    clampScroll();
    headers->resized();
    host.relayout();
}

int LaneStack::laneHeight (int index) const
{
    return allFolded || folded.count (shown[index]) > 0 ? minHeight() : heightOfKind (shown[index]);
}

int LaneStack::fittingHeaderWidth() const
{
    const auto& t = ThemeLookAndFeel::theme (panel);
    auto widest = 0.0f;
    for (auto kind : shown)
        widest = std::max (widest, ThemeText::width (t, TextStyle::small, laneKindName (kind)));
    return shown.isEmpty() ? 0 : (int) std::ceil (widest) + 2 * t.size.ruler + 2 * t.space.s;   // the title between its two buttons
}

//==============================================================================
// The edges

LaneStack::Edge LaneStack::edgeAt (juce::Point<int> p) const
{
    const auto grab = ThemeLookAndFeel::theme (panel).size.edgeGrab / 2;
    if (shown.isEmpty() || ! stackArea.expanded (0, grab).contains (p))
        return {};
    if (std::abs (p.y - (overNotes ? stackArea.getBottom() : stackArea.getY())) <= grab)
        return { Edge::Kind::stack, -1 };
    for (int i = 0; i + 1 < shown.size(); ++i)
        if (const auto y = laneArea (i).getBottom(); std::abs (p.y - y) <= grab && y > lanesArea.getY() && y < lanesArea.getBottom())
            return { Edge::Kind::between, i };
    if (headersArea.contains (p) && p.x >= headersArea.getRight() - grab)
        return { Edge::Kind::headers, -1 };
    return {};
}

bool LaneStack::hoverEdge (juce::Point<int> p, juce::String& tip)
{
    const auto on = edgeAt (p).kind;
    if (on == Edge::Kind::none)
        return false;
    panel.setMouseCursor (on == Edge::Kind::headers ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::UpDownResizeCursor);
    tip = on == Edge::Kind::stack ? "Drag to make every lane taller or shorter."
        : on == Edge::Kind::between ? "Drag to make one lane taller and the other shorter."
                                    : "Drag to make the lanes' titles, and the keys with them, wider or narrower; double-click to fit the titles.";
    return true;
}

bool LaneStack::pressEdge (const juce::MouseEvent& e)
{
    edge = edgeAt (e.getPosition());
    if (edge.kind == Edge::Kind::none)
        return false;
    drag = Drag::edge;
    startSizes.clear();
    if (edge.kind == Edge::Kind::headers)
    {
        startSizes = { headersArea.getWidth() };
        if (e.getNumberOfClicks() == 2)
        {
            drag = Drag::none;
            host.setHeaderWidth (0);
        }
        return true;
    }
    for (int i = 0; i < shown.size(); ++i)
        startSizes.push_back (laneHeight (i));
    return true;
}

void LaneStack::dragEdge (const juce::MouseEvent& e)
{
    if (edge.kind == Edge::Kind::headers)
        return host.setHeaderWidth (std::max (1, startSizes[0] + e.getDistanceFromDragStartX()));
    if (startSizes.size() != (size_t) shown.size())   // a lane came or went mid-drag
        return;
    const auto low = minHeight(), high = maxHeight();
    const auto dy = e.getDistanceFromDragStartY();
    auto now = startSizes;
    if (edge.kind == Edge::Kind::stack)   // away from the lanes is taller; every lane scales alike
    {
        const auto stays = [this] (size_t i) { return ! allFolded && folded.count (shown[(int) i]) > 0; };   // a folded one, among open ones
        auto total = 0;
        for (size_t i = 0; i < startSizes.size(); ++i)
            total += stays (i) ? 0 : startSizes[i];
        const auto scale = std::max (0.0, (double) (total + (overNotes ? dy : -dy)) / (double) std::max (1, total));
        for (size_t i = 0; i < now.size(); ++i)
            if (! stays (i))
                now[i] = juce::jlimit (low, high, juce::roundToInt ((double) now[i] * scale));
    }
    else   // between two lanes: what one gains the other loses, down to the smallest a lane can be
    {
        const auto upper = (size_t) edge.above, lower = upper + 1;
        const auto from = std::max (low - startSizes[upper], startSizes[lower] - high);
        const auto to = std::min (high - startSizes[upper], startSizes[lower] - low);
        const auto moved = from <= to ? juce::jlimit (from, to, dy) : 0;   // no room either way: nothing moves
        now[upper] += moved;
        now[lower] -= moved;
    }
    for (int i = 0; i < shown.size(); ++i)
        if (now[(size_t) i] != laneHeight (i))
            setHeightOfKind (shown[i], now[(size_t) i]);
}

int LaneStack::laneTop (int index) const
{
    auto top = 0;
    for (int i = 0; i < index; ++i)
        top += laneHeight (i);
    return top;
}

int LaneStack::heightFor (int panelHeight) const
{
    if (clip == nullptr)
        return 0;
    const auto row = ThemeLookAndFeel::theme (panel).size.ruler;
    // Half the panel at most; a short panel still gets a quarter of itself for one lane.
    const auto one = shown.isEmpty() ? 0 : std::min (laneHeight (0), panelHeight / 4);
    return row + std::min (totalHeight(), std::max (panelHeight / 2 - row, one));
}

void LaneStack::setBounds (juce::Rectangle<int> stack, int headerWidth, bool over)
{
    stackArea = stack;
    overNotes = over;
    auto body = stack;
    bottomRow->setBounds (body.removeFromBottom (std::min (body.getHeight(), ThemeLookAndFeel::theme (panel).size.ruler)));
    headersArea = body.removeFromLeft (headerWidth);
    lanesArea = body;
    clampScroll();
    headers->setBounds (headersArea);
    headers->resized();
}

void LaneStack::clampScroll()
{
    scroll = juce::jlimit (0, std::max (0, totalHeight() - lanesArea.getHeight()), scroll);
}

juce::Rectangle<int> LaneStack::laneArea (int index) const
{
    return { lanesArea.getX(), lanesArea.getY() + laneTop (index) - scroll, lanesArea.getWidth(), laneHeight (index) };
}

int LaneStack::laneAtY (int y) const
{
    if (y < lanesArea.getY() || y >= lanesArea.getBottom())
        return -1;
    for (int i = 0; i < shown.size(); ++i)
        if (const auto r = laneArea (i); y >= r.getY() && y < r.getBottom())
            return i;
    return -1;
}

juce::Rectangle<int> LaneStack::areaOf (int kind) const
{
    const auto i = shown.indexOf (kind);
    return i >= 0 ? laneArea (i) : juce::Rectangle<int>();
}

std::optional<int> LaneStack::stalkLaneAt (juce::Point<int> p) const
{
    const auto i = laneAt (p);
    return i >= 0 && isStalkLane (shown[i]) ? std::optional (shown[i]) : std::nullopt;
}

int LaneStack::laneAt (juce::Point<int> p) const
{
    return lanesArea.contains (p) ? laneAtY (p.y) : -1;
}

LaneGeometry LaneStack::geometry (int index) const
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

std::shared_ptr<const ControllerLane> LaneStack::lane (int index) const
{
    if (clip == nullptr || ! juce::isPositiveAndBelow (index, shown.size()) || ! isControllerLane (shown[index]))
        return nullptr;
    return std::make_shared<const ControllerLane> (*clip, shown[index]);
}

int LaneStack::indexOf (const CurveLane& l) const
{
    for (int i = 0; i < shown.size(); ++i)
        if (const auto own = lane (i); own != nullptr && own->id() == l.id())
            return i;
    return -1;
}

std::shared_ptr<const ControllerLane> LaneStack::selectedCurve() const
{
    return chosen.has_value() ? lane (shown.indexOf (*chosen)) : nullptr;
}

float LaneStack::centreReach() const { return (float) setting (settings::notesBendSnap) / 100.0f; }

//==============================================================================
// Painting

void LaneStack::paintWells (juce::Graphics& g) const
{
    const auto& t = ThemeLookAndFeel::theme (panel);
    juce::Graphics::ScopedSaveState keep (g);
    g.reduceClipRegion (lanesArea);
    for (int i = 0; i < shown.size(); ++i)
    {
        const auto r = laneArea (i).toFloat();
        paintRuler (g, panel, t, r, "arrangement/notes/velocity");
        paintDivider (g, panel, t, r, Side::top);
    }
}

void LaneStack::paintCurves (juce::Graphics& g) const
{
    const auto& t = ThemeLookAndFeel::theme (panel);
    juce::Graphics::ScopedSaveState keep (g);
    g.reduceClipRegion (lanesArea);
    for (int i = 0; i < shown.size(); ++i)
    {
        const auto r = laneArea (i);
        if (r.getBottom() <= lanesArea.getY() || r.getY() >= lanesArea.getBottom())
            continue;
        const auto l = lane (i);
        if (l == nullptr)   // Velocity and Release: the panel draws them
            continue;
        const auto geo = geometry (i);
        if (shown[i] == lanes::pitchBend)   // centre: no bend
        {
            g.setColour (t.roles.gridBar);
            g.fillRect (geo.left, geo.y (laneDefault (lanes::pitchBend)), geo.right - geo.left, (float) t.line);
        }
        juce::Graphics::ScopedSaveState inLane (g);
        g.reduceClipRegion (r);
        if (drawing != nullptr && drawing->id() == l->id())   // a drag's preview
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
    if (drag == Drag::draw && penUsesStep (host.tools().pen))   // the step being drawn, by the mouse
    {
        g.setColour (t.roles.textPrimary);
        ThemeText::draw (g, t, TextStyle::readout, penName (host.step()),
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

float LaneStack::drawnValue (int kind, float value, const juce::ModifierKeys& mods) const
{
    value = juce::jlimit (0.0f, 1.0f, value);
    return mods.isAltDown() ? value : snapToCentre (kind, value, centreReach());
}

void LaneStack::mouseDown (const juce::MouseEvent& e, Press press)
{
    const auto index = laneAt (e.getPosition());
    if (lane (index) == nullptr)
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

bool LaneStack::mouseDrag (const juce::MouseEvent& e)
{
    if (drag == Drag::edge)
    {
        dragEdge (e);
        return true;
    }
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

void LaneStack::updateDrawing()
{
    auto drawn = path;
    if (host.tools().pen != PenShape::free && drawn.size() > 1)   // the shapes run between grid lines (Alt: free)
        drawn.back().time = std::max (0.0, host.snap (drawn.back().time, drawMods));
    placed = penPoints (host.tools().pen, drawn, host.tools().penStepBeats (host.step()), seed);
    if (clip != nullptr && ! penUsesStep (host.tools().pen) && laneOptions (*clip, drawing->kind()).newLinesStep)   // the lane's own way
        for (auto& p : placed)
            p.step = true;
}

void LaneStack::wheelPen (float delta, bool free)
{
    if (delta == 0.0f)
        return;
    const auto sign = delta > 0.0f ? 1.0 : -1.0;
    host.tools().wheelPenStep (sign, free);
    if (drag == Drag::draw && drawing != nullptr)
        updateDrawing();
    panel.repaint();
}

bool LaneStack::mouseUp (const juce::MouseEvent& e)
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

juce::String LaneStack::mouseMove (const juce::MouseEvent& e, Press press)
{
    const auto index = laneAt (e.getPosition());
    if (lane (index) == nullptr)
    {
        curves.mouseExit();
        return {};
    }
    if (press == Press::draw)
    {
        panel.setMouseCursor (host.toolPointer (true));
        for (const auto& [shape, name] : penShapes())
            if (shape == host.tools().pen)
                return juce::String ("Draw (") + name + "): drag to draw " + laneKindName (shown[index])
                     + " values; the wheel while drawing makes each step wider or narrower (Alt and the wheel: freely). The shapes are in Properties; Shift+P cycles them.";
    }
    if (press == Press::erase)
    {
        panel.setMouseCursor (host.toolPointer (false));
        return "Erase: drag across points to delete them.";
    }
    const auto l = lane (index);
    const auto geo = geometry (index);
    panel.setMouseCursor (curves.cursorAt (*l, geo, e.getPosition()));
    return laneKindName (shown[index]) + ": " + curves.mouseMove (e, *l, geo);
}

void LaneStack::mouseExit()   { curves.mouseExit(); }

int LaneStack::heightStep (float delta) const
{
    // A wheel notch is a fair step; a trackpad's small deltas still move it by a pixel rather than nothing.
    const auto step = juce::roundToInt (delta * 2.5f * (float) ThemeLookAndFeel::theme (panel).size.notesLane);
    return step != 0 || delta == 0.0f ? step : (delta > 0.0f ? 1 : -1);
}

bool LaneStack::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    const auto delta = wheel.deltaY != 0.0f ? wheel.deltaY : wheel.deltaX;   // Shift turns some wheels sideways
    if (const auto index = headersArea.contains (e.getPosition()) ? laneAtY (e.y) : -1; index >= 0 && e.mods.isAltDown())
    {
        // Over a lane's header, as Alt+wheel sizes note rows (Premiere's track heights): that lane, with Shift every lane.
        const auto height = laneHeight (index) + heightStep (delta);
        if (e.mods.isShiftDown())
            setAllHeights (height);
        else
            setHeightOfKind (shown[index], height);
        return true;
    }
    if ((! lanesArea.contains (e.getPosition()) && ! headersArea.contains (e.getPosition())) || e.mods.isAnyModifierKeyDown() || totalHeight() <= lanesArea.getHeight())
        return false;
    scroll -= juce::roundToInt (wheel.deltaY * (float) ThemeLookAndFeel::theme (panel).size.notesLane);
    clampScroll();
    headers->resized();
    panel.repaint();
    return true;
}

const char* LaneStack::elementAt (juce::Point<int> p) const
{
    if (headersArea.contains (p))
        return "arrangement/header";
    if (const auto index = laneAt (p); lane (index) != nullptr)   // the bend handle or the curve under the mouse, else the lane's well
        if (const auto* under = curves.elementAt (*lane (index), geometry (index), p))
            return under;
    return lanesArea.contains (p) ? "arrangement/notes/velocity" : nullptr;
}

//==============================================================================
// Menus

juce::String LaneStack::penName (double grid) const
{
    juce::String name;
    for (const auto& [shape, n] : penShapes())
        if (shape == host.tools().pen)
            name = n;
    if (! penUsesStep (host.tools().pen))
        return name;
    return name + ", " + noteValueText (host.tools().penStepBeats (grid)) + " steps";
}

void LaneStack::addKinds (juce::PopupMenu& menu, const std::function<void (juce::PopupMenu&, int)>& item) const
{
    for (auto kind : mainLaneKinds())
        if (! stalksOnly || isStalkLane (kind))
            item (menu, kind);
    if (stalksOnly)
        return;
    juce::PopupMenu other;
    for (int from = 0; from < 128; from += 16)
    {
        juce::PopupMenu group;
        for (int cc = from; cc < from + 16; ++cc)
            item (group, cc);
        other.addSubMenu ("CC " + juce::String (from) + juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x93")) + juce::String (from + 15), group);
    }
    menu.addSubMenu ("Other controller", other);
}

void LaneStack::showKindMenu (juce::Component& target, int kind)
{
    if (clip == nullptr)
        return;
    juce::PopupMenu menu;
    menu.addSectionHeader ("Show in this lane");
    addKinds (menu, [this, kind] (juce::PopupMenu& m, int k) { m.addItem (laneKindName (k), true, k == kind, [this, kind, k] { changeKind (kind, k); }); });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target));
}

void LaneStack::showAddMenu (juce::Component& target)
{
    // The lanes showing ticked (picking one hides it); a dot by one that's hidden and holds data in this clip.
    if (clip == nullptr)
        return;
    const auto& t = ThemeLookAndFeel::theme (panel);
    const auto withData = controllerKindsIn (*clip);
    const auto colour = t.partsOf ("arrangement/notes/laneData").selection.colour.value_or (t.roles.accent);
    juce::PopupMenu menu;
    addKinds (menu, [&, this] (juce::PopupMenu& m, int kind)
    {
        juce::PopupMenu::Item item (laneKindName (kind));
        item.isTicked = shown.contains (kind);
        if (! item.isTicked && withData.contains (kind))
        {
            juce::Path p;
            const auto side = (float) t.size.row, reach = (float) t.space.xs;
            p.addEllipse (side / 2 - reach, side / 2 - reach, 2 * reach, 2 * reach);
            auto dot = std::make_unique<juce::DrawablePath>();
            dot->setPath (p);
            dot->setFill (colour);
            auto framed = std::make_unique<juce::DrawableComposite>();   // the dot small in the icon's square
            framed->setContentArea ({ side, side });
            framed->setBoundingBox (juce::Rectangle<float> (side, side));
            framed->addAndMakeVisible (dot.release());
            item.image = std::move (framed);
        }
        item.action = [this, kind]
        {
            auto kinds = shown;
            if (kinds.contains (kind))
                kinds.removeFirstMatchingValue (kind);
            else
                kinds.add (kind);
            setShown (kinds);
        };
        m.addItem (std::move (item));
    });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target));
}

void LaneStack::showHeaderMenu (int kind)
{
    if (const auto curve = lane (shown.indexOf (kind)))
        return curves.showLaneMenu (curve);
    showStalkMenu (kind);
}

void LaneStack::showStalkMenu (int kind)
{
    juce::PopupMenu menu;
    host.stalkItems (menu, kind);
    laneMenuItems (menu, kind);
    styleMenu::show (std::move (menu));
}

void LaneStack::laneMenuItems (juce::PopupMenu& menu, int kind)
{
    if (clip == nullptr)
        return;
    menu.addSeparator();
    if (kind == lanes::pitchBend)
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
    menu.addItem ("Match all lanes to this height", [this, kind] { setAllHeights (heightOfKind (kind)); });
    menu.addItem ("Reset lane heights", [this] { setAllHeights (0); });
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
// The selection, and the Edit actions on it

void LaneStack::selectLane (int kind)
{
    chosen = kind;
    byHeader = true;
    selectedPoints.clear();
    host.selected();
    host.selectionChanged();
    headers->repaint();
    panel.repaint();
}

void LaneStack::clearSelection()
{
    if (! chosen.has_value())
        return;
    chosen.reset();
    byHeader = false;
    selectedPoints.clear();
    host.selectionChanged();
    headers->repaint();
    panel.repaint();
}

void LaneStack::deleteSelected()
{
    if (const auto l = selectedCurve(); l != nullptr && hasSelection())
        return curves.deleteSelected (*l);
    if (! isLaneSelected())
        return;
    auto kinds = shown;
    kinds.removeFirstMatchingValue (*chosen);
    setShown (kinds);
}

void LaneStack::copySelected()         { if (const auto l = selectedCurve()) curves.copySelected (*l); }
void LaneStack::pasteAt (double beat)  { if (const auto l = selectedCurve()) curves.paste (*l, beat); }
void LaneStack::duplicateSelected()    { if (const auto l = selectedCurve()) curves.duplicateSelected (*l); }
void LaneStack::selectAll()            { if (const auto l = selectedCurve()) curves.selectAll (*l); }
} // namespace wwd
