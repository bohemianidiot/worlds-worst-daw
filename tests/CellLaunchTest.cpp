#include "engine/Clips.h"
#include "engine/ClipTime.h"
#include "engine/FollowActions.h"
#include "engine/Session.h"
#include "engine/Song.h"
#include "engine/Tracks.h"
#include "engine/Transport.h"
#include "TestEngine.h"

namespace
{
namespace te = tracktion;
using wwd::CellState;

/** Legato and follow actions: where a cell starts, when, and that a jam of them exports as it was heard. */
class CellLaunchTest final : public juce::UnitTest
{
public:
    CellLaunchTest() : UnitTest ("Cells: legato and follow actions (session.md)", "WorldsWorstDAW") {}

    static constexpr int beatSamples = 24000;   // at 120, 48 kHz

    /** One bar whose beats are each louder than the last, so what's heard says where in it playback is. */
    static void writeSteps (const juce::File& file, float quietest, float step)
    {
        juce::AudioBuffer<float> buffer (1, 4 * beatSamples);
        for (int i = 0; i < buffer.getNumSamples(); ++i)
            buffer.setSample (0, i, (quietest + step * (float) (i / beatSamples)) * std::sin ((float) i * 0.05f));
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (new juce::FileOutputStream (file), 48000.0, 1, 24, {}, 0));
        writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
    }

    /** How loud the middle of each beat is. */
    static std::vector<float> beats (const juce::AudioBuffer<float>& sound, int beat = beatSamples)
    {
        std::vector<float> levels;
        for (int at = 0; at + beat <= sound.getNumSamples(); at += beat)
            levels.push_back (sound.getMagnitude (0, at + beat / 4, beat / 2));
        return levels;
    }

    void runTest() override
    {
        wwd::test::TestEngine t;
        te::HostedAudioDeviceInterface::Parameters params;
        params.sampleRate = 48000.0;
        params.blockSize = 256;
        const auto seconds = [] (double s) { return te::TimePosition::fromSeconds (s); };

        wwd::Song song (t.engine, t.folder.getChildFile ("Legato").getChildFile ("Legato.wwdsong"));
        auto& edit = song.getEdit();
        auto& transport = edit.getTransport();
        auto* track = wwd::addAudioTrack (edit);
        const auto low = t.folder.getChildFile ("low.wav"), high = t.folder.getChildFile ("high.wav");
        writeSteps (low, 0.05f, 0.02f);
        writeSteps (high, 0.2f, 0.1f);
        juce::String problem;
        const auto cells = wwd::filesToCells (*track, 0, { low, high }, problem);
        jassert (cells.size() == 2);
        auto& a = *cells[0];
        auto& b = *cells[1];
        edit.getLaunchQuantisation().type = te::LaunchQType::quarter;

        const auto start = [&] (auto& player)
        {
            transport.stop (false, false);
            wwd::backToArrangement (edit);
            player->process (4800);
            transport.setPosition (seconds (0.0));
            player->process (4800);
        };
        const auto exported = [&]
        {
            const auto out = t.folder.getNonexistentChildFile ("out", ".wav");
            juce::BigInteger bits;
            bits.setBit (te::getAllTracks (edit).indexOf (track));
            te::Renderer::renderToFile ("out", out, edit, { seconds (0.0), seconds (8.0) }, bits, true, true, {}, false);
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::AudioFormatReader> reader (wav.createReaderFor (out.createInputStream().release(), true));
            juce::AudioBuffer<float> sound;
            if (reader != nullptr)
            {
                sound.setSize ((int) reader->numChannels, (int) reader->lengthInSamples);
                reader->read (&sound, 0, sound.getNumSamples(), 0, true, true);
            }
            return beats (sound, reader != nullptr ? juce::roundToInt (reader->sampleRate / 2.0) : beatSamples);
        };
        const auto same = [this] (const std::vector<float>& heard, const std::vector<float>& written, size_t from, size_t to)
        {
            expect (heard.size() >= to && written.size() >= to, "long enough");
            for (auto i = from; i < std::min ({ to, heard.size(), written.size() }); ++i)
                expectWithinAbsoluteError (written[i], heard[i], 0.01f, "beat " + juce::String ((int) i));
        };

        beginTest ("Legato goes on from where the playing cell was, on the next beat; a jam of it exports as heard");
        {
            wwd::setLegato (b, true);
            std::vector<float> heard;
            juce::Array<te::Clip*> made;
            for (int pass = 0; pass < 2; ++pass)   // the first loads the files (TestEngine.h)
            {
                auto player = te::test_utilities::createEnginePlayer (edit, params);
                start (player);
                wwd::JamRecorder jam (edit);
                juce::AudioBuffer<float> sound (2, 0);
                const auto play = [&] (int samples)
                {
                    const auto out = player->process (samples);
                    const auto had = sound.getNumSamples();
                    sound.setSize (2, had + samples, true);
                    for (int c = 0; c < 2; ++c)
                        sound.copyFrom (c, had, out, std::min (c, out.getNumChannels() - 1), 0, samples);
                    jam.look();
                };
                wwd::launchCell (a);
                jam.start (true);
                play (beatSamples * 3 / 2);
                wwd::launchCell (b);   // at beat 2: from its third beat
                play (beatSamples * 3);
                wwd::launchCell (a);   // not legato: from its top, at beat 5
                play (beatSamples * 7 / 2);
                transport.stop (false, false);
                heard = beats (sound);
                if (pass == 1)
                    made = jam.finish();
                else
                    wwd::backToArrangement (edit);
            }
            expectEquals (made.size(), 3);
            const std::vector<float> expected { 0.05f, 0.07f, 0.4f, 0.5f, 0.2f, 0.05f, 0.07f, 0.09f };
            expectEquals ((int) heard.size(), (int) expected.size());
            const auto scale = heard[1] / expected[1];   // the track's own level
            for (size_t i = 0; i < std::min (heard.size(), expected.size()); ++i)
                expectWithinAbsoluteError (heard[i], expected[i] * scale, 0.02f, "beat " + juce::String ((int) i));
            same (heard, exported(), 0, 7);
            wwd::undo (edit);
            expect (track->getClips().isEmpty());
        }

        beginTest ("Legato of a cell that doesn't loop: from the same place, or its top once that's past its end; a jam near the song's start keeps its place");
        {
            wwd::setLooping (b, false);
            std::vector<float> heard;
            juce::Array<te::Clip*> made;
            for (int pass = 0; pass < 2; ++pass)
            {
                auto player = te::test_utilities::createEnginePlayer (edit, params);
                start (player);
                transport.play (false);
                player->process (beatSamples * 3 / 2);
                wwd::launchCell (a);   // at beat 2, so its third beat is on the bar
                player->process (beatSamples);
                transport.stop (false, false);
                transport.setPosition (seconds (0.0));
                player->process (4800);
                wwd::JamRecorder jam (edit);
                transport.play (false);
                jam.start (true);
                auto sound = player->process (beatSamples / 2);
                jam.look();
                wwd::launchCell (b);   // at beat 1: its last beat, so its top would be before the song's start
                const auto rest = player->process (beatSamples * 7 / 2);
                jam.look();
                transport.stop (false, false);
                sound.setSize (sound.getNumChannels(), beatSamples * 4, true);
                for (int c = 0; c < sound.getNumChannels(); ++c)
                    sound.copyFrom (c, beatSamples / 2, rest, c, 0, rest.getNumSamples());
                heard = beats (sound);
                if (pass == 1)
                    made = jam.finish();
                else
                    wwd::backToArrangement (edit);
            }
            expect (made.size() == 2 && made[1]->getLengthInBeats().inBeats() < 1.1);
            expect (heard[1] > 3.0f * heard[0] && heard[2] < 0.01f, "one loud beat, then over");
            same (heard, exported(), 0, 4);
            wwd::undo (edit);
            wwd::setLooping (b, true);
            wwd::setLegato (b, false);
        }

        beginTest ("Legato after the song has gone round its loop: from what's heard then, not from how long it has played");
        {
            wwd::setLegato (b, true);
            wwd::setLoop (edit, { seconds (0.0), seconds (3.0) });   // six beats: a round and a half of a
            for (int pass = 0; pass < 2; ++pass)
            {
                auto player = te::test_utilities::createEnginePlayer (edit, params);
                start (player);
                wwd::launchCell (a);
                const auto first = beats (player->process (8 * beatSamples + beatSamples / 2));   // into beat 3 of the second time round
                wwd::launchCell (b);
                player->process (beatSamples / 2);
                const auto second = beats (player->process (3 * beatSamples));
                if (pass == 1)
                {
                    const auto scale = first[1] / 0.07f;
                    expectWithinAbsoluteError (first[7], 0.07f * scale, 0.01f, "round the loop a is where the song is");
                    expectWithinAbsoluteError (second[0], 0.5f * scale, 0.02f);   // and so is b: its beat 4
                    expectWithinAbsoluteError (second[1], 0.2f * scale, 0.02f);
                }
                transport.stop (false, false);
            }
            wwd::toggleLoop (edit);
            wwd::setLegato (b, false);
        }

        beginTest ("A muted cell is silent when it's launched");
        for (const auto muted : { false, true })
        {
            a.setMuted (muted);
            auto most = 0.0f;
            for (int pass = 0; pass < 2; ++pass)   // the first loads the sound
            {
                auto player = te::test_utilities::createEnginePlayer (edit, params);
                start (player);
                wwd::launchCell (a);
                most = 0.0f;
                for (int beat = 0; beat < 8; ++beat)
                    most = std::max (most, beats (player->process (beatSamples)).front());   // between the metronome's clicks
                transport.stop (false, false);
            }
            expect (muted ? most < 1.0e-4f : most > 0.01f, juce::String (most));
        }
        a.setMuted (false);

        beginTest ("Follow actions land on the beat: Next goes round its group, after a time through or bars; a jam of them exports as heard");
        {
            using wwd::FollowAction;
            edit.getUndoManager().beginNewTransaction();
            auto* apart = wwd::copyToCell (a, *track, 3);   // an empty cell between: another group
            expect (apart != nullptr);
            wwd::setFollowAction (a, FollowAction::next);
            wwd::setFollowAction (b, FollowAction::next);
            expectEquals (wwd::followAfter (a), 0);
            std::vector<float> heard;
            juce::Array<te::Clip*> made;
            for (int pass = 0; pass < 2; ++pass)
            {
                auto player = te::test_utilities::createEnginePlayer (edit, params);
                start (player);
                wwd::CellFollower follower (edit);
                wwd::JamRecorder jam (edit);
                juce::AudioBuffer<float> sound (2, 16 * beatSamples);
                wwd::launchCell (a);
                jam.start (true);
                for (int at = 0; at < sound.getNumSamples(); at += beatSamples / 4)
                {
                    follower.look();
                    const auto out = player->process (beatSamples / 4);
                    for (int c = 0; c < 2; ++c)
                        sound.copyFrom (c, at, out, std::min (c, out.getNumChannels() - 1), 0, beatSamples / 4);
                    jam.look();
                }
                transport.stop (false, false);
                heard = beats (sound);
                if (pass == 1)
                    made = jam.finish();
                else
                    wwd::backToArrangement (edit);
            }
            expect (made.size() >= 4);
            const std::vector<float> expected { 0.05f, 0.07f, 0.09f, 0.11f, 0.2f, 0.3f, 0.4f, 0.5f };
            const auto scale = heard[1] / expected[1];
            for (size_t i = 0; i < heard.size(); ++i)
                expectWithinAbsoluteError (heard[i], expected[i % 8] * scale, 0.02f, "beat " + juce::String ((int) i));
            same (heard, exported(), 0, 16);
            wwd::undo (edit);   // the jam
        }

        beginTest ("Stop, Previous, Random and Again; the chance is taken each time; a press comes first");
        {
            using wwd::FollowAction;
            auto player = te::test_utilities::createEnginePlayer (edit, params);
            wwd::CellFollower follower (edit);
            const auto play = [&] (double howMany)
            {
                for (int i = 0; i < juce::roundToInt (howMany * 4.0); ++i)
                {
                    follower.look();
                    player->process (beatSamples / 4);
                }
            };
            const auto playing = [] (te::Clip& clip) { return wwd::cellState (clip) == CellState::playing; };
            const auto begin = [&] (te::Clip& clip)
            {
                start (player);
                wwd::launchCell (clip);
                play (0.5);
                expect (playing (clip));
            };
            const auto oneBar = 5;
            expectEquals (juce::String (wwd::followAfters[oneBar].name), juce::String ("1 bar"));
            wwd::setFollowAfter (a, oneBar);

            wwd::setFollowAction (a, FollowAction::stop);
            begin (a);
            play (3.0);
            expect (wwd::cellState (a) != CellState::stopped);
            play (1.0);
            expect (wwd::cellState (a) == CellState::stopped && wwd::playsCells (*track));

            wwd::setFollowAction (a, FollowAction::previous);   // round to the group's last
            wwd::setFollowAction (b, FollowAction::none);
            begin (a);
            play (4.0);
            expect (playing (b) && ! playing (a));
            expectWithinAbsoluteError (b.getLaunchHandle()->getPlayedRange()->getLength().inBeats(), 0.5, 0.02);
            play (8.0);
            expect (playing (b), "nothing to follow: it plays on");

            wwd::setFollowAction (a, FollowAction::random);
            begin (a);
            play (4.0);
            expect (playing (b), "another one, never itself while there is one");

            wwd::setFollowAction (a, FollowAction::again);
            wwd::setLooping (a, false);
            begin (a);
            play (4.0);
            expect (playing (a));
            expectWithinAbsoluteError (a.getLaunchHandle()->getPlayedRange()->getLength().inBeats(), 0.5, 0.02);
            wwd::setLooping (a, true);

            wwd::setFollowAction (a, FollowAction::stop);
            wwd::setFollowChance (a, 50);
            follower.random.setSeed (7);
            int stopped = 0;
            std::set<int> bars;   // which bar it stopped after
            for (int go = 0; go < 6; ++go)
            {
                begin (a);
                int bar = 0;
                for (; bar < 8 && playing (a); ++bar)
                    play (4.0);
                stopped += playing (a) ? 0 : 1;
                bars.insert (bar);
            }
            expect (stopped >= 5 && bars.size() > 1, "sooner or later, not always the same bar");

            wwd::setFollowChance (a, 100);
            begin (a);
            play (3.0);
            wwd::launchCell (b);   // pressed for the bar line, where a would have stopped the track
            play (1.0);
            expect (playing (b) && ! playing (a));
            start (player);
        }
    }
};

CellLaunchTest cellLaunchTest;
} // namespace
