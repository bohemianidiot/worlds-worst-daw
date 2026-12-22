#include "engine/Guide.h"
#include "ui/Actions.h"
#include <BinaryData.h>
#include <juce_core/juce_core.h>
#include <regex>

namespace
{
class GuideTest final : public juce::UnitTest
{
public:
    GuideTest() : UnitTest ("Guide: parsing, names and shortcuts, every panel covered", "WorldsWorstDAW") {}

    void runTest() override
    {
        const auto action = [] (const juce::String& id) -> std::optional<wwd::GuideAction>
        {
            if (const auto* a = wwd::findAction (id))
                return wwd::GuideAction { a->name, a->keys.isEmpty() ? juce::String() : juce::String ("K") };
            return std::nullopt;
        };

        beginTest ("groups, sections, their panels and lines");
        const auto parsed = wwd::parseGuide ("# Group\r\n\r\n## One {notes beat}\r\nFirst\r\n- second\r\n## Two\r\n");
        expectEquals ((int) parsed.size(), 2);
        expectEquals (parsed[0].group, juce::String ("Group"));
        expectEquals (parsed[0].title, juce::String ("One"));
        expectEquals (parsed[0].panels.joinIntoString (","), juce::String ("notes,beat"));
        expectEquals (parsed[0].lines.joinIntoString ("|"), juce::String ("First|- second"));

        beginTest ("tokens become names, shortcuts and this OS's keys");
        expectEquals (wwd::expandGuideText ("Press {edit.undo}.", action, false), juce::String ("Press Undo (K)."));
        expectEquals (wwd::expandGuideText ("{file.export} {ctrl} {alt}", action, true), juce::String ("Export (K) Command Option"));
        expectEquals (wwd::expandGuideText ("{no.such}", action, false), juce::String ("{no.such}"));

        const auto guide = wwd::parseGuide (juce::String::fromUTF8 (BinaryData::guide_md, BinaryData::guide_mdSize));

        beginTest ("every token in the guide names something");
        for (const auto& section : guide)
            for (const auto& line : section.lines)
                expect (! wwd::expandGuideText (line, action, false).containsChar ('{'), section.title + ": " + line);

        beginTest ("every panel the app registers has a section (docs/systems/help.md)");
        juce::StringArray described;
        for (const auto& section : guide)
            described.addArray (section.panels);
        const auto main = juce::File (juce::String (WWD_SOURCE_DIR) + "/Main.cpp").loadFileAsString().toStdString();
        const std::regex registered (R"re(setPanel \("([a-z]+)")re");
        int found = 0;
        for (std::sregex_iterator it (main.begin(), main.end(), registered), end; it != end; ++it, ++found)
        {
            const juce::String id ((*it)[1].str());
            expect (id == "guide" || described.contains (id), "no guide section for the " + id + " panel");
        }
        expectGreaterThan (found, 5);
    }
};

const GuideTest guideTest;
} // namespace
