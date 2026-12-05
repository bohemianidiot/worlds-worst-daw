#include "ui/Workspace.h"
#include "ui/theme/ThemeManager.h"
#include "ui/theme/RenderCaches.h"

namespace
{
class PanelTest final : public juce::UnitTest
{
public:
    PanelTest() : UnitTest ("Panels: insets, balanced rows, the workspace tree", "WorldsWorstDAW") {}

    void runTest() override
    {
        const auto t = wwd::ThemeManager::graphite().theme;

        beginTest ("content keeps clear of corners, bevels and decals");
        wwd::Material round;
        round.radius = 22.0f;
        expectGreaterOrEqual (wwd::Panel::insetsFor (t, round), 6);
        wwd::Material bevel;
        bevel.inner = wwd::Material::Depth { wwd::Material::Depth::Kind::bevel, 2.0f };
        expectGreaterOrEqual (wwd::Panel::insetsFor (t, bevel), 2);
        wwd::Material screws;
        screws.decals = wwd::Material::Decals { "screws", {}, 10.0f, 1.0f, 4.0f };
        expectGreaterOrEqual (wwd::Panel::insetsFor (t, screws), 14);
        expectEquals (wwd::Panel::insetsFor (t, wwd::Material {}), t.space.s);

        beginTest ("chips wrap in balanced rows, never one orphan");
        const std::vector<int> seven (7, 100);
        expect (wwd::balancedRows (seven, 6 * 100 + 5 * 4, 4) == std::vector<int> { 4, 3 });
        expect (wwd::balancedRows (seven, 2000, 4) == std::vector<int> { 7 });
        expect (wwd::balancedRows ({ 300, 300 }, 100, 4) == std::vector<int> { 1, 1 });   // too wide alone still gets a row
        expect (wwd::balancedRows ({}, 100, 4).empty());

        beginTest ("the standard workspace tiles the window, the view taking what's left");
        wwd::ThemeLookAndFeel lookAndFeel;
        lookAndFeel.apply (wwd::ThemeManager::graphite());
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        {
            std::map<juce::String, std::unique_ptr<juce::Component>> contents;
            std::map<juce::String, std::unique_ptr<wwd::Panel>> panels;
            for (const auto* id : { "menu", "transport", "browser", "view", "devices", "status" })
            {
                contents[id] = std::make_unique<juce::Component>();
                panels[id] = std::make_unique<wwd::Panel> (wwd::Zone::window, juce::String(), *contents[id]);
            }
            const juce::Rectangle<int> area (0, 0, 1000, 700);
            const std::map<juce::String, int> sizes { { "menu", 30 }, { "transport", 40 }, { "browser", 200 }, { "devices", 150 }, { "status", 30 } };
            wwd::layOut (wwd::Workspace::standard(), area, 4, [&] (const juce::String& id) { return panels[id].get(); },
                         [&] (const juce::String& id) { return sizes.count (id) > 0 ? sizes.at (id) : 0; });
            expectEquals (panels["menu"]->getBounds().toString(), juce::Rectangle<int> (0, 0, 1000, 30).toString());
            expectEquals (panels["transport"]->getY(), 34);
            expectEquals (panels["browser"]->getBounds().toString(), juce::Rectangle<int> (0, 78, 200, 700 - 78 - 4 - 150 - 4 - 30).toString());
            expectEquals (panels["view"]->getX(), 204);
            expectEquals (panels["view"]->getRight(), 1000);
            expectEquals (panels["status"]->getBottom(), 700);

            // A panel that takes no room gives its space to the others.
            wwd::layOut (wwd::Workspace::standard(), area, 4, [&] (const juce::String& id) { return id == "browser" ? nullptr : panels[id].get(); },
                         [&] (const juce::String& id) { return sizes.count (id) > 0 ? sizes.at (id) : 0; });
            expectEquals (panels["view"]->getX(), 0);
        }
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    }
};

class BackgroundFieldTest final : public juce::UnitTest
{
public:
    BackgroundFieldTest() : UnitTest ("Background: one field across windows", "WorldsWorstDAW") {}

    void runTest() override
    {
        beginTest ("two windows at different screen places sample the same colour at the same screen point");
        auto t = wwd::ThemeManager::graphite().theme;
        t.background.kind = wwd::Background::Kind::freeform;
        t.background.lights = { { 0.3f, 0.4f, 0.6f, 0.8f, juce::Colours::orange, false }, { 0.8f, 0.7f, 0.5f, 0.6f, juce::Colours::magenta, false } };
        juce::Component main, other;
        main.setBounds (0, 0, 800, 600);
        other.setBounds (500, 400, 400, 300);   // partly off the field's edge
        wwd::Backdrop mainBackdrop (main), otherBackdrop (other);
        mainBackdrop.setBackground (t.background, t.post);
        otherBackdrop.setBackground (t.background, t.post);
        mainBackdrop.makeField();
        for (const juce::Point<float> screen : { juce::Point<float> (550, 450), { 700, 590 }, { 850, 650 } })
        {
            const auto inMain = mainBackdrop.colourAt (screen);
            const auto inOther = otherBackdrop.colourAt (screen - juce::Point<float> (500, 400));
            expectEquals (inOther.toString(), inMain.toString());
        }
        expect (mainBackdrop.colourAt ({ 240, 240 }) != mainBackdrop.colourAt ({ 790, 10 }));   // not one flat colour
    }
};

const PanelTest panelTest;
const BackgroundFieldTest backgroundFieldTest;
} // namespace
