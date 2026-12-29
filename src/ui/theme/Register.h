#pragma once

#include "Theme.h"
#include <numeric>

namespace wwd::look
{
/** What a setting's value is. `corner`: px, `round` or nest(). `line`: a colour, `auto`, `dark` or `light`. */
enum class Type { colour, line, fill, number, percent, corner, choice, yesNo, font, colours, lights, marks, text };

/** Where the Look panel shows a setting (graphics.md "The Look panel"): on Adjust, among a thing's main settings or the
    window's, behind the finer button, or by search and in code only. */
enum class Tier { page, main, fine, rare };

struct Setting
{
    const char* key;     // after the thing's own: "corners"
    const char* label;
    Type type;
    double min = 0, max = 0;
    const char* choices = nullptr;   // "a|b|c"
    const char* words = "";          // others to find it by
    Tier tier = Tier::fine;
    const char* path = nullptr;      // where it lands: a path in a resolved theme, or in the thing's element ("./fill")
    int cost = 0;                    // drawing cost, 0 to 3, when it's on
    const char* more = nullptr;      // what it opens on Adjust: "Titles=text.titles|Lists=text.lists"
};

/** Something a theme can style. A thing follows its parent until it's told otherwise. */
struct Thing
{
    const char* key;
    const char* label;
    const char* parent;              // or nullptr
    bool surface;                    // has every surface setting
    std::vector<Setting> own;        // its other settings
    std::vector<const char*> elements;   // what components call it (Elements.h)
    const char* words = "";
    bool code = false;               // for the code and search only: not in the list of parts
};

struct Row   // one setting of one thing: a line in the language
{
    juce::String key;
    const Thing* thing;              // nullptr: the whole window
    const Setting* setting;
};

const std::vector<Setting>& windowSettings();
const std::vector<Setting>& surfaceSettings();
const std::vector<Thing>& things();
const std::vector<Row>& rows();
const Row* findRow (const juce::String& key);
const Thing* findThing (const juce::String& key);

/** The panels `in` takes: "tracks" for the arrangement's zone, and so on. */
struct PanelName { const char* key; Zone zone; };
const std::vector<PanelName>& panels();
const char* panelKey (Zone);         // "" for the window's own bars

/** The setting nearest a mistyped word, or "". */
juce::String nearest (const juce::String& word, const juce::StringArray& words);
} // namespace wwd::look
