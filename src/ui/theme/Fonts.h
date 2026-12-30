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
/** Looks a family up by name: the fonts that come with the app and font files you loaded first, then this computer's. */
std::optional<FontFamily> find (const juce::String& name);

/** The families this computer has. */
const juce::StringArray& installedNames();

/** Registers a font file (.ttf, .otf, .woff, .woff2) and returns its family name; empty if it can't be read. */
juce::String registerFile (const juce::File&);
/** The family in a font file's bytes, registering nothing; empty if it can't be read. */
juce::String nameIn (const juce::MemoryBlock&);
/** The files registered for a family; none for the app's own and this computer's. */
std::vector<juce::File> filesOf (const juce::String& name);
/** Lets go of the fonts whose files are in `folder`. */
void forgetFilesIn (const juce::File& folder);

/** Every font there is to choose: the ones that come with the app, the files you loaded, and this computer's others. */
struct Choices { juce::StringArray bundled, loaded, installed; };
Choices choices();

/** Lets go of every registered font. Called at shutdown, so JUCE's leak check (which runs before statics are destroyed
    on macOS) finds none held. */
void clear();
} // namespace fonts
} // namespace wwd
