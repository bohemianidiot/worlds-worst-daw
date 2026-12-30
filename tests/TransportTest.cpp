#include "engine/AppSettings.h"
#include "engine/Song.h"
#include "engine/Transport.h"
#include "engine/Timeline.h"
#include "TestEngine.h"
#include <tracktion_engine/testing/tracktion_EnginePlayer.h>

namespace
{
namespace te = tracktion;
using wwd::test::TestEngine;
using namespace std::literals;

std::unique_ptr<te::Edit> newSong (te::Engine& engine)
{
    auto edit = te::createEmptyEdit (engine, {});
    wwd::applySongDefaults (*edit);
    return edit;
}

constexpr double sampleRate = 48000.0;

te::HostedAudioDeviceInterface::Parameters playerParams()
{
    te::HostedAudioDeviceInterface::Parameters p;
    p.sampleRate = sampleRate;
    p.blockSize = 256;
    return p;
}

struct Onset
{
    int sample;
    float peak;
};

// Start of each click: the first non-silent sample after at least 2000 silent ones.
std::vector<Onset> findOnsets (const float* data, int numSamples)
{
    constexpr float threshold = 1.0e-4f;   // the true start of the click, not where it gets loud
    constexpr int quietGap = 2000, peakWindow = 2000;
    std::vector<Onset> onsets;
    int lastLoud = -quietGap;

    for (int i = 0; i < numSamples; ++i)
    {
        if (std::abs (data[i]) < threshold)
            continue;

        if (i - lastLoud >= quietGap)
        {
            float peak = 0.0f;

            for (int j = i; j < std::min (numSamples, i + peakWindow); ++j)
                peak = std::max (peak, std::abs (data[j]));

            onsets.push_back ({ i, peak });
        }

        lastLoud = i;
    }

    return onsets;
}

class ClickTimingTest final : public juce::UnitTest
{
public:
    ClickTimingTest() : UnitTest ("Transport: click timing", "WorldsWorstDAW") {}

    void runTest() override
    {
        TestEngine t;
        checkClicks (t, 120.0, 4, "120 BPM in 4/4");
        checkClicks (t, 120.0, 3, "120 BPM in 3/4");
        checkClicks (t, 97.5, 4, "97.5 BPM in 4/4");

        beginTest ("Click off: silent");
        auto edit = newSong (t.engine);
        edit->clickTrackEnabled = false;
        auto output = render (*edit, 2 * 4 * 24000);
        expectEquals (output.getMagnitude (0, 0, output.getNumSamples()), 0.0f);
    }

private:
    juce::AudioBuffer<float> render (te::Edit& edit, int numSamples)
    {
        auto player = te::test_utilities::createEnginePlayer (edit, playerParams());
        player->process (numSamples);
        auto output = player->getOutput();
        juce::AudioBuffer<float> copy (1, numSamples);
        copy.copyFrom (0, 0, output.getChannel (0).data.data, numSamples);
        edit.getTransport().stop (false, false);
        return copy;
    }

    void checkClicks (TestEngine& t, double bpm, int beatsPerBar, const juce::String& name)
    {
        beginTest (name + ": clicks land on every beat, accented on beat 1");

        auto edit = newSong (t.engine);
        edit->tempoSequence.getTempo (0)->setBpm (bpm);
        edit->tempoSequence.getTimeSig (0)->setStringTimeSig (juce::String (beatsPerBar) + "/4");
        wwd::applyTempoMap (*edit);   // not left queued: a rebuild landing mid-render made this test flaky (9.3)

        const double samplesPerBeat = sampleRate * 60.0 / bpm;
        const int numBeats = 2 * beatsPerBar;
        const auto output = render (*edit, (int) std::ceil (numBeats * samplesPerBeat));
        const auto onsets = findOnsets (output.getReadPointer (0), output.getNumSamples());

        expectEquals ((int) onsets.size(), numBeats, "number of clicks");

        for (int beat = 0; beat < std::min (numBeats, (int) onsets.size()); ++beat)
        {
            const auto expected = juce::roundToInt (beat * samplesPerBeat);
            expect (std::abs (onsets[(size_t) beat].sample - expected) <= 1,
                    "beat " + juce::String (beat) + ": click at " + juce::String (onsets[(size_t) beat].sample)
                        + ", expected " + juce::String (expected));

            // Beat 1 of every bar is the high click; compare against the first beat and the plain beat after it.
            if (beat % beatsPerBar == 0)
                expect (onsets[(size_t) beat].peak > onsets[1].peak,
                        "beat " + juce::String (beat) + " should be accented");
            else
                expect (onsets[(size_t) beat].peak < onsets[0].peak,
                        "beat " + juce::String (beat) + " should be quieter than beat 1");
        }
    }
};

class MidiSynthTest final : public juce::UnitTest
{
public:
    MidiSynthTest() : UnitTest ("Transport: Vital on a MIDI track makes sound", "WorldsWorstDAW") {}

    void runTest() override
    {
        beginTest ("A note on a Vital track renders audio");
        TestEngine t;
        const auto vital = wwd::test::findVital (t.engine);
        if (! vital)
        {
            logMessage ("Vital isn't installed here; skipped");
            return;
        }

        auto edit = newSong (t.engine);
        edit->clickTrackEnabled = false;
        auto* track = wwd::addMidiTrack (*edit, wwd::createHosted (*edit, *vital));
        expect (! track->pluginList.getPluginsOfType<te::ExternalPlugin>().getFirst()->isMissing());
        auto clip = track->insertMIDIClip (te::TimeRange (te::TimePosition(), te::TimeDuration::fromSeconds (2.0)), nullptr);
        expect (clip != nullptr);
        clip->getSequence().addNote (60, te::BeatPosition(), te::BeatDuration::fromBeats (2.0), 100, 0, nullptr);

        auto player = te::test_utilities::createEnginePlayer (*edit, playerParams());
        player->process ((int) sampleRate);
        auto output = player->getOutput();
        float peak = 0.0f;
        for (int i = 0; i < (int) sampleRate; ++i)
            peak = std::max (peak, std::abs (output.getChannel (0).data.data[i]));
        edit->getTransport().stop (false, false);
        expect (peak > 0.01f, "peak " + juce::String (peak));
    }
};

class StopBehaviourTest final : public juce::UnitTest
{
public:
    StopBehaviourTest() : UnitTest ("Transport: stop behaviour", "WorldsWorstDAW") {}

    void runTest() override
    {
        TestEngine t;
        auto edit = newSong (t.engine);
        auto player = te::test_utilities::createEnginePlayer (*edit, playerParams());
        auto& tc = edit->getTransport();
        tc.stop (false, false);   // createEnginePlayer starts playback; start from stopped
        wwd::Recorder recorder (*edit);
        wwd::Transport transport (*edit, *t.storage, recorder);

        const auto playFrom2sAndMoveTo5s = [&]
        {
            tc.setPosition (2s);
            transport.play();
            player->process (4096);
            tc.setPosition (5s);
            transport.stop();
        };

        beginTest ("Return to where Play began");
        t.storage->set (wwd::settings::stopBehaviour, wwd::StopBehaviour::returnToPlayStart);
        playFrom2sAndMoveTo5s();
        expect (! transport.isPlaying());
        expectWithinAbsoluteError (tc.getPosition().inSeconds(), 2.0, 0.001);

        beginTest ("Stay where stopped; Stop again goes to the start");
        t.storage->set (wwd::settings::stopBehaviour, wwd::StopBehaviour::stayWhereStopped);
        playFrom2sAndMoveTo5s();
        expectWithinAbsoluteError (tc.getPosition().inSeconds(), 5.0, 0.001);
        transport.stop();
        expectWithinAbsoluteError (tc.getPosition().inSeconds(), 0.0, 0.001);

        beginTest ("Return to the start");
        t.storage->set (wwd::settings::stopBehaviour, wwd::StopBehaviour::returnToStart);
        playFrom2sAndMoveTo5s();
        expectWithinAbsoluteError (tc.getPosition().inSeconds(), 0.0, 0.001);
        expect (t.storage->get (wwd::settings::stopBehaviour) == wwd::StopBehaviour::returnToStart, "kept in the settings file");

        beginTest ("Tap tempo: from the fourth tap the tempo follows, to one decimal, one undo step for the run");
        {
            const auto before = wwd::tempoAt (*edit, {});
            for (const auto at : { 10.0, 10.5, 11.0 })
                transport.tapTempo (at);
            expectEquals (transport.tapCount (11.0), 3);
            expectWithinAbsoluteError (wwd::tempoAt (*edit, {}), before, 0.001);
            transport.tapTempo (11.5);
            expectWithinAbsoluteError (wwd::tempoAt (*edit, {}), 120.0, 0.001);
            for (const auto at : { 20.0, 20.4, 20.8, 21.2, 21.6 })   // after a pause, a new run
            {
                edit->getUndoManager().beginNewTransaction();   // as the engine's timer does between taps
                transport.tapTempo (at);
            }
            expectWithinAbsoluteError (wwd::tempoAt (*edit, {}), 150.0, 0.001);
            edit->getUndoManager().undo();
            expectWithinAbsoluteError (wwd::tempoAt (*edit, {}), 120.0, 0.001);

            wwd::TapTempo taps;   // a run whose first tempo changes nothing leaves an earlier run's step alone
            int value = 0;
            for (const auto at : { 30.0, 30.5, 31.0, 31.5 })
                taps.tap (at);
            const auto name = te::getAudioTracks (*edit)[0]->getName();
            wwd::setTapped (*edit, taps, 31.5, "Tap", [&] { te::getAudioTracks (*edit)[0]->setName ("Earlier"); });
            wwd::TapTempo later;
            for (const auto at : { 40.0, 40.5, 41.0, 41.5 })
                later.tap (at);
            wwd::setTapped (*edit, later, 41.5, "Tap", [&] { ++value; });
            later.tap (42.0);
            wwd::setTapped (*edit, later, 42.0, "Tap", [&] { ++value; });
            expectEquals (te::getAudioTracks (*edit)[0]->getName(), juce::String ("Earlier"));
            expectEquals (value, 2);
            edit->getUndoManager().undo();
            expectEquals (te::getAudioTracks (*edit)[0]->getName(), name);
        }

        beginTest ("Home goes to the start, stopped or playing; Stop then returns there");
        t.storage->set (wwd::settings::stopBehaviour, wwd::StopBehaviour::returnToPlayStart);
        tc.setPosition (3s);
        transport.jumpTo ({});
        expectWithinAbsoluteError (tc.getPosition().inSeconds(), 0.0, 0.001);
        tc.setPosition (2s);
        transport.play();
        player->process (4096);
        transport.jumpTo ({});
        expect (transport.isPlaying());
        expect (tc.getPosition().inSeconds() < 0.2);
        player->process (4096);
        transport.stop();
        expectWithinAbsoluteError (tc.getPosition().inSeconds(), 0.0, 0.001);
    }
};

class ArmTest final : public juce::UnitTest
{
public:
    ArmTest() : UnitTest ("Song: arming one track or several", "WorldsWorstDAW") {}

    void runTest() override
    {
        // Each step clicks track `clicked` of three (a, b, c) and shows what's armed after.
        auto armed = std::vector<bool> (3, false);
        const auto click = [&] (size_t clicked, bool adding)
        {
            armed = wwd::armedAfterClick (armed, clicked, adding);
            return juce::String (armed[0] ? "a" : "") + (armed[1] ? "b" : "") + (armed[2] ? "c" : "");
        };

        beginTest ("A click arms only that track");
        expectEquals (click (0, false), juce::String ("a"));
        expectEquals (click (1, false), juce::String ("b"));

        beginTest ("Ctrl-click adds and removes, leaving the rest");
        expectEquals (click (2, true), juce::String ("bc"));
        expectEquals (click (0, true), juce::String ("abc"));
        expectEquals (click (0, true), juce::String ("bc"));

        beginTest ("A click on one of several armed arms it alone; on the only one, disarms it");
        expectEquals (click (1, false), juce::String ("b"));
        expectEquals (click (1, false), juce::String());
    }
};

class LoopTest final : public juce::UnitTest
{
public:
    LoopTest() : UnitTest ("Loop: default range, on and off, saved with the song", "WorldsWorstDAW") {}

    void runTest() override
    {
        TestEngine t;
        const auto file = t.folder.getChildFile ("Songs/Loop/Loop.wwdsong");
        {
            wwd::Song song (t.engine, file);
            auto& edit = song.getEdit();
            auto& transport = edit.getTransport();

            beginTest ("Turning Loop on with no range loops 4 bars from the playhead's bar");
            transport.setPosition (te::TimePosition::fromSeconds (5.3));   // 120 BPM 4/4: bar 3 starts at 4 s
            wwd::toggleLoop (edit);
            expect (transport.looping.get());
            expectWithinAbsoluteError (transport.getLoopRange().getStart().inSeconds(), 4.0, 1e-9);
            expectWithinAbsoluteError (transport.getLoopRange().getEnd().inSeconds(), 12.0, 1e-9);

            beginTest ("Off keeps the range; a set range turns it on");
            wwd::toggleLoop (edit);
            expect (! transport.looping.get());
            expectWithinAbsoluteError (transport.getLoopRange().getEnd().inSeconds(), 12.0, 1e-9);
            wwd::setLoop (edit, { te::TimePosition::fromSeconds (2.0), te::TimePosition::fromSeconds (6.0) });
            expect (transport.looping.get());
            expect (song.save());
        }

        beginTest ("The loop survives save and open");
        wwd::Song song (t.engine, file);
        auto& transport = song.getEdit().getTransport();
        expect (transport.looping.get());
        expectWithinAbsoluteError (transport.getLoopRange().getStart().inSeconds(), 2.0, 1e-9);
        expectWithinAbsoluteError (transport.getLoopRange().getEnd().inSeconds(), 6.0, 1e-9);
    }
};

/** When the next beat is heard, as told to sounds played beside the song, against a sound placed on that beat. */
class NextBeatTest final : public juce::UnitTest
{
public:
    NextBeatTest() : UnitTest ("The song's next beat, for synced previews", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::test::TestEngine t;
        auto edit = te::Edit::createSingleTrackEdit (t.engine);
        const auto tone = t.folder.getChildFile ("tone.wav");
        wwd::test::writeTone (tone);
        const auto at = [] (double s) { return te::TimePosition::fromSeconds (s); };
        te::getAudioTracks (*edit)[0]->insertWaveClip ("tone", tone, { { at (1.0), at (1.4) } }, false);   // on the third beat at 120
        auto& transport = edit->getTransport();

        const wwd::BeatClock clock (*edit);

        beginTest ("Stopped: there is none");
        expect (clock.nextBeatHeard() < 0.0);
        expectWithinAbsoluteError (wwd::tempoNow (*edit), 120.0, 1.0e-9);

        /** Plays `from` samples, asks, plays on; returns how far off the asked-for beat the tone was heard. */
        const auto missedBy = [&] (int from)
        {
            auto miss = 1000000;
            for (int pass = 0; pass < 2; ++pass)   // the first loads the file (renderSecond)
            {
                te::HostedAudioDeviceInterface::Parameters params;
                params.sampleRate = 48000.0;
                params.blockSize = 256;
                transport.setPosition ({});
                auto player = te::test_utilities::createEnginePlayer (*edit, params);
                player->process (from);
                const auto wait = clock.nextBeatHeard() - t.engine.getDeviceManager().getCurrentStreamTime();
                player->process (72000);
                const auto out = player->getOutput();
                const auto* data = out.getChannel (0).data.data;
                const auto expected = from + juce::roundToInt (wait * 48000.0);
                int heard = from;
                while (heard < (int) out.getNumFrames() && std::abs (data[heard]) < 0.001f)
                    ++heard;
                miss = heard - expected;
                transport.stop (false, false);
            }
            return miss;
        };

        beginTest ("Playing: the beat it names is where a sound on that beat is heard");
        const auto miss = missedBy (256 * 125);   // 0.67 s in: the next beat is at 1 s
        expect (std::abs (miss) <= 2, juce::String (miss) + " samples off");

        beginTest ("With Loop on, the beat after the loop's end is the first in the loop");
        transport.setLoopRange ({ at (0.0), at (0.75) });
        transport.looping = true;
        te::HostedAudioDeviceInterface::Parameters params;
        params.sampleRate = 48000.0;
        params.blockSize = 256;
        transport.setPosition ({});
        auto player = te::test_utilities::createEnginePlayer (*edit, params);
        player->process (256 * 113);   // 0.603 s in; the loop goes round at 0.75
        const auto wait = clock.nextBeatHeard() - t.engine.getDeviceManager().getCurrentStreamTime();
        expectWithinAbsoluteError (wait, 0.75 - 256 * 113 / 48000.0, 0.001);
        transport.stop (false, false);
    }
};

const NextBeatTest nextBeatTest;
const ClickTimingTest clickTimingTest;
const MidiSynthTest midiSynthTest;
const StopBehaviourTest stopBehaviourTest;
const LoopTest loopTest;
const ArmTest armTest;
} // namespace
