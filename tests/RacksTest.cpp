#include "engine/Presets.h"
#include "engine/Racks.h"
#include "engine/Song.h"
#include "engine/UtilityPlugin.h"
#include "TestEngine.h"

namespace
{
namespace te = tracktion;

class RacksTest final : public juce::UnitTest
{
public:
    RacksTest() : UnitTest ("Racks: devices held together", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::test::TestEngine t;
        wwd::Song song (t.engine, t.folder.getChildFile ("R").getChildFile ("R.wwdsong"));
        auto& edit = song.getEdit();
        const auto add = [&] (te::Track& track, const char* name) -> te::Plugin*
        {
            for (const auto& device : wwd::stockDevices())
                if (juce::String (device.name) == name)
                    return wwd::insertDevice (track, wwd::createStock (edit, device.type));
            return nullptr;
        };
        const auto spell = [] (te::Track& track)   // "Delay Rack 1[Filter Rack 2[Reverb]]" by nesting
        {
            juce::StringArray words;
            for (auto* plugin : wwd::deviceChain (track))
            {
                juce::String word;
                for (const auto& rack : wwd::racksAround (*plugin))
                    word << rack.name() << "/";
                words.add (word + plugin->getName());
            }
            return words.joinIntoString (" ");
        };

        auto* track = wwd::addMidiTrack (edit, wwd::createStock (edit, "synth"));
        if (wwd::deviceChain (*track).isEmpty())
            for (const auto& device : wwd::stockDevices())
                if (juce::String (device.name) == "Synth")
                    wwd::insertDevice (*track, wwd::createStock (edit, device.type));
        auto *arp = add (*track, "Arpeggiator"), *filter = add (*track, "Filter"), *delay = add (*track, "Delay"), *reverb = add (*track, "Reverb");
        expect (arp != nullptr && filter != nullptr && delay != nullptr && reverb != nullptr);
        edit.getUndoManager().beginNewTransaction();

        beginTest ("A rack holds devices; a rack inside it; undo");
        {
            wwd::makeRack (*track, { filter, delay });
            expectEquals (spell (*track), juce::String ("Arpeggiator Synth Rack 1/Filter Rack 1/Delay Reverb"));
            edit.getUndoManager().beginNewTransaction();
            wwd::makeRack (*track, { delay });
            expectEquals (spell (*track), juce::String ("Arpeggiator Synth Rack 1/Filter Rack 1/Rack 2/Delay Reverb"));
            wwd::undo (edit);
            edit.getUndoManager().beginNewTransaction();
            wwd::makeRack (*track, wwd::deviceChain (*track));   // round it
            expectEquals (spell (*track), juce::String ("Rack 2/Arpeggiator Rack 2/Synth Rack 2/Rack 1/Filter Rack 2/Rack 1/Delay Rack 2/Reverb"));
            wwd::unpackRack (*track, wwd::racksOf (*track)[0]);
            expectEquals (spell (*track), juce::String ("Arpeggiator Synth Rack 1/Filter Rack 1/Delay Reverb"));
        }

        beginTest ("Moving: in, out, whole racks; MIDI effects and the instrument keep their places");
        {
            const auto rack = wwd::racksOf (*track)[0];
            expect (! wwd::canMoveDevices (*track, { arp }, reverb));
            expect (! wwd::moveDevices (*track, { filter }, arp, {}));
            expect (wwd::moveDevices (*track, { reverb }, delay, rack.id()));
            expectEquals (spell (*track), juce::String ("Arpeggiator Synth Rack 1/Filter Rack 1/Reverb Rack 1/Delay"));
            expect (wwd::moveDevices (*track, { filter }, nullptr, {}));
            expectEquals (spell (*track), juce::String ("Arpeggiator Synth Rack 1/Reverb Rack 1/Delay Filter"));
            expect (wwd::moveDevices (*track, wwd::devicesIn (*track, rack), nullptr, {}, rack));
            expectEquals (spell (*track), juce::String ("Arpeggiator Synth Filter Rack 1/Reverb Rack 1/Delay"));
            expect (! wwd::moveDevices (*track, wwd::devicesIn (*track, rack), filter, rack.id(), rack));   // into itself
            expect (track->pluginList.indexOf (delay) < track->pluginList.indexOf (track->getVolumePlugin()));
        }

        beginTest ("On and off as one, remembering what was off");
        {
            const auto rack = wwd::racksOf (*track)[0];
            delay->setEnabled (false);
            wwd::setRackOn (*track, rack, false);
            expect (! reverb->isEnabled() && ! wwd::isRackOn (*track, rack));
            wwd::setRackOn (*track, rack, true);
            expect (reverb->isEnabled() && ! delay->isEnabled());
            delay->setEnabled (true);
        }

        beginTest ("Saved and dropped on another track: devices, rack, macros, sources and amounts");
        {
            const auto rack = wwd::racksOf (*track)[0];
            const auto macro = wwd::addMacro (*track, rack);
            macro.setName ("Space");
            wwd::setValue (*macro.macro, 0.25f);
            const auto lfo = wwd::addSource (*track, wwd::SourceKind::lfo);
            const auto mix = [] (te::Plugin& plugin) { return plugin.getAutomatableParameters().getLast(); };
            wwd::modulate (macro, *mix (*reverb), 0.5f);
            wwd::modulate (macro, *mix (*delay), -0.3f);
            wwd::modulate (lfo, *macro.macro, 0.2f);
            wwd::modulate (lfo, *mix (*filter), 0.2f);   // not in the rack
            juce::String problem;
            const auto file = wwd::savePreset (wwd::devicesIn (*track, rack), t.folder.getChildFile ("Racks"), "Echoes", problem);
            expectEquals (problem, juce::String());

            auto* other = wwd::addAudioTrack (edit);
            expectEquals (wwd::dropPreset (*other, file), juce::String());
            expectEquals (spell (*other), juce::String ("Rack 1/Reverb Rack 1/Delay"));
            const auto made = wwd::macrosOf (*other, wwd::racksOf (*other)[0]);
            expectEquals ((int) made.size(), 1);
            expectEquals ((int) wwd::sourcesOf (*other).size(), 2);
            if (made.size() == 1)
            {
                expectEquals (made[0].name(), juce::String ("Space"));
                expectWithinAbsoluteError (made[0].macro->getCurrentBaseValue(), 0.25f, 0.001f);
                const auto moved = wwd::modulationsOf (*mix (*wwd::deviceChain (*other)[1]));
                expect (moved.size() == 1 && moved[0].source == made[0]);
                expectWithinAbsoluteError (moved.empty() ? 0.0f : moved[0].amount(), -0.3f, 0.001f);
                expectEquals ((int) wwd::modulationsOf (*made[0].macro).size(), 1);
            }
        }

        beginTest ("A chain dropped where there are effects keeps its rack together; still there after a save");
        {
            const auto file = wwd::savePreset (wwd::deviceChain (*track), t.folder.getChildFile ("Racks"), "All", *std::make_unique<juce::String>());
            auto* other = wwd::addMidiTrack (edit, {});
            add (*other, "Chorus");
            expectEquals (wwd::dropPreset (*other, file), juce::String());
            expectEquals (spell (*other), juce::String ("Arpeggiator Synth Filter Rack 1/Reverb Rack 1/Delay Chorus"));
            const auto index = te::getAudioTracks (edit).indexOf (other);
            expect (song.save());
            wwd::Song again (t.engine, t.folder.getChildFile ("R").getChildFile ("R.wwdsong"));
            expectEquals (spell (*te::getAudioTracks (again.getEdit())[index]), juce::String ("Arpeggiator Synth Filter Rack 1/Reverb Rack 1/Delay Chorus"));
        }

        beginTest ("Removing a rack takes its devices and macros, and one undo brings them back");
        {
            edit.getUndoManager().beginNewTransaction();
            wwd::removeRack (*track, wwd::racksOf (*track)[0]);
            expectEquals (spell (*track), juce::String ("Arpeggiator Synth Filter"));
            expectEquals ((int) wwd::sourcesOf (*track).size(), 1);
            wwd::undo (edit);
            expectEquals (spell (*track), juce::String ("Arpeggiator Synth Filter Rack 1/Reverb Rack 1/Delay"));
            expectEquals ((int) wwd::macrosOf (*track, wwd::racksOf (*track)[0]).size(), 1);
        }
    }
};

RacksTest racksTest;
} // namespace
