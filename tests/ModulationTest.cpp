#include "engine/Automation.h"
#include "engine/MidiLearn.h"
#include "engine/Mixer.h"
#include "engine/Modulation.h"
#include "engine/Song.h"
#include "engine/UtilityPlugin.h"
#include "ui/Knob.h"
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

        beginTest ("Map to...: lit on what it can move, a click connects once and leaves the value, Shift goes on, Esc ends it");
        {
            const auto lfo = wwd::addSource (track, wwd::SourceKind::lfo), macro = wwd::addSource (track, wwd::SourceKind::macro);
            auto& elsewhere = *wwd::faderOf (*wwd::addAudioTrack (*edit))->volParam;
            expect (wwd::ControlLearn::of (*edit) == nullptr);
            wwd::ControlLearn learn (*edit);
            wwd::MapSpot onVolume (volume), onElsewhere (elsewhere), onItself (*lfo.controls()[0].param);
            const auto look = [&] { for (auto* spot : { &onVolume, &onElsewhere, &onItself }) spot->refresh(); };
            look();
            expect (! onVolume.isVisible() && ! onVolume.choose (false));

            int heard = 0;
            const auto start = [&] (const wwd::ModSource& s) { wwd::startMapping (s, [&heard] (const wwd::ModSource&, te::AutomatableParameter&) { ++heard; }); look(); };
            start (lfo);
            expect (learn.mapping() == lfo.id() && onVolume.isVisible() && ! onElsewhere.isVisible() && ! onItself.isVisible());
            const auto was = wwd::baseValue (volume);
            volume.setParameter (was * 0.5f, juce::sendNotification);   // turning one of ours isn't a click
            volume.setParameter (was, juce::sendNotification);
            expect (learn.mapping().isNotEmpty() && wwd::modulationsOf (volume).empty());
            expect (onVolume.choose (true) && learn.mapping() == lfo.id());
            expect (onVolume.choose (false) && learn.mapping().isEmpty() && ! onVolume.isVisible());
            expectEquals (heard, 2);
            expectEquals ((int) wwd::modulationsOf (volume).size(), 1);   // it moved that already
            expectWithinAbsoluteError (wwd::modulationsOf (volume)[0].amount(), wwd::firstAmount, 1.0e-6f);
            expectWithinAbsoluteError (wwd::baseValue (volume), was, 1.0e-6f);

            start (lfo);
            start (macro);   // the last one asked for is the one that waits
            expect (learn.mapping() == macro.id());
            expect (learn.cancelMapping() && ! learn.cancelMapping());
            learn.start (wwd::ControlLearn::automate, { &volume }, [] (te::AutomatableParameter&) {});
            look();
            expect (! learn.cancelMapping() && ! onVolume.isVisible());   // Automate a control is its own
            learn.stop();
            start (macro);
            wwd::removeSource (macro);
            look();
            expect (! onVolume.isVisible() && ! onVolume.choose (false));
            learn.stop();
            wwd::removeSource (lfo);
        }

        beginTest ("How far, as typed and read");
        {
            expectWithinAbsoluteError (wwd::parseAmount ("-40 %").value_or (9.0f), -0.4f, 1.0e-6f);
            expectWithinAbsoluteError (wwd::parseAmount ("+250").value_or (9.0f), 1.0f, 1.0e-6f);
            expect (! wwd::parseAmount ("far") && ! wwd::parseAmount (""));
            expectEquals (wwd::percentText (0.25f), juce::String ("+25%"));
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
            wwd::MidiLearn learn (*edit);
            wwd::modulate (a, *b.macro, 0.2f);   // moves it as the controller does
            b.macro->updateFromAutomationSources ({});
            b.macro->getCurve().addPoint ({}, 0.1f, 0.0f);
            mappings.sendChange (0x10000 + 21, 0.75f, 1);
            expectWithinAbsoluteError (wwd::baseValue (*b.macro), 0.75f, 0.01f);
            expectWithinAbsoluteError (b.macro->getCurve().getPointValue (0), 0.75f, 0.01f, "not with the modulation in it");
            expectWithinAbsoluteError (a.macro->getCurrentValue(), 0.5f, 0.01f);
            wwd::removeSource (a);
            wwd::removeSource (b);
        }

        beginTest ("Undo and redo return a modulated knob, a macro and a source's controls to what the hand set");
        {
            auto& um = edit->getUndoManager();
            const auto macro = wwd::addSource (track, wwd::SourceKind::macro);
            const auto lfo = wwd::addSource (track, wwd::SourceKind::lfo);
            auto& volume = *wwd::faderOf (track)->volParam;
            auto& rate = *dynamic_cast<te::LFOModifier&> (*lfo.modifier).rateParam;
            wwd::setValue (*macro.macro, 1.0f);
            wwd::setValue (volume, 0.9f);
            wwd::modulate (macro, volume, 0.25f);   // plays at its most: what's saved must still be 0.9
            volume.updateFromAutomationSources ({});
            expectWithinAbsoluteError (volume.getCurrentValue(), 1.0f, 0.001f);
            um.beginNewTransaction();
            wwd::setValue (volume, 0.8f);
            wwd::setValue (rate, 3.0f);
            wwd::undo (*edit);
            expectWithinAbsoluteError (wwd::baseValue (volume), 0.9f, 0.001f);
            expectWithinAbsoluteError (rate.getCurrentValue(), 1.0f, 0.001f);
            wwd::redo (*edit);
            expectWithinAbsoluteError (wwd::baseValue (volume), 0.8f, 0.001f);
            expectWithinAbsoluteError (rate.getCurrentValue(), 3.0f, 0.001f);
            um.beginNewTransaction();
            wwd::setValue (*macro.macro, 0.2f);
            wwd::undo (*edit);
            expectWithinAbsoluteError (macro.macro->getCurrentValue(), 1.0f, 0.001f);
            wwd::removeSource (macro);
            wwd::removeSource (lfo);
        }

        beginTest ("A first macro undone, then another added: it's in the song and works");
        {
            auto fresh = te::createEmptyEdit (t.engine, {});
            fresh->ensureNumberOfAudioTracks (1);
            auto& own = *te::getAudioTracks (*fresh).getFirst();
            fresh->getUndoManager().beginNewTransaction();
            wwd::addSource (own, wwd::SourceKind::macro);
            wwd::undo (*fresh);
            expect (wwd::sourcesOf (own).empty());
            fresh->getUndoManager().beginNewTransaction();
            const auto again = wwd::addSource (own, wwd::SourceKind::macro);
            expect (again.track() == &own && wwd::canModulate (again, *wwd::faderOf (own)->volParam));
            expect (again.macro->state.isAChildOf (fresh->state));
        }

        beginTest ("A macro another source moves saves its own setting");
        {
            const auto file = t.folder.getChildFile ("Moved").getChildFile ("Moved.wwdsong");
            {
                wwd::Song song (t.engine, file);
                auto& first = *te::getAudioTracks (song.getEdit()).getFirst();
                const auto a = wwd::addSource (first, wwd::SourceKind::macro), b = wwd::addSource (first, wwd::SourceKind::macro);
                wwd::setValue (*a.macro, 1.0f);
                wwd::setValue (*b.macro, 0.3f);
                wwd::modulate (a, *b.macro, 0.4f);
                b.macro->updateFromAutomationSources ({});
                expectWithinAbsoluteError (b.macro->getCurrentValue(), 0.7f, 0.001f);
                expect (song.save());
            }
            wwd::Song song (t.engine, file);
            const auto sources = wwd::sourcesOf (*te::getAudioTracks (song.getEdit()).getFirst());
            expect (sources.size() == 2);
            if (sources.size() == 2)
                expectWithinAbsoluteError (wwd::baseValue (*sources[1].macro), 0.3f, 0.001f);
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
