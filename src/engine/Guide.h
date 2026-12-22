#pragma once

#include <juce_core/juce_core.h>
#include <functional>
#include <optional>

namespace wwd
{
/** One foldable section of the in-app guide (docs/systems/help.md). */
struct GuideSection
{
    juce::String group, title;
    juce::StringArray panels;   // the panels it describes, by id
    juce::StringArray lines;    // one paragraph, bullet or numbered step each, tokens unexpanded
};

/** Reads resources/help/guide.md: "# group", "## title {panel}", then one paragraph per line. */
std::vector<GuideSection> parseGuide (const juce::String& markdown);

/** An action as the guide writes it. */
struct GuideAction
{
    juce::String name, key;   // key: empty when it has no shortcut
};

/** Puts current names and shortcuts in place of {action.id}, and {ctrl} / {alt} as this OS calls them. A token that
    names nothing stays as written (and fails the guide's test). */
juce::String expandGuideText (const juce::String& line, const std::function<std::optional<GuideAction> (const juce::String&)>& action,
                              bool mac);
} // namespace wwd
