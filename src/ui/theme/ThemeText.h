#pragma once

#include "Theme.h"

namespace wwd
{
/** All text the app draws goes through here (theme-adoption.md "Text through one door"): the style's font slot and size,
    the theme's tracking (in the font) and case. Numbers (`readout`) never take the case. A source-rule test keeps raw
    text drawing out of every other file but the LookAndFeel's widgets, which use spelled(). */
namespace ThemeText
{
    /** `text` as the theme spells it in this style. */
    juce::String spelled (const Theme&, TextStyle, const juce::String& text);

    /** Draws in the current colour. One line ends in an ellipsis if it doesn't fit; more lines wrap, never squeezed. */
    void draw (juce::Graphics&, const Theme&, TextStyle, const juce::String& text, juce::Rectangle<float> area,
               juce::Justification, int maxLines = 1);

    /** Text wrapped to `width`, to measure (its height) and then draw: a page of prose, where draw() needs the line
        count up front. */
    juce::TextLayout wrapped (const Theme&, TextStyle, const juce::String& text, float width, juce::Colour);

    /** draw() in a font of its own, as a font list previews it: the theme's case, but the font's own tracking. */
    void draw (juce::Graphics&, const Theme&, const juce::Font&, const juce::String& text, juce::Rectangle<float> area,
               juce::Justification);

    /** The width the text takes in one line, as draw() spells it. */
    float width (const Theme&, TextStyle, const juce::String& text);

    /** The width of a control sized to its text: width() plus space.m each side. */
    int fitWidth (const Theme&, TextStyle, const juce::String& text);
}
} // namespace wwd
