#include "engine/Beat.h"
#include "engine/Clips.h"
#include "engine/SongPiece.h"
#include "engine/MidiFiles.h"
#include "engine/Notes.h"
#include "engine/Session.h"
#include "engine/Song.h"
#include "engine/SongParts.h"
#include "engine/Transport.h"
#include "engine/Tracks.h"
#include "PluginCheck.h"
#include "TestEngine.h"

namespace
{
namespace te = tracktion;
using wwd::CellState;

class SessionTest final : public juce::UnitTest
{
public:
    SessionTest() : UnitTest ("Session grid (session.md)", "WorldsWorstDAW") {}

    static constexpr int second = 48000;

    static te::HostedAudioDeviceInterface::Parameters params()
    {
        te::HostedAudioDeviceInterface::Parameters p;
        p.sampleRate = 48000.0;
        p.blockSize = 256;
        return p;
    }
    static double beatOf (te::Edit& edit, te::TimePosition time) { return edit.tempoSequence.toBeats (time).inBeats(); }

    void runTest() override
    {
        wwd::test::TestEngine t;
        const auto seconds = [] (double s) { return te::TimePosition::fromSeconds (s); };
        const auto tone = t.folder.getChildFile ("tone.wav");
        wwd::test::writeTone (tone);
        const auto file = t.folder.getChildFile ("Jam").getChildFile ("Jam.wwdsong");

        beginTest ("Cells: made, copied in and out, scenes duplicated and deleted; saved, undone, and kept off the timeline");
        {
            {
                wwd::Song song (t.engine, file);
                auto& edit = song.getEdit();
                auto& undo = edit.getUndoManager();
                auto* keys = wwd::addMidiTrack (edit, nullptr);
                auto* audio = wwd::addAudioTrack (edit);
                expectEquals (wwd::numScenes (edit), 0);

                undo.beginNewTransaction();
                auto* cell = wwd::addCell (*keys, 1);
                expect (cell != nullptr && wwd::isCell (*cell) && wwd::loops (*cell));
                expectWithinAbsoluteError (cell->getLengthInBeats().inBeats(), 4.0, 1.0e-6);
                expectEquals (wwd::sceneOf (*cell), 1);
                expect (keys->getClips().isEmpty(), "not on the timeline");
                expect (wwd::addCell (*audio, 0) == nullptr);
                expect (wwd::copyToCell (*cell, *audio, 0) == nullptr);
                wwd::undo (edit);
                expectEquals (wwd::numScenes (edit), 0);
                wwd::redo (edit);
                expect (wwd::cellClip (*keys, 1) != nullptr);

                undo.beginNewTransaction();
                wwd::ClipNotes (*dynamic_cast<te::MidiClip*> (wwd::cellClip (*keys, 1))).add ({ 0, 0.0, 1.0, 60, 100 });
                wwd::setSceneName (edit, 1, "Drop");
                wwd::duplicateScene (edit, 1);
                expectEquals (wwd::numScenes (edit), 3);
                expectEquals (wwd::sceneName (edit, 2), juce::String ("Drop"));
                auto* copy = dynamic_cast<te::MidiClip*> (wwd::cellClip (*keys, 2));
                expect (copy != nullptr && wwd::ClipNotes (*copy).notes().size() == 1);
                wwd::deleteScene (edit, 0);
                expect (wwd::cellClip (*keys, 0) != nullptr && wwd::numScenes (edit) == 2);

                auto* out = wwd::copyToTimeline (*wwd::cellClip (*keys, 0), *keys, seconds (4.0));
                expect (out != nullptr && ! wwd::isCell (*out) && keys->getClips().size() == 1);
                wwd::copyToTimeline (*wwd::cellClip (*keys, 0), *keys, seconds (4.0));
                expectEquals (keys->getClips().size(), 1, "it replaces what it covers");
                expect (wwd::dropAudioClips (edit, audio, seconds (0.0), { tone }).isEmpty());
                expect (wwd::copyToCell (*audio->getClips()[0], *audio, 0) != nullptr);
                keys->playSlotClips = true;   // saved mid-jam
                expect (song.save());
            }
            wwd::Song song (t.engine, file);
            auto& edit = song.getEdit();
            expectEquals (wwd::numScenes (edit), 2);
            expectEquals (wwd::sceneName (edit, 0), juce::String ("Drop"));
            expect (! wwd::anyPlaysCells (edit), "opens on the arrangement");
            int cells = 0;
            for (auto* track : te::getAudioTracks (edit))
                for (int i = 0; i < 2; ++i)
                    cells += wwd::cellClip (*track, i) != nullptr ? 1 : 0;
            expectEquals (cells, 3);
        }

        beginTest ("A new cell is one undo step, however long playback takes to pick it up");
        {
            te::test_utilities::EnginePlayer player (t.engine, params());
            wwd::Song song (t.engine, t.folder.getChildFile ("Late").getChildFile ("Late.wwdsong"));
            auto& edit = song.getEdit();
            auto& undo = edit.getUndoManager();
            auto* keys = wwd::addMidiTrack (edit, nullptr);
            auto* audio = wwd::addAudioTrack (edit);
            wwd::ensureScenes (edit, 1);
            expect (wwd::dropAudioClips (edit, audio, seconds (0.0), { tone }).isEmpty());
            auto* sound = audio->getClips()[0];
            pumpMessages (100);   // Tracktion sorts new tracks a message later
            edit.getTransport().ensureContextAllocated();
            const auto oneStep = [&] (te::AudioTrack& track, const std::function<void()>& make)
            {
                undo.beginNewTransaction();
                make();
                expect (wwd::cellClip (track, 0) != nullptr);
                undo.beginNewTransaction();   // as Tracktion does by itself a moment after a change
                edit.getTransport().ensureContextAllocated (true);
                pumpMessages (100);
                wwd::undo (edit);
                expect (wwd::cellClip (track, 0) == nullptr, track.getName());
            };
            oneStep (*keys, [&] { wwd::addCell (*keys, 0); });
            oneStep (*audio, [&] { wwd::copyToCell (*sound, *audio, 0); });
        }

        // Two cells of an audio track and one of another, at 120 (a bar is 2 s); an arrangement clip under the first.
        wwd::Song song (t.engine, t.folder.getChildFile ("Play").getChildFile ("Play.wwdsong"));
        auto& edit = song.getEdit();
        for (auto* track : te::getAudioTracks (edit))
            wwd::deleteTracks (edit, { track });
        auto* keys = wwd::addMidiTrack (edit, nullptr);
        auto* other = wwd::addMidiTrack (edit, nullptr);
        auto* a = wwd::addCell (*keys, 0);
        auto* b = wwd::addCell (*keys, 1);
        auto* c = wwd::addCell (*other, 0);
        wwd::ClipNotes (*a).add ({ 0, 0.0, 1.0, 60, 100 });
        auto* under = wwd::addClip (*keys, { seconds (0.0), seconds (12.0) });
        expect (under != nullptr);
        auto& transport = edit.getTransport();
        const auto rewind = [&]
        {
            transport.stop (false, false);
            wwd::backToArrangement (edit);
            transport.setPosition (seconds (0.0));
        };

        beginTest ("Launching: starts the song on the bar; the next waits for the bar and takes over there; stop, scenes, modes");
        {
            auto player = te::test_utilities::createEnginePlayer (edit, params());
            transport.stop (false, false);   // the player starts it
            player->process (second / 10);
            transport.setPosition (seconds (0.5));
            player->process (second / 10);
            expect (! transport.isPlaying());
            wwd::pressCell (*a);
            expect (transport.isPlaying());
            player->process (second / 2);
            expect (wwd::cellState (*a) == CellState::playing);
            const auto intoBar = [] (te::Clip& clip) { const auto beat = clip.getLaunchHandle()->getPlayedRange()->getStart().inBeats(); return std::abs (beat - 4.0 * std::round (beat / 4.0)); };
            expectWithinAbsoluteError (intoBar (*a), 0.0, 1.0e-3);
            expect (wwd::playsCells (*keys) && ! wwd::playsCells (*other));
            wwd::launchCell (*c);   // while playing, a track keeps its arrangement until the cell is about to start
            expect (! wwd::playsCells (*other));
            wwd::stopCells (*other);
            expect (wwd::cellState (*c) == CellState::stopped);
            expectWithinAbsoluteError (wwd::cellProgress (*a), 0.25, 0.05);

            wwd::pressCell (*b);
            expect (wwd::cellState (*b) == CellState::waiting && wwd::cellState (*a) == CellState::stopping);
            player->process (second * 2);
            expect (wwd::cellState (*b) == CellState::playing && wwd::cellState (*a) == CellState::stopped);
            expectWithinAbsoluteError (intoBar (*b), 0.0, 1.0e-3);
            const auto length = b->getLaunchHandle()->getPlayedRange()->getLength().inBeats();
            expect (length > 0.9 && length < 1.5, "from bar 2, not before");

            wwd::launchScene (edit, 0);
            player->process (second * 2);
            expect (wwd::cellState (*a) == CellState::playing && wwd::cellState (*c) == CellState::playing && wwd::cellState (*b) == CellState::stopped);
            wwd::launchScene (edit, 1);   // nothing there on the other track: it stops
            player->process (second * 2);
            expect (wwd::cellState (*b) == CellState::playing && wwd::cellState (*c) == CellState::stopped);

            wwd::setLaunchMode (*b, wwd::LaunchMode::toggle);
            wwd::pressCell (*b);
            expect (wwd::cellState (*b) == CellState::stopping);
            player->process (second * 2);
            expect (wwd::cellState (*b) == CellState::stopped);
            expect (wwd::playsCells (*keys), "silent until it goes back");

            wwd::setLaunchMode (*c, wwd::LaunchMode::gate);
            edit.getLaunchQuantisation().type = te::LaunchQType::none;
            wwd::pressCell (*c);
            player->process (second / 10);
            expect (wwd::cellState (*c) == CellState::playing, "at once");
            wwd::releaseCell (*c);
            player->process (second / 10);
            expect (wwd::cellState (*c) == CellState::stopped);
            edit.getLaunchQuantisation().type = te::LaunchQType::bar;

            wwd::pressCell (*a);
            player->process (second * 2);
            wwd::backToArrangement (*keys);
            player->process (second / 10);
            expect (! wwd::playsCells (*keys) && wwd::cellState (*a) == CellState::stopped);
            rewind();
            player->process (second / 10);
        }

        beginTest ("Cells swap places; sounds, MIDI files and pastes land in cells, one below the other, and never on the timeline; editing the timeline leaves cells alone");
        {
            wwd::Song song (t.engine, t.folder.getChildFile ("Fill").getChildFile ("Fill.wwdsong"));
            auto& edit = song.getEdit();
            auto* keys = wwd::addMidiTrack (edit, nullptr);
            auto* audio = wwd::addAudioTrack (edit);
            edit.getUndoManager().beginNewTransaction();
            auto* a = wwd::addCell (*keys, 0);
            auto* b = wwd::addCell (*keys, 1);
            a->setName ("A");
            b->setName ("B");
            wwd::setSceneColour (edit, 0, 4);
            const auto swapped = wwd::moveCells ({ a, b }, { { keys, 1 }, { keys, 0 } }, false);
            expectEquals (swapped.size(), 2);
            expectEquals (wwd::cellClip (*keys, 0)->getName(), juce::String ("B"));
            expectEquals (wwd::cellClip (*keys, 1)->getName(), juce::String ("A"));
            expectEquals (wwd::moveCells ({ wwd::cellClip (*keys, 0) }, { { audio, 0 } }, true).size(), 0, "an audio track takes no notes");
            wwd::duplicateScene (edit, 0);
            expectEquals (wwd::sceneColour (edit, 1), 4);

            juce::String problem;
            auto* lane = wwd::addClip (*keys, { seconds (0.0), seconds (2.0) });
            const auto sounds = wwd::filesToCells (*audio, 1, { tone, tone }, problem);
            expect (problem.isEmpty() && sounds.size() == 2 && audio->getClips().isEmpty());
            expect (wwd::cellClip (*audio, 0) == nullptr && wwd::cellClip (*audio, 1) != nullptr && wwd::cellClip (*audio, 2) != nullptr);
            const auto midi = t.folder.getChildFile ("part.mid");
            wwd::ClipNotes (*dynamic_cast<te::MidiClip*> (lane)).add ({ 0, 0.0, 1.0, 64, 100 });
            expect (wwd::exportMidiFile (*dynamic_cast<te::MidiClip*> (lane), midi).isEmpty());
            const auto tracks = te::getAudioTracks (edit).size();
            const auto notes = wwd::filesToCells (*keys, 5, { midi }, problem);
            expect (problem.isEmpty() && notes.size() == 1 && wwd::cellClip (*keys, 5) == notes.getFirst());
            expect (keys->getClips().size() == 1 && te::getAudioTracks (edit).size() == tracks);

            wwd::SongPiece board;
            board.copy (juce::Array<te::Clip*> { notes.getFirst() });
            const auto pasted = wwd::moveIntoCells (board.paste (edit, *keys, wwd::spareTime (edit)), 6);
            expect (pasted.size() == 1 && wwd::cellClip (*keys, 6) != nullptr && keys->getClips().size() == 1);

            // An automated clip in a cell: its lane is the timeline's, so it stays as it was.
            auto& gain = keys->getVolumePlugin()->volParam->getCurve();
            gain.addPoint (seconds (0.5), 0.2f, 0.0f);
            gain.addPoint (seconds (1.5), 0.7f, 0.0f);
            board.copy (juce::Array<te::Clip*> { lane }, true);
            std::vector<int> one;
            expectEquals (wwd::moveIntoCells (board.paste (edit, *keys, wwd::spareTime (edit), &one), 7, one).size(), 1);
            expect (gain.getNumPoints() == 2 && keys->getClips().size() == 1);

            // Two scenes, one between them empty: both come, as far apart, and one whose loop is off stays so.
            auto* lower = wwd::copyToCell (*wwd::cellClip (*keys, 5), *keys, 8);
            wwd::setLooping (*lower, false);
            board.copy (juce::Array<te::Clip*> { wwd::cellClip (*keys, 6), lower });
            std::vector<int> scenes;
            const auto laid = board.paste (edit, *keys, wwd::spareTime (edit), &scenes);
            const auto both = wwd::moveIntoCells (laid, 10, scenes);
            expect (both.size() == 2 && wwd::cellClip (*keys, 10) != nullptr && wwd::cellClip (*keys, 11) == nullptr && wwd::cellClip (*keys, 12) != nullptr);
            expect (both.size() == 2 && wwd::loops (*both[0]) && ! wwd::loops (*both[1]) && keys->getClips().size() == 1);

            auto* cell = wwd::cellClip (*keys, 5);
            expect (wwd::splitClips ({ cell }, seconds (1.0)).isEmpty() && wwd::duplicateClips ({ cell }).isEmpty() && wwd::clipsFrom ({ cell }).empty());
            expect (! wwd::playheadIn (*cell).has_value() && wwd::playheadIn (*lane).has_value());
        }

        beginTest ("Audio in a cell sounds at its own speed at any tempo, with nothing on its track's timeline");
        {
            wwd::Song sounds (t.engine, t.folder.getChildFile ("Sound").getChildFile ("Sound.wwdsong"));
            auto& e = sounds.getEdit();
            e.tempoSequence.getTempo (0)->setBpm (90.0);
            auto* track = wwd::addAudioTrack (e);
            expect (wwd::dropAudioClips (e, track, seconds (0.0), { tone }).isEmpty());
            auto* cell = wwd::copyToCell (*track->getClips()[0], *track, 0);
            track->getClips()[0]->removeFromParent();
            expect (cell != nullptr && track->getClips().isEmpty());
            juce::AudioBuffer<float> out;
            for (int pass = 0; pass < 2; ++pass)   // the first loads the file (TestEngine.h)
            {
                auto player = te::test_utilities::createEnginePlayer (e, params());
                e.getTransport().stop (false, false);
                player->process (second / 10);
                e.getTransport().setPosition (seconds (0.0));
                player->process (second / 10);
                wwd::launchCell (*cell);
                out = player->process (second / 2);
                wwd::backToArrangement (e);
                e.getTransport().stop (false, false);
            }
            expect (out.getMagnitude (0, second / 4, second / 8) > 0.1f);
            int crossings = 0;
            for (int i = second / 8 + 1; i < second * 3 / 8; ++i)
                crossings += out.getSample (0, i - 1) < 0.0f && out.getSample (0, i) >= 0.0f ? 1 : 0;
            expectWithinAbsoluteError (crossings, juce::roundToInt (0.05 * (second / 4) / juce::MathConstants<double>::twoPi), 1);
        }

        beginTest ("A launch just before the bar starts on that bar, not the one after; a playing cell pressed then starts again on it");
        {
            auto player = te::test_utilities::createEnginePlayer (edit, params());
            transport.setPosition (seconds (0.0));
            transport.play (false);
            player->process (second * 2 - 200);   // bar 2 (beat 4) is 200 samples off, less than a block
            const auto startBeat = [] (te::Clip& clip) { const auto played = clip.getLaunchHandle()->getPlayedRange(); return played ? played->getStart().inBeats() : -1000.0; };
            wwd::launchCell (*a);
            player->process (second / 2);
            expect (wwd::cellState (*a) == CellState::playing);
            const auto intoBar = [&] (te::Clip& clip) { const auto beat = startBeat (clip); return std::abs (beat - 4.0 * std::round (beat / 4.0)); };
            expectWithinAbsoluteError (intoBar (*a), 0.0, 0.05);
            expect (wwd::cellProgress (*a) < 0.3, "from that bar, not rounds ago");
            player->process (second * 2 - second / 2 - 200);   // the next bar, 200 samples off again
            wwd::launchCell (*a);
            player->process (second / 2);
            expect (wwd::cellState (*a) == CellState::playing);
            expectWithinAbsoluteError (intoBar (*a), 0.0, 0.05);
            expectWithinAbsoluteError (startBeat (*a), 8.0, 0.05);   // again, from this bar
            rewind();
            player->process (second / 10);
        }

        beginTest ("A jam becomes clips where they sounded, even one between two looks, in one undo step");
        {
            auto player = te::test_utilities::createEnginePlayer (edit, params());
            wwd::JamRecorder jam (edit);
            transport.setPosition (seconds (0.0));
            transport.play (false);
            player->process (second);
            jam.start (false);
            wwd::launchCell (*a);        // from bar 2
            player->process (second * 2);
            jam.look();
            wwd::launchCell (*b);        // bars 3 only, never looked at while it plays
            player->process (second * 2);
            wwd::launchCell (*a);        // from bar 4
            player->process (second * 2);
            jam.look();
            wwd::stopCells (*keys);      // to bar 5
            player->process (second * 2);
            transport.stop (false, false);

            edit.getUndoManager().beginNewTransaction();
            const auto made = jam.finish();
            expectEquals (made.size(), 3);
            for (int i = 0; i < made.size(); ++i)
            {
                expectWithinAbsoluteError (beatOf (edit, made[i]->getPosition().getStart()), 4.0 + 4.0 * i, 1.0e-2);
                expectWithinAbsoluteError (made[i]->getLengthInBeats().inBeats(), 4.0, 1.0e-2);
            }
            expect (other->getClips().isEmpty(), "not launched, not touched");
            expectWithinAbsoluteError (under->getPosition().getEnd().inSeconds(), 2.0, 1.0e-2);   // cut where the jam took over
            expect (! wwd::anyPlaysCells (edit) && ! jam.isRecording());
            expectEquals (keys->getClips().size(), 5);   // what lay before it and after it, and the jam
            wwd::undo (edit);
            expectEquals (keys->getClips().size(), 1);
            expectWithinAbsoluteError (keys->getClips()[0]->getPosition().getEnd().inSeconds(), 12.0, 1.0e-6);
        }

        beginTest ("A beat cell copied to another beat track brings its notes, and the rows and settings they need");
        {
            auto* from = wwd::addBeatTrack (edit);
            auto* to = wwd::addBeatTrack (edit);
            for (auto* row : wwd::rowsOf (*to))
                wwd::removeRow (*row);
            auto* cell = dynamic_cast<te::MidiClip*> (wwd::addCell (*from, 0));
            expect (cell != nullptr);
            auto* row = wwd::rowsOf (*from)[1];
            const auto note = row->getRowNote();
            wwd::setValue (*row->getAutomatableParameters()[0], row->getAutomatableParameters()[0]->getValueRange().getEnd());
            wwd::setStepOn (*cell, note, 2, true);
            wwd::SongPiece board;
            board.copy ({ cell });
            std::vector<int> scenes;
            const auto made = wwd::moveIntoCells (board.paste (edit, *to, seconds (100.0), &scenes), 1, scenes);
            expectEquals (made.size(), 1);
            auto* copy = made.isEmpty() ? nullptr : dynamic_cast<te::MidiClip*> (made[0]);
            expect (copy != nullptr && wwd::isCell (*copy) && copy->getSequence().getNumNotes() == 1);
            expect (to->getClips().isEmpty(), "nothing left in the arrangement");
            auto* brought = wwd::rowFor (*to, note);
            expect (brought != nullptr);
            if (brought != nullptr)
                expectWithinAbsoluteError (brought->getAutomatableParameters()[0]->getCurrentValue(), row->getAutomatableParameters()[0]->getCurrentValue(), 1.0e-4f);
            wwd::deleteTrack (*from);
            wwd::deleteTrack (*to);
        }

        beginTest ("A cell pressed again while it plays leaves no gap in the jam");
        {
            auto player = te::test_utilities::createEnginePlayer (edit, params());
            wwd::JamRecorder jam (edit);
            transport.setPosition (seconds (0.0));
            transport.play (false);
            player->process (second);
            jam.start (false);
            wwd::launchCell (*a);        // from bar 2
            player->process (second * 2);
            jam.look();
            wwd::launchCell (*a);        // again, from bar 3
            player->process (second * 2);
            jam.look();
            transport.stop (false, false);
            edit.getUndoManager().beginNewTransaction();
            const auto made = jam.finish();
            expect (made.size() >= 2);
            for (int i = 1; i < made.size(); ++i)
                expectWithinAbsoluteError (made[i]->getPosition().getStart().inSeconds(), made[i - 1]->getPosition().getEnd().inSeconds(), 1.0e-3);
            wwd::undo (edit);
            rewind();
            player->process (second / 10);
        }

        beginTest ("A jam leaves alone what's heard once its track is back on the arrangement, and what's put there after the song stops");
        {
            auto player = te::test_utilities::createEnginePlayer (edit, params());
            wwd::JamRecorder jam (edit);
            transport.setPosition (seconds (0.0));
            transport.play (false);
            player->process (second);
            jam.start (false);
            wwd::launchCell (*a);        // bar 2
            player->process (second * 2);
            jam.look();
            wwd::backToArrangement (*keys);   // in the middle of it
            jam.look();
            player->process (second * 4);
            jam.look();
            transport.stop (false, false);
            edit.getUndoManager().beginNewTransaction();
            const auto made = jam.finish();
            expectEquals (made.size(), 1);
            expectEquals (keys->getClips().size(), 3);
            const auto covered = std::any_of (keys->getClips().begin(), keys->getClips().end(), [&] (auto* clip)
                { return ! made.contains (clip) && clip->getEditTimeRange().contains (te::TimeRange { seconds (3.2), seconds (11.9) }); });
            expect (covered, "the arrangement after it went back is still there");
            wwd::undo (edit);
        }

        beginTest ("A cell goes on sounding round the song's loop, after a jump back, and when the song stops and plays again; a jam round a jump is written as heard");
        {
            wwd::Song sounds (t.engine, t.folder.getChildFile ("Round").getChildFile ("Round.wwdsong"));
            auto& e = sounds.getEdit();
            auto& tr = e.getTransport();
            auto* track = wwd::addAudioTrack (e);
            expect (wwd::dropAudioClips (e, track, seconds (0.0), { tone }).isEmpty());
            auto* cell = wwd::copyToCell (*track->getClips()[0], *track, 0);
            track->getClips()[0]->removeFromParent();
            expect (cell != nullptr);
            for (int pass = 0; pass < 2; ++pass)   // the first loads the file (TestEngine.h)
            {
                auto player = te::test_utilities::createEnginePlayer (e, params());
                const auto sounding = [&] (int length)
                {
                    const auto out = player->process (length);
                    return pass == 0 || out.getMagnitude (0, length / 2, length / 2) > 0.05f;
                };
                tr.stop (false, false);
                player->process (second / 10);
                tr.setPosition (seconds (4.0));
                player->process (second / 10);
                wwd::launchCell (*cell);
                expect (sounding (second), "launched at bar 3");
                tr.setPosition (seconds (0.0));
                expect (sounding (second), "back at the start");
                tr.stop (false, false);
                player->process (second / 10);
                tr.setPosition (seconds (0.0));
                tr.play (false);
                expect (sounding (second), "played again");
                tr.setLoopRange ({ seconds (0.0), seconds (2.0) });
                tr.looping = true;
                expect (sounding (second * 3), "round the loop");
                tr.looping = false;
                wwd::backToArrangement (e);
                tr.stop (false, false);
            }
        }
    }
};

SessionTest sessionTest;
} // namespace
