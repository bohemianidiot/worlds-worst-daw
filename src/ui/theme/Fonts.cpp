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

juce::StringArray bundledNames()
{
    juce::StringArray names;
    for (const auto& b : bundled)
        names.add (b.name);
    return names;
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
} // namespace fonts
} // namespace wwd
