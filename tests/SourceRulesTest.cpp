#include "ui/theme/ThemeManager.h"
#include "ui/theme/ThemeText.h"
#include <regex>

namespace
{
/** Lines in src/ui (comments aside) that match `pattern`, as "File.cpp:12", outside the `allowed` files (a folder
    name allows every file in it). */
juce::StringArray matchingLines (const std::regex& pattern, const juce::StringArray& allowed)
{
    juce::StringArray found;
    const juce::File ui (juce::String (WWD_SOURCE_DIR) + "/ui");
    for (const auto& file : ui.findChildFiles (juce::File::findFiles, true, "*.cpp;*.h"))
    {
        if (allowed.contains (file.getFileName()) || allowed.contains (file.getParentDirectory().getFileName()))
            continue;
        juce::StringArray lines;
        file.readLines (lines);
        for (int i = 0; i < lines.size(); ++i)
        {
            const auto code = lines[i].upToFirstOccurrenceOf ("//", false, false).toStdString();
            if (std::regex_search (code, pattern))
                found.add (file.getFileName() + ":" + juce::String (i + 1));
        }
    }
    return found;
}

class SourceRulesTest final : public juce::UnitTest
{
public:
    SourceRulesTest() : UnitTest ("Source rules: text and surfaces through the theme", "WorldsWorstDAW") {}

    void runTest() override
    {
        beginTest ("no raw text drawing outside ThemeText and the LookAndFeel");
        const std::regex text (R"(\b(drawText|drawFittedText|drawSingleLineText|drawMultiLineText)\s*\()");
        expectEquals (matchingLines (text, { "ThemeText.cpp", "ThemeLookAndFeel.cpp" }).joinIntoString (", "), juce::String());

        beginTest ("views paint no surface colour by hand: surfaces are materials and parts");
        const std::regex surface (R"((setColour|fillAll)\s*\([^;]*roles\.surface)");
        expectEquals (matchingLines (surface, { "theme" }).joinIntoString (", "), juce::String());

        beginTest ("corners and shadows are the painter's: no view fills its whole rectangle, cuts to a round path or draws a shadow (graphics.md)");
        const std::regex whole (R"(fillAll\s*\(|fillRect\s*\(\s*getLocalBounds\s*\(\s*\)\s*(\.toFloat\s*\(\s*\)\s*)?\))");
        expectEquals (matchingLines (whole, { "theme", "DockHost.cpp" }).joinIntoString (", "), juce::String());   // the host's is the picture floating glass blurs
        const std::regex shadow (R"(DropShadow|\bGlowEffect)");
        expectEquals (matchingLines (shadow, { "theme" }).joinIntoString (", "), juce::String());
        const std::regex roundPath (R"(addRoundedRectangle\s*\([^;]*;\s*\w+\.reduceClipRegion|reduceClipRegion\s*\(\s*(path|rounded|shape|outline|p)\s*\))");
        expectEquals (matchingLines (roundPath, { "theme" }).joinIntoString (", "), juce::String());

        beginTest ("Main.cpp lays out no docking panel by hand: the docking host places them (docking.md)");
        juce::StringArray lines;
        juce::File (juce::String (WWD_SOURCE_DIR) + "/Main.cpp").readLines (lines);
        const std::regex byHand (R"(\b(transport|arrangement|mixer|beat|devices|browser)Panel\b[^;]*\bsetBounds\b)");
        juce::StringArray found;
        for (int i = 0; i < lines.size(); ++i)
            if (std::regex_search (lines[i].toStdString(), byHand))
                found.add ("Main.cpp:" + juce::String (i + 1));
        expectEquals (found.joinIntoString (", "), juce::String());

        beginTest ("what's kept for the user is written whole or not at all: writeWhole, never replaceWithText (recovery.md)");
        juce::StringArray loose;
        for (const auto& file : juce::File (WWD_SOURCE_DIR).findChildFiles (juce::File::findFiles, true, "*.cpp;*.h"))
            if (file.getFileName() != "Main.cpp" && file.getFileName() != "Snapshot.cpp" && file.getFileName() != "WholeFile.h" && file.loadFileAsString().contains ("replaceWithText"))
                loose.add (file.getFileName());
        expectEquals (loose.joinIntoString (", "), juce::String());

        beginTest ("no command picks its panel by name: the focused panel's handler decides (actions.md)");
        const std::regex byName (R"(getFocused\s*\(\s*\)\s*[!=]=)");
        found = matchingLines (byName, {});
        for (int i = 0; i < lines.size(); ++i)
            if (std::regex_search (lines[i].toStdString(), byName))
                found.add ("Main.cpp:" + juce::String (i + 1));
        expectEquals (found.joinIntoString (", "), juce::String());
    }
};

wwd::Theme presetTheme (const juce::String& name)
{
    for (const auto& file : wwd::ThemeManager::presets())
        if (file.name == name)
            return wwd::resolveTheme ({ wwd::ThemeManager::graphiteFile(), file }).theme;
    return wwd::ThemeManager::graphite().theme;
}

class ThemeTextTest final : public juce::UnitTest
{
public:
    ThemeTextTest() : UnitTest ("ThemeText: case and tracking", "WorldsWorstDAW") {}

    void runTest() override
    {
        using wwd::TextStyle;
        const auto terminal = presetTheme ("Terminal");

        beginTest ("Terminal's uppercase applies to a title, never to a readout");
        expectEquals (wwd::ThemeText::spelled (terminal, TextStyle::title, "Track 1"), juce::String ("TRACK 1"));
        expectEquals (wwd::ThemeText::spelled (terminal, TextStyle::readout, "1.1.000 dB"), juce::String ("1.1.000 dB"));
        expectEquals (wwd::ThemeText::spelled (wwd::ThemeManager::graphite().theme, TextStyle::title, "Track 1"), juce::String ("Track 1"));

        beginTest ("tracking widens text");
        auto tight = wwd::ThemeManager::graphite().theme;
        auto wide = tight;
        wide.type.tracking = 0.1f;
        expectGreaterThan (wwd::ThemeText::width (wide, TextStyle::body, "Metronome"), wwd::ThemeText::width (tight, TextStyle::body, "Metronome"));
        beginTest ("colour values read as plain names, never keys");
        expectEquals (wwd::colourName ("magenta"), juce::String ("Theme: Magenta"));
        expectEquals (wwd::colourName ("deepBlue"), juce::String ("Theme: Deep blue"));
        expectEquals (wwd::colourName ("surface"), juce::String ("Theme: Control surface"));
        expectEquals (wwd::colourName ("n1"), juce::String ("Theme: Neutral 1"));
        expectEquals (wwd::colourName ("#3fc1c9"), juce::String ("#3FC1C9"));
        expectEquals (wwd::colourName ("accent@0.5"), juce::String ("Theme: Accent at 50%"));
        expectEquals (wwd::colourName ("mix(accent@0.5, edge, 0.3)"), juce::String ("Theme: A mix"));
        // Every role has a plain name (a missing one would keep its key's dot or camel case).
        const auto roles = wwd::ThemeManager::graphiteFile().json["roles"];
        expect (roles.getDynamicObject() != nullptr);
        for (const auto& [key, value] : roles.getDynamicObject()->getProperties())
            expect (! wwd::colourName (key.toString()).contains ("."), key.toString() + " has no plain name");
    }
};

const SourceRulesTest sourceRulesTest;
const ThemeTextTest themeTextTest;
} // namespace
