#pragma once

#include "engine/Clips.h"
#include "engine/Devices.h"
#include "engine/Sampler.h"
#include <tracktion_engine/testing/tracktion_EnginePlayer.h>

namespace wwd::test
{
namespace te = tracktion;

/** An Engine with no system audio devices. Audio is pulled through Tracktion's hosted device instead. */
struct NoDevices final : te::EngineBehaviour
{
    bool autoInitialiseDeviceManager() override { return false; }
    bool addSystemAudioIODeviceTypes() override { return false; }
    te::EditLimits getEditLimits() override     { return editLimits(); }
    bool enableExperimentalAutomation() override { return true; }   // as the app (automation.md 9.2)
    bool enableReadAheadForTimeStretchNodes() override { return true; }   // as the app (time-and-pitch.md)
    juce::MidiMessageSequence createPlaybackMidiSequence (const te::MidiList& list, te::MidiClip& clip, te::MidiList::TimeBase tb, bool mpe) override
    {
        return playbackSequence (list, clip, tb, mpe);
    }
};

/** A path in the temp folder that no other test has, this run's or one running at the same time (on a Mac every
    test process shares one temp folder, so "the next free name" can be taken twice). Not created. */
inline juce::File scratchFolder (const juce::String& what)
{
    return juce::File::getSpecialLocation (juce::File::tempDirectory)
        .getChildFile ("WorldsWorstDAW-" + what + "-" + juce::Uuid().toString());
}

/** An Engine whose settings live in a temporary folder, deleted afterwards. */
struct TestEngine
{
    juce::File folder = scratchFolder ("test");
    AppPropertyStorage* storage = new AppPropertyStorage (folder);   // owned by the engine
    te::Engine engine { std::unique_ptr<te::PropertyStorage> (storage), nullptr, std::make_unique<NoDevices>() };

    TestEngine()
    {
        registerStockDevices (engine);
        // Tracktion silences a block when the processor is too busy to keep up live. Tests aren't live, only slow.
        engine.getDeviceManager().setCpuLimitBeforeMuting (std::numeric_limits<double>::max());
    }
    ~TestEngine() { folder.deleteRecursively(); }
};

/** A 1 s, 48 kHz sine WAV. */
inline void writeTone (const juce::File& file)
{
    file.getParentDirectory().createDirectory();
    juce::AudioBuffer<float> buffer (1, 48000);
    for (int i = 0; i < buffer.getNumSamples(); ++i)
        buffer.setSample (0, i, 0.5f * std::sin ((float) i * 0.05f));

    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (new juce::FileOutputStream (file), 48000.0, 1, 24, {}, 0));
    writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
}

/** Seconds of the song's output (left channel) at 48 kHz, from the start. Tracktion reads clip files on a
    background thread, so the first pass over a file can come back partly silent on a slow machine (the macOS CI
    runners); the first pass is thrown away to load them, and the second is the one returned. */
inline juce::AudioBuffer<float> renderSeconds (te::Edit& edit, int seconds)
{
    const auto length = seconds * 48000;
    juce::AudioBuffer<float> copy (1, length);
    for (int pass = 0; pass < 2; ++pass)
    {
        te::HostedAudioDeviceInterface::Parameters params;
        params.sampleRate = 48000.0;
        params.blockSize = 256;
        auto player = te::test_utilities::createEnginePlayer (edit, params);
        player->process (length);
        auto out = player->getOutput();
        copy.copyFrom (0, 0, out.getChannel (0).data.data, length);
        edit.getTransport().stop (false, false);
    }
    return copy;
}

inline juce::AudioBuffer<float> renderSecond (te::Edit& edit) { return renderSeconds (edit, 1); }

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
