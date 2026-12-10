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

// The files under resources/fonts (see docs/systems/theme.md, "Fonts").
const Bundled bundled[] = {
    { "Inter",                 "InterRegular_ttf",                "InterMedium_ttf" },
    { "JetBrains Mono",        "JetBrainsMonoRegular_ttf",        "JetBrainsMonoMedium_ttf" },
    { "Atkinson Hyperlegible", "AtkinsonHyperlegibleRegular_ttf", "AtkinsonHyperlegibleBold_ttf" },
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

void registerBundled()
{
    if (! registered().empty())
        return;

    for (const auto& b : bundled)
        registered().push_back ({ b.name, load (b.regularFile), load (b.strongFile) });
}

std::optional<FontFamily> find (const juce::String& name)
{
    for (const auto& family : registered())
        if (family.name == name)
            return family;

    static const auto installed = juce::Font::findAllTypefaceNames();
    if (! installed.contains (name))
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
    if (! std::any_of (registered().begin(), registered().end(), [&] (const auto& f) { return f.name == name; }))
        registered().push_back ({ name, typeface, typeface });
    loadedFiles().addIfNotAlreadyThere (name);
    return name;
}

juce::StringArray stockNames()
{
    int size = 0;
    const auto* data = BinaryData::getNamedResource ("fonts_json", size);
    juce::StringArray names;
    if (data != nullptr)
        if (const auto* list = juce::JSON::parse (juce::String::fromUTF8 (data, size))["fonts"].getArray())
            for (const auto& f : *list)
                if (find (f["name"].toString()).has_value())
                    names.add (f["name"].toString());
    for (const auto& name : loadedFiles())
        names.addIfNotAlreadyThere (name);
    return names;
}

} // namespace fonts
} // namespace wwd
