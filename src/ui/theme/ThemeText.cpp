#include "ThemeText.h"

namespace wwd::ThemeText
{
juce::String spelled (const Theme& t, TextStyle style, const juce::String& text)
{
    if (style == TextStyle::readout || style == TextStyle::code)
        return text;
    return t.type.uppercase ? text.toUpperCase() : t.type.lowercase ? text.toLowerCase() : text;
}

void draw (juce::Graphics& g, const Theme& t, TextStyle style, const juce::String& text, juce::Rectangle<float> area,
           juce::Justification justification, int maxLines)
{
    g.setFont (t.font (style));
    if (maxLines <= 1)
        g.drawText (spelled (t, style, text), area, justification, true);
    else
        g.drawFittedText (spelled (t, style, text), area.toNearestInt(), justification, maxLines, 1.0f);
}

void draw (juce::Graphics& g, const Theme& t, const juce::Font& font, const juce::String& text, juce::Rectangle<float> area,
           juce::Justification justification)
{
    g.setFont (font);
    g.drawText (spelled (t, TextStyle::body, text), area, justification, true);
}

juce::TextLayout wrapped (const Theme& t, TextStyle style, const juce::String& text, float width, juce::Colour colour)
{
    juce::AttributedString string;
    string.append (spelled (t, style, text), t.font (style), colour);
    juce::TextLayout layout;
    layout.createLayout (string, width);
    return layout;
}

float width (const Theme& t, TextStyle style, const juce::String& text)
{
    return juce::GlyphArrangement::getStringWidth (t.font (style), spelled (t, style, text));
}
int fitWidth (const Theme& t, TextStyle style, const juce::String& text)
{
    return juce::roundToInt (width (t, style, text)) + 2 * t.space.m;
}
} // namespace wwd::ThemeText
