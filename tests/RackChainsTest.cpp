#include "engine/Automation.h"
#include "engine/Bounce.h"
#include "engine/Devices.h"
#include "engine/Editing.h"
#include "engine/Mixer.h"
#include "engine/Presets.h"
#include "engine/RackChains.h"
#include "engine/Song.h"
#include "engine/Tracks.h"
#include "engine/UtilityPlugin.h"
#include "TestEngine.h"

namespace
{
namespace te = tracktion;
using Part = wwd::RackPartPlugin::Part;

/** The row as it plays: "[ Utility |1 Limiter |2 ]", | for a strip with its chain's number. */
juce::String spell (te::Track& track)
{
    juce::StringArray words;
    for (auto* plugin : wwd::chainParts (track))
        if (auto* part = dynamic_cast<wwd::RackPartPlugin*> (plugin))
            words.add (part->getPart() == Part::split ? "[" : part->getPart() == Part::join ? "]" : "|" + juce::String (wwd::rackOf (*part).name().getTrailingIntValue()));
        else
            words.add (plugin->getName());
    return words.joinIntoString (" ");
}

class RackChainsTest final : public juce::UnitTest
{
public:
    RackChainsTest() : UnitTest ("Racks: chains side by side", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::test::TestEngine t;
        const auto tone = t.folder.getChildFile ("tone.wav");
        wwd::test::writeTone (tone);

        struct Made { std::unique_ptr<te::Edit> edit; te::AudioTrack* track; };
        const auto song = [&]
        {
            Made made { te::createEmptyEdit (t.engine, {}), nullptr };
            made.edit->editFileRetriever = [file = t.folder.getChildFile ("song.wwdsong")] { return file; };   // a bounce writes beside it
            wwd::applySongDefaults (*made.edit);
            wwd::ensureMainChain (*made.edit);
            made.edit->clickTrackEnabled = false;
            made.track = te::getAudioTracks (*made.edit)[0];
            te::insertWaveClip (*made.track, "a", tone, { { te::TimePosition(), te::TimePosition::fromSeconds (1.0) }, {} }, te::DeleteExistingClips::no);
            return made;
        };
        const auto add = [] (te::Track& track, const char* type, float gain = 0.0f)
        {
            auto* made = wwd::insertDevice (track, wwd::createStock (track.edit, type));
            if (auto* utility = dynamic_cast<wwd::UtilityPlugin*> (made))
                wwd::setValue (*utility->gain, gain);
            return made;
        };
        const auto utility = wwd::UtilityPlugin::xmlTypeName;
        const auto limiter = wwd::LimiterPlugin::xmlTypeName;
        const auto into = [] (te::Track& track, te::Plugin* plugin, const wwd::Rack& chain)
        {
            auto* before = wwd::deviceAfter (track, chain);
            const auto row = wwd::deviceChain (track);
            return wwd::moveDevices (track, { plugin }, before == plugin ? row[row.indexOf (plugin) + 1] : before, chain.id());
        };
        /** The most `a` differs from `b` times `gain`, past the first tenth of a second. */
        const auto differs = [] (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b, float gain)
        {
            float most = 0.0f;
            for (int i = 4800; i < 43000; ++i)
                most = std::max (most, std::abs (a.getSample (0, i) - gain * b.getSample (0, i)));
            return most;
        };
        const auto plain = [&] { auto s = song(); return wwd::test::renderSecond (*s.edit); }();

        beginTest ("The first + Chain puts what's there in Chain 1 beside an empty one; undo; not with an instrument");
        {
            auto s = song();
            auto& track = *s.track;
            auto* a = add (track, utility, -6.0f);
            add (track, limiter);
            const auto rack = wwd::makeRack (track, { a });
            expect (wwd::canAddChain (track, rack));
            juce::ValueTree frozen ("WWDFROZEN");
            track.state.appendChild (frozen, nullptr);
            expect (! wwd::canAddChain (track, rack), "frozen: its devices are off, and stay so");
            track.state.removeChild (frozen, nullptr);
            s.edit->getUndoManager().beginNewTransaction();
            const auto made = wwd::addChain (track, rack);
            expect (wwd::isChain (made) && wwd::devicesIn (track, made).isEmpty());
            expectEquals (spell (track), juce::String ("[ Utility |1 |2 ] Limiter"));
            expectEquals ((int) wwd::chainsOf (track, rack).size(), 2);
            expectEquals ((int) wwd::racksOf (track).size(), 3);
            expectEquals (wwd::deviceChain (track).size(), 2);
            wwd::undo (*s.edit);
            expectEquals (spell (track), juce::String ("Utility Limiter"));
            expect (wwd::rackOf (*wwd::deviceChain (track)[0]) == rack);
            wwd::redo (*s.edit);
            expectEquals (spell (track), juce::String ("[ Utility |1 |2 ] Limiter"));

            auto* midi = wwd::addMidiTrack (*s.edit, wwd::createStock (*s.edit, "wwdWavetable"));
            const auto held = wwd::makeRack (*midi, { wwd::deviceChain (*midi)[0] });
            expect (! wwd::canAddChain (*midi, held) && ! wwd::addChain (*midi, held));
            auto* effect = add (*midi, utility);
            const auto inside = wwd::makeRack (*midi, { effect });
            wwd::addChain (*midi, inside);
            expect (! wwd::moveDevices (*midi, { wwd::deviceChain (*midi)[0] }, effect, wwd::chainsOf (*midi, inside)[0].id()), "an instrument can't go in");
        }

        beginTest ("The chains are added up: level, pan, off and solo; an empty one is the sound itself; off, the rack is passed once");
        {
            expectGreaterThan (plain.getMagnitude (0, 48000), 0.1f);
            auto s = song();
            auto& track = *s.track;
            const auto rack = wwd::makeRack (track, { add (track, utility, -6.0206f) });
            const auto two = wwd::addChain (track, rack);
            const auto one = wwd::chainsOf (track, rack)[0];
            const auto heard = [&] { return wwd::test::renderSecond (*s.edit); };
            expectLessThan (differs (heard(), plain, 1.5f), 0.002f);
            auto* first = wwd::stripOf (track, one);
            auto* second = wwd::stripOf (track, two);
            wwd::setValue (*second->level, -6.0206f);
            expectLessThan (differs (heard(), plain, 1.0f), 0.002f);
            wwd::setValue (*second->pan, 100.0f);   // away from the left, which is what's read
            expectLessThan (differs (heard(), plain, 0.5f), 0.002f);
            wwd::setValue (*second->pan, 0.0f);
            wwd::setValue (*second->level, 0.0f);
            wwd::setRackOn (track, two, false);
            expect (! wwd::isRackOn (track, two) && wwd::isRackOn (track, one) && wwd::isRackOn (track, rack));
            expectLessThan (differs (heard(), plain, 0.5f), 0.002f);
            wwd::setValue (*second->solo, 1.0f);
            expectLessThan (heard().getMagnitude (4800, 38000), 0.001f, "soloed but off");
            wwd::setRackOn (track, two, true);
            expectLessThan (differs (heard(), plain, 1.0f), 0.002f);
            wwd::setValue (*first->solo, 1.0f);
            expectLessThan (differs (heard(), plain, 1.5f), 0.002f);
            wwd::setRackOn (track, rack, false);
            expect (! wwd::isRackOn (track, rack));
            expectLessThan (differs (heard(), plain, 1.0f), 0.002f);
            wwd::setRackOn (track, rack, true);
            expectLessThan (differs (heard(), plain, 1.5f), 0.002f);
            // Off, then something on in it: the rack is on again as a whole, whichever way.
            for (int way = 0; way < 2; ++way)
            {
                wwd::setRackOn (track, rack, false);
                if (way == 0)
                    wwd::setDeviceOn (*wwd::devicesIn (track, rack)[0], true);
                else
                    expect (into (track, add (track, utility), two));
                expect (wwd::isRackOn (track, rack));
                for (int press = 0; press < 2; ++press)
                    wwd::setRackOn (track, rack, press == 1);
                for (auto* part : wwd::chainParts (track))
                    expect (part->isEnabled() || (way == 1 && part == wwd::devicesIn (track, rack)[0]));
            }
        }

        beginTest ("Chains that delay by different amounts line up, in a rack inside a chain too, with automation running");
        {
            // Beside the same devices one after another: a limiter that never limits is only its delay.
            const auto delayed = [&] (int limiters)
            {
                auto s = song();
                for (int i = 0; i < limiters; ++i)
                    add (*s.track, limiter);
                return wwd::test::renderSecond (*s.edit);
            };
            auto s = song();
            auto& track = *s.track;
            const auto rack = wwd::makeRack (track, { add (track, limiter) });
            const auto two = wwd::addChain (track, rack);   // nothing in it
            expectGreaterThan (delayed (1).getMagnitude (4800, 38000), 0.1f);
            expectLessThan (differs (wwd::test::renderSecond (*s.edit), delayed (1), 2.0f), 0.002f);
            const auto three = wwd::addChain (track, rack);
            auto* a = add (track, limiter);
            auto* b = add (track, limiter);
            expect (into (track, a, three) && into (track, b, three));
            expectEquals (spell (track), juce::String ("[ Limiter |1 |2 Limiter Limiter |3 ]"));
            expectLessThan (differs (wwd::test::renderSecond (*s.edit), delayed (3), 3.0f), 0.002f);

            const auto inner = wwd::makeRack (track, { b });
            wwd::addChain (track, inner);
            expectEquals (spell (track), juce::String ("[ Limiter |1 |2 Limiter [ Limiter |1 |2 ] |3 ]"));
            expectLessThan (differs (wwd::test::renderSecond (*s.edit), delayed (3), 4.0f), 0.003f);

            auto& level = *wwd::stripOf (track, two)->level;
            level.getCurve().addPoint (te::TimePosition(), 0.0f, 0.0f);
            level.getCurve().addPoint (te::TimePosition::fromSeconds (30.0), 0.0f, 0.0f);
            wwd::stripOf (track, two)->updateActiveParameters();
            expectLessThan (differs (wwd::test::renderSecond (*s.edit), delayed (3), 4.0f), 0.003f, "a strip automated plays whole blocks as the rest do");
            expectWithinAbsoluteError (wwd::trackLatency (track), 3.0 * a->getLatencySeconds(), 1.0e-6);
        }

        beginTest ("Moving: chains change places, empty ones too; devices go between them and out; a stray one joins a chain");
        {
            auto s = song();
            auto& track = *s.track;
            auto* a = add (track, utility);
            const auto rack = wwd::makeRack (track, { a });
            const auto two = wwd::addChain (track, rack), three = wwd::addChain (track, rack);
            const auto one = wwd::chainsOf (track, rack)[0];
            auto* b = add (track, limiter);
            expectEquals (spell (track), juce::String ("[ Utility |1 |2 |3 ] Limiter"));
            expect (into (track, b, two));
            expectEquals (spell (track), juce::String ("[ Utility |1 Limiter |2 |3 ]"));
            expect (! wwd::canNudge (track, {}, 1, three) && wwd::canNudge (track, {}, -1, three));
            wwd::nudge (track, {}, -1, three);
            expectEquals (spell (track), juce::String ("[ Utility |1 |3 Limiter |2 ]"));
            wwd::moveChain (track, one, 2);
            expectEquals (spell (track), juce::String ("[ |3 Limiter |2 Utility |1 ]"));
            expect (! wwd::moveDevices (track, { b }, nullptr, {}, two), "a chain stays in its rack");
            expect (wwd::canTakeOut (track, *b));
            wwd::takeOut (track, *b);
            expect (! wwd::rackOf (*b));
            expectEquals (spell (track), juce::String ("Limiter [ |3 |2 Utility |1 ]"));
            wwd::moveDevices (track, { b }, a, rack.id());
            expect (wwd::isChain (wwd::rackOf (*b)), "between the chains is in one");
            const auto wrapped = wwd::makeRack (track, wwd::deviceChain (track));
            expect (wrapped && wwd::findRack (track, rack.id()).parent() == wrapped.id(), "a rack round devices of several chains goes round them all");
            {
                auto t2 = song();
                auto* x = add (*t2.track, utility);
                auto* y = add (*t2.track, limiter);
                const auto empty = wwd::makeRack (*t2.track, { x });
                wwd::addChain (*t2.track, empty);
                wwd::removeDevice (*x);
                expectEquals (spell (*t2.track), juce::String ("[ |1 |2 ] Limiter"));
                expect (wwd::moveDevices (*t2.track, { add (*t2.track, utility) }, y, {}));
                expect (wwd::moveDevices (*t2.track, { y }, nullptr, {}));
                expectEquals (spell (*t2.track), juce::String ("[ |1 |2 ] Utility Limiter"));
            }
            expect (! wwd::wrapRack (track, one) && ! wwd::canUnpack (track, one) && ! wwd::canUnpack (track, rack));
        }

        beginTest ("Removing: a chain, the last with its rack; a rack of one chain unpacks; one undo each");
        {
            auto s = song();
            auto& track = *s.track;
            auto* a = add (track, utility);
            const auto rack = wwd::makeRack (track, { a });
            const auto two = wwd::addChain (track, rack);
            const auto one = wwd::chainsOf (track, rack)[0];
            s.edit->getUndoManager().beginNewTransaction();
            wwd::removeRack (track, two);
            expectEquals (spell (track), juce::String ("[ Utility |1 ]"));
            s.edit->getUndoManager().beginNewTransaction();
            wwd::unpackRack (track, rack);
            expectEquals (spell (track), juce::String ("Utility"));
            expect (wwd::racksOf (track).empty());
            wwd::undo (*s.edit);
            expectEquals (spell (track), juce::String ("[ Utility |1 ]"));
            s.edit->getUndoManager().beginNewTransaction();
            wwd::removeRack (track, one);
            expectEquals (spell (track), juce::String());
            wwd::undo (*s.edit);
            wwd::undo (*s.edit);
            expectEquals (spell (track), juce::String ("[ Utility |1 |2 ]"));
            expect (wwd::stripOf (track, two) != nullptr);
        }

        beginTest ("Saved: in the song, as a preset with its levels and what moves them, and frozen");
        {
            const auto file = t.folder.getChildFile ("Chains").getChildFile ("Chains.wwdsong");
            juce::File preset;
            {
                wwd::Song saved (t.engine, file);
                auto& track = *te::getAudioTracks (saved.getEdit()).getFirst();
                const auto rack = wwd::makeRack (track, { add (track, utility, -3.0f) });
                const auto two = wwd::addChain (track, rack);
                auto* strip = wwd::stripOf (track, two);
                wwd::setValue (*strip->level, -9.0f);
                wwd::setValue (*strip->solo, 1.0f);
                wwd::modulate (wwd::addMacro (track, rack), *strip->pan, 0.4f);
                expect (wwd::automatableParameters (track).contains (strip->level.get()));
                expectEquals (wwd::laneName (*strip->level), juce::String ("Rack 1 Chain 2: Level"));
                juce::String problem;
                preset = wwd::savePreset (wwd::devicesIn (track, rack), t.folder.getChildFile ("Racks"), "Side by side", problem);
                expectEquals (problem, juce::String());

                wwd::freeze (track, tone, {});
                for (auto* plugin : wwd::chainParts (track))
                    expect (! plugin->isEnabled(), "off with the devices, or the sound would double");
                wwd::unfreeze (track);
                for (auto* plugin : wwd::chainParts (track))
                    expect (plugin->isEnabled());
                expect (saved.save());
            }
            wwd::Song again (t.engine, file);
            auto& edit = again.getEdit();
            auto& track = *te::getAudioTracks (edit).getFirst();
            auto& other = *wwd::addAudioTrack (edit);
            add (other, limiter);
            expectEquals (wwd::dropPreset (other, preset), juce::String());
            expectEquals (spell (track), juce::String ("[ Utility |1 |2 ]"));
            expectEquals (spell (other), juce::String ("Limiter [ Utility |1 |2 ]"));
            for (auto* on : { &track, &other })
            {
                const auto racks = wwd::racksOf (*on);
                expectEquals ((int) racks.size(), 3);
                auto* strip = racks.size() == 3 ? wwd::stripOf (*on, racks[2]) : nullptr;
                expect (strip != nullptr);
                if (strip == nullptr)
                    continue;
                expectWithinAbsoluteError (wwd::baseValue (*strip->level), -9.0f, 0.001f);
                expectWithinAbsoluteError (wwd::baseValue (*strip->solo), 1.0f, 0.001f);
                const auto by = wwd::modulationsOf (*strip->pan);
                expect (by.size() == 1 && by[0].source.track() == on && wwd::rackOf (by[0].source) == racks[0].id());
            }
        }

        beginTest ("An export plays the chains as the song does");
        {
            auto s = song();
            auto& track = *s.track;
            const auto rack = wwd::makeRack (track, { add (track, limiter), add (track, utility, -12.0412f) });
            wwd::addChain (track, rack);
            wwd::TrackRender bounce (*s.edit, { &track }, {}, 48000.0);
            std::atomic<float> progress { 0.0f };
            std::atomic<bool> cancel { false };
            {
                const te::Edit::ScopedRenderStatus status (*s.edit, true);
                wwd::RenderBatch batch (bounce.renders);
                expectEquals (batch.run (progress, cancel), juce::String());
            }
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::AudioFormatReader> reader (wav.createReaderFor (bounce.renders[0].destFile.createInputStream().release(), true));
            expect (reader != nullptr);
            if (reader != nullptr)
            {
                juce::AudioBuffer<float> file ((int) reader->numChannels, 48000);
                reader->read (&file, 0, 48000, 0, true, true);
                expectWithinAbsoluteError (file.getMagnitude (0, 4800, 38000), 0.625f, 0.005f);
            }
        }
    }
};

RackChainsTest rackChainsTest;
} // namespace
