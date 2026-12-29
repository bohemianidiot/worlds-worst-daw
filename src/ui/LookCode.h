#pragma once

#include "LookRow.h"

namespace wwd
{
/** The code side of a look (docs/systems/graphics.md "The code"): your changes, or the theme itself, as text. Live both
    ways: what you type is worn a moment later, and a control that writes a line lights it here. What it offers while you
    type, and what a word means under the mouse, come from the register. */
class LookCode final : public juce::Component,
                       private juce::CodeDocument::Listener,
                       private juce::Timer
{
public:
    explicit LookCode (ThemeManager&);
    ~LookCode() override;

    using Source = ThemeManager::Source;
    void show (Source);
    /** The look changed: the text follows, unless it's being typed. */
    void refresh();
    /** A key, as if it had the keys. */
    void press (const juce::KeyPress&);

    /** Its header dragged, to dock it on another side, and let go; its x. */
    std::function<void (const juce::MouseEvent&)> onDrag;
    std::function<void()> onDrop, onClose;

    void resized() override;
    void paint (juce::Graphics&) override;
    void lookAndFeelChanged() override;
    void mouseDrag (const juce::MouseEvent& e) override { onDrag (e); }
    void mouseUp (const juce::MouseEvent&) override { onDrop(); }

private:
    class Editor;
    class Offers;
    class Problems;
    ThemeManager& themes;
    std::unique_ptr<lookParts::Segments> tabs;
    juce::String tabsFor;                  // the theme they name
    juce::TextButton close { "x" };
    juce::CodeDocument document;
    std::unique_ptr<juce::CodeTokeniser> words;
    std::unique_ptr<Editor> editor;
    std::unique_ptr<Offers> offers;
    std::unique_ptr<Problems> problems;
    juce::Rectangle<int> grip;
    Source source = Source::changes;
    bool putting = false;                  // the text is changing, but not by the keys
    int litLine = -1;                      // the one a control just wrote

    void typed();                          // the manager wears it, a moment after the last key
    void codeDocumentTextInserted (const juce::String&, int) override { typed(); }
    void codeDocumentTextDeleted (int, int) override { typed(); }
    void put (const juce::String& text, bool light);
    void offer (bool asked);
    void timerCallback() override;         // the lit line goes out

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LookCode)
};
} // namespace wwd
