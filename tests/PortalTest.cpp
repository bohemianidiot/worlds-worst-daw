#include "ui/DragFeel.h"
#include "ui/Portal.h"
#include "ui/theme/ThemeLookAndFeel.h"
#include "ui/theme/ThemeManager.h"

namespace
{
/** A Properties panel with three tabs of one slider each, saved under `key` (no app settings: the session's memory). */
wwd::PortalDescription threeTabs (const juce::String& key, double& value)
{
    wwd::PortalDescription d;
    d.key = key;
    for (const auto* id : { "a", "b", "c" })
    {
        wwd::PortalTab tab;
        tab.id = id;
        tab.name = juce::String (id).toUpperCase();
        wwd::PortalRow row;
        row.id = juce::String ("test.") + id;
        row.label = "Amount";
        row.kind = wwd::PortalRow::Kind::slider;
        row.min = 0.0;
        row.max = 100.0;
        row.get = [&value] { return value; };
        row.set = [&value] (double v) { value = v; };
        tab.rows.push_back (row);
        d.tabs.push_back (tab);
    }
    d.required = { "a" };
    return d;
}

/** The component of the panel that has the keys (only one ever takes them). */
juce::Component* withKeys (juce::Component& in)
{
    for (auto* c : in.getChildren())
        if (c->getWantsKeyboardFocus() && dynamic_cast<juce::TextEditor*> (c) == nullptr)
            return c;
        else if (auto* inside = withKeys (*c))
            return inside;
    return nullptr;
}

/** A key as it arrives: at what has the keys, then at each parent up to the panel. */
void press (wwd::Portal& p, int code, juce::ModifierKeys mods = {})
{
    const juce::KeyPress key (code, mods, 0);
    auto* at = withKeys (p);
    for (auto* c = at != nullptr ? at : &p; c != nullptr && ! c->keyPressed (key);)
        c = c == &p ? nullptr : c->getParentComponent();
}

/** A drag in `c` by as much as from one place to another, after the few pixels that make a press a drag (the mouse with `mods` held). */
void drag (juce::Component& c, juce::Point<float> from, juce::Point<float> to, juce::ModifierKeys mods = {})
{
    const auto now = juce::Time::getCurrentTime();
    const auto onScreen = c.localPointToGlobal (juce::Point<float>());
    const auto at = [&] (juce::Point<float> local)   // the mouse is where it is on the screen, wherever `c` has gone
    {
        const auto p = c.getLocalPoint (nullptr, onScreen + local), down = c.getLocalPoint (nullptr, onScreen + from);
        return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), p, mods.withFlags (juce::ModifierKeys::leftButtonModifier),
                                 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now, down, now, 1, local != from);
    };
    const auto starts = from + (to - from) * ((float) wwd::dragSlop / from.getDistanceFrom (to));
    const auto ends = starts + (to - from);
    c.mouseDown (at (from));
    c.mouseDrag (at (starts));
    c.mouseDrag (at (starts + (to - from) * 0.5f));
    c.mouseDrag (at (ends));
    c.mouseUp (at (ends));
}

class PortalTest final : public juce::UnitTest
{
public:
    PortalTest() : UnitTest ("Properties panel: adjustments are added, open, fold, reorder and are remembered (properties-portal.md)", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::ThemeLookAndFeel lookAndFeel;
        lookAndFeel.apply (wwd::ThemeManager::graphite());
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        double value = 0.0;

        beginTest ("Only the required adjustment is there at first, open; added ones arrive open; several open; Ctrl-click (alone) leaves one");
        {
            wwd::Portal p (threeTabs ("portalTest1", value), nullptr);
            p.setSize (260, 600);
            expect (! p.isTabHidden ("a") && p.isTabHidden ("b") && p.isTabHidden ("c"), "the required one is the only one");
            expect (p.isTabOpen ("a"), "open at first");
            p.foldTab ("a");
            p.addTab ("b");
            expect (! p.isTabHidden ("b") && p.isTabOpen ("b"), "an added one arrives open");
            p.openTab ("a");
            p.openTab ("b");
            expect (p.isTabOpen ("a") && p.isTabOpen ("b"), "several open at once");
            p.openTab ("c", true);
            expect (p.isTabOpen ("c") && ! p.isTabOpen ("a") && ! p.isTabOpen ("b"), "alone folds the others; opening an absent one adds it");
            expect (! p.isTabHidden ("c"));
        }

        beginTest ("A required adjustment can't be removed; a removed one comes back from the menu (added again, open)");
        {
            wwd::Portal p (threeTabs ("portalTest1b", value), nullptr);
            p.removeTab ("a");
            expect (! p.isTabHidden ("a"), "Quantize-like: stays");
            p.addTab ("b");
            p.openTab ("b");
            p.removeTab ("b");
            expect (p.isTabHidden ("b") && ! p.isTabOpen ("b"));
            p.addTab ("b");
            expect (! p.isTabHidden ("b") && p.isTabOpen ("b"), "back, open");
            expectEquals (p.tabOrder().joinIntoString (" "), juce::String ("a b"));
        }

        beginTest ("Adjustments at work are listed first, by id; one that stays keeps its controls; Remove and the Add menu go by kind");
        {
            auto d = threeTabs ("portalTest1c", value);
            const auto resting = d.tabs;
            wwd::Portal p (std::move (d), nullptr);
            p.setSize (260, 600);
            auto removed = 0, again = 0;
            // The first tweak: the tab "a" goes on as the one at work, and another of its kind rests behind it.
            auto tabs = resting;
            tabs[0].placed = true;
            tabs[0].kind = "a";
            tabs[0].remove = [&] { ++removed; };
            auto behind = resting[0];
            behind.id = "a~1";
            behind.kind = "a";
            behind.covered = true;
            behind.another = [&] { ++again; };
            tabs.insert (tabs.begin() + 1, behind);
            juce::Component* view = nullptr;
            for (auto* c : p.getChildren())
                if (auto* v = dynamic_cast<juce::Viewport*> (c))
                    view = v->getViewedComponent();
            const auto* control = view->getComponentAt (p.rowBounds ("test.a").getCentre());
            p.setTabs (tabs);
            expect (view->getComponentAt (p.rowBounds ("test.a").getCentre()) == control, "its controls stay, so a drag goes on");
            expectEquals (p.tabOrder().joinIntoString (" "), juce::String ("a"), "the resting one waits behind it");
            p.removeTab ("a");
            expectEquals (removed, 1, "a required kind's can go too: another rests");
            p.addTab ("a");
            expectEquals (again, 1, "added beside the one at work");
            auto other = resting[1];   // one another song brought: listed though it was never added
            other.id = "b#4";
            other.kind = "b";
            other.placed = true;
            tabs[1].covered = false;
            tabs.insert (tabs.begin() + 1, other);
            p.setTabs (tabs);
            expectEquals (p.tabOrder().joinIntoString (" "), juce::String ("a b#4 a~1"));
            p.setTabs (resting);
            expectEquals (p.tabOrder().joinIntoString (" "), juce::String ("a"));
            expect (p.isTabOpen ("a"));
        }

        beginTest ("The chosen side tab, the added adjustments, their order and open state are remembered; where it sits is the window's");
        {
            {
                wwd::Portal p (threeTabs ("portalTest2", value), nullptr);
                expect (p.side() == wwd::Portal::Pane::tool);
                p.setSide (wwd::Portal::Pane::settings);
                p.foldTab ("a");
                p.addTab ("b");
                p.addTab ("c");
                p.moveTab ("c", 0);
                p.openTab ("b");
            }
            wwd::Portal again (threeTabs ("portalTest2", value), nullptr);
            expect (again.side() == wwd::Portal::Pane::settings, "the tab is remembered");
            expectEquals (again.tabOrder().joinIntoString (" "), juce::String ("c a b"));
            expect (again.isTabOpen ("b") && ! again.isTabOpen ("a"));
            again.showSettings();
            expect (again.side() == wwd::Portal::Pane::settings);
            again.setPlace ({ false, true, 0 });
            expectEquals (again.widthIn (1000), again.widthIn (2000), "folded: the strip, whatever the window");
            int told = 0;
            again.onPlaceChanged = [&] { ++told; };
            again.openTab ("a");
            expect (! again.getPlace().folded && told == 1, "opening a tab unfolds it, and the window hears");
            expect (again.widthIn (300) >= lookAndFeel.getTheme().size.portalMin, "never narrower than its minimum");
            expect (again.widthIn (1000) <= 500, "never wider than half the window");
        }

        beginTest ("A row's value can be set by id (as typing does)");
        {
            wwd::Portal p (threeTabs ("portalTest3", value), nullptr);
            p.setRowValue ("test.a", 42.0);
            expectEquals (value, 42.0);
        }

        beginTest ("A typed value may pass the slider's travel, as far as the row allows");
        {
            auto d = threeTabs ("portalTest4", value);
            d.tabs[1].rows[0].lowest = -10.0;
            d.tabs[1].rows[0].highest = 500.0;
            wwd::Portal p (std::move (d), nullptr);
            p.typeInRow ("test.b", "250");
            expectEquals (value, 250.0);
            p.typeInRow ("test.b", "9999");
            expectEquals (value, 500.0);
            p.typeInRow ("test.b", "-50%");
            expectEquals (value, -10.0);
            p.typeInRow ("test.b", "nonsense");
            expectEquals (value, -10.0, "text that isn't a number changes nothing");
            p.typeInRow ("test.a", "250");
            expectEquals (value, 100.0, "with no limits of its own, the travel's");
        }

        beginTest ("Slider ranges and presets are remembered");
        {
            {
                wwd::Portal p (threeTabs ("portalTest5", value), nullptr);
                p.setRange ("test.a", wwd::SliderRange { -5.5, 40.0, 0.25, true });
                value = 33.0;
                p.savePreset ("a", "My \"tight\" one");
            }
            wwd::Portal again (threeTabs ("portalTest5", value), nullptr);
            const auto r = again.getRange ("test.a");
            expectEquals (r.min, -5.5);
            expectEquals (r.max, 40.0);
            expectEquals (r.step, 0.25);
            expect (r.fine);
            expectEquals (again.getRange ("test.b").max, 100.0, "the others keep theirs");
            expect (again.presetNames ("a") == juce::StringArray { "My \"tight\" one" });
            expect (again.presetNames ("b").isEmpty());
            value = 0.0;
            again.applyPreset ("a", "My \"tight\" one");
            expectEquals (value, 33.0);
            again.setRange ("test.a", std::nullopt);
            expectEquals (again.getRange ("test.a").max, 100.0, "back to the usual range");
        }

        beginTest ("A value with two units has a travel for each");
        {
            auto d = threeTabs ("portalTest6", value);
            int unit = 0;
            auto& row = d.tabs[0].rows[0];
            row.units = { { "ms", 0.0, 2000.0, 1.0 }, { "note", -4.0, 2.0, 1.0 } };
            row.unit = [&unit] { return unit; };
            row.setUnit = [&unit] (int u) { unit = u; };
            wwd::Portal p (std::move (d), nullptr);
            expectEquals (p.getRange ("test.a").max, 2000.0);
            p.setRange ("test.a", wwd::SliderRange { 0.0, 50.0, 1.0, false });
            unit = 1;
            expectEquals (p.getRange ("test.a").max, 2.0, "the other unit keeps its own");
            unit = 0;
            expectEquals (p.getRange ("test.a").max, 50.0);
        }

        beginTest ("Rows that pair share a line, and part when one goes; More folds its rows away and is remembered; the footer stays last");
        {
            auto d = threeTabs ("portalTest8", value);
            auto second = d.tabs[0].rows[0], rare = second, last = second;
            second.id = "test.second";
            second.pairWith = "test.a";
            auto secondShows = true;
            second.shown = [&secondShows] { return secondShows; };
            rare.id = "test.rare";
            rare.more = true;
            last.id = "test.last";
            last.footer = true;
            d.tabs[0].rows = { last, d.tabs[0].rows[0], second, rare };
            wwd::Portal p (std::move (d), nullptr);
            p.setSize (300, 600);
            p.openTab ("a");
            expectEquals (p.rowBounds ("test.a").getY(), p.rowBounds ("test.second").getY(), "one line");
            expect (p.rowBounds ("test.a").getRight() < p.rowBounds ("test.second").getX(), "side by side");
            expect (p.rowBounds ("test.rare").isEmpty(), "More starts folded");
            const auto footer = p.rowBounds ("test.last").getY();
            expect (footer > p.rowBounds ("test.a").getY(), "after the rows, wherever it was described");
            p.openMore ("tab:a", true);
            expect (p.rowBounds ("test.rare").getY() > p.rowBounds ("test.a").getY() && p.rowBounds ("test.rare").getY() < p.rowBounds ("test.last").getY());
            secondShows = false;
            p.refresh();
            expect (p.rowBounds ("test.second").isEmpty() && p.rowBounds ("test.a").getWidth() > 200, "alone, it takes the line");
        }

        beginTest ("Checks, icon rows and choosers with a heading are set by id; the panel's parts hide and come back");
        {
            auto d = threeTabs ("portalTest9", value);
            auto& row = d.tabs[0].rows[0];
            row.kind = wwd::PortalRow::Kind::icons;
            row.options = [] { return juce::StringArray { "One", "Two" }; };
            row.icon = [] (int) { return juce::Path(); };
            auto& chooser = d.tabs[1].rows[0];
            chooser.kind = wwd::PortalRow::Kind::choice;
            chooser.options = [] { return juce::StringArray { "One", "--Heading", "Two", ">>Inner", "Three" }; };
            wwd::Portal p (std::move (d), nullptr);
            p.setSize (300, 600);
            p.setRowValue ("test.a", 1.0);
            expectEquals (value, 1.0);
            p.openTab ("b");
            p.setRowValue ("test.b", 1.0);
            expectEquals (value, 1.0, "a heading isn't counted as a choice, and showing the choice changes nothing");
            p.setRowValue ("test.b", 2.0);
            expectEquals (value, 2.0, "one in an inner list is a choice like the rest");
        }

        beginTest ("A swipe scrolls one way: a trackpad's drift to the side doesn't count, a sideways swipe does, a pause starts again");
        {
            wwd::ScrollDirection d;
            expect (! d.isSideways (1000, 0.02f, 0.1f) && ! d.isSideways (1010, 0.06f, 0.05f) && ! d.isSideways (1020, 0.01f, 0.2f));
            expect (d.isSideways (2000, 0.1f, 0.02f) && d.isSideways (2010, 0.1f, 0.05f), "sideways after a pause");
            expect (! d.isSideways (3000, 0.0f, 0.1f), "a wheel");
        }

        beginTest ("The keys: Down and Tab go on, Up goes back, Left and Right change a value, Esc gives them back; none are taken until asked");
        {
            wwd::Portal p (threeTabs ("portalTest10", value), nullptr);
            p.setSize (300, 140);   // short, so its list scrolls: the arrows still move between rows
            p.openTab ("a");
            expect (withKeys (p) == nullptr, "a click never lands the keys in a row");
            p.takeKeys();   // the adjustments' header: there's nothing on the Tool tab here
            auto* header = withKeys (p);
            press (p, juce::KeyPress::leftKey);
            press (p, juce::KeyPress::downKey);
            expect (header != nullptr && withKeys (p) == header, "folded: nothing under it");
            press (p, juce::KeyPress::returnKey);
            press (p, juce::KeyPress::downKey);
            auto* title = withKeys (p);
            expect (title != nullptr);
            press (p, juce::KeyPress::leftKey);
            expect (! p.isTabOpen ("a"), "Left folds it");
            press (p, juce::KeyPress::returnKey);
            expect (p.isTabOpen ("a"), "Enter opens it");
            press (p, juce::KeyPress::downKey);
            expect (withKeys (p) != title);
            value = 10.0;
            press (p, juce::KeyPress::rightKey);
            expectEquals (value, 11.0);
            press (p, juce::KeyPress::leftKey, juce::ModifierKeys::shiftModifier);
            expectEquals (value, 1.0, "Shift: ten steps");
            press (p, juce::KeyPress::tabKey, juce::ModifierKeys::shiftModifier);
            expect (withKeys (p) == title, "Shift+Tab goes back");
            press (p, juce::KeyPress::escapeKey);
            expect (withKeys (p) == nullptr);
            expect (! p.keyPressed (juce::KeyPress (juce::KeyPress::upKey)), "then the arrows are the window's again");
        }

        beginTest ("A number drags on its text, one undo step a drag; Ctrl is fine; it stops at the ends of its travel");
        {
            auto d = threeTabs ("portalTest11", value);
            auto& row = d.tabs[0].rows[0];
            row.kind = wwd::PortalRow::Kind::number;
            int started = 0, ended = 0;
            row.dragStarted = [&started] { ++started; };
            row.dragEnded = [&ended] { ++ended; };
            wwd::Portal p (std::move (d), nullptr);
            p.setSize (300, 600);
            p.openTab ("a");
            juce::Component* view = nullptr;
            for (auto* c : p.getChildren())
                if (auto* v = dynamic_cast<juce::Viewport*> (c))
                    view = v->getViewedComponent();
            auto* field = view->getComponentAt (p.rowBounds ("test.a").getCentre());
            const juce::Point<float> from { (float) field->getWidth() - 20.0f, 10.0f };
            value = 50.0;
            drag (*field, from, from.translated (0.0f, -40.0f));
            expectEquals (value, 70.0, "up is more: 200 pixels for all of 0 to 100");
            expect (started == 1 && ended == 1, "one undo step");
            drag (*field, from, from.translated (0.0f, -40.0f), juce::ModifierKeys::commandModifier);   // Ctrl, or Cmd on a Mac
            expectEquals (value, 72.0);
            drag (*field, from, from.translated (0.0f, 900.0f));
            expectEquals (value, 0.0);
            drag (*field, { 5.0f, 10.0f }, { 5.0f, -90.0f });
            expectEquals (value, 0.0, "its label doesn't drag");
        }

        beginTest ("A drag goes on when a row appearing over it moves it; the keys move on when their row goes");
        {
            auto d = threeTabs ("portalTest12", value);
            d.tabs[0].rows[0].kind = wwd::PortalRow::Kind::number;
            auto over = d.tabs[0].rows[0];
            over.id = "test.over";
            over.shown = [&value] { return value > 5.0; };
            d.tabs[0].rows.insert (d.tabs[0].rows.begin(), over);
            wwd::Portal p (std::move (d), nullptr);
            p.setSize (300, 600);
            p.openTab ("a");
            value = 0.0;
            p.refresh();
            juce::Component* view = nullptr;
            for (auto* c : p.getChildren())
                if (auto* v = dynamic_cast<juce::Viewport*> (c))
                    view = v->getViewedComponent();
            const auto was = p.rowBounds ("test.a");
            auto* field = view->getComponentAt (was.getCentre());
            const juce::Point<float> from { (float) field->getWidth() - 20.0f, 10.0f };
            drag (*field, from, from.translated (0.0f, -40.0f));
            expectEquals (value, 20.0);
            expect (p.rowBounds ("test.a").getY() > was.getY(), "it did move");
            p.takeKeys();
            press (p, juce::KeyPress::downKey);
            press (p, juce::KeyPress::downKey);   // past the title, onto the row that comes and goes
            auto* gone = withKeys (p);
            value = 0.0;
            p.refresh();
            expect (gone != nullptr && ! gone->isVisible() && withKeys (p) != gone);
        }

        beginTest ("Changing a value or the size leaves the panel where it's scrolled");
        {
            wwd::Portal p (threeTabs ("portalTest7", value), nullptr);
            p.addTab ("b");
            p.addTab ("c");
            p.setSize (260, 200);
            p.openTab ("a");
            p.openTab ("b");
            p.openTab ("c");
            juce::Viewport* view = nullptr;   // the adjustments': the last
            for (auto* c : p.getChildren())
                if (auto* v = dynamic_cast<juce::Viewport*> (c))
                    view = v;
            expect (view != nullptr);
            view->setViewPosition (0, 30);
            expectEquals (view->getViewPositionY(), 30);
            p.setRowValue ("test.a", 20.0);
            expectEquals (view->getViewPositionY(), 30);
            p.setSize (270, 200);
            expectEquals (view->getViewPositionY(), 30);
        }
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    }
};

static PortalTest portalTest;
} // namespace
