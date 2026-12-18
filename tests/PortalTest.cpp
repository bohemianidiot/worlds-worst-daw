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

        beginTest ("Order, open tabs, hidden tabs, folding and width are remembered");
        {
            {
                wwd::Portal p (threeTabs ("portalTest2", value), nullptr);
                p.moveTab ("c", 0);
                p.foldTab ("a");
                p.setTabHidden ("b", true);
                p.setFolded (true);
            }
            wwd::Portal again (threeTabs ("portalTest2", value), nullptr);
            expectEquals (again.tabOrder().joinIntoString (" "), juce::String ("c a b"));
            expect (! again.isTabOpen ("a"), "all folded stays folded");
            expect (again.isTabHidden ("b"));
            expect (again.isFolded());
            expectEquals (again.widthIn (1000), again.widthIn (2000), "folded: the strip, whatever the window");
            again.setFolded (false);
            expect (again.widthIn (300) >= wwd::Portal::minWidth, "never narrower than its minimum");
            expect (again.widthIn (1000) <= 500, "never wider than half the window");
        }

        beginTest ("A row's value can be set by id (as typing does)");
        {
            wwd::Portal p (threeTabs ("portalTest3", value), nullptr);
            p.setRowValue ("test.a", 42.0);
            expectEquals (value, 42.0);
        }
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    }
};

static PortalTest portalTest;
} // namespace
