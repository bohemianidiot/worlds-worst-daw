#pragma once

#include "StyleMenu.h"
#include "theme/ThemeManager.h"

namespace wwd
{
class LookRow;

/** The Look panel's third depth (graphics.md "The Look panel"): the window-wide settings and the list of parts; one part's
    settings, for it or for the wider kinds it follows; or what a search finds. Every control is a row of the register. */
class LookEverything final : public juce::Component
{
public:
    explicit LookEverything (ThemeManager&);
    ~LookEverything() override;

    std::function<void()> onPick;     // Pick a part was pressed
    std::function<void()> onChange;   // it shows something else, from its top

    void showPart (const StyleTarget&);
    void find (const juce::String& words);
    bool isSearching() const { return words.isNotEmpty(); }
    void setPicking (bool);
    /** Follows the look: the values, not what's listed. */
    void refresh();
    /** Lays it out `width` wide, and sets its height. */
    void layout (int width);

    void paint (juce::Graphics&) override;

private:
    /** One stretch of the page: a heading, a note, a row, or buttons that wrap. */
    struct Block
    {
        juce::String heading, note;
        LookRow* row = nullptr;
        std::vector<juce::Button*> buttons;
        juce::Rectangle<int> area;
    };

    ThemeManager& themes;
    juce::String words;                    // what's searched for
    const look::Thing* first = nullptr;    // the part picked; what's shown is it or a kind it follows
    const look::Thing* shown = nullptr;
    juce::String panel;                    // where it was picked, or ""
    bool only = false, finer = false;
    juce::TextButton pick { "Pick a part" };
    std::vector<std::unique_ptr<juce::Component>> made;
    std::vector<Block> blocks;

    void choose (const look::Thing*);
    void build();
    void buildList();
    void buildPart();
    void buildFound();
    void addHeading (const juce::String& text) { blocks.push_back ({ text, {}, nullptr, {}, {} }); }
    void addNote (const juce::String& text) { blocks.push_back ({ {}, text, nullptr, {}, {} }); }
    void addRow (const look::Row&, const juce::String& inPanel = {});
    void addParts (const std::vector<const look::Thing*>&);
    juce::Button& addButton (std::unique_ptr<juce::Button>, std::function<void()> onClick);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LookEverything)
};
} // namespace wwd
