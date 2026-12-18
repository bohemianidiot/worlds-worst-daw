#include "ui/Panel.h"
#include "ui/theme/Material.h"
#include "ui/theme/ThemeManager.h"
#include "ui/theme/RenderCaches.h"

namespace
{
class PanelTest final : public juce::UnitTest
{
public:
    PanelTest() : UnitTest ("Panels: insets, balanced rows", "WorldsWorstDAW") {}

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

        beginTest ("a divider between control groups has equal room each side");
        for (const int gap : { 4, 8, 12, 18 })
            for (const int line : { 1, 2 })
            {
                const auto d = wwd::groupDivider (170, gap, line);
                expectEquals (d.x - 170, d.next - (d.x + line));
            }
        juce::Label label;
        label.setBorderSize ({});
        expectEquals (label.getBorderSize().getLeft(), 0);   // the tool row's labels: the text is the visible edge

        beginTest ("chips wrap in balanced rows, never one orphan");
        const std::vector<int> seven (7, 100);
        expect (wwd::balancedRows (seven, 6 * 100 + 5 * 4, 4) == std::vector<int> { 4, 3 });
        expect (wwd::balancedRows (seven, 2000, 4) == std::vector<int> { 7 });
        expect (wwd::balancedRows ({ 300, 300 }, 100, 4) == std::vector<int> { 1, 1 });   // too wide alone still gets a row
        expect (wwd::balancedRows ({}, 100, 4).empty());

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
