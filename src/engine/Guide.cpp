#include "Guide.h"

namespace wwd
{
std::vector<GuideSection> parseGuide (const juce::String& markdown)
{
    std::vector<GuideSection> sections;
    juce::String group;
    for (const auto& raw : juce::StringArray::fromLines (markdown))
    {
        const auto line = raw.trim();
        if (line.startsWith ("## "))
        {
            GuideSection s;
            s.group = group;
            s.title = line.substring (3).upToFirstOccurrenceOf ("{", false, false).trim();
            s.panels.addTokens (line.fromFirstOccurrenceOf ("{", false, false).upToFirstOccurrenceOf ("}", false, false), " ", {});
            sections.push_back (std::move (s));
        }
        else if (line.startsWith ("# "))
            group = line.substring (2).trim();
        else if (line.isNotEmpty() && ! sections.empty())
            sections.back().lines.add (line);
    }
    return sections;
}

juce::String expandGuideText (const juce::String& line, const std::function<std::optional<GuideAction> (const juce::String&)>& action,
                              bool mac)
{
    juce::String out;
    auto rest = line;
    while (rest.containsChar ('{'))
    {
        out << rest.upToFirstOccurrenceOf ("{", false, false);
        const auto token = rest.fromFirstOccurrenceOf ("{", false, false).upToFirstOccurrenceOf ("}", false, false);
        rest = rest.fromFirstOccurrenceOf ("}", false, false);
        if (token == "ctrl")
            out << (mac ? "Command" : "Ctrl");
        else if (token == "alt")
            out << (mac ? "Option" : "Alt");
        else if (const auto a = action (token))
            out << a->name.trimCharactersAtEnd (".") << (a->key.isEmpty() ? juce::String() : " (" + a->key + ")");
        else
            out << "{" << token << "}";
    }
    return out + rest;
}
} // namespace wwd
