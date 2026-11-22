#pragma once

#include "engine/AudioEngine.h"
#include "theme/ThemedWindow.h"

namespace wwd
{
/** Audio Settings: JUCE's stock device selector (including the driver's Control Panel button)
    plus the latency readout and Preferences. Closing it only hides it; changes apply immediately. */
class AudioSettingsWindow final : public ThemedWindow
{
public:
    AudioSettingsWindow (juce::AudioDeviceManager&, AppPropertyStorage&);

    void closeButtonPressed() override { setVisible (false); }

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioSettingsWindow)
};
} // namespace wwd
