#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace wwd::pack
{
/** What a pack says about itself (`pack.txt`), each a short line of plain text. */
struct About
{
    juce::String name, by, version, licence, line;
    /** "by Ann, version 2, CC0": what it says of these. */
    juce::String credit() const;
};

struct Part
{
    juce::String name;   // a file name, safe on every system, never a path
    juce::MemoryBlock data;
};

/** Themes with their fonts and corner marks (graphics.md "Packs"): one file to pass on, or a folder once installed. It
    comes from a stranger, so what's in here has been checked: nothing in it can run or name a place on this computer. */
struct Pack
{
    About about;
    std::vector<Part> looks, fonts, marks, licences;
    juce::StringArray leftOut;   // files that aren't part of a theme
    juce::StringArray broken;    // a font or a mark that can't be read
};

constexpr const char* extension = "lookpack";   // DRAFT name
constexpr const char* filePattern = "*.lookpack;*.zip;*.look";
bool isPack (const juce::File&);   // by its ending: a pack, or a theme by itself

bool isLicence (const juce::String& fileName);

/** Reads a pack, or a `.look` file as a pack of one. "" or why it can't be used; `out` is then empty. Writes nothing. */
juce::String open (const juce::File&, Pack& out);

/** As one file, and as a folder. False: it couldn't be written. */
bool writeFile (const Pack&, const juce::File&);
bool writeFolder (const Pack&, const juce::File&);
About readAbout (const juce::File& folder);

/** An SVG's shapes and nothing else in it (no pictures, links, scripts or style sheets); nullptr if it has none to read. */
std::unique_ptr<juce::Drawable> shapesOf (const juce::String& svg);
/** The same as text, for sharing: no comments, names or paths a drawing program wrote into it. "" if it can't be read. */
juce::String cleanMark (const juce::String& svg);

/** Whether the font's own file says it may not be passed on. */
bool isRestricted (const juce::MemoryBlock& font);
} // namespace wwd::pack
