#include "ui/theme/ThemeManager.h"
#include "BinaryData.h"

namespace
{
using wwd::contrastRatio;

juce::var parse (const char* json) { return juce::JSON::parse (juce::String (json)); }

class ShippedThemeTest final : public juce::UnitTest
{
public:
    ShippedThemeTest() : UnitTest ("Theme: shipped theme is complete", "WorldsWorstDAW") {}

    void runTest() override
    {
        beginTest ("graphite.json defines every token, and every value is valid");
        const auto json = juce::JSON::parse (juce::String::fromUTF8 (BinaryData::graphite_json, BinaryData::graphite_jsonSize));
        expect (json.isObject());
        expectEquals (wwd::missingTokens (json).joinIntoString (", "), juce::String());

        const auto resolved = wwd::ThemeManager::graphite();
        expectEquals (resolved.problems.joinIntoString (", "), juce::String());
        expectEquals (resolved.theme.name, juce::String ("Graphite"));
        expectEquals (resolved.theme.type.fonts.ui.name, juce::String ("Inter"));
        expect (resolved.theme.type.fonts.readout.regular != nullptr && resolved.theme.type.fonts.readout.strong != nullptr);
        expect (resolved.theme.roles.accent == juce::Colour (0xff3fc1c9));   // via the palette name "teal"
    }
};

class ContrastTest final : public juce::UnitTest
{
public:
    ContrastTest() : UnitTest ("Theme: Graphite text contrast (WCAG)", "WorldsWorstDAW") {}

    void runTest() override
    {
        beginTest ("contrastRatio");
        expectWithinAbsoluteError (contrastRatio (juce::Colours::black, juce::Colours::white), 21.0, 1e-9);
        expectWithinAbsoluteError (contrastRatio (juce::Colour (0xff3fc1c9), juce::Colour (0xff3fc1c9)), 1.0, 1e-9);

        const auto t = wwd::ThemeManager::graphite().theme;
        const auto& r = t.roles;
        const auto& s = t.surfaces;
        const auto ends = [] (const wwd::Surface& surface) { return std::vector { surface.top, surface.bottom }; };

        const auto check = [&] (const juce::String& token, juce::Colour text, std::vector<juce::Colour> backgrounds, double minimum)
        {
            for (auto background : backgrounds)
                expect (contrastRatio (text, background) >= minimum,
                        token + " on " + background.toDisplayString (false) + ": "
                            + juce::String (contrastRatio (text, background), 2) + " < " + juce::String (minimum));
        };

        beginTest ("Main and secondary text: 4.5:1");
        std::vector surfaces { r.surfaceWindow, r.surfaceStrip, r.surfacePanel, r.surfaceField,
                               s.raised.top, s.raised.bottom, s.inset.top, s.inset.bottom };
        check ("text.primary", r.textPrimary, surfaces, 4.5);
        check ("text.muted", r.textMuted, surfaces, 4.5);

        beginTest ("Accent, play and warning: 4.5:1");
        check ("accent", r.accent, ends (s.raised), 4.5);
        check ("state.play", r.statePlay, ends (s.raised), 4.5);
        check ("accent.on", r.accentOn, { r.accent }, 4.5);
        check ("state.warning", r.stateWarning, { r.surfaceStrip }, 4.5);

        beginTest ("Faint text: 3:1");
        check ("text.faint", r.textFaint, { r.surfacePanel, s.inset.top, s.inset.bottom, s.raised.top, s.raised.bottom }, 3.0);
    }
};

class ValidationTest final : public juce::UnitTest
{
public:
    ValidationTest() : UnitTest ("Theme: validation", "WorldsWorstDAW") {}

    void runTest() override
    {
        const auto graphite = wwd::ThemeManager::graphite().theme;

        const auto resolve = [&] (const char* json) { return wwd::resolveTheme (parse (json), graphite); };

        beginTest ("A bad hex is a problem and keeps the parent's value");
        {
            const auto r = resolve (R"({ "roles": { "accent": "#3FC1C", "edge": "#112233" } })");
            expectEquals (r.problems.joinIntoString ("|"), juce::String ("roles.accent \"#3FC1C\" isn't a colour"));
            expect (r.theme.roles.accent == graphite.roles.accent);
            expect (r.theme.roles.edge == juce::Colour (0xff112233));
        }

        beginTest ("An out-of-range number is a problem");
        {
            const auto r = resolve (R"({ "space": { "m": 65 }, "surfaces": { "raised": { "shade": 1.5 } }, "line": "x" })");
            expectEquals (r.problems.size(), 3);
            expectEquals (r.problems[0], juce::String::fromUTF8 ("space.m \"65\" is out of range (0\xe2\x80\x93" "64)"));
            expect (r.problems[2].endsWith ("isn't a number"));
            expectEquals (r.theme.space.m, graphite.space.m);
            expectEquals (r.theme.surfaces.raised.shade, graphite.surfaces.raised.shade);
        }

        beginTest ("An unknown key is a problem");
        {
            const auto r = resolve (R"({ "roles": { "acent": "#FF0000" }, "sise": { "row": 20 } })");
            expectEquals (r.problems.joinIntoString ("|"),
                          juce::String ("roles.acent \"#FF0000\" isn't a known key|sise.row \"20\" isn't a known key"));
            expect (wwd::sameTokens (r.theme, graphite));
        }

        beginTest ("A role naming another role is a problem");
        {
            const auto r = resolve (R"({ "roles": { "focus": "accent" } })");
            expectEquals (r.problems.joinIntoString ("|"), juce::String ("roles.focus \"accent\" isn't a colour"));
            expect (r.theme.roles.focus == graphite.roles.focus);
        }

        beginTest ("An unknown font is a problem");
        {
            const auto r = resolve (R"({ "type": { "fonts": { "ui": "No Such Font 123" } } })");
            expectEquals (r.problems.joinIntoString ("|"),
                          juce::String ("type.fonts.ui \"No Such Font 123\" isn't an installed font"));
            expectEquals (r.theme.type.fonts.ui.name, juce::String ("Inter"));
        }

        beginTest ("A role may name a palette entry defined later in the file");
        {
            const auto r = resolve (R"({ "roles": { "accent": "pink" }, "palette": { "pink": "#FF00FF" } })");
            expect (r.problems.isEmpty());
            expect (r.theme.roles.accent == juce::Colour (0xffff00ff));
        }

        beginTest ("Colours named by palette follow a palette change");
        {
            const auto r = resolve (R"({ "palette": { "teal": "#FF0000" } })");
            expect (r.problems.isEmpty());
            expect (r.theme.roles.accent == juce::Colour (0xffff0000));
        }
    }
};

const ShippedThemeTest shippedThemeTest;
const ContrastTest contrastTest;
const ValidationTest validationTest;
} // namespace
