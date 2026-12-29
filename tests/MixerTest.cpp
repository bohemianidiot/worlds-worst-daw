#include "engine/Bounce.h"
#include "engine/LoudnessMeter.h"
#include "engine/MixDevices.h"
#include "engine/Mixer.h"
#include "engine/SongPiece.h"
#include "engine/Tracks.h"
#include "engine/Song.h"
#include "TestEngine.h"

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

/** Test-only: a steady 1 kHz sine at -6 dBFS into the track. */
class ToneSource final : public te::Plugin
{
public:
    explicit ToneSource (te::PluginCreationInfo info) : te::Plugin (info) {}
    ~ToneSource() override { notifyListenersOfDeletion(); }
    static const char* xmlTypeName;
    juce::String getName() const override              { return "Tone"; }
    juce::String getPluginType() override              { return xmlTypeName; }
    juce::String getSelectableDescription() override   { return getName(); }
    int getNumOutputChannelsGivenInputs (int) override { return 2; }
    void initialise (const te::PluginInitialisationInfo&) override {}
    void deinitialise() override {}
    void applyToBuffer (const te::PluginRenderContext& fc) override
    {
        for (int i = 0; i < fc.bufferNumSamples; ++i, ++phase)
            for (int ch = 0; ch < 2; ++ch)
                fc.destBuffer->setSample (ch, fc.bufferStartSample + i,
                                          0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * 1000.0 * phase / testRate));
    }
private:
    juce::int64 phase = 0;
};
const char* ToneSource::xmlTypeName = "test-tone";


/** The peak a track's meter saw while `play` ran, in dB. */
float meteredPeak (te::Track& track, const std::function<void()>& play)
{
    te::LevelMeasurer::Client client;
    auto& measurer = wwd::meterOf (track)->measurer;
    measurer.addClient (client);
    play();
    measurer.removeClient (client);
    return client.getAndClearAudioLevel (0).dB;
}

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

        t.engine.getPluginManager().createBuiltInType<ImpulseSource>();
        t.engine.getPluginManager().createBuiltInType<ToneSource>();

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

        beginTest ("Undo restores exactly what a parameter plays");
        {
            auto& fader = *wwd::faderOf (track);
            auto& volume = *fader.volParam;
            const auto before = volume.getCurrentValue();
            wwd::ParameterGesture (volume).set (0.3141f);
            const auto moved = volume.getCurrentValue();
            expect (moved != before);

            wwd::undo (edit);
            expect (volume.getCurrentValue() == before, "bit for bit: " + juce::String (volume.getCurrentValue()));
            expect (volume.getCurrentBaseValue() == before);
            wwd::redo (edit);
            expect (volume.getCurrentValue() == moved);
            wwd::undo (edit);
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
            expect (plugins[plugins.size() - 2].get() == wwd::meterOf (main), "the meter reads after the fader");
            expect (plugins.getLast().get() == wwd::loudnessOf (edit), "and the loudness meter last");
            expect (song.save());

            wwd::Song reopened (t.engine, song.getFile());
            auto& reopenedMain = wwd::mainTrack (reopened.getEdit());
            expectEquals (reopenedMain.pluginList.size(), 4);
            expectEquals (wwd::deviceChain (reopenedMain).size(), 1);

            for (int i = 0; i < 4; ++i)
                wwd::insertDevice (reopenedMain, reopened.getEdit().getPluginCache().createNewPlugin (te::ReverbPlugin::xmlTypeName, {}));
            expectEquals (wwd::deviceChain (reopenedMain).size(), 5, "Main takes as many devices as a track");
        }

        beginTest ("Delay compensation: an impulse through a dry track and a limiter track lands on the same master sample");
        {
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
            add (*tracks[1], wwd::LimiterPlugin::xmlTypeName);
            expectWithinAbsoluteError (wwd::trackLatency (*tracks[1]), 0.0015, 1e-9);
            expectWithinAbsoluteError (wwd::compensatedLatency (*pdcEdit), 0.0015, 1e-9);
            {
                auto withMain = te::createEmptyEdit (t.engine, {});   // Main's devices delay everything on top
                wwd::ensureMainChain (*withMain);
                for (auto* track : { static_cast<te::Track*> (te::getAudioTracks (*withMain)[0]), &wwd::mainTrack (*withMain) })
                    wwd::insertDevice (*track, withMain->getPluginCache().createNewPlugin (wwd::LimiterPlugin::xmlTypeName, {}));
                expectWithinAbsoluteError (wwd::compensatedLatency (*withMain), 0.003, 1e-9);
            }

            const auto render = [&] { return wwd::test::renderSecond (*pdcEdit); };

            // Both impulses together: one spike, nothing earlier or later.
            const auto both = render();
            const auto at = firstNonSilent (both);
            expectEquals (at, 12000 + 72, "the dry track waits for the latency track");
            float elsewhere = 0.0f;
            for (int i = 0; i < both.getNumSamples(); ++i)
                if (i != at)
                    elsewhere = std::max (elsewhere, std::abs (both.getSample (0, i)));
            expect (elsewhere < 1.0e-4f, "the two impulses arrive on the same sample");

            // Each alone lands on that same sample.
            wwd::toggleMute (*tracks[1]);
            expectEquals (firstNonSilent (render()), at);
            wwd::toggleMute (*tracks[1]);
            wwd::toggleMute (*tracks[0]);
            expectEquals (firstNonSilent (render()), at);
        }
        beginTest ("Sends: a post send at 0 dB delivers the source to the bus; the fader silences a post send, not a pre send");
        {
            auto routed = te::createEmptyEdit (t.engine, {});
            routed->clickTrackEnabled = false;
            auto& source = *te::getAudioTracks (*routed)[0];
            wwd::insertDevice (source, routed->getPluginCache().createNewPlugin (ImpulseSource::xmlTypeName, {}));
            auto& bus = *wwd::addBus (*routed);
            expect (wwd::isBus (bus) && ! wwd::isBus (source));
            auto& send = *wwd::addSend (source, bus);
            expect (! wwd::isPreFader (send), "a new send is post-fader");
            expect (wwd::busOf (send) == &bus);
            expect (wwd::deviceChain (source).size() == 1 && wwd::deviceChain (bus).isEmpty(), "strips show sends and returns, not cards");

            const auto play = [&] { wwd::test::renderSecond (*routed); };
            const auto sourcePeak = meteredPeak (source, play);
            expect (sourcePeak > -1.0f);
            expectWithinAbsoluteError (meteredPeak (bus, play), sourcePeak, 0.1f);

            wwd::faderOf (source)->setVolumeDb (-100.0f);
            expect (meteredPeak (bus, play) < -90.0f, "post: the fader silences the send");
            wwd::setPreFader (send, true);
            expect (wwd::isPreFader (send));
            expect (meteredPeak (bus, play) > -1.0f, "pre: the send ignores the fader");

            wwd::undo (*routed);
            expect (! wwd::isPreFader (send), "pre/post is one undo step");
        }

        beginTest ("Inserts: devices and racks move and copy between tracks (mixer.md \"Inserts\")");
        {
            wwd::Song song (t.engine, t.folder.getChildFile ("Inserts").getChildFile ("Inserts.wwdsong"));
            auto& edit = song.getEdit();
            auto& keys = *wwd::addMidiTrack (edit, nullptr);
            auto& bass = *wwd::addMidiTrack (edit, nullptr);
            for (auto* t : { &keys, &bass })
                wwd::setInstrument (*t, wwd::createStock (edit, "wwdSynth"));
            const auto add = [&edit] (te::Track& t, const char* type) { return wwd::insertDevice (t, wwd::createStock (edit, type)); };
            const auto names = [] (te::Track& t)
            {
                juce::StringArray all;
                for (auto* p : wwd::deviceChain (t))
                    all.add (p->getName());
                return all.joinIntoString (" ");
            };
            auto* eq = add (keys, "wwdEq");
            auto* filter = add (keys, "wwdFilter");
            auto* delay = add (keys, "wwdDelay");
            auto* reverb = add (bass, "wwdReverb");
            const auto rack = wwd::makeRack (keys, { filter, delay });
            wwd::addMacro (keys, rack).macro->getCurve().addPoint (te::TimePosition::fromSeconds (1.0), 0.5f, 0.0f);
            auto& cutoff = *filter->getAutomatableParameters()[0];
            cutoff.getCurve().addPoint (te::TimePosition::fromSeconds (1.0), cutoff.getValueRange().getStart(), 0.0f);
            cutoff.getCurve().addPoint (te::TimePosition::fromSeconds (2.0), cutoff.getValueRange().getEnd(), 0.0f);
            const auto place = [&edit] (te::Track& from, juce::Array<te::Plugin*> which, const wwd::Rack& whole, te::Track& to, wwd::DevicePlace at, bool copy)
            {
                edit.getUndoManager().beginNewTransaction();
                return wwd::placeDevices (from, which, whole, to, at, copy);
            };

            // A rack, moved: whole, before the reverb, its automation with it; one undo step.
            const auto moved = place (keys, { filter, delay }, rack, bass, { reverb, {} }, false);
            expectEquals (names (keys), juce::String ("Synth EQ"));
            expectEquals (names (bass), juce::String ("Synth Filter Delay Reverb"));
            expect (moved.size() == 2 && bool (wwd::rackOf (*moved[0])) && wwd::rackOf (*moved[0]) == wwd::rackOf (*moved[1]) && wwd::racksOf (keys).empty());
            expectEquals (moved[0]->getAutomatableParameters()[0]->getCurve().getNumPoints(), 2);
            const auto macros = wwd::macrosOf (bass, wwd::rackOf (*moved[0]));
            expect (macros.size() == 1 && macros[0].macro->getCurve().getNumPoints() == 1, "a macro's automation too");
            wwd::undo (edit);
            expectEquals (names (keys), juce::String ("Synth EQ Filter Delay"));
            expectEquals (names (bass), juce::String ("Synth Reverb"));

            // A device, copied: the first stays, and the copy has no automation.
            auto* first = wwd::deviceChain (keys)[2];
            const auto copied = place (keys, { first }, {}, bass, {}, true);
            expectEquals (names (keys), juce::String ("Synth EQ Filter Delay"));
            expectEquals (names (bass), juce::String ("Synth Reverb Filter"));
            expect (copied.size() == 1 && copied[0]->getAutomatableParameters()[0]->getCurve().getNumPoints() == 0);

            // Along its own track, and to before all of them on Main, where there's no instrument.
            place (keys, { eq }, {}, keys, {}, false);
            expectEquals (names (keys), juce::String ("Synth Filter Delay EQ"));
            auto& main = wwd::mainTrack (edit);
            auto* limiter = add (main, "wwdLimiter");
            place (keys, { eq }, {}, main, { limiter, {} }, true);
            expectEquals (names (main), juce::String ("EQ Limiter"));

            // Before an instrument isn't an effect's place: as near as it can be. An instrument takes the other's.
            place (keys, { eq }, {}, bass, { wwd::deviceChain (bass)[0], {} }, true);
            expectEquals (names (bass), juce::String ("Synth EQ Reverb Filter"));
            auto* synth = wwd::deviceChain (keys)[0];
            expect (! wwd::canPlaceDevices (keys, { synth }, {}, main, {}, true), "no instrument on Main");
            expect (! wwd::canPlaceDevices (keys, { synth }, {}, keys, {}, true), "nor a second one on its own track");
            place (keys, { synth }, {}, bass, {}, false);
            expectEquals (names (keys), juce::String ("Filter Delay EQ"));
            expectEquals (names (bass), juce::String ("Synth EQ Reverb Filter"));

            const auto tone = t.folder.getChildFile ("Inserts").getChildFile ("tone.wav");
            wwd::test::writeTone (tone);
            wwd::freeze (bass, tone, {});
            expect (wwd::isFrozen (bass));
            expect (! wwd::canPlaceDevices (keys, { eq }, {}, bass, {}, false) && ! wwd::canPlaceDevices (bass, { wwd::deviceChain (bass)[1] }, {}, keys, {}, true), "a frozen track neither gives nor takes");
        }

        beginTest ("Solo: a soloed track's send bus stays audible");
        {
            auto routed = te::createEmptyEdit (t.engine, {});
            routed->clickTrackEnabled = false;
            wwd::ensureMainChain (*routed);
            auto& source = *te::getAudioTracks (*routed)[0];
            wwd::insertDevice (source, routed->getPluginCache().createNewPlugin (ImpulseSource::xmlTypeName, {}));
            auto& bus = *wwd::addBus (*routed);
            wwd::setPreFader (*wwd::addSend (source, bus), true);
            wwd::faderOf (source)->setVolumeDb (-100.0f);   // only the bus reaches Main
            auto& main = wwd::mainTrack (*routed);
            const auto play = [&] { wwd::test::renderSecond (*routed); };

            wwd::toggleSolo (source);
            expect (wwd::isSoloed (source) && ! source.isSolo (false), "the solo is ours, not Tracktion's");
            expect (meteredPeak (main, play) > -1.0f, "the bus a soloed track sends to is heard");
            wwd::toggleSolo (source);
            expect (meteredPeak (main, play) > -1.0f);
        }

        beginTest ("Solo: who is heard with solo, mute and buses in play");
        {
            // A and B go to Drums, Drums goes to Group; A sends to Verb; C goes to Main; D sends to Verb.
            auto mix = te::createEmptyEdit (t.engine, {});
            mix->ensureNumberOfAudioTracks (4);
            auto tracks = te::getAudioTracks (*mix);
            auto &a = *tracks[0], &b = *tracks[1], &c = *tracks[2], &d = *tracks[3];
            auto& drums = *wwd::addBus (*mix);
            auto& group = *wwd::addBus (*mix);
            auto& verb = *wwd::addBus (*mix);
            wwd::setOutput (a, &drums);
            wwd::setOutput (b, &drums);
            wwd::setOutput (drums, &group);
            wwd::addSend (a, verb);
            wwd::addSend (d, verb);

            const auto heard = [&] (std::initializer_list<te::Track*> expected, const juce::String& why)
            {
                juce::Array<te::Track*> want (expected);
                juce::StringArray got;
                for (auto* track : te::getAudioTracks (*mix))
                {
                    const bool isHeard = track->shouldBePlayed();   // Tracktion's own verdict, which the graph plays
                    if (isHeard)
                        got.add (track->getName());
                    expect (isHeard == want.contains (track), why + ": " + got.joinIntoString (", "));
                }
            };

            heard ({ &a, &b, &c, &d, &drums, &group, &verb }, "no solo: everyone");

            wwd::toggleSolo (a);
            heard ({ &a, &drums, &group, &verb }, "a soloed track: it, its buses down to Main, and its send's bus");

            wwd::toggleSolo (c);
            heard ({ &a, &c, &drums, &group, &verb }, "two soloed tracks add up");
            wwd::toggleSolo (c);
            wwd::toggleSolo (a);

            wwd::toggleSolo (group);
            heard ({ &a, &b, &drums, &group, &verb }, "a soloed bus brings its own tracks, through other buses, and their sends");
            wwd::toggleSolo (group);

            wwd::toggleSolo (verb);
            heard ({ &verb }, "a track that only sends to a soloed bus isn't heard (its dry signal would be)");
            wwd::toggleSolo (verb);

            wwd::toggleSolo (a);
            wwd::toggleMute (drums);
            heard ({ &group, &verb }, "a muted bus silences itself and what goes into it, solo or not");
            wwd::toggleMute (drums);
            wwd::toggleMute (a);
            heard ({ &drums, &group, &verb }, "mute beats solo on the track itself");
            wwd::toggleMute (a);
            wwd::toggleSolo (a);

            wwd::setOutput (c, &drums);   // a routing change: the song's watcher would run this
            wwd::toggleSolo (drums);
            heard ({ &a, &b, &c, &drums, &group, &verb }, "solo follows routing changes");
        }

        beginTest ("Solo: songs from before 9.0 keep their mute and solo");
        {
            auto mix = te::createEmptyEdit (t.engine, {});
            mix->ensureNumberOfAudioTracks (3);
            auto tracks = te::getAudioTracks (*mix);
            tracks[0]->setSolo (true);   // how they were stored
            tracks[1]->setMute (true);
            wwd::adoptMuteAndSolo (*mix);
            expect (wwd::isSoloed (*tracks[0]) && ! wwd::isSoloed (*tracks[1]) && wwd::isMuted (*tracks[1]));
            expect (tracks[0]->shouldBePlayed() && ! tracks[1]->shouldBePlayed() && ! tracks[2]->shouldBePlayed());

            wwd::toggleSolo (*tracks[0]);
            wwd::adoptMuteAndSolo (*mix);   // a second open doesn't read Tracktion's flags (they're ours now)
            expect (! wwd::isSoloed (*tracks[0]) && ! wwd::isMuted (*tracks[2]), "adopted once");
            expect (tracks[2]->shouldBePlayed() && ! tracks[1]->shouldBePlayed());
        }

        beginTest ("Outputs: a track can go to a bus, never into a loop; a bus device goes after the return");
        {
            auto routed = te::createEmptyEdit (t.engine, {});
            routed->clickTrackEnabled = false;
            auto& source = *te::getAudioTracks (*routed)[0];
            wwd::insertDevice (source, routed->getPluginCache().createNewPlugin (ImpulseSource::xmlTypeName, {}));
            auto& bus1 = *wwd::addBus (*routed);
            auto& bus2 = *wwd::addBus (*routed);
            expectEquals (bus2.getName(), juce::String ("Bus 2"));

            const auto direct = wwd::test::renderSecond (*routed).getMagnitude (0, 0, 48000);
            wwd::setOutput (source, &bus1);
            expect (wwd::outputOf (source) == &bus1);
            expect (meteredPeak (bus1, [&] { wwd::test::renderSecond (*routed); }) > -1.0f, "the bus receives the track");
            expectWithinAbsoluteError (wwd::test::renderSecond (*routed).getMagnitude (0, 0, 48000), direct, direct * 0.02f,
                                       "through the bus, Main hears the track once, not twice");
            expect (wwd::busesFor (bus1).contains (&bus2));
            wwd::setOutput (bus1, &bus2);
            expect (! wwd::busesFor (bus2).contains (&bus1), "bus 2 can't feed bus 1, which feeds it");
            expect (wwd::feeds (source, bus2));

            auto* eq = wwd::insertDevice (bus1, routed->getPluginCache().createNewPlugin (wwd::EqPlugin::xmlTypeName, {}));
            expect (bus1.pluginList.indexOf (eq) == 1, "after the Aux Return");
        }

        beginTest ("Deleting a bus sends its tracks back to Main and drops the sends to it, in one undo step");
        {
            auto routed = te::createEmptyEdit (t.engine, {});
            routed->ensureNumberOfAudioTracks (2);
            auto& source = *te::getAudioTracks (*routed)[0];
            auto& sender = *te::getAudioTracks (*routed)[1];
            auto* bus = wwd::addBus (*routed);
            wwd::setOutput (source, bus);
            wwd::addSend (sender, *bus);
            wwd::undo (*routed);
            expectEquals (wwd::sendsOf (sender).size(), 0, "adding a send is one undo step");
            wwd::redo (*routed);

            wwd::setOutput (source, nullptr);
            wwd::undo (*routed);
            expect (wwd::outputOf (source) == bus, "an output change is one undo step");

            wwd::deleteTrack (*bus);
            expect (wwd::outputOf (source) == nullptr);
            expectEquals (wwd::sendsOf (sender).size(), 0);
            routed->getUndoManager().beginNewTransaction();   // adding a track joins the caller's step
            expectEquals (wwd::addBus (*routed)->getName(), juce::String ("Bus 1"), "the name is free again");
            wwd::undo (*routed);   // the new bus
            wwd::undo (*routed);   // the delete
            auto* restored = te::getAudioTracks (*routed).getLast();
            expect (wwd::isBus (*restored) && wwd::outputOf (source) == restored && wwd::sendsOf (sender).size() == 1);
        }

        beginTest ("Routing round-trip: outputs, sends, bus flags and colours survive save and open");
        {
            const auto file = t.folder.getChildFile ("Routing").getChildFile ("Routing.wwdsong");
            {
                wwd::Song saved (t.engine, file);
                auto& e = saved.getEdit();
                auto& source = *te::getAudioTracks (e)[0];
                expectEquals (wwd::colourIndex (*te::getAudioTracks (e)[1]), 1, "new songs' tracks take palette colours in turn");
                auto& bus = *wwd::addBus (e);
                wwd::setOutput (source, &bus);
                auto& send = *wwd::addSend (*te::getAudioTracks (e)[1], bus);
                wwd::setPreFader (send, true);
                send.setGainDb (-6.0f);
                wwd::setColours ({ &bus }, 5);
                expect (saved.save());
            }

            wwd::Song reopened (t.engine, file);
            const auto tracks = te::getAudioTracks (reopened.getEdit());
            auto& bus = *tracks[2];
            expect (wwd::isBus (bus));
            expectEquals (wwd::colourIndex (bus), 5);
            expect (wwd::outputOf (*tracks[0]) == &bus);
            const auto sends = wwd::sendsOf (*tracks[1]);
            expectEquals (sends.size(), 1);
            expect (wwd::busOf (*sends[0]) == &bus && wwd::isPreFader (*sends[0]));
            expectWithinAbsoluteError (sends[0]->getGainDb(), -6.0f, 0.01f);
        }

        beginTest ("Sidechain: a compressor keyed from another track reacts to it, not to its own input");
        {
            auto keyedEdit = te::createEmptyEdit (t.engine, {});
            keyedEdit->clickTrackEnabled = false;
            keyedEdit->ensureNumberOfAudioTracks (2);
            auto& source = *te::getAudioTracks (*keyedEdit)[0];
            auto& target = *te::getAudioTracks (*keyedEdit)[1];
            wwd::insertDevice (source, keyedEdit->getPluginCache().createNewPlugin (ToneSource::xmlTypeName, {}));
            auto& comp = dynamic_cast<wwd::CompressorPlugin&> (
                *wwd::insertDevice (target, keyedEdit->getPluginCache().createNewPlugin (wwd::CompressorPlugin::xmlTypeName, {})));
            comp.threshold->setParameter (-30.0f, juce::dontSendNotification);
            expect (comp.canSidechain());

            // As in the app: the song is already playing when the source is picked, so the graph rebuild finds the
            // compressor initialised and only calls initialiseWithoutStopping.
            comp.baseClassInitialise ({ {}, testRate, 256 });

            wwd::test::renderSecond (*keyedEdit);
            expectWithinAbsoluteError (comp.getGainReduction(), 0.0f, 0.01f, "unkeyed, its silent input never compresses");

            expect (wwd::sidechainSources (comp).contains (&source) && ! wwd::sidechainSources (comp).contains (&target));
            wwd::setSidechain (comp, &source);
            expect (wwd::sidechainOf (comp) == &source);
            wwd::test::renderSecond (*keyedEdit);
            expect (comp.getGainReduction() > 10.0f, "keyed by a -6 dBFS tone against -30 dB, picked while playing");
            comp.baseClassDeinitialise();

            keyedEdit->getUndoManager().beginNewTransaction();   // adding a track joins the caller's step
            wwd::setOutput (target, wwd::addBus (*keyedEdit));
            auto& bus = *te::getAudioTracks (*keyedEdit).getLast();
            expect (wwd::feeds (source, target), "a sidechain counts as feeding");
            expect (! wwd::sidechainSources (comp).contains (&bus), "a device can't be keyed from a bus its own track feeds");

            wwd::undo (*keyedEdit);   // the output
            wwd::setSidechain (comp, nullptr);
            wwd::undo (*keyedEdit);
            expect (wwd::sidechainOf (comp) == &source, "picking a source is one undo step");

            wwd::deleteTrack (source);
            expect (! comp.getSidechainSourceID().isValid(), "deleting the source unkeys the device");
            wwd::undo (*keyedEdit);
            expect (comp.getSidechainSourceID() == source.itemID, "and undo keys it again");
        }
    }
};

static MixerTest mixerTest;
} // namespace
