#include "engine/Automation.h"
#include "engine/Bounce.h"
#include "engine/Devices.h"
#include "engine/Editing.h"
#include "engine/Export.h"
#include "engine/MidiLearn.h"
#include "engine/MixDevices.h"
#include "engine/Mixer.h"
#include "engine/Modulation.h"
#include "engine/Presets.h"
#include "engine/Racks.h"
#include "engine/Song.h"
#include "engine/SongParts.h"
#include "engine/Tracks.h"
#include "engine/UtilityPlugin.h"
#include "TestEngine.h"

namespace
{
namespace te = tracktion;
using wwd::SourceKind;

/** How loud each eighth of a second is, on the left. */
std::vector<float> eighths (const juce::File& file)
{
    std::vector<float> levels;
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatReader> reader (wav.createReaderFor (file.createInputStream().release(), true));
    if (reader == nullptr)
        return levels;
    juce::AudioBuffer<float> buffer ((int) reader->numChannels, 48000);
    reader->read (&buffer, 0, 48000, 0, true, true);
    for (int i = 0; i < 8; ++i)
        levels.push_back (buffer.getMagnitude (0, i * 6000 + 1500, 3000));
    return levels;
}

class SongSourcesTest final : public juce::UnitTest
{
public:
    SongSourcesTest() : UnitTest ("Modulation sources on Main reach the whole song", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::test::TestEngine t;
        auto edit = te::createEmptyEdit (t.engine, {});
        wwd::applySongDefaults (*edit);
        wwd::ensureMainChain (*edit);
        auto& main = wwd::mainTrack (*edit);
        auto& one = *te::getAudioTracks (*edit)[0];
        auto& two = *wwd::addAudioTrack (*edit);
        auto& volume = *wwd::faderOf (one)->volParam;
        auto& other = *wwd::faderOf (two)->volParam;
        const auto apply = [] (te::AutomatableParameter& p) { p.updateFromAutomationSources (wwd::modulationsOf (p)[0].source.modifier->getCurrentTime()); return p.getCurrentValue(); };

        beginTest ("Main takes every kind but Keys; all but its Follower reach any track");
        {
            for (const auto& type : wwd::sourceTypes())
            {
                const auto source = wwd::addSource (main, type.kind);
                expect (bool (source) == (type.kind != SourceKind::keys), type.name);
                if (! source)
                    continue;
                expect (source.kind() == type.kind && source.track() == &main, type.name);
                expectEquals (source.name(), juce::String (type.name) + " 1");
                const auto reaches = type.kind != SourceKind::follower;
                expect (wwd::canModulate (source, volume) == reaches && wwd::canModulate (source, other) == reaches, type.name);
                expect (wwd::canModulate (source, *wwd::faderOf (main)->volParam), type.name);
                const auto seen = wwd::sourcesFor (one);
                expect ((std::find (seen.begin(), seen.end(), source) != seen.end()) == reaches, type.name);
                wwd::removeSource (source);
                expect (wwd::sourcesOf (main).empty());
            }
        }

        beginTest ("A macro on Main moves two tracks by its knob, and what it moves is found again");
        {
            const auto macro = wwd::addSource (main, SourceKind::macro);
            auto& amount = *macro.controls().front().param;
            expectEquals ((int) macro.controls().size(), 1);
            wwd::setValue (volume, 0.5f);
            wwd::setValue (other, 0.5f);
            wwd::modulate (macro, volume, -0.25f);
            wwd::modulate (macro, other, 0.25f);
            wwd::setValue (amount, 1.0f);
            wwd::test::renderSecond (*edit);   // its level is worked out as the song plays
            expectWithinAbsoluteError (macro.level(), 1.0f, 0.001f);
            expectWithinAbsoluteError (apply (volume), 0.25f, 0.01f);
            expectWithinAbsoluteError (apply (other), 0.75f, 0.01f);
            expectEquals ((int) wwd::targetsOf (macro).size(), 2);
            expect (wwd::laneControls (*edit).contains (&amount));
            expectEquals (wwd::laneName (amount), juce::String ("Macro 1: Amount"));

            const auto lfo = wwd::addSource (main, SourceKind::lfo);
            wwd::modulate (lfo, amount, 0.1f);
            expect (wwd::targetsOf (lfo) == std::vector<te::AutomatableParameter*> { &amount }, "one of Main's moves another");
            expect (! wwd::canModulate (macro, *lfo.controls()[3].param), "not in a circle");
            edit->getUndoManager().beginNewTransaction();
            wwd::removeSource (macro);
            expect (wwd::modulationsOf (volume).empty() && wwd::modulationsOf (other).empty() && wwd::targetsOf (lfo).empty());
            wwd::undo (*edit);
            expect (wwd::modulationsOf (volume).size() == 1 && wwd::modulationsOf (other).size() == 1);
            for (const auto& source : wwd::sourcesOf (main))
                wwd::removeSource (source);
        }

        beginTest ("A track's source sent to Main keeps its settings, all it moves and what moves it; and comes back");
        {
            const auto steps = wwd::addSource (one, SourceKind::steps), macro = wwd::addSource (one, SourceKind::macro);
            steps.setName ("Pulse");
            auto* pattern = dynamic_cast<te::StepModifier*> (steps.modifier.get());
            pattern->setStep (3, 0.33f);
            wwd::setValue (*pattern->numStepsParam, 5.0f);
            wwd::setValue (*macro.macro, 0.8f);
            wwd::modulate (steps, volume, 0.4f);
            wwd::modulate (macro, *pattern->rateParam, 0.2f);
            expect (! wwd::canModulate (steps, other));
            expect (wwd::canMoveSource (steps, main) && ! wwd::canMoveSource (steps, two));
            edit->getUndoManager().beginNewTransaction();
            const auto colour = steps.colour();
            const auto there = wwd::moveSource (steps, main);
            expectEquals (there.colour(), colour);
            expect (there && there.reachesSong());
            expectEquals ((int) wwd::sourcesOf (one).size(), 0);
            expectEquals ((int) wwd::sourcesOf (main).size(), 2);
            expectEquals (there.name(), juce::String ("Pulse"));
            auto* moved = dynamic_cast<te::StepModifier*> (there.modifier.get());
            expectWithinAbsoluteError (moved->getStep (3), 0.33f, 0.001f);
            expectWithinAbsoluteError (wwd::baseValue (*moved->numStepsParam), 5.0f, 0.001f);
            const auto by = wwd::modulationsOf (volume), of = wwd::modulationsOf (*moved->rateParam);
            expect (by.size() == 1 && by[0].source == there && of.size() == 1 && of[0].source.kind() == SourceKind::macro);
            expectWithinAbsoluteError (by.empty() ? 0.0f : by[0].amount(), 0.4f, 0.001f);
            expectWithinAbsoluteError (of.empty() ? 0.0f : wwd::baseValue (*of[0].source.controls().front().param), 0.8f, 0.001f);

            wwd::modulate (there, other, 0.1f);
            expect (! wwd::canMoveSource (there, one), "it moves another track's too");
            wwd::stopModulating (there, other);
            const auto back = wwd::moveSource (there, one);
            expect (back.track() == &one && wwd::modulationsOf (volume).size() == 1);
            wwd::undo (*edit);
            expect (wwd::sourcesOf (main).empty() && wwd::sourcesOf (one).size() == 2 && wwd::modulationsOf (volume).size() == 1);
            for (const auto& source : wwd::sourcesOf (one))
                wwd::removeSource (source);
        }

        beginTest ("A controller mapped to a macro stays with it on Main, also in the song opened again");
        {
            const auto file = t.folder.getChildFile ("Learn").getChildFile ("Learn.wwdsong");
            const auto turned = [&] (wwd::Song& song)
            {
                auto& e = song.getEdit();
                const auto sources = wwd::sourcesOf (wwd::mainTrack (e));
                expectEquals ((int) sources.size(), 1);
                if (sources.empty())
                    return -1.0f;
                auto& amount = *sources[0].controls().front().param;
                expect (e.getParameterControlMappings().isParameterMapped (amount));
                e.getParameterControlMappings().sendChange (0x10000 + 21, 0.75f, 1);
                return wwd::baseValue (amount);
            };
            {
                wwd::Song song (t.engine, file);
                wwd::MidiLearn learn (song.getEdit());
                const auto macro = wwd::addSource (*te::getAudioTracks (song.getEdit()).getFirst(), SourceKind::macro);
                song.getEdit().state.getOrCreateChildWithName (te::IDs::CONTROLLERMAPPINGS, nullptr)
                    .addChild (te::createValueTree (te::IDs::MAP, te::IDs::id, 0x10000 + 21, te::IDs::channel, 1,
                                                    te::IDs::param, macro.macro->getFullName(), te::IDs::pluginID, macro.macro->getOwnerID()), -1, nullptr);
                wwd::moveSource (macro, wwd::mainTrack (song.getEdit()));
                expectWithinAbsoluteError (turned (song), 0.75f, 0.01f);
                wwd::setValue (*wwd::sourcesOf (wwd::mainTrack (song.getEdit()))[0].controls().front().param, 0.1f);
                expect (song.save());
            }
            wwd::Song song (t.engine, file);
            wwd::MidiLearn learn (song.getEdit());
            expectWithinAbsoluteError (turned (song), 0.75f, 0.01f);
        }

        beginTest ("Deleting a track leaves Main's source to the others; a rack on Main has macros; a preset takes the source along");
        {
            const auto lfo = wwd::addSource (main, SourceKind::lfo);
            auto* gone = wwd::addAudioTrack (*edit);
            auto device = wwd::createStock (*edit, "wwdFilter");
            wwd::insertDevice (one, device);
            wwd::modulate (lfo, *device->getAutomatableParameters()[0], 0.3f);
            wwd::modulate (lfo, *wwd::faderOf (*gone)->volParam, 0.3f);
            expectEquals ((int) wwd::targetsOf (lfo).size(), 2);
            wwd::deleteTracks (*edit, { gone });
            expectEquals ((int) wwd::targetsOf (lfo).size(), 1);

            auto held = wwd::createStock (*edit, "wwdFilter");
            wwd::insertDevice (main, held);
            const auto rack = wwd::makeRack (main, { held.get() });
            const auto macro = wwd::addMacro (main, rack);
            expect (macro && wwd::macrosOf (main, rack).size() == 1 && wwd::canModulate (macro, *held->getAutomatableParameters()[0]));

            auto filter = wwd::createStock (*edit, "wwdFilter");
            wwd::insertDevice (one, filter);
            const auto held1 = wwd::makeRack (one, { filter.get() });
            auto knob = wwd::addMacro (one, held1);
            for (auto* to : { &main, static_cast<te::Track*> (&one) })
            {
                knob = wwd::moveSource (knob, *to);
                const auto on = wwd::macrosOf (one, held1);
                expect (on.size() == 1 && on[0] == knob && knob.track() == to, "it stays on its rack's head");
            }
            wwd::unpackRack (one, held1);
            wwd::removeSource (knob);
            wwd::removeDevice (*filter);

            juce::String problem;
            const auto file = wwd::savePreset (wwd::deviceChain (one), t.folder.getChildFile ("Presets"), "Moved", problem);
            expectEquals (problem, juce::String());
            expectEquals (wwd::dropPreset (two, file), juce::String());
            const auto brought = wwd::sourcesOf (two);
            expect (brought.size() == 1 && brought[0].kind() == SourceKind::lfo && wwd::targetsOf (brought[0]).size() == 1);
            wwd::removeRack (main, rack);
            wwd::removeSource (lfo);
        }

        beginTest ("A track dragged in from another song brings the sources on Main that move it, and only those");
        {
            const auto file = t.folder.getChildFile ("From").getChildFile ("From.wwdsong");
            {
                wwd::Song from (t.engine, file);
                auto& e = from.getEdit();
                auto* track = te::getAudioTracks (e).getFirst();
                track->setName ("Moved");
                const auto macro = wwd::addSource (wwd::mainTrack (e), SourceKind::macro), lfo = wwd::addSource (wwd::mainTrack (e), SourceKind::lfo);
                wwd::addSource (wwd::mainTrack (e), SourceKind::random);
                wwd::modulate (macro, *wwd::faderOf (*track)->volParam, 0.3f);
                wwd::modulate (lfo, *macro.controls().front().param, 0.2f);
                expect (from.save());
            }
            const auto own = wwd::addSource (main, SourceKind::lfo);
            const auto listed = wwd::listSong (t.engine, wwd::readSong (t.engine, file), file);
            juce::String problem;
            edit->getUndoManager().beginNewTransaction();
            const auto made = wwd::bringTracks (*edit, listed.tracks[0].part, problem);
            expectEquals (problem, juce::String());
            expectEquals ((int) wwd::sourcesOf (main).size(), 3);
            const auto by = wwd::modulationsOf (*wwd::faderOf (*made[0])->volParam);
            expect (by.size() == 1 && by[0].source.kind() == SourceKind::macro && by[0].source.track() == &main);
            expect (! by.empty() && wwd::modulationsOf (*by[0].source.controls().front().param).size() == 1);
            wwd::undo (*edit);
            expectEquals ((int) wwd::sourcesOf (main).size(), 1);
            wwd::removeSource (own);
        }

        beginTest ("Stems and frozen files have Main's movement as the mix does, and not Main's devices; the song is as it was");
        {
            const auto tone = t.folder.getChildFile ("tone.wav");
            wwd::test::writeTone (tone);
            auto song = te::createEmptyEdit (t.engine, {});
            song->editFileRetriever = [file = t.folder.getChildFile ("song.wwdsong")] { return file; };   // a bounce writes beside it
            wwd::applySongDefaults (*song);
            wwd::ensureMainChain (*song);
            auto& track = *te::getAudioTracks (*song)[0];
            auto& mainOf = wwd::mainTrack (*song);
            te::insertWaveClip (track, "a", tone, { { te::TimePosition(), te::TimePosition::fromSeconds (1.0) }, {} }, te::DeleteExistingClips::no);
            auto gain = wwd::createStock (*song, wwd::UtilityPlugin::xmlTypeName), quiet = wwd::createStock (*song, wwd::UtilityPlugin::xmlTypeName);
            wwd::insertDevice (track, wwd::createStock (*song, wwd::LimiterPlugin::xmlTypeName));   // it delays, so the gain after it looks back in time
            wwd::insertDevice (track, gain);
            wwd::insertDevice (mainOf, quiet);
            wwd::setValue (*quiet->getAutomatableParameterByID ("gain"), -12.0f);
            const auto steps = wwd::addSource (mainOf, SourceKind::steps);   // eighths: a quarter of a second each
            wwd::modulate (steps, *gain->getAutomatableParameterByID ("gain"), -0.5f);

            std::atomic<float> progress { 0.0f };
            std::atomic<bool> cancel { false };
            const auto exported = [&] (bool stems)
            {
                const auto renders = wwd::exportRenders (*song, t.folder.getChildFile (stems ? "stems" : "mix"), "S", wwd::ExportRange::song, stems, 24, 48000.0);
                const te::Edit::ScopedRenderStatus status (*song, true);
                wwd::RenderBatch batch (renders);
                expectEquals (batch.run (progress, cancel), juce::String());
                return eighths (renders[0].destFile);
            };
            const auto before = song->getMasterPluginList().state.createCopy();
            gain->updateActiveParameters();   // which the app does a moment after
            const auto mix = exported (false), stem = exported (true);
            juce::File file;
            {
                wwd::TrackRender bounce (*song, { &track }, {}, 48000.0);
                const te::Edit::ScopedRenderStatus status (*song, true);
                wwd::RenderBatch batch (bounce.renders);
                expectEquals (batch.run (progress, cancel), juce::String());
                file = bounce.renders[0].destFile;
            }
            const auto frozen = eighths (file);
            expect (mix.size() == 8 && stem.size() == 8 && frozen.size() == 8);
            expect (quiet->isEnabled() && wwd::faderOf (mainOf)->isEnabled());
            expect (song->getMasterPluginList().state.isEquivalentTo (before), "the song is as it was");
            if (mix.size() == 8 && stem.size() == 8 && frozen.size() == 8)
            {
                expectGreaterThan (stem[3], stem[0] * 2.0f, "it moves");
                for (size_t i = 0; i < 8; ++i)
                {
                    expectWithinAbsoluteError (stem[i] / stem[3], mix[i] / mix[3], 0.02f);
                    expectWithinAbsoluteError (frozen[i] / frozen[3], mix[i] / mix[3], 0.02f);
                }
                expectGreaterThan (stem[3], mix[3] * 3.0f, "without Main's devices");
            }
        }
    }
};

SongSourcesTest songSourcesTest;
} // namespace
