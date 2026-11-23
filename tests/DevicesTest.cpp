#include "engine/Devices.h"
#include "engine/Song.h"
#include "TestEngine.h"

namespace
{
namespace te = tracktion;

class DevicesTest final : public juce::UnitTest
{
public:
    DevicesTest() : UnitTest ("Devices: chain, bypass, remove", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::test::TestEngine t;
        wwd::Song song (t.engine, t.folder.getChildFile ("Devices").getChildFile ("Devices.wwdsong"));
        auto& edit = song.getEdit();
        auto& track = *te::getAudioTracks (edit)[0];
        auto& undo = edit.getUndoManager();

        beginTest ("The chain hides the mixer's Volume & Pan and Level Meter");
        {
            auto reverb = edit.getPluginCache().createNewPlugin (te::ReverbPlugin::xmlTypeName, {});
            track.pluginList.insertPlugin (reverb, 0, nullptr);
            expect (track.pluginList.size() > 1);   // the mixer's plugins are there
            const auto chain = wwd::deviceChain (track);
            expectEquals (chain.size(), 1);
            expect (chain[0] == reverb.get());
        }

        auto* device = wwd::deviceChain (track)[0];

        beginTest ("Bypass is one undo step");
        {
            wwd::setDeviceOn (*device, false);
            expect (! device->isEnabled());
            undo.undo();
            expect (device->isEnabled());
        }

        beginTest ("Remove is one undo step");
        {
            wwd::removeDevice (*device);
            expectEquals (wwd::deviceChain (track).size(), 0);
            undo.undo();
            expectEquals (wwd::deviceChain (track).size(), 1);
        }
    }
};

static DevicesTest devicesTest;
} // namespace
