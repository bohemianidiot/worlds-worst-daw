#include "engine/Beat.h"
#include "engine/Song.h"
#include "TestEngine.h"
#include <tracktion_engine/testing/tracktion_EnginePlayer.h>

namespace
{
namespace te = tracktion;
constexpr double rate = 48000.0;

/** Note-on times (seconds) of one row (MIDI channel) in a schedule. */
std::vector<double> onsets (const wwd::Schedule& notes, int channel)
{
    std::vector<double> times;
    for (const auto& n : notes)
        if (n.on && n.channel == channel)
            times.push_back (n.time);
    return times;
}

/** A short click: one full-scale sample, then silence. */
void writeClick (const juce::File& file)
{
    file.getParentDirectory().createDirectory();
    juce::AudioBuffer<float> buffer (1, 64);
    buffer.clear();
    buffer.setSample (0, 0, 1.0f);
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (new juce::FileOutputStream (file), rate, 1, 32, {}, 0));
    writer->writeFromAudioSampleBuffer (buffer, 0, 64);
}

/** Two seconds of the song's output (left channel) from the start, as the PDC test renders. */
juce::AudioBuffer<float> renderTwoSeconds (te::Edit& edit)
{
    te::HostedAudioDeviceInterface::Parameters params;
    params.sampleRate = rate;
    params.blockSize = 256;
    auto player = te::test_utilities::createEnginePlayer (edit, params);
    player->process (96000);
    auto out = player->getOutput();
    juce::AudioBuffer<float> copy (1, 96000);
    copy.copyFrom (0, 0, out.getChannel (0).data.data, 96000);
    edit.getTransport().stop (false, false);
    return copy;
}

class BeatTest final : public juce::UnitTest
{
public:
    BeatTest() : UnitTest ("Beat track: patterns, schedule, playback", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::test::TestEngine t;
        const auto songFile = t.folder.getChildFile ("Songs/Beats/Beats.wwdsong");

        {
            wwd::Song song (t.engine, songFile);
            auto& edit = song.getEdit();
            auto* um = &edit.getUndoManager();

            beginTest ("A new beat track: 4 rows on channels 1-4, Pattern 1, one 4-bar clip, the player hidden");
            auto* track = wwd::addBeatTrack (edit);
            expect (wwd::isBeatTrack (*track));
            expectEquals (track->getName(), juce::String ("Beat 1"));
            const auto rows = wwd::rowsOf (*track);
            expectEquals (rows.size(), 4);
            for (int i = 0; i < rows.size(); ++i)
                expectEquals (rows[i]->getChannel(), i + 1);
            expectEquals (wwd::patternsOf (*track).size(), 1);
            expectEquals (track->getClips().size(), 1);
            auto* clip = track->getClips()[0];
            expect (wwd::isPatternClip (*clip));
            expectWithinAbsoluteError (clip->getPosition().getLength().inSeconds(), 8.0, 1e-6);
            expect (! wwd::deviceChain (*track).contains (wwd::playerOf (*track)));
            expectEquals (wwd::deviceChain (*track).size(), 4);

            auto pattern = wwd::currentPattern (*track);
            auto& kick = *rows[0];
            for (int step = 0; step < 16; ++step)
                expect (! wwd::isStepOn (pattern, kick, step), "a new row's steps are all off");
            for (int step : { 0, 4, 8, 12 })
                wwd::setStepOn (pattern, kick, step, true, um);

            beginTest ("At 120 BPM, a step on every beat lands at 0, 0.5, 1.0, 1.5 s, and the 4-bar clip plays it 4 times");
            {
                const auto times = onsets (wwd::buildSchedule (*track), 1);
                expectEquals ((int) times.size(), 16);
                for (int i = 0; i < 4; ++i)
                    expectWithinAbsoluteError (times[(size_t) i], 0.5 * i, 1e-9);
                expectWithinAbsoluteError (times[4], 2.0, 1e-9);
            }

            beginTest ("Swing 100% moves the second 16th from 0.125 to 0.1667 s");
            {
                auto& hat = *rows[1];
                wwd::setStepOn (pattern, hat, 1, true, um);
                expectWithinAbsoluteError (onsets (wwd::buildSchedule (*track), 2)[0], 0.125, 1e-9);
                wwd::setSwing (pattern, 100.0f, um);
                expectWithinAbsoluteError (onsets (wwd::buildSchedule (*track), 2)[0], 1.0 / 6.0, 1e-9);
                const auto notes = wwd::buildSchedule (*track);
                const auto off = std::find_if (notes.begin(), notes.end(), [] (auto& n) { return ! n.on && n.channel == 2; });
                expectWithinAbsoluteError (off->time, 0.25, 1e-9, "a swung step ends when the next step starts");
                wwd::setSwing (pattern, 50.0f, um);
                expectWithinAbsoluteError (onsets (wwd::buildSchedule (*track), 2)[0], 0.125 + 1.0 / 48.0, 1e-9);
                wwd::setSwing (pattern, 0.0f, um);
                wwd::setStepOn (pattern, hat, 1, false, um);
            }

            beginTest ("Chance: 0% never plays, 100% always; 50% is the same every time and about half");
            {
                auto& snare = *rows[2];
                for (int step = 0; step < 16; ++step)
                    wwd::setStepOn (pattern, snare, step, true, um);
                clip->setEnd (clip->getPosition().getStart() + te::TimeDuration::fromSeconds (128.0), true);   // 64 repeats
                expectEquals ((int) onsets (wwd::buildSchedule (*track), 3).size(), 64 * 16);

                for (int step = 0; step < 16; ++step)
                    wwd::setStepValue (pattern, snare, wwd::StepValue::chance, step, 0, um);
                expectEquals ((int) onsets (wwd::buildSchedule (*track), 3).size(), 0);

                for (int step = 0; step < 16; ++step)
                    wwd::setStepValue (pattern, snare, wwd::StepValue::chance, step, 50, um);
                const auto first = onsets (wwd::buildSchedule (*track), 3);
                expect (first == onsets (wwd::buildSchedule (*track), 3), "the same seed rolls the same");
                expectWithinAbsoluteError ((double) first.size() / (64 * 16), 0.5, 0.06);

                wwd::newChanceRoll (*clip);
                expect (first != onsets (wwd::buildSchedule (*track), 3), "a new roll differs");

                for (int step = 0; step < 16; ++step)
                    wwd::setStepOn (pattern, snare, step, false, um);
                clip->setEnd (clip->getPosition().getStart() + te::TimeDuration::fromSeconds (8.0), true);
            }

            beginTest ("Velocity and pitch per step reach the notes");
            {
                wwd::setStepValue (pattern, kick, wwd::StepValue::velocity, 4, 40, um);
                wwd::setStepValue (pattern, kick, wwd::StepValue::pitch, 4, -12, um);
                const auto notes = wwd::buildSchedule (*track);
                const auto second = std::find_if (notes.begin(), notes.end(), [] (auto& n) { return n.on && n.time > 0.4; });
                expectEquals (second->velocity, 40);
                expectEquals (second->note, 48);
                wwd::setStepValue (pattern, kick, wwd::StepValue::velocity, 4, 100, um);
                wwd::setStepValue (pattern, kick, wwd::StepValue::pitch, 4, 0, um);
            }

            beginTest ("A clip trimmed to start at step 5 starts there");
            {
                wwd::setStepOn (pattern, kick, 5, true, um);
                clip->setStart (te::TimePosition::fromSeconds (5 * 0.125), true, false);   // trim: content stays put
                const auto times = onsets (wwd::buildSchedule (*track), 1);
                expectWithinAbsoluteError (times[0], 0.625, 1e-9);
                expectEquals (wwd::stepAt (*clip, te::TimePosition::fromSeconds (0.7)), 5);
                clip->setStart (te::TimePosition(), true, false);
                wwd::setStepOn (pattern, kick, 5, false, um);
            }

            beginTest ("Two clips sharing a pattern both change when it's edited");
            {
                auto* second = wwd::addPatternClip (*track, 1, { te::TimePosition::fromSeconds (16.0), te::TimePosition::fromSeconds (18.0) });
                expectEquals ((int) onsets (wwd::buildSchedule (*track), 1).size(), 16 + 4);
                wwd::setStepOn (pattern, kick, 2, true, um);
                const auto times = onsets (wwd::buildSchedule (*track), 1);
                expectEquals ((int) times.size(), 20 + 5);
                expect (std::find_if (times.begin(), times.end(), [] (double s) { return std::abs (s - 16.25) < 1e-9; }) != times.end());
                wwd::setStepOn (pattern, kick, 2, false, um);
                second->removeFromParent();
            }

            beginTest ("Rows: move keeps the steps with their sound; remove takes its steps away");
            {
                auto& snare = *rows[2];
                wwd::setStepOn (pattern, snare, 3, true, um);
                wwd::moveRow (snare, -2);
                const auto moved = wwd::rowsOf (*track);
                expect (moved[0] == &snare);
                expectEquals (snare.getChannel(), 1);
                expectEquals (kick.getChannel(), 2);
                expect (wwd::isStepOn (pattern, snare, 3) && wwd::isStepOn (pattern, kick, 0));
                wwd::moveRow (snare, 2);
                expect (wwd::rowsOf (*track)[2] == &snare);
                wwd::setStepOn (pattern, snare, 3, false, um);
            }

            beginTest ("Rendering: a click on beats 1-4 sounds on the right samples");
            {
                writeClick (t.folder.getChildFile ("click.wav"));
                expectEquals (wwd::loadSample (kick, t.folder.getChildFile ("click.wav")), juce::String());
                wwd::test::waitForLoad (kick);
                kick.velocity->setParameter (0.0f, juce::dontSendNotification);
                wwd::playerOf (*track)->rebuildSchedule();
                edit.clickTrackEnabled = false;   // a new song has the metronome on

                const auto out = renderTwoSeconds (edit);
                std::vector<int> hits;
                for (int i = 0; i < out.getNumSamples(); ++i)
                    if (std::abs (out.getSample (0, i)) > 0.5f)
                        hits.push_back (i);
                expect (hits == std::vector<int> { 0, 24000, 48000, 72000 }, "onsets at " + juce::String (hits.size()) + " places");
            }

            expect (song.save());
        }

        beginTest ("Round trip: patterns, rows tied to their Samplers, clips and samples survive save and open");
        {
            wwd::Song song (t.engine, songFile);
            auto* track = te::getAudioTracks (song.getEdit()).getLast();
            expect (wwd::isBeatTrack (*track));
            const auto rows = wwd::rowsOf (*track);
            expectEquals (rows.size(), 4);
            const auto pattern = wwd::currentPattern (*track);
            for (int step = 0; step < 16; ++step)
                expect (wwd::isStepOn (pattern, *rows[0], step) == (step % 4 == 0));
            expectEquals (wwd::getStepValue (pattern, *rows[2], wwd::StepValue::chance, 0), 50);
            expectEquals (rows[0]->getSamplePath(), juce::String ("assets/samples/click.wav"));
            auto* clip = track->getClips()[0];
            expectEquals (wwd::patternIdOf (*clip), 1);
            expect (clip->state["chanceSeed"].toString().isNotEmpty());
            expectEquals ((int) onsets (wwd::buildSchedule (*track), 1).size(), 16);

            beginTest ("A loaded sample has a waveform summary");
            wwd::test::waitForLoad (*rows[0]);
            const auto wave = rows[0]->getWaveform();
            expect (wave != nullptr && (int) wave->size() == wwd::waveformBins);
            expectWithinAbsoluteError ((*wave)[0].getEnd(), 1.0f, 1e-6f);
            expect (rows[1]->getWaveform() == nullptr, "an empty row has none");

            beginTest ("Dropping files: onto a row replaces it and adds the rest below; below the rows adds rows; 16 at most");
            {
                auto& snare = *rows[2];
                const auto snareSteps = wwd::isStepOn (pattern, snare, 0);
                writeClick (t.folder.getChildFile ("hat.wav"));
                writeClick (t.folder.getChildFile ("ride.wav"));
                t.folder.getChildFile ("notes.txt").replaceWithText ("not audio");
                const juce::Array<juce::File> files { t.folder.getChildFile ("hat.wav"), t.folder.getChildFile ("notes.txt"),
                                                      t.folder.getChildFile ("ride.wav") };
                const auto problem = wwd::dropSamples (*track, files, rows[1]);
                expect (problem.contains ("notes.txt"), problem);
                auto now = wwd::rowsOf (*track);
                expectEquals (now.size(), 5);
                expect (now[1] == rows[1] && now[1]->getSampleName() == "hat");
                expectEquals (now[2]->getSampleName(), juce::String ("ride"));
                expect (now[3] == &snare && wwd::isStepOn (pattern, snare, 0) == snareSteps, "the rows below move down with their steps");
                for (int i = 0; i < now.size(); ++i)
                    expectEquals (now[i]->getChannel(), i + 1);

                expectEquals (wwd::dropSamples (*track, { t.folder.getChildFile ("ride.wav") }, nullptr), juce::String());
                expectEquals (wwd::rowsOf (*track).getLast()->getSampleName(), juce::String ("ride"));

                juce::Array<juce::File> many;
                for (int i = 0; i < 12; ++i)
                    many.add (t.folder.getChildFile ("ride.wav"));
                expect (wwd::dropSamples (*track, many, nullptr).contains ("16"));
                expectEquals (wwd::rowsOf (*track).size(), wwd::maxRows);
            }
        }

        beginTest ("Patterns: new, duplicate, delete only when unused, Make unique, switch a clip's pattern");
        {
            wwd::Song song (t.engine, t.folder.getChildFile ("Songs/Patterns/Patterns.wwdsong"));
            auto& edit = song.getEdit();
            auto* um = &edit.getUndoManager();
            auto* track = wwd::addBeatTrack (edit);
            auto& kick = *wwd::rowsOf (*track)[0];
            auto first = wwd::findPattern (*track, 1);
            wwd::setStepOn (first, kick, 0, true, um);
            auto* clip = track->getClips()[0];

            expect (! wwd::deletePattern (*track, 1), "the last pattern stays");
            const auto empty = wwd::addPattern (*track);
            expectEquals (wwd::patternName (wwd::findPattern (*track, empty)), juce::String ("Pattern 2"));
            expect (! wwd::isStepOn (wwd::findPattern (*track, empty), kick, 0));
            const auto copy = wwd::addPattern (*track, first);
            expectEquals (wwd::patternName (wwd::findPattern (*track, copy)), juce::String ("Pattern 3"));
            expect (wwd::isStepOn (wwd::findPattern (*track, copy), kick, 0), "a duplicate has the same steps");

            expectEquals (wwd::clipsUsing (*track, 1), 1);
            expect (! wwd::deletePattern (*track, 1), "a pattern a clip plays stays");
            expect (wwd::deletePattern (*track, empty));
            expectEquals (wwd::patternsOf (*track).size(), 2);

            wwd::setClipPattern (*clip, copy);
            expectEquals (wwd::patternIdOf (*clip), copy);
            expectEquals (wwd::clipsUsing (*track, 1), 0);

            auto* other = wwd::addPatternClip (*track, copy, wwd::patternClipRangeAt (edit, te::TimePosition::fromSeconds (9.3)));
            wwd::makeUnique (*other);
            expect (wwd::patternIdOf (*other) != copy);
            expect (wwd::isStepOn (wwd::findPattern (*track, wwd::patternIdOf (*other)), kick, 0), "a unique copy keeps the steps");
            wwd::setStepOn (wwd::findPattern (*track, wwd::patternIdOf (*other)), kick, 1, true, um);
            expect (! wwd::isStepOn (wwd::findPattern (*track, copy), kick, 1), "editing the copy leaves the original alone");

            um->beginNewTransaction();
            const auto before = wwd::patternsOf (*track).size();
            wwd::makeUnique (*other);
            um->beginNewTransaction();
            um->undo();
            expectEquals (wwd::patternsOf (*track).size(), before, "undoing Make unique removes the copy");
            expect (wwd::isStepOn (wwd::findPattern (*track, wwd::patternIdOf (*other)), kick, 1), "and puts the clip back on its pattern");

            wwd::renamePattern (*track, copy, "Verse");
            expectEquals (wwd::patternName (wwd::findPattern (*track, copy)), juce::String ("Verse"));

            beginTest ("A double-clicked clip starts at its bar and lasts one pattern (a bar of 4/4)");
            const auto range = wwd::patternClipRangeAt (edit, te::TimePosition::fromSeconds (9.3));   // 120 BPM: bar 5 is 8-10 s
            expectWithinAbsoluteError (range.getStart().inSeconds(), 8.0, 1e-9);
            expectWithinAbsoluteError (range.getEnd().inSeconds(), 10.0, 1e-9);
        }
    }
};

static BeatTest beatTest;
} // namespace
