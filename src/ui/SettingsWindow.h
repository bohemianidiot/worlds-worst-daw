#pragma once

#include "engine/Browser.h"
#include "engine/PluginScanner.h"
#include "theme/ThemeManager.h"
#include "theme/ThemedWindow.h"

namespace wwd
{
/** Settings: Audio (JUCE's stock device selector, including the driver's Control Panel button, plus the latency
    readout), Preferences, Appearance, Plugins and Browser (the sample places), stacked in a scrolling view. Closing it only hides it; changes apply
    immediately. */
class SettingsWindow final : public ThemedWindow
{
public:
    SettingsWindow (juce::AudioDeviceManager&, AppPropertyStorage&, ThemeManager&, PluginScanner&, Places&);

    void closeButtonPressed() override { setVisible (false); }
    void visibilityChanged() override;   // re-reads the themes folder each time the window opens

private:
    class View;
    View* view;   // the window's content, owned by the window

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SettingsWindow)
};
} // namespace wwd
