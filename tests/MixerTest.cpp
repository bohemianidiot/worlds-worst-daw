#include "engine/Mixer.h"
#include "engine/Song.h"
#include "TestEngine.h"

namespace
{
namespace te = tracktion;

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
    }
};

static MixerTest mixerTest;
} // namespace
