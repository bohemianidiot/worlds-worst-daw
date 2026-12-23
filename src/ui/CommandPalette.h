#pragma once

#include "Actions.h"

namespace wwd
{
/** The command palette (docs/systems/actions.md "Command palette"): a search field over a list of actions, drawn as
    a drop-down menu is (menus are plain: theme-engine.md). Typing filters; Up/Down move; Enter or a click runs the
    highlighted action on the scope that had focus when it opened; Esc, a click anywhere else, or the field losing focus
    closes it. The owner adds it as a child and shows it with `open`. */
class CommandPalette final : public juce::Component,
                             private juce::KeyListener
{
public:
    explicit CommandPalette (Actions&);
    ~CommandPalette() override { close(); }

    /** Shows it at the top centre of `area` (the owner's coordinates), the field focused, for actions run from `target`. */
    void open (juce::Rectangle<int> area, ActionScope* target);
    void close();
    /** Greying and ticks again (an action ran meanwhile). */
    void refresh();

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    Actions& actions;
    ActionScope* target = nullptr;
    juce::TextEditor search;
    struct Row { const ActionInfo* action = nullptr; juce::String heading; };   // a heading has no action
    std::vector<Row> results;   // while searching: those that can run first, then the greyed ones; else by category
    int highlighted = 0, first = 0, shown = 0;   // the highlighted result, the first row in view, how many fit

    int rowHeight();
    juce::Rectangle<int> rowArea (int row);
    bool underCategory (int row) const;   // its category is written above it, so its label needn't say it
    void move (int by);
    void runHighlighted();
    bool keyPressed (const juce::KeyPress&, juce::Component*) override;

    /** While it shows: a press anywhere outside it closes it (one that takes no keyboard focus too). */
    struct OutsideClick final : juce::MouseListener
    {
        explicit OutsideClick (CommandPalette& p) : palette (p) {}
        void mouseDown (const juce::MouseEvent&) override;
        CommandPalette& palette;
    } outsideClick { *this };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CommandPalette)
};
} // namespace wwd
