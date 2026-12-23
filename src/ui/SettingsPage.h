#pragma once

#include "engine/Browser.h"
#include "engine/PluginScanner.h"
#include "theme/ThemeManager.h"
#include "AppearancePage.h"
#include "KeysPage.h"
#include "StyleMenu.h"

namespace wwd
{
/** Settings, three pages (docking.md "Closing and reopening": a panel that opens floating). General: Audio (JUCE's
    stock device selector, including the driver's Control Panel button, plus the latency readout), Preferences,
    Plugins and Browser (the sample places), stacked in a scrolling view. Appearance: the theme engine's page.
    Keys and MIDI: every action's keys and buttons. Changes apply immediately. */
class SettingsPage final : public juce::Component
{
public:
    SettingsPage (juce::AudioDeviceManager&, AppPropertyStorage&, ThemeManager&, PluginScanner&, Places&, Shortcuts&, MidiMap&);
    ~SettingsPage() override;

    void showAppearance();
    void showKeys();
    /** Opens Appearance › Style at a tier (the right-click menu's Style items). */
    void showStyle (const StyleTarget&);

    void resized() override;

private:
    class Content;
    juce::TextButton generalTab { "General" }, appearanceTab { "Appearance" }, keysTab { "Keys and MIDI" };
    juce::Viewport general;
    std::unique_ptr<Content> content;
    AppearancePage appearance;
    KeysPage keys;

    void showPage (int);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SettingsPage)
};
} // namespace wwd
