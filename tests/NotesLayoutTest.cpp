#include "TestEngine.h"
#include "engine/Beat.h"
#include "engine/Controllers.h"
#include "engine/Song.h"
#include "ui/LaneStack.h"
#include "ui/InnerDock.h"
#include "ui/NotesLayout.h"
#include "ui/Tools.h"
#include "ui/theme/ThemeLookAndFeel.h"
#include "ui/theme/ThemeManager.h"

namespace
{
namespace te = tracktion;
using wwd::DockSide;
using wwd::NotesLayout;
using Part = NotesLayout::Part;

/** A lane stack on a panel that lays it out as the Notes panel does. */
struct StackPanel final : juce::Component, wwd::ActionScope
{
    explicit StackPanel (te::MidiClip& clip, bool beat = false)
    {
        wwd::LaneStack::Host host;
        host.toX = [] (double beat) { return (float) beat * 50.0f; };
        host.toBeat = [] (float x) { return x / 50.0; };
        host.snap = [] (double beat, const juce::ModifierKeys&) { return beat; };
        host.step = [] { return 0.25; };
        host.selected = [this] { ++notesCleared; };
        host.selectionChanged = [] {};
        host.movePlayhead = [] (double, bool) {};
        host.beatText = [] (double) { return juce::String(); };
        host.toolPointer = [] (wwd::Tool) { return juce::MouseCursor(); };
        host.stalkItems = [] (juce::PopupMenu&, int) {};
        host.relayout = [this] { layOut(); };
        host.setFolded = [this] (bool f) { folded = f; stack->setFolded (f); layOut(); };
        host.setHeaderWidth = [this] (int w) { header = w; };
        host.gripDrag = [] (const juce::MouseEvent&) {};
        host.gripDrop = [] {};
        setVisible (true);   // else nothing is under the mouse
        setSize (800, 600);
        stack = std::make_unique<wwd::LaneStack> (*this, actions, *this, tools, std::move (host));
        stack->show (&clip, beat);
        layOut();
    }

    void layOut()
    {
        auto area = getLocalBounds();
        stack->setBounds (area.removeFromBottom (stack->heightFor (getHeight(), folded)), 100, false);
    }

    /** A drag from one place to another as the mouse does it: the component there, or the panel (its edges). */
    void drag (juce::Point<int> from, juce::Point<int> to)
    {
        auto* target = getComponentAt (from);
        const auto event = [&] (juce::Point<int> at, bool moved)
        {
            const auto local = [&] (juce::Point<int> p) { return target->getLocalPoint (this, p).toFloat(); };
            return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), local (at), juce::ModifierKeys::leftButtonModifier,
                                     juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation, juce::MouseInputSource::defaultRotation,
                                     juce::MouseInputSource::defaultTiltX, juce::MouseInputSource::defaultTiltY,
                                     target, target, juce::Time(), local (from), juce::Time(), 1, moved);
        };
        target->mouseDown (event (from, false));
        target->mouseDrag (event (to, true));
        target->mouseUp (event (to, true));
    }

    void mouseDown (const juce::MouseEvent& e) override   { stack->pressEdge (e); }
    void mouseDrag (const juce::MouseEvent& e) override   { stack->mouseDrag (e); }
    void mouseUp (const juce::MouseEvent& e) override     { stack->mouseUp (e); }

    /** Where a lane's title is. */
    juce::Point<int> titleOf (int kind) const { return { 50, stack->areaOf (kind).getY() + 12 }; }

    wwd::Actions actions { *this };
    wwd::ToolOptions tools { nullptr };
    std::unique_ptr<wwd::LaneStack> stack;
    int notesCleared = 0, header = 0;
    bool folded = false;
};

class NotesLayoutTest final : public juce::UnitTest
{
public:
    NotesLayoutTest() : UnitTest ("Notes panel: the inner layout and the lane stack (properties-portal.md 9.14)", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::ThemeLookAndFeel lookAndFeel;
        lookAndFeel.apply (wwd::ThemeManager::graphite());
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);

        beginTest ("Each part takes only its own sides");
        {
            NotesLayout l;
            l.dock (Part::lanes, DockSide::left);
            l.dock (Part::properties, DockSide::top);
            l.dock (Part::tools, DockSide::bottom);
            expect (l == NotesLayout(), "nothing moved");
            l.dock (Part::lanes, DockSide::top);
            l.dock (Part::properties, DockSide::left);
            l.dock (Part::tools, DockSide::right);
            expect (l.lanes == DockSide::top && l.properties == DockSide::left && l.tools == DockSide::right);
        }

        beginTest ("The room rule: Properties fold, then the lanes, then the tools, until the notes have 60%; what's opened by hand stays, and it all comes back");
        {
            const auto shown = [] (const NotesLayout& l, juce::Rectangle<int> panel)
            {
                const auto now = l.withRoom (panel, [panel] (const NotesLayout& n)
                {
                    const auto a = n.areas (panel, n.toolsFolded ? 8 : 36, n.propertiesFolded ? 30 : 260);
                    return n.body (a.edit, n.lanesFolded ? 30 : 120).notes;
                });
                return juce::String (now.propertiesFolded ? "P" : "") + (now.lanesFolded ? "L" : "") + (now.toolsFolded ? "T" : "");
            };
            NotesLayout l;
            expectEquals (shown (l, { 1600, 1000 }), juce::String());
            expectEquals (shown (l, { 1000, 500 }), juce::String ("P"));
            expectEquals (shown (l, { 1000, 300 }), juce::String ("PL"));
            expectEquals (shown (l, { 1000, 120 }), juce::String ("PLT"));
            l.fold (Part::properties, false);
            expectEquals (shown (l, { 1000, 300 }), juce::String ("LT"), "kept, so the rest makes the room");
            expect (NotesLayout::fromString (l.toString()) == l, "kept with the workspace");
            l.fold (Part::properties, true);
            expectEquals (shown (l, { 1600, 1000 }), juce::String ("P"), "folded by hand stays folded");
            l.propertiesShown = false;
            expect (! l.withRoom ({ 1000, 300 }, [] (const NotesLayout&) { return juce::Rectangle<int>(); }).propertiesShown);
        }

        beginTest ("The parts fill the panel without overlapping, on every side");
        {
            const juce::Rectangle<int> panel (0, 0, 1000, 600);
            for (const auto tools : { DockSide::top, DockSide::left, DockSide::right })
                for (const auto properties : { DockSide::left, DockSide::right })
                    for (const auto lanes : { DockSide::top, DockSide::bottom })
                    {
                        NotesLayout l;
                        l.tools = tools;
                        l.properties = properties;
                        l.lanes = lanes;
                        const auto a = l.areas (panel, 24, 260);
                        expectEquals (a.properties.getHeight(), 600, "Properties: the full height");
                        expect (! a.properties.intersects (a.tools) && ! a.edit.intersects (a.tools) && ! a.edit.intersects (a.properties));
                        const auto size = [] (juce::Rectangle<int> r) { return r.getWidth() * r.getHeight(); };
                        expectEquals (size (a.properties) + size (a.tools) + size (a.edit), size (panel));
                        const auto b = l.body (a.edit, 150);
                        expectEquals (b.lanes.getHeight(), 150);
                        expect (lanes == DockSide::top ? b.lanes.getBottom() == b.notes.getY() : b.notes.getBottom() == b.lanes.getY());
                    }
            NotesLayout hidden;
            hidden.propertiesShown = false;
            expect (hidden.areas (panel, 24, 260).properties.isEmpty());
        }

        beginTest ("The inner layout survives saving, in a workspace too; the defaults save nothing");
        {
            expect (NotesLayout().toString().isEmpty());
            NotesLayout l;
            l.tools = DockSide::left;
            l.toolsFolded = l.lanesFolded = l.propertiesFolded = true;
            l.lanes = DockSide::top;
            l.laneHeader = 150;
            l.properties = DockSide::left;
            l.propertiesShown = false;
            l.propertiesWidth = 320;
            expect (NotesLayout::fromString (l.toString()) == l);
            expect (NotesLayout::fromString ("not json") == NotesLayout());
            expect (NotesLayout::fromString ("{\"lanes\":\"left\"}") == NotesLayout(), "a side it can't take");

            wwd::Layout workspace;
            workspace.docked = wwd::LayoutNode::tabs ({ "notes" });
            workspace.inner["notes"] = l.toString();
            const auto back = wwd::layoutFile::fromVar (juce::JSON::parse (juce::JSON::toString (wwd::layoutFile::toVar (workspace))));
            expect (NotesLayout::fromString (back.inner.at ("notes")) == l);
            expect (back == workspace);
            expect (back.collapse ("notes", true).inner == workspace.inner, "other changes keep it");
        }

        beginTest ("A grip's drag finds the place under the pointer, a thin one from a little outside it");
        {
            const std::vector<wwd::InnerDock::Place> places { { DockSide::top, { 0, 0, 500, 12 }, {} }, { DockSide::left, { 0, 0, 12, 400 }, {} } };
            expectEquals (wwd::InnerDock::placeAt (places, { 300, 5 }, 20), 0);
            expectEquals (wwd::InnerDock::placeAt (places, { 5, 200 }, 20), 1);
            expectEquals (wwd::InnerDock::placeAt (places, { 5, 25 }, 20), 1, "in one beats near another");
            expectEquals (wwd::InnerDock::placeAt (places, { 300, 25 }, 20), 0);
            expectEquals (wwd::InnerDock::placeAt (places, { 300, 200 }, 20), -1, "nowhere: it stays");
        }

        wwd::test::TestEngine t;
        wwd::Song song (t.engine, t.folder.getChildFile ("Songs/Stack/Stack.wwdsong"));
        auto* track = wwd::addMidiTrack (song.getEdit(), nullptr);
        auto clip = track->insertMIDIClip ("Lead", te::TimeRange (te::TimePosition(), te::TimeDuration::fromSeconds (4.0)), nullptr);
        const auto velocity = wwd::lanes::velocity, bend = wwd::lanes::pitchBend, mod = wwd::lanes::modWheel;
        wwd::ControllerLane (*clip, bend).add ({ 1.0, 0.7f, 0.0f, false });

        beginTest ("Emptying a lane that was open by itself keeps it open, and leaves the clip following Notes settings");
        {
            auto own = track->insertMIDIClip ("Own", te::TimeRange (te::TimePosition::fromSeconds (8.0), te::TimeDuration::fromSeconds (4.0)), nullptr);
            wwd::ControllerLane (*own, mod).add ({ 1.0, 0.5f, 0.0f, false });
            StackPanel p (*own);
            t.storage->set (wwd::settings::notesVelocityLane, false);
            p.stack->refresh();
            expect (p.stack->kinds() == juce::Array<int> { mod });
            wwd::ControllerLane (*own, mod).remove ({ 0 });
            p.stack->refresh();
            expect (p.stack->kinds() == juce::Array<int> { mod });
            expect (! wwd::hasChosenLanes (*own));
            t.storage->reset (wwd::settings::notesVelocityLane);
        }

        beginTest ("Lanes: selected by the header, Delete hides one and keeps its data, the order is the clip's");
        {
            StackPanel p (*clip);
            expect (p.stack->kinds() == juce::Array<int> { velocity, bend }, "velocity on top, then those holding data");
            p.stack->selectLane (bend);
            expect (p.stack->isLaneSelected() && p.notesCleared == 1, "one selection at a time");
            p.stack->deleteSelected();
            expect (p.stack->kinds() == juce::Array<int> { velocity });
            expect (! p.stack->selectedKind().has_value());
            expectEquals ((int) wwd::ControllerLane (*clip, bend).points().size(), 1, "its data stays");
            p.stack->selectLane (velocity);
            p.stack->deleteSelected();
            expect (p.stack->kinds().isEmpty(), "Velocity hides like the others");
            expect (p.stack->heightFor (600, p.folded) > 0, "the row that adds lanes stays");
            p.stack->setShown ({ mod, velocity, bend });
            StackPanel again (*clip);
            expect (again.stack->kinds() == juce::Array<int> { mod, velocity, bend });
        }

        beginTest ("A lane changed to one already showing swaps with it");
        {
            StackPanel p (*clip);
            p.stack->selectLane (mod);
            p.stack->changeKind (mod, bend);
            expect (p.stack->kinds() == juce::Array<int> { bend, velocity, mod });
            expect (p.stack->selectedKind() == bend, "still the lane in hand");
        }

        beginTest ("A header dragged moves its lane, up or down; a press that doesn't move only selects");
        {
            StackPanel p (*clip);
            p.stack->setShown ({ velocity, bend, mod });
            p.drag (p.titleOf (mod), p.titleOf (velocity).translated (0, -8));
            expect (p.stack->kinds() == juce::Array<int> { mod, velocity, bend });
            expect (p.stack->selectedKind() == mod);
            p.drag (p.titleOf (mod), p.stack->areaOf (bend).getBottomLeft().translated (50, -4));
            expect (p.stack->kinds() == juce::Array<int> { velocity, bend, mod });
            p.drag (p.titleOf (bend), p.titleOf (bend).translated (1, 1));
            expect (p.stack->kinds() == juce::Array<int> { velocity, bend, mod });
            expect (p.stack->selectedKind() == bend);
        }

        beginTest ("The edges drag: between two lanes one gains what the other loses; the headers' right edge sets their width");
        {
            StackPanel p (*clip);
            const auto usual = p.stack->heightOfKind (velocity);
            const auto line = p.stack->areaOf (velocity).getBottom();
            p.drag ({ 50, line }, { 50, line + 15 });
            expectEquals (p.stack->heightOfKind (velocity), usual + 15);
            expectEquals (p.stack->heightOfKind (bend), usual - 15);
            expectEquals (p.stack->heightOfKind (mod), usual, "the others stay");
            const auto right = p.stack->headerArea().getRight();
            p.drag ({ right - 1, line + 40 }, { right + 59, line + 40 });
            expectEquals (p.header, 160);
        }

        beginTest ("Deleting points comes before hiding the lane");
        {
            StackPanel p (*clip);
            p.stack->selectLane (bend);
            p.stack->selectAll();
            expectEquals (p.stack->points().size(), 1);
            expect (! p.stack->isLaneSelected());
            p.stack->deleteSelected();
            expect (wwd::ControllerLane (*clip, bend).points().empty());
            expect (p.stack->kinds().contains (bend), "the lane stays");
        }

        beginTest ("Heights: all alike, back to the usual, folded and opened by sizing one");
        {
            StackPanel p (*clip);
            const auto usual = p.stack->heightOfKind (mod);
            p.stack->setAllHeights (usual + 20);
            for (auto kind : p.stack->kinds())
                expectEquals (p.stack->heightOfKind (kind), usual + 20);
            p.stack->setAllHeights (0);
            expectEquals (p.stack->heightOfKind (mod), usual);
            const auto open = p.stack->heightFor (2000, p.folded);
            p.setSize (800, 2000);
            p.stack->setFolded (p.folded = true);
            expect (p.stack->heightFor (2000, p.folded) < open);
            p.stack->setHeightOfKind (mod, usual + 10);
            expect (! p.folded, "sizing a lane opens the stack");
            expectEquals (p.stack->heightOfKind (mod), usual + 10);
        }

        beginTest ("The titles fit their column, and a beat clip has the notes' own lanes only");
        {
            StackPanel p (*clip);
            p.stack->setShown ({ velocity });
            const auto narrow = p.stack->fittingHeaderWidth();
            p.stack->setShown ({ velocity, wwd::lanes::pressure });
            expect (p.stack->fittingHeaderWidth() > narrow, "Channel pressure is longer");
            StackPanel beat (*clip, true);
            expect (beat.stack->kinds() == juce::Array<int> { velocity });
        }

        beginTest ("A tool's pointer has its hotspot in points, the same at every display scale (outside the picture, macOS can't use it)");
        for (const auto tool : { wwd::Tool::draw, wwd::Tool::split, wwd::Tool::erase })
        {
            const auto usual = wwd::toolPointer (lookAndFeel.getTheme(), tool, 1.0f).hotspot;
            for (const auto scale : { 1.0f, 1.5f, 2.0f })
            {
                const auto drawn = wwd::toolPointer (lookAndFeel.getTheme(), tool, scale);
                expect (drawn.image.getScaledBounds().toNearestInt().contains (drawn.hotspot));
                expect (drawn.hotspot.getDistanceFrom (usual) <= 1, "rounding only");
            }
        }

        beginTest ("A window's tools: an action or a button changes the one in hand, and Esc puts it down (tools.md)");
        {
            wwd::ActionScope app;
            wwd::Actions actions (app);
            actions.onRun = [] {};
            juce::Component window;
            wwd::ToolSet tools { window, actions, { { wwd::Tool::pointer, "notes.pointerTool", {} }, { wwd::Tool::split, "notes.splitTool", {} } } };
            int changes = 0;
            tools.onChange = [&] { ++changes; };
            expect (! tools.putDown(), "the Pointer is in hand already");
            tools.choose (tools.items[1]);
            expect (tools.get() == wwd::Tool::split && juce::String (tools.item().action) == "notes.splitTool");
            tools.keysChanged();
            expect (tools.get() == wwd::Tool::split, "no key was held, so nothing was borrowed");
            wwd::ToolRow row (tools);
            row.setSize (400, 30);
            expect (dynamic_cast<juce::Button*> (row.getChildComponent (1))->getToggleState(), "its button is lit");
            dynamic_cast<juce::Button*> (row.getChildComponent (0))->onClick();
            expect (tools.get() == wwd::Tool::pointer);
            tools.choose (tools.items[1]);
            expect (tools.putDown() && tools.get() == wwd::Tool::pointer);
            expectEquals (changes, 4);
        }
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    }
};

static NotesLayoutTest notesLayoutTest;
} // namespace
