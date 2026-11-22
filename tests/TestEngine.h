#pragma once

#include "engine/AudioEngine.h"

namespace wwd::test
{
namespace te = tracktion;

/** An Engine with no system audio devices. Audio is pulled through Tracktion's hosted device instead. */
struct NoDevices final : te::EngineBehaviour
{
    bool autoInitialiseDeviceManager() override { return false; }
    bool addSystemAudioIODeviceTypes() override { return false; }
};

/** An Engine whose settings live in a temporary folder, deleted afterwards. */
struct TestEngine
{
    juce::File folder = juce::File::getSpecialLocation (juce::File::tempDirectory)
                            .getNonexistentChildFile ("WorldsWorstDAW-test", {});
    AppPropertyStorage* storage = new AppPropertyStorage (folder);   // owned by the engine
    te::Engine engine { std::unique_ptr<te::PropertyStorage> (storage), nullptr, std::make_unique<NoDevices>() };

    ~TestEngine() { folder.deleteRecursively(); }
};
} // namespace wwd::test
