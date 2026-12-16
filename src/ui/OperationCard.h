#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace wwd
{
/** An operation's popup (midi-tools.md "Operation popups", Live's Transformations feel): a small card under the mouse,
    drawn as a drop-down menu is (the `menu` element, through the look-and-feel's popover), with one to three sliders.
    Each move calls `onChange` with every slider's value, so the caller previews the result. Enter or a click outside
    keeps it (`onClose (true)`); Esc puts it back (`onClose (false)`). */
class OperationCard final : public juce::Component
{
public:
    struct Amount
    {
        juce::String name;
        double min = 0.0, max = 1.0, step = 1.0, value = 0.0;
        std::function<juce::String (double)> text;   // what the value reads
    };

    /** Shows the card pointing at `screenArea` (usually a few pixels round the mouse). */
    static void show (const juce::String& title, std::vector<Amount>, std::function<void (const std::vector<double>&)> onChange,
                      std::function<void (bool keep)> onClose, juce::Rectangle<int> screenArea);

    ~OperationCard() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    OperationCard (const juce::String& title, std::vector<Amount>, std::function<void (const std::vector<double>&)>, std::function<void (bool)>);

    juce::String title;
    std::vector<Amount> amounts;
    juce::OwnedArray<juce::Slider> sliders;
    std::function<void (const std::vector<double>&)> onChange;
    std::function<void (bool)> onClose;
    bool closed = false;

    std::vector<double> values() const;
    void close (bool keep);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OperationCard)
};
} // namespace wwd
