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

/** A ThemeManager on a temporary settings folder, so its themes folder is temporary too. */
struct TempSettings
{
    juce::File folder = juce::File::getSpecialLocation (juce::File::tempDirectory)
                            .getNonexistentChildFile ("WorldsWorstDAW-theme-test", {});
    wwd::AppPropertyStorage storage { folder };
    juce::File themes = folder.getChildFile ("themes");

    TempSettings() { themes.createDirectory(); }
    ~TempSettings() { folder.deleteRecursively(); }

    void write (const juce::String& file, const juce::String& json) { themes.getChildFile (file).replaceWithText (json); }
};

class UserThemeTest final : public juce::UnitTest
{
public:
    UserThemeTest() : UnitTest ("Theme: user themes", "WorldsWorstDAW") {}

    void runTest() override
    {
        const auto graphite = wwd::ThemeManager::graphite().theme;

        beginTest ("Partial override changes only that key");
        {
            const auto r = wwd::resolveTheme (parse (R"({ "extends": "Graphite", "roles": { "accent": "#FF0000" } })"), graphite);
            expect (r.problems.isEmpty());
            auto expected = graphite;
            expected.roles.accent = juce::Colour (0xffff0000);
            expected.paletteRefs.erase ("roles/accent");
            expect (wwd::sameTokens (r.theme, expected));
        }

        beginTest ("Extends chain: A extends B extends Graphite");
        {
            TempSettings s;
            s.write ("a.json", R"({ "name": "A", "extends": "B", "roles": { "accent": "#FF0000" } })");
            s.write ("b.json", R"({ "name": "B", "roles": { "edge": "#00FF00", "accent": "#0000FF" } })");
            s.storage.setThemeName ("A");
            wwd::ThemeManager manager (s.storage);
            expectEquals (manager.takeNotice(), juce::String());
            expect (manager.getTheme().roles.accent == juce::Colour (0xffff0000));
            expect (manager.getTheme().roles.edge == juce::Colour (0xff00ff00));
            expect (manager.getTheme().roles.focus == graphite.roles.focus);
        }

        beginTest ("Extends cycle: a problem, and the theme extends Graphite");
        {
            TempSettings s;
            s.write ("a.json", R"({ "name": "A", "extends": "B", "roles": { "accent": "#FF0000" } })");
            s.write ("b.json", R"({ "name": "B", "extends": "A", "roles": { "edge": "#00FF00" } })");
            for (auto selected : { "A", "B" })
            {
                s.storage.setThemeName (selected);
                wwd::ThemeManager manager (s.storage);
                expect (manager.takeNotice().contains ("makes a loop"));
                expect (manager.getTheme().roles.edge == (juce::String (selected) == "B" ? juce::Colour (0xff00ff00) : graphite.roles.edge));
                expect (manager.getTheme().roles.accent == (juce::String (selected) == "A" ? juce::Colour (0xffff0000) : graphite.roles.accent));
            }
        }

        beginTest ("Unreadable reload keeps the theme, with one notice");
        {
            TempSettings s;
            s.write ("x.json", R"({ "name": "x", "roles": { "accent": "#FF0000" } })");
            s.storage.setThemeName ("x");
            wwd::ThemeManager manager (s.storage);
            const auto before = manager.getTheme();

            juce::StringArray notices;
            manager.onNotice = [&] (const juce::String& n) { notices.add (n); };
            s.write ("x.json", R"({"name": "x", "roles": {)");
            manager.reload();

            expect (wwd::sameTokens (manager.getTheme(), before));
            expectEquals (notices.size(), 1);
            expect (notices[0].contains ("Keeping the current look"));
            s.themes.getChildFile ("x.json").deleteFile();   // an editor that saves by delete-then-rename
            manager.reload();
            expect (wwd::sameTokens (manager.getTheme(), before));
            expect (notices[1].contains ("Keeping the current look"));

            s.write ("x.json", R"({ "name": "x", "roles": { "accent": "#00FF00" } })");
            manager.reload();
            expect (manager.getTheme().roles.accent == juce::Colour (0xff00ff00));
        }

        beginTest ("A missing selected theme uses Graphite and keeps the preference");
        {
            TempSettings s;
            s.storage.setThemeName ("Gone");
            wwd::ThemeManager manager (s.storage);
            expect (manager.takeNotice().contains ("isn't in the themes folder"));
            expect (wwd::sameTokens (manager.getTheme(), graphite));
            expectEquals (s.storage.getThemeName(), juce::String ("Gone"));
        }

        beginTest ("Duplicate round trip");
        {
            TempSettings s;
            wwd::ThemeManager manager (s.storage);
            manager.duplicateTheme();
            const auto file = s.themes.getChildFile ("Graphite copy.json");
            expect (file.existsAsFile());
            expectEquals (manager.getSelectedTheme(), juce::String ("Graphite copy"));
            expectEquals (manager.takeNotice(), juce::String());

            const auto json = juce::JSON::parse (file);
            expectEquals (json["extends"].toString(), juce::String ("Graphite"));
            expect (wwd::missingTokens (json).isEmpty());
            const auto r = wwd::resolveTheme (json, {});
            expect (r.problems.isEmpty());
            expect (wwd::sameTokens (r.theme, graphite));
            expect (wwd::sameTokens (manager.getTheme(), graphite));

            manager.duplicateTheme();   // of "Graphite copy"
            expect (s.themes.getChildFile ("Graphite copy copy.json").existsAsFile());
        }

        beginTest ("Repeated names get a number in the list");
        {
            TempSettings s;
            s.write ("a.json", R"({ "name": "Mine" })");
            s.write ("b.json", R"({ "name": "Mine" })");
            s.write ("c.json", R"({ "name": "Graphite" })");
            wwd::ThemeManager manager (s.storage);
            expectEquals (manager.themeNames().joinIntoString ("|"), juce::String ("Graphite|Mine|Mine (2)|Graphite (2)"));
        }
    }
};

class AppearancePreferencesTest final : public juce::UnitTest
{
public:
    AppearancePreferencesTest() : UnitTest ("Theme: preferences round trip", "WorldsWorstDAW") {}

    void runTest() override
    {
        beginTest ("Theme, UI scale and font survive a restart; scale is clamped");
        const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                .getNonexistentChildFile ("WorldsWorstDAW-appearance-test", {});
        {
            wwd::AppPropertyStorage storage (folder);
            expectEquals (storage.getThemeName(), juce::String ("Graphite"));
            expectEquals (storage.getUiScale(), 1.0f);
            expectEquals (storage.getFontChoice(), juce::String ("theme"));

            storage.setThemeName ("Graphite copy");
            storage.setUiScale (3.0f);
            storage.setFontChoice ("Atkinson Hyperlegible");
            storage.flushSettingsToDisk();
        }

        wwd::AppPropertyStorage reloaded (folder);
        expectEquals (reloaded.getThemeName(), juce::String ("Graphite copy"));
        expectEquals (reloaded.getUiScale(), 2.0f);
        expectEquals (reloaded.getFontChoice(), juce::String ("Atkinson Hyperlegible"));

        reloaded.setUiScale (0.1f);
        expectEquals (reloaded.getUiScale(), 0.75f);
        expect (folder.deleteRecursively());
    }
};

const ShippedThemeTest shippedThemeTest;
const UserThemeTest userThemeTest;
const AppearancePreferencesTest appearancePreferencesTest;
const ContrastTest contrastTest;
const ValidationTest validationTest;
} // namespace
