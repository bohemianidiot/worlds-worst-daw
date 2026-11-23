#pragma once

#include "engine/Devices.h"
#include "theme/ThemedWindow.h"

namespace wwd
{
/** Tracktion's hooks into the app's UI: plugin windows (Tracktion keeps one per plugin and closes it when the
    plugin or the song goes). */
class AppUIBehaviour final : public te::UIBehaviour
{
public:
    std::unique_ptr<juce::Component> createPluginWindow (te::PluginWindowState&) override;
};

/** A hosted plugin's own editor in a window. Touching a control in it pins that parameter to the device card. */
class PluginWindow final : public ThemedWindow,
                           private te::AutomatableParameter::Listener
{
public:
    explicit PluginWindow (te::ExternalPlugin&);
    ~PluginWindow() override;

    void closeButtonPressed() override;
    void moved() override;
    float getDesktopScaleFactor() const override { return 1.0f; }   // the plugin scales itself

private:
    te::ExternalPlugin& plugin;
    std::unique_ptr<juce::AudioProcessorEditor> editor;
    juce::ReferenceCountedArray<te::AutomatableParameter> watched;

    void parameterChangeGestureBegin (te::AutomatableParameter&) override;
    void curveHasChanged (te::AutomatableParameter&) override {}

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginWindow)
};
} // namespace wwd
