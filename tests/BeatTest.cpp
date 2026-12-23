#include "engine/Beat.h"
#include "engine/Clips.h"
#include "engine/Devices.h"
#include "engine/Groove.h"
#include "engine/Mixer.h"
#include "engine/Racks.h"
#include "engine/RowChannels.h"
#include "engine/Song.h"
#include "engine/Tracks.h"
#include "TestEngine.h"
#include <tracktion_engine/testing/tracktion_EnginePlayer.h>

namespace
{
namespace te = tracktion;
constexpr double rate = 48000.0;

/** What a clip plays (our playback sequence: swing, chance and Pitch applied), in song seconds. */
juce::MidiMessageSequence played (te::MidiClip& clip)
{
    auto sequence = wwd::playbackSequence (clip.getSequenceLooped(), clip, te::MidiList::TimeBase::seconds, false);
    sequence.addTimeToMessages (clip.getPosition().getStart().inSeconds());
    return sequence;
}

/** Note-on times (song seconds) of one note in what a clip plays. */
std::vector<double> onsets (te::MidiClip& clip, int note)
{
    std::vector<double> times;
    for (auto* e : played (clip))
        if (e->message.isNoteOn() && e->message.getNoteNumber() == note)
            times.push_back (e->message.getTimeStamp());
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

te::MidiClip& firstClip (te::Track& track)
{
    return *dynamic_cast<te::MidiClip*> (dynamic_cast<te::ClipTrack&> (track).getClips()[0]);
}

class BeatTest final : public juce::UnitTest
{
public:
    BeatTest() : UnitTest ("Beat track: beats as MIDI", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::test::TestEngine t;
        const auto songFile = t.folder.getChildFile ("Songs/Beats/Beats.wwdsong");

        {
            wwd::Song song (t.engine, songFile);
            auto& edit = song.getEdit();
            auto* um = &edit.getUndoManager();

            beginTest ("A new beat track: 4 rows on notes 36-39 and no clip; a 4-bar clip made on it loops its first bar");
            auto* track = wwd::addBeatTrack (edit);
            expect (wwd::isBeatTrack (*track));
            expectEquals (track->getName(), juce::String ("Beat 1"));
            const auto rows = wwd::rowsOf (*track);
            expectEquals (rows.size(), 4);
            for (int i = 0; i < rows.size(); ++i)
                expectEquals (rows[i]->getRowNote(), 36 + i);
            expectEquals (track->getClips().size(), 0);
            wwd::addClip (*track, { te::TimePosition(), te::TimePosition::fromSeconds (8.0) });   // 4 bars at 120 BPM
            auto& clip = firstClip (*track);
            expect (wwd::loops (clip));
            expect (wwd::loopBeats (clip) == juce::Range<double> (0.0, 4.0));
            expectWithinAbsoluteError (clip.getPosition().getLength().inSeconds(), 8.0, 1e-6);
            expectEquals (wwd::deviceChain (*track).size(), 4);
            expectEquals (wwd::stepsOf (clip), 16);

            auto& kick = *rows[0];
            for (int step = 0; step < 16; ++step)
                expect (! wwd::isStepOn (clip, 36, step), "a new clip's steps are all off");
            for (int step : { 0, 4, 8, 12 })
                wwd::setStepOn (clip, 36, step, true);
            expectEquals (clip.getSequence().getNumNotes(), 4);
            expectEquals (clip.getSequence().getNotes()[0]->getLengthBeats().inBeats(), wwd::stepBeats (clip));

            beginTest ("A beat track's arm button is a MIDI track's: clicking it arms or disarms it (it crashed in 9.0b)");
            {
                wwd::clickArm (*track, false);   // read past the end of the tracks list when beat tracks were left out
                wwd::clickArm (*track, false);
                const auto armed = wwd::isArmed (*track);
                wwd::clickArm (*track, true);
                wwd::clickArm (*track, true);    // a Ctrl-click twice toggles it back
                expect (wwd::isArmed (*track) == armed);
            }

            beginTest ("At 120 BPM, a step on every beat lands at 0, 0.5, 1.0, 1.5 s, and the 4-bar clip plays its loop 4 times");
            {
                const auto times = onsets (clip, 36);
                expectEquals ((int) times.size(), 16);
                for (int i = 0; i < 4; ++i)
                    expectWithinAbsoluteError (times[(size_t) i], 0.5 * i, 1e-9);
                expectWithinAbsoluteError (times[4], 2.0, 1e-9);
            }

            beginTest ("Groove Swing 16ths at 100% moves the second 16th from 0.125 to 0.1667 s, as swing did");
            {
                wwd::setStepOn (clip, 37, 1, true);
                expectWithinAbsoluteError (onsets (clip, 37)[0], 0.125, 1e-9);
                wwd::setGroove (clip, { "Swing 16ths", 100.0f });
                expectWithinAbsoluteError (onsets (clip, 37)[0], 1.0 / 6.0, 1e-9);
                expectWithinAbsoluteError (onsets (clip, 36)[1], 0.5, 1e-9, "on-beat steps don't move");
                wwd::setGroove (clip, {});
                wwd::setStepOn (clip, 37, 1, false);
            }

            beginTest ("Chance: 0% never plays, 100% always; 50% is the same every time, about half over 64 repeats, and per repeat");
            {
                for (int step = 0; step < 16; ++step)
                    wwd::setStepOn (clip, 38, step, true);
                expectEquals ((int) onsets (clip, 38).size(), 64);
                for (auto* n : clip.getSequence().getNotes())
                    if (n->getNoteNumber() == 38)
                        wwd::setValue (*n, wwd::StepValue::chance, 0, um);
                expectEquals ((int) onsets (clip, 38).size(), 0);
                expect (wwd::usesChance (clip));

                // One step at 50% over 64 repeats of the loop.
                for (int step = 1; step < 16; ++step)
                    wwd::setStepOn (clip, 38, step, false);
                wwd::setValue (*wwd::stepNote (clip, 38, 0), wwd::StepValue::chance, 50, um);
                clip.setEnd (te::TimePosition::fromSeconds (128.0), true);
                const auto first = onsets (clip, 38);
                expect (first == onsets (clip, 38), "the same seed rolls the same");
                expect (first.size() > 20 && first.size() < 44, juce::String ((int) first.size()) + " of 64");
                wwd::newChanceRoll (clip);
                expect (first != onsets (clip, 38), "a new roll differs");
                clip.setEnd (te::TimePosition::fromSeconds (8.0), true);
                wwd::setStepOn (clip, 38, 0, false);
            }

            beginTest ("A note's Pitch arrives as aftertouch for its note right before the note-on, on beat tracks only");
            {
                wwd::setValue (*wwd::stepNote (clip, 36, 4), wwd::StepValue::pitch, -12, um);
                wwd::setValue (*wwd::stepNote (clip, 36, 4), wwd::StepValue::velocity, 40, um);
                const auto sequence = played (clip);
                int aftertouch = -1, noteOn = -1;
                for (int i = 0; i < sequence.getNumEvents(); ++i)
                {
                    const auto& m = sequence.getEventPointer (i)->message;
                    if (std::abs (m.getTimeStamp() - 0.5) > 1e-9 || m.getNoteNumber() != 36)
                        continue;
                    if (m.isAftertouch() && aftertouch < 0)
                        aftertouch = i, expectEquals (m.getAfterTouchValue(), wwd::SamplerPlugin::pitchCentre - 12);
                    if (m.isNoteOn() && noteOn < 0)
                        noteOn = i, expectEquals ((int) m.getVelocity(), 40);
                }
                expect (aftertouch >= 0 && aftertouch < noteOn);

                auto* midi = wwd::addMidiTrack (edit, nullptr);
                auto* melody = wwd::addClip (*midi, { te::TimePosition(), te::TimePosition::fromSeconds (2.0) });
                auto* n = melody->getSequence().addNote (60, {}, te::BeatDuration::fromBeats (1.0), 100, 0, um);
                wwd::setValue (*n, wwd::StepValue::pitch, 5, um);
                for (auto* e : played (*melody))
                    expect (! e->message.isAftertouch(), "a MIDI track's notes carry no Pitch");
                wwd::setValue (*wwd::stepNote (clip, 36, 4), wwd::StepValue::pitch, 0, um);
                wwd::setValue (*wwd::stepNote (clip, 36, 4), wwd::StepValue::velocity, 100, um);
            }

            beginTest ("The step under the playhead counts from the loop's start in every repeat");
            expectEquals (wwd::stepAt (clip, te::TimePosition::fromSeconds (0.3)), 2);
            expectEquals (wwd::stepAt (clip, te::TimePosition::fromSeconds (2.3)), 2);
            expectEquals (wwd::stepAt (clip, te::TimePosition::fromSeconds (9.0)), -1);

            beginTest ("Clearing a row removes its notes, every step and any length, and no other row's");
            {
                wwd::setStepOn (clip, 38, 1, true);
                wwd::setStepOn (clip, 38, 5, true);
                const auto count = [&clip] (int note)
                {
                    int n = 0;
                    for (auto* m : clip.getSequence().getNotes())
                        n += m->getNoteNumber() == note ? 1 : 0;
                    return n;
                };
                const auto others = clip.getSequence().getNumNotes() - count (38);
                expect (count (38) >= 2);
                wwd::clearRow (clip, 38);
                expectEquals (count (38), 0);
                expectEquals (clip.getSequence().getNumNotes(), others);
            }

            beginTest ("Length: 2 bars makes the loop 32 steps");
            wwd::setLengthInBars (clip, 2);
            expectEquals (wwd::stepsOf (clip), 32);
            expectWithinAbsoluteError (wwd::lengthInBars (clip), 2.0, 1e-9);
            wwd::setLengthInBars (clip, 1);

            beginTest ("Rows: + Row takes the next note up; moving renumbers notes and steps follow; Note... swaps; removing deletes notes");
            {
                wwd::setStepOn (clip, 37, 2, true);
                auto* fifth = wwd::addRow (*track);
                expectEquals (fifth->getRowNote(), 40);

                um->beginNewTransaction();
                wwd::moveRow (kick, 2);   // the kick (36) to the third place: 37 -> 36, 38 -> 37, kick -> 38
                expectEquals (kick.getRowNote(), 38);
                expect (wwd::isStepOn (clip, 38, 0) && wwd::isStepOn (clip, 38, 4), "the kick's steps went with it");
                expect (wwd::isStepOn (clip, 36, 2) && ! wwd::isStepOn (clip, 36, 0), "the row that was on 37 is on 36");
                expect (wwd::rowsOf (*track)[2] == &kick);
                um->undo();
                expectEquals (kick.getRowNote(), 36);
                expect (wwd::isStepOn (clip, 36, 0) && wwd::isStepOn (clip, 37, 2), "one undo step puts it back");

                um->beginNewTransaction();
                wwd::setRowNote (kick, 37);
                expectEquals (kick.getRowNote(), 37);
                expectEquals (rows[1]->getRowNote(), 36);
                expect (wwd::isStepOn (clip, 37, 0) && wwd::isStepOn (clip, 36, 2), "the two rows swap, steps and all");
                um->undo();

                um->beginNewTransaction();
                wwd::removeRow (*fifth);
                wwd::removeRow (*rows[1]);
                expect (! wwd::isStepOn (clip, 37, 2), "removing a row deletes its notes");
                expectEquals (wwd::rowsOf (*track).size(), 3);
                um->undo();
                expectEquals (wwd::rowsOf (*track).size(), 5);
                expect (wwd::isStepOn (clip, 37, 2));
                wwd::removeRow (*wwd::rowFor (*track, 40));
            }

            beginTest ("Rendering: a click on beats 1-4 sounds on the right samples");
            {
                writeClick (t.folder.getChildFile ("click.wav"));
                expectEquals (wwd::loadSample (kick, t.folder.getChildFile ("click.wav")), juce::String());
                wwd::test::waitForLoad (kick);
                kick.velocity->setParameter (0.0f, juce::dontSendNotification);
                edit.clickTrackEnabled = false;   // a new song has the metronome on
                for (auto* other : te::getAudioTracks (edit))
                    if (other != track)
                        other->setMute (true);

                const auto out = renderTwoSeconds (edit);
                std::vector<int> hits;
                for (int i = 0; i < out.getNumSamples(); ++i)
                    if (std::abs (out.getSample (0, i)) > 0.5f)
                        hits.push_back (i);
                expect (hits == std::vector<int> { 0, 24000, 48000, 72000 }, "onsets at " + juce::String (hits.size()) + " places");
            }

            beginTest ("Rendering: a step with Pitch +12 plays its row's sample an octave up, through the engine");
            {
                const auto file = t.folder.getChildFile ("long.wav");
                {
                    juce::AudioBuffer<float> buffer (1, 4800);
                    for (int i = 0; i < 4800; ++i)
                        buffer.setSample (0, i, 0.5f);
                    juce::WavAudioFormat wav;
                    std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (new juce::FileOutputStream (file), rate, 1, 32, {}, 0));
                    writer->writeFromAudioSampleBuffer (buffer, 0, 4800);
                }
                auto& tone = *rows[1];
                expectEquals (wwd::loadSample (tone, file), juce::String());
                wwd::test::waitForLoad (tone);
                tone.velocity->setParameter (0.0f, juce::dontSendNotification);
                wwd::setStepOn (clip, 37, 2, false);
                wwd::setStepOn (clip, 37, 9, true);   // at 1.125 s, sample 54000
                wwd::setValue (*wwd::stepNote (clip, 37, 9), wwd::StepValue::pitch, 12, um);
                const auto out = renderTwoSeconds (edit);
                int loud = 0;
                for (int i = 54001; i < 70000; ++i)
                    loud += std::abs (out.getSample (0, i)) > 0.25f ? 1 : 0;
                expectWithinAbsoluteError (loud, 2399, 4, "an octave up lasts half as long");
                wwd::setStepOn (clip, 37, 9, false);
            }

            wwd::setValue (*wwd::stepNote (clip, 36, 0), wwd::StepValue::chance, 50, um);
            wwd::setValue (*wwd::stepNote (clip, 36, 4), wwd::StepValue::pitch, 7, um);
            wwd::setGroove (clip, { "Swing 16ths", 30.0f });
            expect (song.save());
        }

        beginTest ("Round trip: rows' notes, clip notes with Pitch and Chance, groove, seed and loop survive save and open");
        {
            wwd::Song song (t.engine, songFile);
            te::AudioTrack* track = nullptr;
            for (auto* candidate : te::getAudioTracks (song.getEdit()))
                if (wwd::isBeatTrack (*candidate))
                    track = candidate;
            expect (track != nullptr);
            const auto rows = wwd::rowsOf (*track);
            expectEquals (rows.size(), 4);
            for (int i = 0; i < rows.size(); ++i)
                expectEquals (rows[i]->getRowNote(), 36 + i);
            auto& clip = firstClip (*track);
            for (int step = 0; step < 16; ++step)
                expect (wwd::isStepOn (clip, 36, step) == (step % 4 == 0));
            expectEquals (wwd::getValue (*wwd::stepNote (clip, 36, 0), wwd::StepValue::chance), 50);
            expectEquals (wwd::getValue (*wwd::stepNote (clip, 36, 4), wwd::StepValue::pitch), 7);
            expect (wwd::grooveOf (clip) == wwd::GrooveSettings { "Swing 16ths", 30.0f });
            expect (wwd::chanceSeed (clip) != 0);
            expect (wwd::loopBeats (clip) == juce::Range<double> (0.0, 4.0));
            expectEquals (rows[0]->getSamplePath(), juce::String ("assets/samples/click.wav"));

            beginTest ("A loaded sample has a waveform summary");
            wwd::test::waitForLoad (*rows[0]);
            const auto wave = rows[0]->getWaveform();
            expect (wave != nullptr && (int) wave->size() == wwd::waveformBins);
            expectWithinAbsoluteError ((*wave)[0].getEnd(), 1.0f, 1e-6f);
            expect (rows[2]->getWaveform() == nullptr, "an empty row has none");

            beginTest ("Dropping files: onto a row replaces it and adds the rest above it; with no row adds rows at the top; 16 at most");
            {
                auto& snare = *rows[2];
                wwd::setStepOn (clip, 38, 3, true);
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
                expectEquals (now[2]->getRowNote(), 38);
                expect (now[3] == &snare && snare.getRowNote() == 39 && wwd::isStepOn (clip, 39, 3), "the rows above move up with their steps");

                expectEquals (wwd::dropSamples (*track, { t.folder.getChildFile ("ride.wav") }, nullptr), juce::String());
                expectEquals (wwd::rowsOf (*track).getLast()->getSampleName(), juce::String ("ride"));

                juce::Array<juce::File> many;
                for (int i = 0; i < wwd::maxRows; ++i)
                    many.add (t.folder.getChildFile ("ride.wav"));
                expect (wwd::dropSamples (*track, many, nullptr).contains (juce::String (wwd::maxRows)));
                expectEquals (wwd::rowsOf (*track).size(), wwd::maxRows);
            }
        }

        beginTest ("Steps of any size, patterns of any length, and variations in one clip");
        {
            wwd::Song song (t.engine, t.folder.getChildFile ("Songs/Steps/Steps.wwdsong"));
            auto& edit = song.getEdit();
            auto* track = wwd::addBeatTrack (edit);
            auto& clip = *wwd::addClip (*track, { te::TimePosition(), te::TimePosition::fromSeconds (8.0) });
            edit.getUndoManager().beginNewTransaction();
            wwd::setStepsPerBeat (clip, 6);
            expectEquals (wwd::stepsOf (clip), 24);
            wwd::setStepOn (clip, 36, 1, true);
            const auto& note = *clip.getSequence().getNotes()[0];
            expectWithinAbsoluteError (note.getStartBeat().inBeats(), 1.0 / 6.0, 1.0e-4);
            expect (wwd::isStepOn (clip, 36, 1) && ! wwd::isStepOn (clip, 36, 0) && ! wwd::isStepOn (clip, 36, 2));
            wwd::undo (edit);
            expectEquals (wwd::stepsOf (clip), 16);

            wwd::setLengthInSteps (clip, 14);   // 7/8 in a 4/4 song
            wwd::setStepOn (clip, 36, 0, true);
            expectEquals (wwd::stepsOf (clip), 14);
            const auto times = onsets (clip, 36);
            expect (times.size() >= 4);
            for (size_t i = 0; i < times.size(); ++i)
                expectWithinAbsoluteError (times[i], (double) i * 1.75, 1.0e-6);

            edit.getUndoManager().beginNewTransaction();
            wwd::showVariation (clip, 1);   // B, a copy of A
            expect (wwd::variationOf (clip) == 1 && wwd::hasVariation (clip, 0) && ! wwd::hasVariation (clip, 2) && wwd::isStepOn (clip, 36, 0));
            wwd::setStepOn (clip, 36, 0, false);
            wwd::setStepOn (clip, 37, 3, true);
            wwd::setValue (*wwd::stepNote (clip, 37, 3), wwd::StepValue::chance, 40, &edit.getUndoManager());
            wwd::setLengthInSteps (clip, 8);
            wwd::showVariation (clip, 0);
            expect (wwd::isStepOn (clip, 36, 0) && ! wwd::isStepOn (clip, 37, 3) && wwd::stepsOf (clip) == 14);
            expect (song.save());
            {
                wwd::Song again (t.engine, song.getFile());
                auto& loaded = firstClip (*te::getAudioTracks (again.getEdit()).getLast());
                wwd::showVariation (loaded, 1);
                expect (wwd::isStepOn (loaded, 37, 3) && ! wwd::isStepOn (loaded, 36, 0) && wwd::stepsOf (loaded) == 8);
                expectEquals (wwd::getValue (*wwd::stepNote (loaded, 37, 3), wwd::StepValue::chance), 40);
                expect (onsets (loaded, 36).empty());
            }
            // A row's new note, and its going, reach the variations that aren't playing.
            wwd::moveRow (*wwd::rowFor (*track, 37), 0);   // to 36
            wwd::showVariation (clip, 1);
            expect (wwd::isStepOn (clip, 36, 3) && ! wwd::isStepOn (clip, 37, 3));
            wwd::showVariation (clip, 0);
            wwd::removeRow (*wwd::rowFor (*track, 36));
            wwd::showVariation (clip, 1);
            expect (! wwd::isStepOn (clip, 36, 3));
            wwd::undo (edit);   // all of it was one step
            expect (! wwd::hasVariations (clip) && wwd::isStepOn (clip, 36, 0) && wwd::stepsOf (clip) == 14);
        }

        beginTest ("A row's own channel takes its sound, and only its, out of the beat track");
        {
            wwd::Song song (t.engine, t.folder.getChildFile ("Songs/Channels/Channels.wwdsong"));
            auto& edit = song.getEdit();
            edit.clickTrackEnabled = false;
            auto* track = wwd::addBeatTrack (edit);
            auto clip = wwd::addClip (*track, { te::TimePosition(), te::TimePosition::fromSeconds (2.0) });
            auto rows = wwd::rowsOf (*track);
            for (int i = 0; i < 3; ++i)
            {
                const auto file = t.folder.getChildFile ("row " + juce::String (i) + ".wav");
                writeClick (file);
                expectEquals (wwd::dropSamples (*track, { file }, rows[i]), juce::String());
                wwd::setStepOn (*clip, rows[i]->getRowNote(), 4 * i, true);   // at 0, 0.5 and 1 s
            }
            for (int tries = 0; tries < 200 && ! std::all_of (rows.begin(), rows.begin() + 3, [] (auto* r) { return r->getStatus() == wwd::SamplerPlugin::Status::ready; }); ++tries)
                juce::Thread::sleep (10);
            const auto levels = [&]
            {
                const auto out = renderTwoSeconds (edit);
                std::array<float, 3> peaks;
                for (int i = 0; i < 3; ++i)
                    peaks[(size_t) i] = out.getMagnitude (0, i * 24000, 4000);
                return peaks;
            };
            const auto whole = levels();
            expect (whole[0] > 0.1f && whole[1] > 0.1f && whole[2] > 0.1f);

            edit.getUndoManager().beginNewTransaction();
            auto* channel = wwd::addRowChannel (*rows[1]);
            expect (channel != nullptr && wwd::rowChannel (*rows[1]) == channel && wwd::hasRowChannels (*track));
            expectEquals (channel->getName(), juce::String ("row 1"));
            const auto same = levels();
            for (size_t i = 0; i < 3; ++i)
                expectWithinAbsoluteError (same[i], whole[i], 0.001f);   // nothing twice, nothing lost

            auto* second = wwd::addRowChannel (*rows[2]);
            wwd::faderOf (*channel)->setVolumeDb (-100.0f);
            auto now = levels();
            expect (now[0] > 0.1f && now[1] < 0.001f && now[2] > 0.1f, "its fader moves only its row");
            wwd::faderOf (*channel)->setVolumeDb (0.0f);
            wwd::faderOf (*track)->setVolumeDb (-100.0f);
            now = levels();
            expect (now[0] < 0.001f && now[1] > 0.1f && now[2] > 0.1f, "the beat track's moves only the rest");
            wwd::faderOf (*track)->setVolumeDb (0.0f);
            wwd::toggleMute (*track);
            now = levels();
            expect (now[0] < 0.001f && now[1] < 0.001f && now[2] < 0.001f, "muting the beat track mutes every row");
            wwd::toggleMute (*track);
            wwd::toggleSolo (*channel);
            now = levels();
            expect (now[0] < 0.001f && now[1] > 0.1f && now[2] < 0.001f, "soloing a channel leaves its row");
            wwd::toggleSolo (*channel);

            // Devices moved and added around it leave it whole.
            auto* added = wwd::addRow (*track);
            expect (added != nullptr);
            expect (wwd::moveDevices (*track, { rows[1] }, added, {}));
            now = levels();
            expect (now[0] > 0.1f && now[1] > 0.1f && now[2] > 0.1f && wwd::rowChannel (*rows[1]) == channel && wwd::rowChannel (*rows[2]) == second);

            wwd::deleteTracks (edit, { channel });   // the row plays in the beat track again
            now = levels();
            expect (now[1] > 0.1f && wwd::rowChannel (*rows[1]) == nullptr);
            wwd::faderOf (*second)->setVolumeDb (-100.0f);
            now = levels();
            expect (now[1] > 0.1f && now[2] < 0.001f, "and not in the next row's channel");
            wwd::addRowChannel (*rows[1]);
            wwd::removeRowChannel (*rows[1]);
            now = levels();
            expect (now[1] > 0.1f && now[2] < 0.001f, "nor when its own is taken away by hand");
            wwd::faderOf (*second)->setVolumeDb (0.0f);

            // The channels go where the beat track goes, and go with it.
            auto* bus = wwd::addBus (edit);
            wwd::routeTo (*track, bus);
            expect (wwd::outputOf (*second) == bus);
            wwd::routeTo (*track, nullptr);
            expect (wwd::outputOf (*second) == nullptr);
            edit.getUndoManager().beginNewTransaction();
            wwd::deleteTracks (edit, { track, second });
            expect (! te::getAudioTracks (edit).contains (track) && ! te::getAudioTracks (edit).contains (second) && te::getAudioTracks (edit).contains (bus));
            wwd::undo (edit);
            for (auto* back : te::getAudioTracks (edit))
                if (wwd::isBeatTrack (*back))
                    track = back;
            rows = wwd::rowsOf (*track);
            second = wwd::rowChannel (*rows[2]);
            expect (second != nullptr);
            wwd::deleteTracks (edit, { bus });

            // As many rows as there can be, all with channels, still fit.
            while (wwd::rowsOf (*track).size() < wwd::maxRows)
                wwd::addRow (*track);
            for (auto* row : wwd::rowsOf (*track))
                expect (wwd::addRowChannel (*row) != nullptr);
            expectEquals (track->pluginList.getPluginsOfType<wwd::RowCutPlugin>().size(), wwd::maxRows + 1);
            wwd::faderOf (*track)->setVolumeDb (-100.0f);
            expect (levels()[0] > 0.1f, "each in its own");
            wwd::faderOf (*track)->setVolumeDb (0.0f);
            for (auto* row : wwd::rowsOf (*track))
                if (row != rows[2])
                    wwd::removeRowChannel (*row);
            while (wwd::rowsOf (*track).size() > 4)
                wwd::removeRow (*wwd::rowsOf (*track).getLast());
            wwd::removeRowChannel (*rows[2]);
            expect (! wwd::hasRowChannels (*track) && ! te::getAudioTracks (edit).contains (second));
            expectWithinAbsoluteError (levels()[2], whole[2], 0.001f);
        }

        beginTest ("A song from before 9.0b opens with its patterns as clips' notes, rows on 36 up, and no pattern player");
        {
            const auto source = juce::File (WWD_TEST_DATA).getChildFile ("old-beats");
            const auto folder = t.folder.getChildFile ("Songs/Old beats");
            source.copyDirectoryTo (folder);
            wwd::Song song (t.engine, folder.getChildFile ("Old beats.wwdsong"));
            auto& edit = song.getEdit();
            te::AudioTrack* track = nullptr;
            for (auto* candidate : te::getAudioTracks (edit))
                if (wwd::isBeatTrack (*candidate))
                    track = candidate;
            expect (track != nullptr);
            if (track == nullptr)
                return;
            for (auto* plugin : track->pluginList)
                expect (plugin->getPluginType() != "wwdPatternPlayer");
            expect (! track->state.getChildWithName ("WWD_OLD_PATTERNS").isValid());
            const auto rows = wwd::rowsOf (*track);
            expectEquals (rows.size(), 4);
            for (int i = 0; i < rows.size(); ++i)
                expectEquals (rows[i]->getRowNote(), 36 + i);

            const auto clips = track->getClips();
            expectEquals (clips.size(), 3);
            juce::StringArray names;
            for (auto* c : clips)
            {
                auto& midi = dynamic_cast<te::MidiClip&> (*c);
                names.add (c->getName());
                expect (! c->state.hasProperty ("pattern"));
                expect (wwd::loopBeats (midi) == juce::Range<double> (0.0, 4.0), "Loop on over 16 steps");
            }
            expect (names == juce::StringArray { "Groove", "Groove", "Pattern 1" }, names.joinIntoString (", "));
            auto& groove = dynamic_cast<te::MidiClip&> (*clips[0]);
            expect (wwd::grooveOf (groove) == wwd::GrooveSettings { "Swing 16ths", 50.0f }, "the old swing is Swing 16ths at the same amount");
            expect (! groove.state.hasProperty ("swing"));
            expectEquals (wwd::getValue (*wwd::stepNote (groove, 37, 6), wwd::StepValue::velocity), 70);
            expectEquals (wwd::getValue (*wwd::stepNote (groove, 37, 10), wwd::StepValue::pitch), 5);
            expectEquals (wwd::getValue (*wwd::stepNote (groove, 38, 0), wwd::StepValue::chance), 50);
            expectEquals (wwd::getValue (*wwd::stepNote (groove, 38, 1), wwd::StepValue::chance), 100);
            expectEquals (wwd::getValue (*wwd::stepNote (groove, 36, 0), wwd::StepValue::velocity), 100);

            // Every note-on the old player scheduled (rows without chance), at the same time, from the new clips.
            std::map<int, std::vector<double>> before, after;   // note: times
            for (const auto& line : juce::StringArray::fromLines (source.getChildFile ("schedule.txt").loadFileAsString()))
            {
                const auto parts = juce::StringArray::fromTokens (line, " ", {});
                if (parts.size() == 4 && parts[1].getIntValue() != 3)
                    before[35 + parts[1].getIntValue()].push_back (parts[0].getDoubleValue());
            }
            for (auto* c : clips)
                for (int note : { 36, 37, 39 })
                    for (auto time : onsets (dynamic_cast<te::MidiClip&> (*c), note))
                        after[note].push_back (time);
            for (auto& [note, times] : after)
                std::sort (times.begin(), times.end());
            for (auto& [note, times] : before)
            {
                expectEquals ((int) after[note].size(), (int) times.size(), "note " + juce::String (note));
                for (size_t i = 0; i < std::min (times.size(), after[note].size()); ++i)
                    expectWithinAbsoluteError (after[note][i], times[i], 1e-4);
            }
        }
    }
};

static BeatTest beatTest;
} // namespace
