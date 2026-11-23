#include "engine/Mixer.h"
#include "engine/Song.h"
#include "TestEngine.h"
#include <tracktion_engine/testing/tracktion_EnginePlayer.h>

namespace
{
namespace te = tracktion;
constexpr double testRate = 48000.0;   // not `sampleRate`: te::Plugin has a member of that name

/** Test-only: writes one full-scale sample at 0.25 s into the track. */
class ImpulseSource final : public te::Plugin
{
public:
    explicit ImpulseSource (te::PluginCreationInfo info) : te::Plugin (info) {}
    ~ImpulseSource() override { notifyListenersOfDeletion(); }
    static const char* xmlTypeName;
    juce::String getName() const override              { return "Impulse"; }
    juce::String getPluginType() override              { return xmlTypeName; }
    juce::String getSelectableDescription() override   { return getName(); }
    int getNumOutputChannelsGivenInputs (int) override { return 2; }
    void initialise (const te::PluginInitialisationInfo& info) override { rate = info.sampleRate; }
    void deinitialise() override {}
    void applyToBuffer (const te::PluginRenderContext& fc) override
    {
        const auto at = (int) std::llround ((0.25 - fc.editTime.getStart().inSeconds()) * rate);
        if (fc.destBuffer != nullptr && fc.isPlaying && at >= 0 && at < fc.bufferNumSamples)
            for (int ch = 0; ch < fc.destBuffer->getNumChannels(); ++ch)
                fc.destBuffer->setSample (ch, fc.bufferStartSample + at, 1.0f);
    }
private:
    double rate = testRate;
};
const char* ImpulseSource::xmlTypeName = "test-impulse";

/** Test-only: delays its input by 72 samples (1.5 ms at 48 kHz) and says so, like a lookahead limiter. */
class LatencyDevice final : public te::Plugin
{
public:
    explicit LatencyDevice (te::PluginCreationInfo info) : te::Plugin (info) {}
    ~LatencyDevice() override { notifyListenersOfDeletion(); }
    static const char* xmlTypeName;
    static constexpr int delay = 72;
    juce::String getName() const override              { return "Latency"; }
    juce::String getPluginType() override              { return xmlTypeName; }
    juce::String getSelectableDescription() override   { return getName(); }
    int getNumOutputChannelsGivenInputs (int) override { return 2; }
    double getLatencySeconds() override                { return delay / testRate; }
    void initialise (const te::PluginInitialisationInfo&) override { line.setSize (2, delay); line.clear(); pos = 0; }
    void deinitialise() override {}
    void applyToBuffer (const te::PluginRenderContext& fc) override
    {
        for (int i = 0; i < fc.bufferNumSamples; ++i, pos = (pos + 1) % delay)
            for (int ch = 0; ch < 2; ++ch)
            {
                auto& sample = fc.destBuffer->getWritePointer (ch)[fc.bufferStartSample + i];
                std::swap (sample, line.getWritePointer (ch)[pos]);
            }
    }
private:
    juce::AudioBuffer<float> line;
    int pos = 0;
};
const char* LatencyDevice::xmlTypeName = "test-latency";

int firstNonSilent (const juce::AudioBuffer<float>& b)
{
    for (int i = 0; i < b.getNumSamples(); ++i)
        if (std::abs (b.getSample (0, i)) > 1.0e-4f)
            return i;
    return -1;
}

class MixerTest final : public juce::UnitTest
{
public:
    MixerTest() : UnitTest ("Mixer: strips, Main, routing", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::test::TestEngine t;
        wwd::Song song (t.engine, t.folder.getChildFile ("Mixer").getChildFile ("Mixer.wwdsong"));
        auto& edit = song.getEdit();
        auto& track = *te::getAudioTracks (edit)[0];

        beginTest ("Fader and pan move the track's Volume & Pan; undo restores them");
        {
            auto& fader = *wwd::faderOf (track);
            const auto unityDb = fader.getVolumeDb();
            wwd::ParameterGesture volume (*fader.volParam), pan (*fader.panParam);
            volume.begin();
            volume.set (te::decibelsToVolumeFaderPosition (-6.0f));
            volume.set (te::decibelsToVolumeFaderPosition (-12.0f));   // still the same drag
            volume.end();
            pan.set (0.25f);   // a wheel move: its own undo step

            expectWithinAbsoluteError (fader.getVolumeDb(), -12.0f, 0.01f);
            expectWithinAbsoluteError (fader.getPan(), -0.5f, 0.001f);
            wwd::undo (edit);
            expectWithinAbsoluteError (fader.getPan(), 0.0f, 0.001f);
            wwd::undo (edit);
            expectWithinAbsoluteError (fader.getVolumeDb(), unityDb, 0.01f);
            wwd::redo (edit);
            wwd::redo (edit);
            expectWithinAbsoluteError (fader.getVolumeDb(), -12.0f, 0.01f);
            expectWithinAbsoluteError (fader.getPan(), -0.5f, 0.001f);
        }

        beginTest ("Rename is one undo step");
        {
            const auto before = track.getName();
            wwd::rename (track, "Vox");
            wwd::rename (track, "Lead vox");
            wwd::undo (edit);
            expectEquals (track.getName(), juce::String ("Vox"));
            wwd::undo (edit);
            expectEquals (track.getName(), before);
        }

        beginTest ("The Main strip is the master track: devices, then its fader and meter, kept once on reopen");
        {
            auto& main = wwd::mainTrack (edit);
            expect (wwd::faderOf (main) != nullptr && wwd::meterOf (main) != nullptr);
            expect (wwd::deviceChain (main).isEmpty());

            wwd::insertDevice (main, edit.getPluginCache().createNewPlugin (te::ReverbPlugin::xmlTypeName, {}));
            const auto plugins = main.pluginList.getPlugins();
            expect (dynamic_cast<te::ReverbPlugin*> (plugins[0].get()) != nullptr, "a mastering device goes before the fader");
            expect (plugins.getLast().get() == wwd::meterOf (main), "the meter reads after the fader");
            expect (song.save());

            wwd::Song reopened (t.engine, song.getFile());
            auto& reopenedMain = wwd::mainTrack (reopened.getEdit());
            expectEquals (reopenedMain.pluginList.size(), 3);
            expectEquals (wwd::deviceChain (reopenedMain).size(), 1);
        }

        beginTest ("Delay compensation: an impulse through a dry track and a latency track lands on the same master sample");
        {
            t.engine.getPluginManager().createBuiltInType<ImpulseSource>();
            t.engine.getPluginManager().createBuiltInType<LatencyDevice>();
            auto pdcEdit = te::createEmptyEdit (t.engine, {});
            pdcEdit->clickTrackEnabled = false;
            pdcEdit->ensureNumberOfAudioTracks (2);
            auto tracks = te::getAudioTracks (*pdcEdit);
            const auto add = [&] (te::AudioTrack& tr, const char* type)
            {
                return wwd::insertDevice (tr, pdcEdit->getPluginCache().createNewPlugin (type, {}));
            };
            add (*tracks[0], ImpulseSource::xmlTypeName);
            add (*tracks[1], ImpulseSource::xmlTypeName);
            add (*tracks[1], LatencyDevice::xmlTypeName);
            expectWithinAbsoluteError (wwd::trackLatency (*tracks[1]), 0.0015, 1e-9);
            expectWithinAbsoluteError (wwd::compensatedLatency (*pdcEdit), 0.0015, 1e-9);

            const auto render = [&]
            {
                te::HostedAudioDeviceInterface::Parameters params;
                params.sampleRate = testRate;
                params.blockSize = 256;
                auto player = te::test_utilities::createEnginePlayer (*pdcEdit, params);
                player->process (48000);
                auto out = player->getOutput();
                juce::AudioBuffer<float> copy (1, 48000);
                copy.copyFrom (0, 0, out.getChannel (0).data.data, 48000);
                pdcEdit->getTransport().stop (false, false);
                return copy;
            };

            // Both impulses together: one spike, nothing earlier or later.
            const auto both = render();
            const auto at = firstNonSilent (both);
            expectEquals (at, 12000 + LatencyDevice::delay, "the dry track waits for the latency track");
            float elsewhere = 0.0f;
            for (int i = 0; i < both.getNumSamples(); ++i)
                if (i != at)
                    elsewhere = std::max (elsewhere, std::abs (both.getSample (0, i)));
            expect (elsewhere < 1.0e-4f, "the two impulses arrive on the same sample");

            // Each alone lands on that same sample.
            tracks[1]->setMute (true);
            expectEquals (firstNonSilent (render()), at);
            tracks[1]->setMute (false);
            tracks[0]->setMute (true);
            expectEquals (firstNonSilent (render()), at);
        }
    }
};

static MixerTest mixerTest;
} // namespace
