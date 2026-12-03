#pragma once

#include "engine/Devices.h"
#include "engine/Sampler.h"

namespace wwd::test
{
namespace te = tracktion;

/** An Engine with no system audio devices. Audio is pulled through Tracktion's hosted device instead. */
struct NoDevices final : te::EngineBehaviour
{
    bool autoInitialiseDeviceManager() override { return false; }
    bool addSystemAudioIODeviceTypes() override { return false; }
    te::EditLimits getEditLimits() override     { return editLimits(); }
};

/** An Engine whose settings live in a temporary folder, deleted afterwards. */
struct TestEngine
{
    juce::File folder = juce::File::getSpecialLocation (juce::File::tempDirectory)
                            .getNonexistentChildFile ("WorldsWorstDAW-test", {});
    AppPropertyStorage* storage = new AppPropertyStorage (folder);   // owned by the engine
    te::Engine engine { std::unique_ptr<te::PropertyStorage> (storage), nullptr, std::make_unique<NoDevices>() };

    TestEngine() { registerStockDevices (engine); }
    ~TestEngine() { folder.deleteRecursively(); }
};

/** Waits up to 5 s for a Sampler's load to finish (a stalled load fails the test rather than hanging it). */
inline void waitForLoad (SamplerPlugin& sampler)
{
    const auto deadline = juce::Time::getMillisecondCounter() + 5000;
    while (sampler.getStatus() == SamplerPlugin::Status::loading && juce::Time::getMillisecondCounter() < deadline)
        juce::Thread::sleep (1);
}

/** An instrument nobody has installed: it loads as a missing plugin. */
inline juce::PluginDescription missingInstrument()
{
    juce::PluginDescription d;
    d.name = "Gone Synth";
    d.manufacturerName = "Nobody";
    d.pluginFormatName = "VST3";
    d.fileOrIdentifier = "C:/Program Files/Common Files/VST3/Gone Synth.vst3";
    d.uniqueId = 0x600d;
    d.isInstrument = true;
    return d;
}

/** Vital's description, read in-process from its usual install folder, if it's installed. */
inline std::optional<juce::PluginDescription> findVital (te::Engine& engine)
{
    const auto file = juce::File::getSpecialLocation (juce::File::globalApplicationsDirectory)
                          .getChildFile ("Common Files/VST3/Vital.vst3");
    auto& formats = engine.getPluginManager().pluginFormatManager;
    for (int i = 0; i < formats.getNumFormats() && file.exists(); ++i)
    {
        juce::OwnedArray<juce::PluginDescription> found;
        if (formats.getFormat (i)->getName() == "VST3")
            formats.getFormat (i)->findAllTypesForFile (found, file.getFullPathName());
        if (! found.isEmpty())
        {
            engine.getPluginManager().knownPluginList.addType (*found[0]);   // Tracktion loads only known plugins
            return *found[0];
        }
    }
    return std::nullopt;
}
} // namespace wwd::test
