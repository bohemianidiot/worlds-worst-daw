#include "ui/Workspace.h"

namespace
{
using wwd::DockSide;
using wwd::Layout;
using wwd::LayoutNode;
using K = LayoutNode::Kind;

/** Arrange's tree with Beat as a third tab: Transport above, Sounds | (Arrangement, Mixer, Beat), Devices below. */
Layout arrange()
{
    for (const auto& p : wwd::shippedPresets())
        if (p.name == "Arrange")
            return *p.layout.dock ({ "beat" }, "arrangement", DockSide::centre);
    return {};
}

const juce::StringArray allPanels { "transport", "sounds", "arrangement", "mixer", "beat", "devices" };

wwd::PanelInfo infoOf (const juce::String& id)
{
    wwd::PanelInfo i;
    i.known = allPanels.contains (id);
    i.minimum = { 100, 60 };
    i.collapsedDepth = 30;
    if (id == "transport")
        i.measuredHeight = 40;
    return i;
}

/** Every panel id exactly once, and no empty groups or one-child splits. */
bool wellFormed (const Layout& l)
{
    const auto ids = l.panelIds();
    juce::StringArray unique (ids);
    unique.removeDuplicates (false);
    if (unique.size() != ids.size())
        return false;
    std::function<bool (const LayoutNode&)> ok = [&] (const LayoutNode& n)
    {
        if (! n.isSplit())
            return ! n.panels.isEmpty() && n.selected >= 0 && n.selected < n.panels.size();
        return n.children.size() >= 2 && std::all_of (n.children.begin(), n.children.end(), ok);
    };
    if (l.docked.has_value() && ! ok (*l.docked))
        return false;
    for (const auto& f : l.floats)
        if (f.node.isSplit() || f.node.panels.isEmpty())
            return false;
    return true;
}

class WorkspaceTest final : public juce::UnitTest
{
public:
    WorkspaceTest() : UnitTest ("Docking: the layout tree, sizes and files", "WorldsWorstDAW") {}

    void runTest() override
    {
        const auto start = arrange().close ("notes").close ("audio");   // Devices alone along the bottom

        beginTest ("dock beside a panel on each side, and along the window's edges");
        {
            auto l = *start.dock ({ "mixer" }, "arrangement", DockSide::bottom);
            expect (l.where ("mixer") == Layout::Where::docked);
            expect (l.groupOf ("arrangement")->panels == juce::StringArray { "arrangement", "beat" });
            expect (wellFormed (l));
            // The arrangement's group and the mixer now share a column, mixer below.
            const auto* mixer = l.groupOf ("mixer");
            expect (mixer->panels == juce::StringArray { "mixer" });

            for (auto side : { DockSide::left, DockSide::right, DockSide::top, DockSide::bottom })
            {
                auto edge = *start.dock ({ "beat" }, {}, side);
                expect (wellFormed (edge));
                const auto& root = *edge.docked;
                const auto rowSide = side == DockSide::left || side == DockSide::right;
                expect (root.kind == (rowSide ? K::row : K::column));
                const auto& outer = side == DockSide::left || side == DockSide::top ? root.children.front() : root.children.back();
                expect (outer.panels == juce::StringArray { "beat" });
                expect (! outer.grow);
            }
            expect (! start.dock ({ "mixer" }, "mixer", DockSide::left).has_value(), "onto itself is refused");
            expect (! start.dock ({ "mixer" }, "nowhere", DockSide::left).has_value(), "onto a closed panel is refused");
            expect (! start.dock ({ "mixer" }, {}, DockSide::centre).has_value(), "the window has no centre zone");
        }

        beginTest ("add as a tab; the last panel out of a group or split normalises away");
        {
            auto l = *start.dock ({ "devices" }, "sounds", DockSide::centre);
            expect (l.groupOf ("sounds")->panels == juce::StringArray { "sounds", "devices" });
            expect (l.groupOf ("devices")->selected == 1, "the panel added shows");
            expect (wellFormed (l));

            // Beat beside Devices makes a row; moving Beat back out leaves Devices alone (the row goes).
            auto split = *start.dock ({ "beat" }, "devices", DockSide::right);
            expect (wellFormed (split));
            auto back = *split.dock ({ "beat" }, "arrangement", DockSide::centre);
            expect (wellFormed (back));
            expect (back.docked->children.back().panels == juce::StringArray { "devices" }, "the one-child split became its child");
            expect (! back.docked->children.back().grow, "in the split's place, at its size");
        }

        beginTest ("float, and dock back to the last place");
        {
            auto floated = start.floatAt ({ "devices" }, { 100, 100, 300, 200 });
            expect (floated.where ("devices") == Layout::Where::floating);
            expect (floated.lastPlace.at ("devices").beside.isNotEmpty());
            auto back = floated.dockBack ("devices");
            expect (back.where ("devices") == Layout::Where::docked);
            expect (wellFormed (back));
            // Devices was below the middle row: it comes back below it.
            expect (back.docked->children.back().panels.contains ("devices"));

            auto tab = start.floatAt ({ "mixer" }, { 0, 0, 200, 200 });
            expect (tab.lastPlace.at ("mixer").side == DockSide::centre);
            expect (tab.dockBack ("mixer").groupOf ("mixer")->panels.contains ("arrangement"), "a tab goes back to its group");
        }

        beginTest ("close and reopen to the last place, or a float when that place is gone");
        {
            auto closed = start.close ("devices");
            expect (! closed.contains ("devices"));
            auto reopened = closed.reopen ("devices", { 10, 10, 300, 200 });
            expect (reopened.where ("devices") == Layout::Where::docked);

            auto gone = closed.close ("sounds").close ("arrangement").close ("mixer").close ("beat");
            gone = gone.reopen ("transport", {});   // already open: nothing moves
            auto lost = gone.dock ({ "transport" }, {}, DockSide::top);
            auto floated = gone.reopen ("devices", { 10, 10, 300, 200 });
            juce::ignoreUnused (lost);
            expect (wellFormed (floated));
            expect (floated.where ("devices") != Layout::Where::closed);
        }

        beginTest ("each panel id appears exactly once after 1,000 random operations");
        {
            juce::Random random (20261210);
            auto l = start;
            for (int i = 0; i < 1000; ++i)
            {
                const auto id = allPanels[random.nextInt (allPanels.size())];
                const auto other = allPanels[random.nextInt (allPanels.size())];
                const auto side = (DockSide) random.nextInt (5);
                switch (random.nextInt (9))
                {
                    case 0: if (auto d = l.dock ({ id }, other, side)) l = *d; break;
                    case 1: if (auto d = l.dock ({ id }, {}, side)) l = *d; break;
                    case 2: l = l.floatAt ({ id }, { 0, 0, 200, 100 }); break;
                    case 3: l = l.popOut ({ id }, { 0, 0, 200, 100 }); break;
                    case 4: l = l.close (id); break;
                    case 5: l = l.reopen (id, { 0, 0, 200, 100 }); break;
                    case 6: l = l.dockBack (id); break;
                    case 7: l = l.collapse (id, random.nextBool()); break;
                    default:
                        if (const auto* g = l.groupOf (id))
                            if (auto d = l.dock (g->panels, other, side)) l = *d;
                        break;
                }
                if (! wellFormed (l))
                {
                    expect (false, "malformed after operation " + juce::String (i));
                    break;
                }
            }
        }

        beginTest ("sizes: a window resize keeps fixed sizes and shares the rest by grow proportion");
        {
            Layout l;
            l.docked = LayoutNode::split (K::column, { LayoutNode::tabs ({ "transport" }), LayoutNode::tabs ({ "arrangement" }, 200),
                                                       LayoutNode::tabs ({ "mixer" }, 100), LayoutNode::tabs ({ "devices" }, 150, false) });
            for (auto height : { 600, 900 })
            {
                const auto a = wwd::arrange (*l.docked, { 0, 0, 800, height }, 0, {}, infoOf);
                expect (a.fits);
                expectEquals ((int) a.groups.size(), 4);
                expectEquals (a.groups[0].bounds.getHeight(), 40);   // measured
                expectEquals (a.groups[3].bounds.getHeight(), 150);  // fixed
                const auto rest = height - 40 - 150;
                expectWithinAbsoluteError (a.groups[1].bounds.getHeight(), rest * 2 / 3, 1);
                expectEquals (a.groups[3].bounds.getBottom(), height);
            }
            // A collapsed panel is its header deep and keeps its size for later.
            const auto c = wwd::arrange (*l.docked, { 0, 0, 800, 600 }, 0, { "devices" }, infoOf);
            expectEquals (c.groups[3].bounds.getHeight(), 30);
            expect (c.groups[3].collapsed);
            // Collapsed in a row it is a sideways strip.
            Layout row;
            row.docked = LayoutNode::split (K::row, { LayoutNode::tabs ({ "sounds" }, 200, false), LayoutNode::tabs ({ "arrangement" }) });
            const auto r = wwd::arrange (*row.docked, { 0, 0, 800, 600 }, 0, { "sounds" }, infoOf);
            expect (r.groups[0].sideways);
            expectEquals (r.groups[0].bounds.getWidth(), 30);
        }

        beginTest ("sizes: below the sum of minimums, panels collapse from the last in tree order");
        {
            Layout l;
            l.docked = LayoutNode::split (K::column, { LayoutNode::tabs ({ "arrangement" }), LayoutNode::tabs ({ "mixer" }, 100, false),
                                                       LayoutNode::tabs ({ "devices" }, 100, false) });
            const auto roomy = wwd::arrange (*l.docked, { 0, 0, 800, 400 }, 0, {}, infoOf);
            expect (roomy.fits && roomy.squeezed.empty());
            // 160: the grow one at its minimum (60), the fixed ones shrink to 50 each... below 60, so Devices collapses.
            const auto tight = wwd::arrange (*l.docked, { 0, 0, 800, 160 }, 0, {}, infoOf);
            expect (tight.fits);
            expect (tight.squeezed == std::set<juce::String> { "devices" });
            const auto tighter = wwd::arrange (*l.docked, { 0, 0, 800, 100 }, 0, {}, infoOf);
            expect (tighter.squeezed == std::set<juce::String> { "devices", "mixer" });
        }

        beginTest ("sizes: a row with everything in it folded is one strip, its headers side by side; one of them open and it has its height again");
        {
            const auto info = [] (const juce::String& id) { return wwd::PanelInfo { true, { 100, 100 }, 0, 0, id == "notes" ? 32 : 30 }; };
            const auto tree = *wwd::shippedPresets().front().large->docked;   // Devices beside Notes along the bottom
            const juce::Rectangle<int> area (0, 0, 1200, 900);
            const auto boxOf = [&] (const std::set<juce::String>& folded, const juce::String& id)
            {
                for (const auto& g : wwd::arrange (tree, area, 4, folded, info).groups)
                    if (g.shown == id)
                        return std::pair (g.bounds, g.sideways);
                return std::pair (juce::Rectangle<int>(), false);
            };
            const auto [devices, devicesSideways] = boxOf ({ "devices", "notes" }, "devices");
            const auto [notes, notesSideways] = boxOf ({ "devices", "notes" }, "notes");
            expect (devices.getHeight() == 32 && notes.getHeight() == 32 && notes.getBottom() == area.getBottom());
            expect (! devicesSideways && ! notesSideways && devices.getWidth() > 500 && notes.getWidth() > 500);
            expect (boxOf ({ "devices" }, "notes").first.getHeight() > 200 && boxOf ({ "devices" }, "devices").second);
        }

        beginTest ("a refused drop leaves the tree unchanged");
        {
            const auto before = start;
            expect (! start.dock ({ "mixer" }, "mixer", DockSide::centre).has_value());
            expect (start == before);
        }

        beginTest ("divider drag: fixed beside grow changes only the fixed size; double-click restores");
        {
            Layout l;
            l.docked = LayoutNode::split (K::row, { LayoutNode::tabs ({ "sounds" }, 260, false), LayoutNode::tabs ({ "arrangement" }) });
            const auto a = wwd::arrange (*l.docked, { 0, 0, 1000, 600 }, 0, {}, infoOf);
            expectEquals ((int) a.dividers.size(), 1);
            const auto& d = a.dividers.front();
            auto wider = l.resize (d.path, d.index, 40, d.extents);
            expectEquals (wider.docked->children[0].size, 300);
            expect (wider.docked->children[1].size == a.groups[1].bounds.getWidth(), "the grow one only re-based to its px");
            auto back = wider.restoreSizes (d.path, d.index, d.extents);
            expectEquals (back.docked->children[0].size, 260);

            // Two grow children: the divider moves room between them; double-click gives back their base proportion.
            Layout two;
            two.docked = LayoutNode::split (K::column, { LayoutNode::tabs ({ "arrangement" }, 100), LayoutNode::tabs ({ "mixer" }, 100) });
            const auto b = wwd::arrange (*two.docked, { 0, 0, 800, 600 }, 0, {}, infoOf);
            auto moved = two.resize (b.dividers[0].path, b.dividers[0].index, 100, b.dividers[0].extents);
            expectEquals (moved.docked->children[0].size, 400);
            expectEquals (moved.docked->children[1].size, 200);
            auto restored = moved.restoreSizes (b.dividers[0].path, b.dividers[0].index, b.dividers[0].extents);
            expectEquals (restored.docked->children[0].size, 300);
        }

        beginTest ("drop zones: a box over the panel's middle two-thirds, a centre and four sides cut by its diagonals");
        {
            const juce::Rectangle<int> panel (0, 0, 600, 300);   // box (100, 50)-(500, 250), centre (200, 100)-(400, 200)
            expect (wwd::dropBoxOf (panel) == juce::Rectangle<int> (100, 50, 400, 200));
            expect (wwd::dropZoneAt (panel, { 300, 150 }) == DockSide::centre);
            expect (wwd::dropZoneAt (panel, { 120, 150 }) == DockSide::left);
            expect (wwd::dropZoneAt (panel, { 480, 150 }) == DockSide::right);
            expect (wwd::dropZoneAt (panel, { 300, 60 }) == DockSide::top);
            expect (wwd::dropZoneAt (panel, { 300, 240 }) == DockSide::bottom);
            expect (wwd::dropZoneAt (panel, { 110, 240 }) == DockSide::left, "a corner of the box: the nearer side");
            expect (! wwd::dropZoneAt (panel, { 50, 150 }).has_value(), "the ring around the box: it floats there");
        }

        beginTest ("drop zones: the window's edge bands run the whole edge; just inside them is no zone");
        {
            const juce::Rectangle<int> area (0, 0, 1000, 600);
            expect (wwd::edgeBandAt (area, 14, { 5, 300 }) == DockSide::left);
            expect (wwd::edgeBandAt (area, 14, { 995, 40 }) == DockSide::right);
            expect (wwd::edgeBandAt (area, 14, { 200, 5 }) == DockSide::top);
            expect (wwd::edgeBandAt (area, 14, { 900, 595 }) == DockSide::bottom);
            expect (wwd::edgeBandAt (area, 14, { 3, 8 }) == DockSide::left, "a corner: the nearer edge");
            expect (! wwd::edgeBandAt (area, 14, { 20, 300 }).has_value());
        }

        beginTest ("dock between two panels: into their common split, between the children that hold them");
        {
            // Between Sounds and the Arrangement's group: a new child of that row, not a split of either.
            auto l = *start.dockBetween ({ "devices" }, "sounds", "arrangement");
            expect (wellFormed (l));
            const auto* row = &l.docked->children[1];
            expect (row->kind == K::row && row->children.size() == 3);
            expect (row->children[1].panels == juce::StringArray { "devices" });
            expect (row->children[1].grow && row->children[1].size == row->children[2].size, "a grow share like the Arrangement's");
            expectEquals (row->children[0].size, start.docked->children[1].children[0].size, "Sounds keeps its width");
            // Between the Transport and the row below it: a new row of the top column.
            auto top = *start.dockBetween ({ "mixer" }, "transport", "sounds");
            expect (top.docked->children[1].panels == juce::StringArray { "mixer" });
            expect (top.docked->children[1].grow, "not the transport's size 0");
            expect (! start.dockBetween ({ "sounds" }, "sounds", "arrangement").has_value(), "one of them moves");
            expect (! start.dockBetween ({ "devices" }, "arrangement", "beat").has_value(), "the same group");
        }

        beginTest ("floats: snapping lines an edge up with the window or another panel within reach, nearest first");
        {
            const juce::Rectangle<int> area (0, 0, 1000, 600);
            const std::vector<juce::Rectangle<int>> others { { 600, 100, 200, 200 } };
            expect (wwd::snapped ({ 5, 50, 100, 100 }, area, others, 8).getPosition() == juce::Point<int> (0, 50), "left edge to the window");
            expect (wwd::snapped ({ 494, 103, 100, 100 }, area, others, 8).getPosition() == juce::Point<int> (500, 100),
                          "right edge to the panel's left, top to its top");
            expect (wwd::snapped ({ 300, 300, 100, 100 }, area, others, 8).getPosition() == juce::Point<int> (300, 300), "nothing near");
            expect (wwd::snapped ({ 10, 50, 100, 100 }, area, others, 8).getPosition() == juce::Point<int> (10, 50), "just out of reach");
        }

        beginTest ("files: every shipped preset round-trips through JSON unchanged");
        for (const auto& preset : wwd::shippedPresets())
        {
            const auto text = juce::JSON::toString (wwd::layoutFile::toVar (preset.layout));
            const auto back = wwd::layoutFile::fromVar (juce::JSON::parse (text));
            expect (back == preset.layout, preset.name);
            expect (wellFormed (preset.layout), preset.name);
        }
        expectEquals ((int) wwd::shippedPresets().size(), 7);

        beginTest ("files: an unknown panel id survives load and save, and takes no room");
        {
            auto l = *start.dock ({ "mixer" }, "arrangement", DockSide::right);
            auto v = wwd::layoutFile::toVar (l);
            auto text = juce::JSON::toString (v).replace ("\"mixer\"", "\"notes-from-the-future\"");
            const auto loaded = wwd::layoutFile::fromVar (juce::JSON::parse (text));
            expect (loaded.contains ("notes-from-the-future"));
            const auto again = wwd::layoutFile::fromVar (juce::JSON::parse (juce::JSON::toString (wwd::layoutFile::toVar (loaded))));
            expect (again == loaded);
            const auto a = wwd::arrange (*loaded.docked, { 0, 0, 1000, 700 }, 0, {}, infoOf);
            for (const auto& g : a.groups)
                expect (g.shown != "notes-from-the-future");
        }

        beginTest ("files: no docked panels loads empty (the caller opens Arrange's), repeats are dropped");
        {
            expect (! wwd::layoutFile::fromVar (juce::JSON::parse ("{ \"floats\": [] }")).docked.has_value());
            const auto twice = wwd::layoutFile::fromVar (juce::JSON::parse (
                "{ \"docked\": { \"row\": [ { \"tabs\": [\"mixer\", \"mixer\"] }, { \"tabs\": [\"mixer\", \"beat\"] } ] } }"));
            expect (twice.panelIds() == juce::StringArray { "mixer", "beat" });
        }

        beginTest ("files: a pop-out saved on a display that no longer exists opens centred on the main display");
        {
            const juce::Rectangle<int> main (0, 0, 1920, 1080), gone (1920, 0, 1920, 1080);
            const juce::Rectangle<int> onGone (2200, 100, 800, 600);
            expect (wwd::placeOnDisplays (onGone, { main, gone }, main) == onGone);
            const auto moved = wwd::placeOnDisplays (onGone, { main }, main);
            expect (moved.getCentre() == main.getCentre());
            expectEquals (moved.getWidth(), 800);
        }

        beginTest ("files: no backslash, drive letter or login name");
        for (const auto& preset : wwd::shippedPresets())
        {
            const auto text = juce::JSON::toString (wwd::layoutFile::toVar (preset.layout.popOut ({ "mixer" }, { 2000, 50, 600, 400 })));
            expect (! text.containsChar ('\\'));
            expect (! text.matchesWildcard ("*?:/*", true));
            const auto login = juce::SystemStats::getLogonName();
            expect (login.isEmpty() || ! text.containsIgnoreCase (login));
        }

        workspacesAndPresets();
        screens();
        editorArea();
        everyPanel();
        keeping();
        oldTabs();
    }

    void screens()
    {
        beginTest ("workspaces: a tab takes the small or large layout by the window's size when it's made or reset, not after");
        const juce::TemporaryFile temp;
        auto large = false;
        wwd::Workspaces w (temp.getFile(), [&] { return large; });
        const auto small = w.layout();
        large = true;
        expect (w.layout() == small, "a resize swaps nothing");
        expect (w.reset (0));
        expect (w.layout() != small);
        large = false;
        expect (w.reset (0));
        expect (w.layout() == small);
        large = true;
        w.openPreset ("Arrange");
        expect (w.layout() == *w.preset ("Arrange") && w.layout() != small);
    }

    void editorArea()
    {
        beginTest ("the editor area follows a pick: only where an editor is showing, and not with the setting off");
        const auto& presets = wwd::shippedPresets();
        const auto arrange = presets.front().layout;
        const auto shown = [] (const Layout& l) { const auto* g = l.groupOf ("notes"); return g->panels[g->selected]; };
        const auto notes = wwd::followEditor (arrange, "notes", true);
        expectEquals (shown (notes), juce::String ("notes"));
        expect (notes.panelIds() == arrange.panelIds() && notes.collapsed == arrange.collapsed, "nothing opens or closes");
        expectEquals (shown (wwd::followEditor (notes, "audio", true)), juce::String ("audio"));
        expectEquals (shown (wwd::followEditor (notes, "devices", true)), juce::String ("devices"));
        expect (wwd::followEditor (arrange, "notes", false) == arrange, "off");
        const auto mixerShown = arrange.dock ({ "notes" }, "arrangement", DockSide::centre)->select ("arrangement");
        expect (wwd::followEditor (mixerShown, "notes", true) == mixerShown, "never over the arrangement");
        expect (wwd::followEditor (arrange, "beat", true) == arrange, "not open: nothing");

        beginTest ("Show editor folds the editor area to its tabs, and back");
        const auto folded = *wwd::toggleEditorArea (arrange);
        for (const auto* id : { "devices", "notes", "audio" })
            expect (folded.collapsed.count (id) == 1, id);
        expect (folded.collapsed.count ("arrangement") == 0);
        const auto both = *wwd::toggleEditorArea (*presets.front().large);
        expect (both.collapsed.count ("devices") == 1 && both.collapsed.count ("notes") == 1, "side by side, they fold together");
        expect (*wwd::toggleEditorArea (folded) == arrange);
        expect (! wwd::toggleEditorArea (arrange.close ("devices").close ("notes").close ("audio")).has_value());
    }

    void keeping()
    {
        beginTest ("workspaces: a tab says when it differs from its preset; Save over takes a preset of yours; an old file is told once");
        const juce::TemporaryFile temp;
        const auto folder = temp.getFile();
        auto large = false;
        wwd::Workspaces w (folder, [&] { return large; });
        expect (! w.hasNewLayouts(), "a fresh start");
        expect (! w.differsFromPreset (0));
        w.setLayout (w.layout().select ("mixer").close ("sounds"));
        expect (! w.differsFromPreset (0), "the tab showing and Sounds aside");
        large = true;
        expect (! w.differsFromPreset (0), "either size's");
        large = false;
        w.setLayout (w.layout().close ("mixer"));
        expect (w.differsFromPreset (0));
        expect (! w.saveOver (0), "a shipped one");
        expect (w.saveAsPreset ("Mine", 0));
        w.openPreset ("Mine");
        const auto at = w.getCurrent();
        expect (! w.differsFromPreset (at));
        w.setLayout (w.layout().close ("devices"));
        expect (w.differsFromPreset (at) && w.saveOver (at) && ! w.differsFromPreset (at));
        expect (*w.preset ("Mine") == w.layout());

        expect (w.save());
        expect (! wwd::Workspaces (folder).hasNewLayouts());
        const auto file = folder.getChildFile ("workspaces.json");
        auto v = juce::JSON::parse (file);
        v.getDynamicObject()->removeProperty ("layouts");
        file.replaceWithText (juce::JSON::toString (v));
        wwd::Workspaces old (folder);
        expect (old.hasNewLayouts());
        expect (old.save() && ! wwd::Workspaces (folder).hasNewLayouts(), "told once");
    }

    void everyPanel()
    {
        beginTest ("workspaces: every panel the app has is in the spec's table or belongs to none");
        juce::StringArray app;
        const auto main = juce::File (WWD_SOURCE_DIR).getChildFile ("Main.cpp").loadFileAsString();
        for (auto at = main.indexOf ("setPanel (\""); at >= 0; at = main.indexOf (at + 1, "setPanel (\""))
            app.addIfNotAlreadyThere (main.substring (at + 11).upToFirstOccurrenceOf ("\"", false, false));
        const juce::StringArray table { "transport", "arrangement", "mixer", "devices", "notes", "audio", "sounds", "beat", "session", "routing" };
        const juce::StringArray none { "settings", "look", "guide" };
        for (const auto& id : app)
            expect (table.contains (id) || none.contains (id), id + " has no place in the table");
        juce::StringArray used;
        for (const auto& p : wwd::shippedPresets())
        {
            for (const auto& l : { p.layout, p.large.value_or (p.layout) })
            {
                used.addArray (l.panelIds());
                for (const auto& [id, place] : l.lastPlace)
                    used.add (id);
            }
            for (const auto* id : { "transport", "arrangement", "mixer", "devices" })
                expect (! p.isTab || p.layout.contains (id), p.name + " has " + id);
        }
        for (const auto& id : table)
            expect (used.contains (id) && app.contains (id), id);
        for (const auto& id : none)
            expect (! used.contains (id), id);
    }

    void oldTabs()
    {
        beginTest ("workspaces: a workspaces.json with all six old tabs opens as it was; Essentials resets to Everything");
        const juce::TemporaryFile temp;
        const auto folder = temp.getFile();
        const auto old = arrange();
        juce::Array<juce::var> list;
        for (const auto* name : { "Arrange", "Essentials", "Mixing", "Beatmaking", "Mastering", "Session" })
        {
            auto* tab = new juce::DynamicObject();
            tab->setProperty ("name", name);
            tab->setProperty ("preset", name);
            tab->setProperty ("layout", wwd::layoutFile::toVar (old));
            list.add (tab);
        }
        auto* root = new juce::DynamicObject();
        root->setProperty ("current", 1);
        root->setProperty ("tabs", list);
        folder.createDirectory();
        folder.getChildFile ("workspaces.json").replaceWithText (juce::JSON::toString (juce::var (root)));
        wwd::Workspaces w (folder);
        expectEquals ((int) w.getTabs().size(), 6);
        expectEquals (w.getCurrent(), 1);
        for (const auto& t : w.getTabs())
            expect (t.layout == old, t.name + " unchanged");
        expectEquals (w.getTabs()[1].preset, juce::String ("Everything"));
        expect (w.reset (1) && w.layout() == *w.preset ("Everything"));
    }

    void workspacesAndPresets()
    {
        const juce::TemporaryFile temp;
        const auto folder = temp.getFile();
        const auto names = [] (const wwd::Workspaces& w)
        {
            juce::StringArray out;
            for (const auto& t : w.getTabs())
                out.add (t.name);
            return out;
        };

        beginTest ("workspaces: first launch opens the six as tabs, Everything only in the list");
        {
            const wwd::Workspaces w (folder);
            expectEquals (names (w).joinIntoString (","), juce::String ("Arrange,Recording,Beatmaking,Session,Mixing,Mastering"));
            expectEquals (w.getCurrent(), 0);
        }

        beginTest ("workspaces: a layout change survives writing and reading workspaces.json");
        {
            wwd::Workspaces w (folder);
            w.switchTo (2);
            w.setLayout (w.layout().floatAt ({ "mixer" }, { 10, 20, 300, 200 }));
            expect (w.save());
            const wwd::Workspaces again (folder);
            expectEquals (again.getCurrent(), 2);
            expect (again.layout() == w.layout());
            expect (again.layout().where ("mixer") == wwd::Layout::Where::floating);
        }

        beginTest ("workspaces: a workspaces.json that can't be read is kept, not written over");
        {
            const auto place = folder.getChildFile ("unreadable");
            const auto file = place.getChildFile ("workspaces.json");
            expect (place.createDirectory() && file.replaceWithText ("{ \"tabs\": ["));
            wwd::Workspaces w (place);
            expect (w.wasUnreadable() && w.save());
            expectEquals (place.getChildFile ("workspaces (unreadable).json").loadFileAsString(), juce::String ("{ \"tabs\": ["));
            expect (! wwd::Workspaces (place).wasUnreadable());
        }

        beginTest ("workspaces: opening a preset adds a tab and leaves the current one untouched");
        {
            wwd::Workspaces w (folder);
            const auto before = w.getTabs();
            w.openPreset ("Mixing");
            expectEquals ((int) w.getTabs().size(), (int) before.size() + 1);
            expectEquals (w.getTabs().back().name, juce::String ("Mixing 2"));
            expectEquals (w.getCurrent(), (int) before.size());
            expect (w.getTabs()[2].layout == before[2].layout);
        }

        beginTest ("workspaces: a panel a tab has never had opens docked where its preset has it, or else Arrange's; one closed goes back to its own place");
        {
            wwd::Workspaces w (folder);
            const auto old = [] (const wwd::Layout& l)   // a tab from before Notes and Audio
            {
                auto out = l.close ("notes").close ("audio");
                out.lastPlace.erase ("notes");
                out.lastPlace.erase ("audio");
                return out;
            };
            for (const auto* name : { "Arrange", "Everything", "Beatmaking", "Session", "Mixing", "Mastering" })
            {
                w.openPreset (name);
                w.setLayout (old (w.layout()));
                const auto opened = w.withHome (w.layout(), "notes").reopen ("notes", {});
                expect (opened.where ("notes") == wwd::Layout::Where::docked, name);
                expect (opened.close ("notes").docked == w.layout().docked, "nothing else moves");
                if (juce::String (name) != "Beatmaking")   // its editors share the arrangement's group
                    expectEquals (opened.close ("notes").lastPlace.at ("notes").beside, juce::String ("devices"), name);
                expect (w.withHome (opened, "audio").reopen ("audio", {}).groupOf ("audio")->panels.contains ("notes"), "a tab behind Notes");
            }
            const auto moved = w.layout().dock ({ "notes" }, "transport", wwd::DockSide::right)->close ("notes");
            expect (w.withHome (moved, "notes") == moved, "its own place is kept");
            expect (w.withHome (w.layout(), "settings") == w.layout(), "no preset has it");

            beginTest ("workspaces: Add what's new puts in what its preset has and the tab never had, and touches nothing else");
            w.openPreset ("Everything");
            const auto index = w.getCurrent();
            expect (w.newInPreset (index).isEmpty());
            auto mine = old (w.layout()).close ("sounds");
            mine = *mine.dock ({ "mixer" }, "beat", wwd::DockSide::right);
            w.setLayout (mine);
            expectEquals (w.newInPreset (index).joinIntoString (","), juce::String ("notes,audio"), "not Sounds, which was closed");
            w.addNew (index);
            const auto* group = w.layout().groupOf ("notes");
            expect (group != nullptr && group->panels == juce::StringArray { "notes", "audio" } && group->selected == 0);
            expect (w.layout().close ("audio").close ("notes").docked == mine.docked);
            expect (w.newInPreset (index).isEmpty() && ! w.layout().contains ("sounds"));
        }

        beginTest ("workspaces: Reset after floating and popping out restores the preset exactly, floats and pop-outs included");
        {
            wwd::Workspaces w (folder);
            w.switchTo (0);
            w.setLayout (w.layout().floatAt ({ "beat" }, { 0, 0, 300, 200 }).popOut ({ "mixer" }, { 2000, 0, 500, 400 }));
            expect (w.reset (0));
            expect (w.layout() == *w.preset ("Arrange"));
            expect (w.layout().floats.empty() && w.layout().popOuts.empty());
        }

        beginTest ("workspaces: Ctrl+N maps to the Nth tab after a reorder; the current tab stays current");
        {
            wwd::Workspaces w (folder);
            w.switchTo (1);
            w.move (0, 3);
            expectEquals (names (w)[3], juce::String ("Arrange"));
            expectEquals (names (w)[0], juce::String ("Recording"));
            expectEquals (names (w)[w.getCurrent()], juce::String ("Recording"));
            w.rename (2, "Same");
            w.rename (4, "Same");
            w.switchTo (4);
            w.move (0, 2);
            expectEquals (w.getCurrent(), 4, "the current tab, not the first of its name");
        }

        beginTest ("workspaces: the last tab can't be closed; duplicate and rename");
        {
            wwd::Workspaces w (folder);
            w.duplicate (0);
            expectEquals (w.getTabs().back().name, juce::String ("Arrange 2"));
            w.rename ((int) w.getTabs().size() - 1, "  Mine ");
            expectEquals (w.getTabs().back().name, juce::String ("Mine"));
            while (w.getTabs().size() > 1)
                expect (w.close (0));
            expect (! w.close (0));
            expectEquals (w.getCurrent(), 0);
        }

        beginTest ("presets: saving under a shipped name makes a user preset that wins; Restore shipped removes it");
        {
            wwd::Workspaces w (folder);
            w.switchTo (0);
            const auto shipped = *w.preset ("Mixing");
            w.setLayout (w.layout().close ("devices"));
            expect (w.saveAsPreset ("Mixing", 0));
            expect (w.hasUserPreset ("Mixing"));
            expect (*w.preset ("Mixing") == w.layout());
            expect (*wwd::Workspaces (folder).preset ("Mixing") == w.layout(), "read back from its file");
            w.restoreShipped();
            expect (*w.preset ("Mixing") == shipped);
            expect (! wwd::Workspaces (folder).hasUserPreset ("Mixing"));
        }

        beginTest ("presets: the user's own come after the shipped ones; rename and delete them; a tab whose preset is gone can't reset");
        {
            wwd::Workspaces w (folder);
            expect (w.saveAsPreset ("Zed", 0));
            expect (w.saveAsPreset ("Alpha", 0));
            const auto list = w.presets();
            expectEquals (list[7].name, juce::String ("Alpha"));
            expectEquals (list[8].name, juce::String ("Zed"));
            w.openPreset ("Zed");
            expect (w.renamePreset ("Zed", "Zulu"));
            expectEquals (w.getTabs().back().preset, juce::String ("Zulu"));
            expect (! w.deletePreset ("Arrange"), "shipped presets can't be deleted");
            expect (w.deletePreset ("Zulu"));
            expect (! w.reset ((int) w.getTabs().size() - 1));
            expect (! wwd::Workspaces (folder).preset ("Zulu").has_value());

            // Names are files: one differing only in case is the same preset, and renaming to it keeps it.
            expect (w.saveAsPreset ("Keep", 0));
            expect (w.hasUserPreset ("KEEP"));
            expect (w.renamePreset ("Keep", "keep"));
            expect (wwd::Workspaces (folder).preset ("keep").has_value(), "still on disk");
            expect (w.saveAsPreset ("KEEP", 0));
            int keeps = 0;
            for (const auto& p : w.presets())
                keeps += p.name.equalsIgnoreCase ("keep") ? 1 : 0;
            expectEquals (keeps, 1);
        }
        folder.deleteRecursively();
    }
};

static WorkspaceTest workspaceTest;
} // namespace
