#pragma once

#include "theme/ThemeLookAndFeel.h"
#include "theme/ThemeText.h"

namespace wwd
{
/** A search box: says what it finds while it's empty, and Esc empties it before Esc means anything else. */
class SearchField final : public juce::TextEditor
{
public:
    explicit SearchField (const juce::String& says) : words (says) { setTitle (says); }

    bool keyPressed (const juce::KeyPress& key) override
    {
        if (key != juce::KeyPress::escapeKey)
            return TextEditor::keyPressed (key);
        if (isEmpty())
            return false;   // on to the panel, which closes
        setText ({});   // clear() tells nobody
        return true;
    }

    void paintOverChildren (juce::Graphics& g) override
    {
        TextEditor::paintOverChildren (g);
        if (! isEmpty())
            return;
        const auto& t = ThemeLookAndFeel::theme (*this);
        g.setColour (t.roles.textMuted);
        ThemeText::draw (g, t, TextStyle::body, words, getLocalBounds().reduced (t.space.m, 0).toFloat(), juce::Justification::centredLeft);
    }

private:
    const juce::String words;
};
} // namespace wwd
