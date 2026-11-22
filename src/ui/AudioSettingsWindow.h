#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

namespace wwd
{
/** Audio Settings: JUCE's stock device selector (including the driver's Control Panel button)
    plus the latency readout. Closing it only hides it; changes apply immediately. */
class AudioSettingsWindow final : public juce::DocumentWindow
{
public:
    explicit AudioSettingsWindow (juce::AudioDeviceManager&);

    void closeButtonPressed() override { setVisible (false); }

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioSettingsWindow)
};
} // namespace wwd
