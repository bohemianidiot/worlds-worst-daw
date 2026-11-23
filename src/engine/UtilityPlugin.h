#pragma once

#include "AudioEngine.h"

namespace wwd
{
/** The first stock device: Gain, Pan, Width and per-side polarity invert (see docs/systems/devices.md).
    Every parameter is smoothed, so moving it doesn't click. */
class UtilityPlugin final : public te::Plugin
{
public:
    explicit UtilityPlugin (te::PluginCreationInfo);
    ~UtilityPlugin() override;

    static const char* xmlTypeName;
    static const char* getPluginName() { return "Utility"; }

    juce::String getName() const override              { return getPluginName(); }
    juce::String getPluginType() override              { return xmlTypeName; }
    juce::String getSelectableDescription() override   { return getPluginName(); }
    int getNumOutputChannelsGivenInputs (int) override { return 2; }

    void initialise (const te::PluginInitialisationInfo&) override;
    void deinitialise() override {}
    void applyToBuffer (const te::PluginRenderContext&) override;

    te::AutomatableParameter::Ptr gain, pan, width, invertL, invertR;   // dB, -100..100, %, off/on, off/on

private:
    juce::CachedValue<float> gainValue, panValue, widthValue, invertLValue, invertRValue;
    juce::SmoothedValue<float> leftGain, rightGain, widthAmount;

    void setTargets();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UtilityPlugin)
};
} // namespace wwd
