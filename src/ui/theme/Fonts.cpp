#include "Fonts.h"
#include "BinaryData.h"

namespace wwd
{
juce::Font makeFont (const FontFamily& family, float pointHeight, bool strong)
{
    return juce::Font (juce::FontOptions (strong ? family.strong : family.regular)).withPointHeight (pointHeight);
}

namespace fonts
{
namespace
{
struct Bundled
{
    const char* name;
    const char* regularFile;
    const char* strongFile;
};

// The files under resources/fonts, each family beside its licence (graphics.md "Fonts"). Which ones is DRAFT.
const Bundled bundled[] = {
    { "Atkinson Hyperlegible", "AtkinsonHyperlegibleRegular_ttf", "AtkinsonHyperlegibleBold_ttf" },
    { "Barlow",                "BarlowRegular_ttf",               "BarlowMedium_ttf" },
    { "Chakra Petch",          "ChakraPetchRegular_ttf",          "ChakraPetchMedium_ttf" },
    { "IBM Plex Mono",         "IBMPlexMonoRegular_ttf",          "IBMPlexMonoMedium_ttf" },
    { "IBM Plex Sans",         "IBMPlexSansRegular_ttf",          "IBMPlexSansMedium_ttf" },
    { "Inter",                 "InterRegular_ttf",                "InterMedium_ttf" },
    { "JetBrains Mono",        "JetBrainsMonoRegular_ttf",        "JetBrainsMonoMedium_ttf" },
    { "Space Grotesk",         "SpaceGroteskRegular_ttf",         "SpaceGroteskMedium_ttf" },
    { "Varela Round",          "VarelaRoundRegular_ttf",          "VarelaRoundRegular_ttf" },   // one weight
    { "VT323",                 "VT323Regular_ttf",                "VT323Regular_ttf" },
    { "Zilla Slab",            "ZillaSlabRegular_ttf",            "ZillaSlabMedium_ttf" },
};

std::vector<FontFamily>& registered()
{
    static std::vector<FontFamily> families;
    return families;
}

juce::StringArray& loadedFiles()
{
    static juce::StringArray names;
    return names;
}

juce::Typeface::Ptr load (const char* resourceName)
{
    int size = 0;
    const auto* data = BinaryData::getNamedResource (resourceName, size);
    jassert (data != nullptr);
    return juce::Typeface::createSystemTypefaceFor (data, (size_t) size);
}
} // namespace

const juce::StringArray& installedNames()
{
    static const auto names = juce::Font::findAllTypefaceNames();
    return names;
}

std::optional<FontFamily> find (const juce::String& name)
{
    for (const auto& family : registered())
        if (family.name == name)
            return family;

    for (const auto& b : bundled)   // read the first time it's asked for
        if (name == b.name)
            return registered().emplace_back (FontFamily { b.name, load (b.regularFile), load (b.strongFile) });

    if (! installedNames().contains (name))
        return std::nullopt;

    const auto typeface = [&] (int style) { return juce::Font (juce::FontOptions (name, 12.0f, style)).getTypefacePtr(); };
    return FontFamily { name, typeface (juce::Font::plain), typeface (juce::Font::bold) };
}

void clear()
{
    registered().clear();
    loadedFiles().clear();
}

juce::String registerFile (const juce::File& file)
{
    juce::MemoryBlock data;
    if (! file.loadFileAsData (data) || data.isEmpty())
        return {};
    const auto typeface = juce::Typeface::createSystemTypefaceFor (data.getData(), data.getSize());
    if (typeface == nullptr || typeface->getName().isEmpty())
        return {};
    const auto name = typeface->getName();
    if (std::any_of (std::begin (bundled), std::end (bundled), [&] (const auto& b) { return name == b.name; }))
        return name;   // the app's own has both weights
    if (! std::any_of (registered().begin(), registered().end(), [&] (const auto& f) { return f.name == name; }))
        registered().push_back ({ name, typeface, typeface });
    loadedFiles().addIfNotAlreadyThere (name);
    return name;
}

Choices choices()
{
    Choices c;
    for (const auto& b : bundled)
        c.bundled.add (b.name);
    c.loaded = loadedFiles();
    for (const auto& name : installedNames())
        if (! name.startsWithChar ('@') && ! c.bundled.contains (name) && ! c.loaded.contains (name))   // @: turned for vertical text
            c.installed.add (name);
    return c;
}

} // namespace fonts
} // namespace wwd
