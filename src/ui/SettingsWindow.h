#pragma once

#include "engine/Browser.h"
#include "engine/PluginScanner.h"
#include "theme/ThemeManager.h"
#include "theme/ThemedWindow.h"
#include "StyleMenu.h"

namespace wwd
{
/** Settings, two pages. General: Audio (JUCE's stock device selector, including the driver's Control Panel button,
    plus the latency readout), Preferences, Plugins and Browser (the sample places), stacked in a scrolling view.
    Appearance: the theme engine's page. Closing it only hides it; changes apply immediately. */
class SettingsWindow final : public ThemedWindow
{
public:
    SettingsWindow (juce::AudioDeviceManager&, AppPropertyStorage&, ThemeManager&, PluginScanner&, Places&);

    void closeButtonPressed() override { setVisible (false); }
    void visibilityChanged() override;   // re-reads the themes folder each time the window opens
    void showAppearance();
    /** Opens Appearance › Style at a tier (the right-click menu's Style items). */
    void showStyle (const StyleTarget&);

private:
    class View;
    ThemeManager& themes;
    View* view;   // the window's content, owned by the window

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SettingsWindow)
};
} // namespace wwd
