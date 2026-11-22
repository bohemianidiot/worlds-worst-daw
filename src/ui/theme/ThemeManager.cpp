#include "ThemeManager.h"
#include "BinaryData.h"

namespace wwd
{
ThemeManager::ThemeManager()
{
    lookAndFeel.apply (graphite().theme);
    juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
}

ThemeManager::~ThemeManager()
{
    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
}

ResolvedTheme ThemeManager::graphite()
{
    fonts::registerBundled();
    const auto json = juce::JSON::parse (juce::String::fromUTF8 (BinaryData::graphite_json, BinaryData::graphite_jsonSize));
    return resolveTheme (json, {});
}
} // namespace wwd
