#pragma once

#include "theme/ThemeLookAndFeel.h"
#include "theme/ThemeText.h"

namespace wwd
{
/** What a panel shows with nothing in it (docs/systems/beat.md "Nothing to show"): a line of text over a button that starts
    something, in the panel's middle. Clicks beside the button go to the panel. */
class EmptyState final : public juce::Component
{
public:
    EmptyState()
    {
        setInterceptsMouseClicks (false, true);
        button.setWantsKeyboardFocus (false);
        addAndMakeVisible (button);
    }

    juce::TextButton button;

    void set (const juce::String& line, const juce::String& does)
    {
        if (line == text && does == button.getButtonText())
            return;
        text = line;
        button.setButtonText (does);
        resized();
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        g.setColour (t.roles.textMuted);
        ThemeText::draw (g, t, TextStyle::body, text, getLocalBounds().withBottom (button.getY() - t.space.s).withTop (button.getY() - t.space.s - t.size.row).toFloat(),
                         juce::Justification::centred);
    }

    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto width = std::max (t.size.button, ThemeText::fitWidth (t, TextStyle::body, button.getButtonText()) + 2 * t.space.l);
        auto both = getLocalBounds().withSizeKeepingCentre (std::min (width, getWidth()), 2 * t.size.row + t.space.s);
        button.setBounds (both.removeFromBottom (t.size.row));
    }

    void lookAndFeelChanged() override { resized(); }

private:
    juce::String text;
};
} // namespace wwd
