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

/** Looks a family up by name: the bundled fonts and font files you loaded first, then installed Windows fonts. */
std::optional<FontFamily> find (const juce::String& name);

/** Registers a font file (.ttf, .otf, .woff, .woff2) and returns its family name; empty if it can't be read. */
juce::String registerFile (const juce::File&);

/** The stock font list (resources/themes/fonts.json, DRAFT) that's usable here, then the font files you loaded. */
juce::StringArray stockNames();
/** Lets go of every registered font. Called at shutdown, so JUCE's leak check (which runs before statics are destroyed
    on macOS) finds none held. */
void clear();
} // namespace fonts
} // namespace wwd
