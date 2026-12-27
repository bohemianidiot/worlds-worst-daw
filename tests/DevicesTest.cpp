#include "engine/Devices.h"
#include "engine/Mixer.h"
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

        beginTest ("A missing plugin keeps its settings and instrument flag, and pins persist, through save and open");
        {
            const auto file = t.folder.getChildFile ("Missing").getChildFile ("Missing.wwdsong");
            {
                wwd::Song saved (t.engine, file);
                auto* midi = wwd::addMidiTrack (saved.getEdit(), wwd::createHosted (saved.getEdit(), wwd::test::missingInstrument()));
                auto* missing = wwd::deviceChain (*midi)[0];
                expect (missing->isMissing());
                missing->state.setProperty ("state", "opaque plugin chunk", nullptr);   // stands in for its settings

                auto reverb = saved.getEdit().getPluginCache().createNewPlugin (te::ReverbPlugin::xmlTypeName, {});
                midi->pluginList.insertPlugin (reverb, 1, nullptr);
                wwd::setPinned (*reverb->getAutomatableParameter (2), true);
                expect (saved.save());
            }

            wwd::Song reopened (t.engine, file);
            auto* midi = te::getAudioTracks (reopened.getEdit()).getLast();
            const auto chain = wwd::deviceChain (*midi);
            expect (wwd::kindOf (*midi) == wwd::TrackKind::midi);
            expect (chain[0]->isMissing());
            expect (wwd::missingPlugins (reopened.getEdit()) == juce::StringArray { "Gone Synth, on " + midi->getName() });
            expect (t.storage->firstMissing (file, { "Gone Synth" }) && ! t.storage->firstMissing (file, { "Gone Synth" }), "said once");
            expect (t.storage->firstMissing (file, { "Gone Synth", "Another" }), "and again when more is missing");
            expectEquals (chain[0]->state["state"].toString(), juce::String ("opaque plugin chunk"));
            expect (wwd::isPinned (*chain[1]->getAutomatableParameter (2)));
            expect (! wwd::isPinned (*chain[1]->getAutomatableParameter (1)));
        }

        beginTest ("Plugin roles: stored on each plugin, kept through save and open; songs from before 9.0 get theirs");
        {
            const auto file = t.folder.getChildFile ("Roles").getChildFile ("Roles.wwdsong");
            {
                wwd::Song saved (t.engine, file);
                auto& e = saved.getEdit();
                auto* first = te::getAudioTracks (e)[0];
                auto* bus = wwd::addBus (e);
                wwd::addSend (*first, *bus);
                // A Volume & Pan the user adds is theirs, though the strip's fader is the same type.
                wwd::insertDevice (*first, e.getPluginCache().createNewPlugin (te::VolumeAndPanPlugin::xmlTypeName, {}));
                expectEquals (wwd::deviceChain (*first).size(), 1);
                expect (saved.save());
            }
            wwd::Song reopened (t.engine, file);
            auto& e = reopened.getEdit();
            auto* first = te::getAudioTracks (e)[0];
            for (auto* any : te::getAllTracks (e))
                for (auto* plugin : any->pluginList)
                    expect (plugin->state.hasProperty ("role"), plugin->getName() + " has its role written down");
            const auto chain = wwd::deviceChain (*first);
            expect (chain.size() == 1 && wwd::roleOf (*chain[0]) == wwd::PluginRole::device, "the user's Volume & Pan stays theirs");
            expect (wwd::roleOf (*wwd::faderOf (*first)) == wwd::PluginRole::mixer);
            expect (wwd::roleOf (*wwd::sendsOf (*first)[0]) == wwd::PluginRole::mixer);
            expect (wwd::deviceChain (*te::getAudioTracks (e)[1]).isEmpty(), "a bus's return is the mixer's");
            expect (wwd::deviceChain (wwd::mainTrack (e)).isEmpty(), "Main's fader, meter and loudness meter are the mixer's");

            // A song from before 9.0: no roles anywhere.
            for (auto* any : te::getAllTracks (e))
                for (auto* plugin : any->pluginList)
                    plugin->state.removeProperty ("role", nullptr);
            wwd::ensurePluginRoles (e);
            expect (wwd::roleOf (*wwd::faderOf (*first)) == wwd::PluginRole::mixer && wwd::deviceChain (*first).isEmpty(),
                    "old songs: a role from each plugin's type (a Volume & Pan then reads as the mixer's, as it did)");
        }

        beginTest ("A hosted plugin's card shows its pinned parameters only, in pinning order");
        if (const auto vital = wwd::test::findVital (t.engine))
        {
            auto* plugin = wwd::insertPlugin (track, *vital);
            expect (wwd::shownParameters (*plugin).isEmpty());
            auto* later = plugin->getAutomatableParameter (40).get();
            auto* earlier = plugin->getAutomatableParameter (10).get();
            wwd::setPinned (*later, true);
            wwd::setPinned (*earlier, true);
            expect (wwd::shownParameters (*plugin) == juce::Array<te::AutomatableParameter*> { later, earlier });
            wwd::setPinned (*later, false);
            expect (wwd::shownParameters (*plugin) == juce::Array<te::AutomatableParameter*> { earlier });
            plugin->deleteFromParent();
        }
        else
        {
            logMessage ("Vital isn't installed here; skipped");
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
