#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <optional>

namespace wwd
{
/** A font family in its two weights: regular, and strong (headings and the Play label). */
struct FontFamily
{
    juce::String name;
    juce::Typeface::Ptr regular, strong;
};

/** A font from a family at a point height, so sizes match design-tool sizes. */
juce::Font makeFont (const FontFamily&, float pointHeight, bool strong = false);

namespace fonts
{
/** Registers the bundled fonts from the embedded binary data. Call once, before the first window. */
void registerBundled();

/** The bundled family names, in the order the Font setting lists them. */
juce::StringArray bundledNames();

/** Looks a family up by name: the bundled fonts first, then installed Windows fonts. */
std::optional<FontFamily> find (const juce::String& name);
} // namespace fonts
} // namespace wwd
