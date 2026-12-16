#include "ControllerLanes.h"
#include "StyleMenu.h"
#include "theme/Material.h"
#include "theme/ThemeLookAndFeel.h"
#include "theme/ThemeText.h"

namespace wwd
{
namespace
{
const juce::String chooserArrow = juce::CharPointer_UTF8 (" \xe2\x96\xbe");
}

/** The lanes' headers at the keys' side: per lane its chooser, + and x, scrolled with the lanes and clipped to the
    stack (each a header button, `arrangement/header`'s). */
class ControllerLanes::Headers final : public juce::Component
{
public:
    explicit Headers (ControllerLanes& o) : owner (o) { setInterceptsMouseClicks (false, true); }

    void rebuild (const juce::Array<int>& kinds)
    {
        choosers.clear();
        adds.clear();
        hides.clear();
        for (int i = 0; i < kinds.size(); ++i)
        {
            auto* chooser = choosers.add (new juce::TextButton (laneShortName (kinds[i]) + chooserArrow));
            chooser->setTooltip (laneKindName (kinds[i]) + ": click to show another controller in this lane.");
            chooser->onClick = [this, i] { owner.showKindMenu (*choosers[i], i, false); };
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
            for (auto* b : { chooser, add, hide })
            {
                b->setWantsKeyboardFocus (false);
                addAndMakeVisible (b);
            }
        }
        resized();
    }

    void resized() override
    {
        // Two rows per lane: the chooser, then + and x side by side.
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto laneH = owner.laneHeight();
        for (int i = 0; i < choosers.size(); ++i)
        {
            auto r = juce::Rectangle<int> (0, i * laneH - owner.scroll, getWidth(), laneH).withTrimmedTop (t.line);
            choosers[i]->setBounds (r.removeFromTop (t.size.ruler).reduced (t.space.xxs));
            auto second = r.removeFromTop (t.size.ruler).reduced (t.space.xxs);
            adds[i]->setBounds (second.removeFromLeft (second.getWidth() / 2).withTrimmedRight (t.space.xxs / 2));
            hides[i]->setBounds (second.withTrimmedLeft (t.space.xxs / 2));
        }
    }

private:
    ControllerLanes& owner;
    juce::OwnedArray<juce::TextButton> choosers, adds, hides;
};

ControllerLanes::ControllerLanes (juce::Component& p, Actions& actions, ActionScope& scope, Host h)
    : panel (p), host (std::move (h)), curves (p, actions, scope), headers (std::make_unique<Headers> (*this))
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
    velocityAdd.setVisible (clip != nullptr);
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

int ControllerLanes::laneHeight() const   { return std::max (1, ThemeLookAndFeel::theme (panel).size.notesLane); }

int ControllerLanes::heightFor (int panelHeight, int velocityHeight) const
{
    if (shown.isEmpty())
        return 0;
    // With the velocity lane, half the panel; a short panel still gets a quarter of itself for one lane.
    return std::min (shown.size() * laneHeight(), std::max (panelHeight / 2 - velocityHeight, std::min (laneHeight(), panelHeight / 4)));
}

void ControllerLanes::setBounds (juce::Rectangle<int> h, juce::Rectangle<int> l, juce::Rectangle<int> velocityHeader)
{
    headersArea = h;
    lanesArea = l;
    const auto& t = ThemeLookAndFeel::theme (panel);
    auto second = velocityHeader.withTrimmedTop (t.size.ruler).withHeight (t.size.ruler).reduced (t.space.xxs);
    velocityAdd.setBounds (second.withWidth (second.getWidth() / 2));
    clampScroll();
    headers->setBounds (headersArea);
    headers->resized();
}

void ControllerLanes::clampScroll()
{
    scroll = juce::jlimit (0, std::max (0, shown.size() * laneHeight() - lanesArea.getHeight()), scroll);
}

juce::Rectangle<int> ControllerLanes::laneArea (int index) const
{
    return { lanesArea.getX(), lanesArea.getY() + index * laneHeight() - scroll, lanesArea.getWidth(), laneHeight() };
}

int ControllerLanes::laneAt (juce::Point<int> p) const
{
    if (! lanesArea.contains (p))
        return -1;
    const auto index = (p.y - lanesArea.getY() + scroll) / laneHeight();
    return juce::isPositiveAndBelow (index, shown.size()) ? index : -1;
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
        curves.paint (g, *lane (i), geo);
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
    // An edit can empty a lane: a clip still showing what has data keeps its lanes from now on, so none vanishes.
    setShownControllerLanes (*clip, shown);
    if (press == Press::edit || e.mods.isPopupMenu())
    {
        curves.mouseDown (e, lane (index), geo);
        return;
    }
    drawing = lane (index);
    drawing->undo().beginNewTransaction();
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
    if (indexOf (*drawing) < 0)   // its lane was hidden mid-drag
        return mouseUp (e);
    // Each move undoes the drag's last preview and lays it again, so the whole drag is one undo step.
    auto& undo = drawing->undo();
    undo.undoCurrentTransactionOnly();
    const auto beat = std::max (0.0, host.toBeat ((float) e.x));
    if (drag == Drag::erase)
    {
        const auto span = juce::Range<double>::between (eraseFrom, beat);
        const auto points = drawing->points();
        juce::Array<int> under;
        for (int i = 0; i < (int) points.size(); ++i)
            if (points[(size_t) i].time >= span.getStart() && points[(size_t) i].time <= span.getEnd())
                under.add (i);
        if (! under.isEmpty())
            drawing->remove (under);
    }
    else
    {
        const auto geo = geometry (indexOf (*drawing));
        if (e.mouseWasDraggedSinceMouseDown())
            path.push_back ({ beat, drawnValue (drawing->kind(), geo.value ((float) e.y), e.mods), 0.0f, false });
        auto drawn = path;
        if (pen != PenShape::free && drawn.size() > 1)   // the shapes run between grid lines (Alt: free)
            drawn.back().time = std::max (0.0, host.snap (drawn.back().time, e.mods));
        drawPoints (*drawing, penPoints (pen, drawn, host.step != nullptr ? host.step() : 0.0, seed));
    }
    clearSelection();
    panel.repaint();
    return true;
}

bool ControllerLanes::mouseUp (const juce::MouseEvent& e)
{
    if (drag == Drag::none)
        return curves.mouseUp (e);
    drag = Drag::none;
    drawing = nullptr;
    path.clear();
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
        panel.setMouseCursor (juce::MouseCursor::CrosshairCursor);
        for (const auto& [shape, name] : penShapes())
            if (shape == pen)
                return juce::String ("Draw (") + name + "): drag to draw " + laneKindName (shown[index])
                     + " values. Right-click the Draw button for another shape; hold Alt for free.";
    }
    if (press == Press::erase)
    {
        panel.setMouseCursor (juce::MouseCursor::PointingHandCursor);
        return "Erase: drag across points to delete them.";
    }
    const auto l = lane (index);
    const auto geo = geometry (index);
    panel.setMouseCursor (curves.cursorAt (*l, geo, e.getPosition()));
    return laneKindName (shown[index]) + ": " + curves.mouseMove (e, *l, geo);
}

void ControllerLanes::mouseExit()   { curves.mouseExit(); }

bool ControllerLanes::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (! lanesArea.contains (e.getPosition()) || e.mods.isAnyModifierKeyDown() || shown.size() * laneHeight() <= lanesArea.getHeight())
        return false;
    scroll -= juce::roundToInt (wheel.deltaY * (float) laneHeight());
    clampScroll();
    headers->resized();
    panel.repaint();
    return true;
}

const char* ControllerLanes::elementAt (juce::Point<int> p) const
{
    if (headersArea.contains (p))
        return "arrangement/header";
    return lanesArea.contains (p) ? "arrangement/notes/velocity" : nullptr;
}

//==============================================================================
// Menus

void ControllerLanes::showPenMenu (juce::Component& target)
{
    juce::PopupMenu menu;
    menu.addSectionHeader ("Draw in controller lanes");
    for (const auto& [shape, name] : penShapes())
        menu.addItem (name, true, shape == pen, [this, s = shape] { pen = s; });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target));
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
    menu.addItem ("Hide lane", [this, kind]
    {
        auto kinds = shown;
        kinds.removeFirstMatchingValue (kind);
        setShown (kinds);
    });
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
