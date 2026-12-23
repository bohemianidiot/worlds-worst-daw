#include "engine/Automation.h"
#include "engine/Mixer.h"
#include "engine/Modulation.h"
#include "engine/Song.h"
#include "engine/UtilityPlugin.h"
#include "TestEngine.h"

namespace
{
namespace te = tracktion;

class ModulationTest final : public juce::UnitTest
{
public:
    ModulationTest() : UnitTest ("Modulation: sources, amounts, macros", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::test::TestEngine t;
        auto edit = te::createEmptyEdit (t.engine, {});
        wwd::applySongDefaults (*edit);
        auto& track = *te::getAudioTracks (*edit)[0];
        auto& volume = *wwd::faderOf (track)->volParam;

        beginTest ("Every kind of source can be added, is named by number, and has controls");
        {
            for (const auto& type : wwd::sourceTypes())
            {
                const auto source = wwd::addSource (track, type.kind);
                expect (bool (source), type.name);
                expect (source.kind() == type.kind, type.name);
                expectEquals (source.name(), juce::String (type.name) + " 1");
                expect (! source.controls().empty(), type.name);
                expect (wwd::findSource (*edit, source.id()) == source, type.name);
            }
            expectEquals (wwd::addSource (track, wwd::SourceKind::lfo).name(), juce::String ("LFO 2"));
            expectEquals ((int) wwd::sourcesOf (track).size(), (int) wwd::sourceTypes().size() + 1);
            for (const auto& source : wwd::sourcesOf (track))
                wwd::removeSource (source);
            expect (wwd::sourcesOf (track).empty());
        }

        beginTest ("Controls say their values in words");
        {
            const auto lfo = wwd::addSource (track, wwd::SourceKind::lfo);
            juce::StringArray said;
            for (const auto& control : lfo.controls())
                said.add (control.name + " " + wwd::baseText (*control.param));
            expectEquals (said.joinIntoString (", "), juce::String ("Wave Sine, Restart With song, Speed 1 bar, Rate x 1.00, Start at 0%, Goes Both ways"));
            wwd::removeSource (lfo);
        }

        beginTest ("Only things on its own track, and the card shown is remembered");
        {
            const auto macro = wwd::addSource (track, wwd::SourceKind::macro);
            auto* other = wwd::addAudioTrack (*edit);
            expect (! wwd::canModulate (macro, *wwd::faderOf (*other)->volParam));
            expect (wwd::canModulate (macro, volume));
            wwd::setShownSource (track, macro.id());
            expect (wwd::shownSource (track) == macro);
            wwd::removeSource (macro);
            expect (! wwd::shownSource (track));
            edit->deleteTrack (other);
        }

        beginTest ("A macro moves a parameter by its amount; the control's own value stays put");
        {
            const auto macro = wwd::addSource (track, wwd::SourceKind::macro);
            wwd::setValue (volume, 0.5f);
            wwd::modulate (macro, volume, -0.25f);
            expectEquals ((int) wwd::modulationsOf (volume).size(), 1);
            wwd::setValue (*macro.macro, 1.0f);
            volume.updateFromAutomationSources ({});
            expectWithinAbsoluteError (volume.getCurrentValue(), 0.25f, 0.01f);
            expectWithinAbsoluteError (wwd::baseValue (volume), 0.5f, 0.001f);
            wwd::setAmount (wwd::modulationsOf (volume)[0], 0.5f);
            volume.updateFromAutomationSources ({});
            expectWithinAbsoluteError (volume.getCurrentValue(), 1.0f, 0.01f);

            edit->getUndoManager().beginNewTransaction();
            wwd::removeSource (macro);
            expect (wwd::modulationsOf (volume).empty());
            wwd::undo (*edit);
            expectEquals ((int) wwd::modulationsOf (volume).size(), 1);
            wwd::removeSource (wwd::sourcesOf (track)[0]);
        }

        beginTest ("A source can't move its own controls, directly or through another");
        {
            const auto a = wwd::addSource (track, wwd::SourceKind::lfo), b = wwd::addSource (track, wwd::SourceKind::lfo);
            auto& speedOfA = *a.controls()[3].param;
            auto& speedOfB = *b.controls()[3].param;
            expect (! wwd::canModulate (a, speedOfA));
            wwd::modulate (a, speedOfB);
            expectEquals ((int) wwd::modulationsOf (speedOfB).size(), 1);
            expect (! wwd::canModulate (b, speedOfA));
            wwd::modulate (b, speedOfA);
            expect (wwd::modulationsOf (speedOfA).empty());
            wwd::removeSource (a);
            wwd::removeSource (b);
        }

        beginTest ("A macro has an automation lane, found again by its id");
        {
            const auto macro = wwd::addSource (track, wwd::SourceKind::macro);
            const auto id = wwd::laneIdOf (*macro.macro);
            expect (id.isNotEmpty() && wwd::findLane (*edit, id) == macro.macro.get());
            expect (wwd::automatableParameters (track).contains (macro.macro.get()));
            expectEquals (wwd::laneName (*macro.macro), juce::String ("Macro 1"));
            wwd::removeSource (macro);
            expect (wwd::findLane (*edit, id) == nullptr);
        }

        beginTest ("A controller mapped to a macro moves that macro and no other, also after reading the song again");
        {
            auto& mappings = edit->getParameterControlMappings();
            wwd::removeSource (wwd::addSource (track, wwd::SourceKind::macro));
            const auto a = wwd::addSource (track, wwd::SourceKind::macro), gone = wwd::addSource (track, wwd::SourceKind::macro);
            wwd::removeSource (gone);
            const auto b = wwd::addSource (track, wwd::SourceKind::macro);
            // As Tracktion saves a learnt controller; it then finds the control by its name and owner.
            edit->state.getOrCreateChildWithName (te::IDs::CONTROLLERMAPPINGS, nullptr)
                .addChild (te::createValueTree (te::IDs::MAP, te::IDs::id, 0x10000 + 21, te::IDs::channel, 1,
                                                te::IDs::param, b.macro->getFullName(), te::IDs::pluginID, b.macro->getOwnerID()), -1, nullptr);
            mappings.loadFromEdit();
            expect (mappings.isParameterMapped (*b.macro));
            expect (! mappings.isParameterMapped (*a.macro));
            wwd::setValue (*a.macro, 0.5f);
            mappings.sendChange (0x10000 + 21, 0.75f, 1);
            expectWithinAbsoluteError (b.macro->getCurrentValue(), 0.75f, 0.01f);
            expectWithinAbsoluteError (a.macro->getCurrentValue(), 0.5f, 0.01f);
            wwd::removeSource (a);
            wwd::removeSource (b);
        }

        beginTest ("An LFO on the volume is heard in a render, and is still there after a save");
        {
            const auto file = t.folder.getChildFile ("Mod").getChildFile ("Mod.wwdsong");
            {
                wwd::Song song (t.engine, file);
                auto& first = *te::getAudioTracks (song.getEdit()).getFirst();
                const auto lfo = wwd::addSource (first, wwd::SourceKind::lfo);
                wwd::modulate (lfo, *wwd::faderOf (first)->volParam, 0.4f);
                expect (song.save());
            }
            wwd::Song song (t.engine, file);
            auto& first = *te::getAudioTracks (song.getEdit()).getFirst();
            const auto found = wwd::modulationsOf (*wwd::faderOf (first)->volParam);
            expectEquals ((int) found.size(), 1);
            if (! found.empty())
            {
                expectWithinAbsoluteError (found[0].amount(), 0.4f, 0.001f);
                expectEquals (found[0].source.name(), juce::String ("LFO 1"));
            }

            const auto tone = t.folder.getChildFile ("tone.wav");
            wwd::test::writeTone (tone);
            te::insertWaveClip (first, "a", tone, { { te::TimePosition(), te::TimePosition::fromSeconds (1.0) }, {} }, te::DeleteExistingClips::no);
            const auto out = t.folder.getChildFile ("mod.wav");
            juce::BigInteger bits;
            bits.setBit (te::getAllTracks (song.getEdit()).indexOf (&first));
            te::Renderer::renderToFile ("mod", out, song.getEdit(), { te::TimePosition(), te::TimePosition::fromSeconds (1.0) }, bits, true, true, {}, false);
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::AudioFormatReader> reader (wav.createReaderFor (out.createInputStream().release(), true));
            expect (reader != nullptr);
            if (reader != nullptr)
            {
                const auto part = (int) reader->lengthInSamples / 8;
                juce::AudioBuffer<float> buffer ((int) reader->numChannels, (int) reader->lengthInSamples);
                reader->read (&buffer, 0, buffer.getNumSamples(), 0, true, true);
                float low = 10.0f, high = 0.0f;
                for (int i = 0; i < 8; ++i)
                {
                    low = std::min (low, buffer.getMagnitude (0, i * part, part));
                    high = std::max (high, buffer.getMagnitude (0, i * part, part));
                }
                expectGreaterThan (high, low * 1.5f);
            }
        }
    }
};

ModulationTest modulationTest;
} // namespace
