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
    d.settingsName = "Test settings";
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
    d.openByDefault = { "a" };
    return d;
}

class PortalTest final : public juce::UnitTest
{
public:
    PortalTest() : UnitTest ("Properties panel: tabs open, fold, hide, reorder and are remembered (properties-portal.md)", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::ThemeLookAndFeel lookAndFeel;
        lookAndFeel.apply (wwd::ThemeManager::graphite());
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        double value = 0.0;

        beginTest ("Several tabs open; Ctrl-click (alone) leaves one; a hidden tab opened by its action shows again");
        {
            wwd::Portal p (threeTabs ("portalTest1", value), nullptr);
            p.setSize (260, 600);
            expect (p.isTabOpen ("a") && ! p.isTabOpen ("b"), "the default tabs open at first");
            p.openTab ("b");
            expect (p.isTabOpen ("a") && p.isTabOpen ("b"), "several open at once");
            p.openTab ("c", true);
            expect (p.isTabOpen ("c") && ! p.isTabOpen ("a") && ! p.isTabOpen ("b"), "alone folds the others");
            p.setTabHidden ("b", true);
            expect (p.isTabHidden ("b"));
            p.openTab ("b");
            expect (! p.isTabHidden ("b") && p.isTabOpen ("b"), "opening a hidden tab shows it");
        }

        beginTest ("Order, open tabs and hidden tabs are remembered; where it sits is the window's");
        {
            {
                wwd::Portal p (threeTabs ("portalTest2", value), nullptr);
                p.moveTab ("c", 0);
                p.foldTab ("a");
                p.setTabHidden ("b", true);
            }
            wwd::Portal again (threeTabs ("portalTest2", value), nullptr);
            expectEquals (again.tabOrder().joinIntoString (" "), juce::String ("c a b"));
            expect (! again.isTabOpen ("a"), "all folded stays folded");
            expect (again.isTabHidden ("b"));
            again.setPlace ({ false, true, 0 });
            expectEquals (again.widthIn (1000), again.widthIn (2000), "folded: the strip, whatever the window");
            int told = 0;
            again.onPlaceChanged = [&] { ++told; };
            again.openTab ("a");
            expect (! again.getPlace().folded && told == 1, "opening a tab unfolds it, and the window hears");
            expect (again.widthIn (300) >= wwd::Portal::minWidth, "never narrower than its minimum");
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

        beginTest ("Changing a value or the size leaves the panel where it's scrolled");
        {
            wwd::Portal p (threeTabs ("portalTest7", value), nullptr);
            p.setSize (260, 80);
            juce::Viewport* view = nullptr;
            for (auto* c : p.getChildren())
                if (auto* v = dynamic_cast<juce::Viewport*> (c))
                    view = v;
            expect (view != nullptr);
            view->setViewPosition (0, 30);
            expectEquals (view->getViewPositionY(), 30);
            p.setRowValue ("test.a", 20.0);
            expectEquals (view->getViewPositionY(), 30);
            p.setSize (270, 80);
            expectEquals (view->getViewPositionY(), 30);
        }
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    }
};

static PortalTest portalTest;
} // namespace
