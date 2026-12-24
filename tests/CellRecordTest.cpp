#include "engine/CellRecorder.h"
#include "engine/Groove.h"
#include "engine/NoteDrives.h"
#include "engine/Clips.h"
#include "engine/Recorder.h"
#include "engine/Session.h"
#include "engine/Song.h"
#include "engine/TakeJournal.h"
#include "engine/Tracks.h"
#include "engine/Transport.h"
#include "ui/SongWatcher.h"
#include "PluginCheck.h"
#include "TestEngine.h"

namespace
{
namespace te = tracktion;
using wwd::CellState;

/** Recording into a session cell: what's played comes back round on the beat, a jam of it exports as it was heard, and a
    crash keeps it. */
class CellRecordTest final : public juce::UnitTest
{
public:
    CellRecordTest() : UnitTest ("Cells: recording into one (session.md)", "WorldsWorstDAW") {}

    static constexpr int beatSamples = 24000;   // at 120, 48 kHz
    static constexpr int block = 256;

    /** What comes in: each beat of a bar louder than the last, and each bar than the last. */
    static float levelAt (int sample) { return 0.05f + 0.03f * (float) ((sample / beatSamples) % 4) + 0.12f * (float) ((sample / (4 * beatSamples)) % 4); }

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
        sounds (t);
        notes (t);
        crash (t);
    }

    void sounds (wwd::test::TestEngine& t)
    {
        te::HostedAudioDeviceInterface::Parameters params;
        params.sampleRate = 48000.0;
        params.blockSize = block;
        te::test_utilities::EnginePlayer player (t.engine, params);
        for (auto* device : t.engine.getDeviceManager().getWaveInputDevices())
            device->setFilenameMask ("%projectdir%/assets/%track%");
        wwd::Song song (t.engine, t.folder.getChildFile ("Looper").getChildFile ("Looper.wwdsong"));
        auto& edit = song.getEdit();
        auto& transport = edit.getTransport();
        auto& cells = song.getRecorder().getCells();
        transport.ensureContextAllocated();
        auto* track = te::getAudioTracks (edit)[0];
        wwd::setTrackInput (*track, 1);
        edit.getLaunchQuantisation().type = te::LaunchQType::bar;

        edit.clickTrackEnabled = false;
        bool silent = false;   // nobody plays
        int played = 0;   // since Play, at the song's start
        juce::AudioBuffer<float> heard;
        std::unique_ptr<wwd::JamRecorder> jam;
        const auto play = [&] (double howManyBeats)
        {
            juce::AudioBuffer<float> out (1, juce::roundToInt (howManyBeats * beatSamples / block) * block);
            for (int at = 0; at < out.getNumSamples(); at += block)
            {
                juce::AudioBuffer<float> in (2, block);
                for (int i = 0; i < block; ++i)
                    for (int c = 0; c < 2; ++c)
                        in.setSample (c, i, (silent ? 0.0f : levelAt (played + i)) * std::sin ((float) (played + i) * juce::MathConstants<float>::twoPi / 48.0f));   // a cycle a millisecond
                const auto result = player.process (in);
                out.copyFrom (0, at, result, 0, 0, block);
                played += block;
                if (at / block % 4 == 0)
                {
                    pumpMessages (1);   // a clip that has just landed is given to playback a moment later
                    cells.look();
                    if (jam != nullptr)
                        jam->look();
                }
            }
            heard = out;
        };
        const auto rewind = [&]
        {
            transport.stop (false, false);
            wwd::backToArrangement (edit);
            juce::AudioBuffer<float> silence (2, 4800);
            silence.clear();
            player.process (silence);
            transport.setPosition ({});
            silence.clear();
            player.process (silence);
            played = 0;
        };
        const auto begin = [&]   // Play, and what comes in counted from the song's own start
        {
            pumpMessages (300);   // what has changed since is given to playback first
            rewind();
            transport.play (false);
            const auto at = [&] { return juce::roundToInt (transport.getCurrentPlaybackContext()->getSyncPoint()->unloopedTime.inSeconds() * 48000.0); };
            for (int i = 0; i < 100 && at() <= 0; ++i)   // it gets going a few blocks later
                play (0.05);
            played = at();   // what's put in next is played to this place
            play (1.0);
        };

        beginTest ("An audio track that isn't armed has nothing to record");
        expect (cells.start (*track, 0, 0).isNotEmpty() && ! cells.isRecording());

        beginTest ("A bar of sound goes into the cell from the bar line, exactly, and then plays round in time");
        wwd::setArmed (*track, true);
        wwd::setMonitoring (*track, false);   // only what the cells play is heard
        begin();
        jam = std::make_unique<wwd::JamRecorder> (edit);
        jam->start (true);
        expectEquals (cells.start (*track, 1, 1), juce::String());
        expect (cells.isRecording (*track) && wwd::isAnythingRecording (edit) && wwd::isRecordingOn (*track));
        const auto progress = cells.progress (*track, 1);
        expect (progress && progress->beats < 0.0 && std::abs (progress->length - 4.0) < 1.0e-3);
        play (3.0);
        play (3.5);
        expect (cells.isRecording());
        play (1.5);   // over the end
        expect (! cells.isRecording());
        auto* clip = dynamic_cast<te::WaveAudioClip*> (wwd::cellClip (*track, 1));
        expect (clip != nullptr);
        if (clip == nullptr)
            return;
        expect (wwd::loops (*clip) && wwd::cellState (*clip) == CellState::playing);
        expectWithinAbsoluteError (clip->getLoopLengthBeats().inBeats(), 4.0, 1.0e-3);
        {
            juce::WavAudioFormat format;
            std::unique_ptr<juce::AudioFormatReader> reader (format.createReaderFor (new juce::FileInputStream (clip->getOriginalFile()), true));
            expect (reader != nullptr && reader->lengthInSamples >= 4 * beatSamples, "a whole bar, or it would tick where it goes round");
            juce::AudioBuffer<float> sound (1, 2 * beatSamples);
            reader->read (&sound, 0, sound.getNumSamples(), 0, true, false);
            int change = 0;
            while (change < sound.getNumSamples() - 1 && std::abs (sound.getSample (0, change)) < levelAt (4 * beatSamples) + 0.015f)
                ++change;
            // As a take on the timeline joined mid-song has it: a block early, for the block it was heard late by.
            expectWithinAbsoluteError (change, beatSamples - block, 24);
        }
        silent = true;
        play (7.0);
        silent = false;
        const auto round = beats (heard);
        const auto scale = round[0] / levelAt (5 * beatSamples);
        for (size_t i = 0; i < round.size(); ++i)
            expectWithinAbsoluteError (round[i], levelAt (4 * beatSamples + (int) ((i + 1) % 4) * beatSamples) * scale, 0.02f, "beat " + juce::String ((int) i));

        beginTest ("A jam of it has the first time round too, and exports as it was heard");
        transport.stop (false, false);
        const auto made = jam->finish();
        jam.reset();
        expectEquals (made.size(), 2);
        if (made.size() == 2)
        {
            expectWithinAbsoluteError (made[0]->getPosition().getStart().inSeconds(), 2.0, 0.001);
            const auto joined = made[1]->getPosition().getStart().inSeconds();   // a sound can only start round once its file is whole
            expect (joined >= 4.0 && joined < 4.05, juce::String (joined));
            const auto out = t.folder.getChildFile ("looper.wav");
            juce::BigInteger bits;
            bits.setRange (0, te::getAllTracks (edit).size(), true);
            te::Renderer::renderToFile ({}, out, edit, { te::TimePosition(), te::TimePosition::fromSeconds (8.0) }, bits, true, true, {}, false);
            std::unique_ptr<juce::AudioFormatReader> reader (t.engine.getAudioFileFormatManager().readFormatManager.createReaderFor (out));
            expect (reader != nullptr);
            if (reader != nullptr)
            {
                juce::AudioBuffer<float> sound (1, (int) reader->lengthInSamples);
                reader->read (&sound, 0, sound.getNumSamples(), 0, true, false);
                const auto exported = beats (sound, juce::roundToInt (reader->sampleRate / 2.0));
                for (size_t i = 4; i < std::min<size_t> (16, exported.size()); ++i)
                    expectWithinAbsoluteError (exported[i], levelAt (4 * beatSamples + (int) (i % 4) * beatSamples) * scale, 0.02f, "beat " + juce::String ((int) i));
            }
        }

        beginTest ("Ended by hand it's as long as was played, one undo step; called off before it begins it's nothing");
        begin();
        expectEquals (cells.start (*track, 2, 0), juce::String());
        play (1.0);
        cells.press (*track);
        expect (! cells.isRecording() && wwd::cellClip (*track, 2) == nullptr);
        play (0.5);
        expectEquals (cells.start (*track, 2, 0), juce::String());
        play (6.5);   // into the second bar of it
        cells.press (*track);
        wwd::undo (edit);   // not in the middle of one
        play (4.0);
        auto* second = wwd::cellClip (*track, 2);
        expect (second != nullptr && ! cells.isRecording());
        if (second != nullptr)
            expectWithinAbsoluteError (second->getLoopLengthBeats().inBeats(), 8.0, 1.0e-3);
        transport.stop (false, false);
        const auto steps = edit.getUndoManager().getUndoDescriptions().joinIntoString (" | ");   // failed once on the Mac (2026-12-24), nobody knows why
        expect (! wwd::isAnythingRecording (edit), "or nothing is undone");
        wwd::undo (edit);
        expect (wwd::cellClip (*track, 2) == nullptr, "the take goes; the steps were: " + steps);
        expect (wwd::cellClip (*track, 1) != nullptr, "the one before it stays; the steps were: " + steps);

        beginTest ("Another cell launched ends it there and plays; Stop keeps the whole bars");
        begin();
        expectEquals (cells.start (*track, 3, 0), juce::String());
        play (4.0);
        wwd::launchCell (*wwd::cellClip (*track, 1));
        play (4.0);
        auto* third = wwd::cellClip (*track, 3);
        expect (third != nullptr && wwd::cellState (*third) == CellState::stopped && wwd::cellState (*wwd::cellClip (*track, 1)) == CellState::playing);
        if (third != nullptr)
            expectWithinAbsoluteError (third->getLoopLengthBeats().inBeats(), 4.0, 1.0e-3);
        expectEquals (cells.start (*track, 4, 0), juce::String());
        play (9.5);
        transport.stop (false, false);
        expect (! cells.isRecording());
        auto* cut = wwd::cellClip (*track, 4);
        expect (cut != nullptr);
        if (cut != nullptr)
            expectWithinAbsoluteError (cut->getLoopLengthBeats().inBeats(), 4.0, 1.0e-3);
        rewind();

        beginTest ("The song's loop goes round under a take: it's one take, in time");
        wwd::setLoop (edit, { te::TimePosition(), te::TimePosition::fromSeconds (3.0) });   // six beats
        begin();
        expectEquals (cells.start (*track, 5, 2), juce::String());   // beats 4 to 12: over the loop's end twice
        play (11.5);
        expect (! cells.isRecording());
        auto* round2 = dynamic_cast<te::WaveAudioClip*> (wwd::cellClip (*track, 5));
        expect (round2 != nullptr && wwd::cellState (*round2) == CellState::playing);
        if (round2 != nullptr)
        {
            expectWithinAbsoluteError (round2->getLoopLengthBeats().inBeats(), 8.0, 1.0e-3);
            juce::WavAudioFormat format;
            std::unique_ptr<juce::AudioFormatReader> reader (format.createReaderFor (new juce::FileInputStream (round2->getOriginalFile()), true));
            expect (reader != nullptr && reader->lengthInSamples >= 8 * beatSamples);
            juce::AudioBuffer<float> sound (1, (int) reader->lengthInSamples);
            reader->read (&sound, 0, sound.getNumSamples(), 0, true, false);
            const auto levels = beats (sound);
            for (size_t i = 0; i < 8 && i < levels.size(); ++i)   // without a jump where the song went round
                expectWithinAbsoluteError (levels[i], levelAt ((int) (4 + i) * beatSamples), 0.005f, "beat " + juce::String ((int) i));
        }
        rewind();
        edit.getTransport().looping = false;

        beginTest ("The playhead moved back to before a sound's take began: the take ends there and keeps its whole bars");
        begin();
        expectEquals (cells.start (*track, 6, 0), juce::String());
        play (9.0);   // from beat 4, into its second bar
        wwd::movePlayhead (edit, {});
        expect (! cells.isRecording());
        auto* before = dynamic_cast<te::WaveAudioClip*> (wwd::cellClip (*track, 6));
        expect (before != nullptr && before->getOriginalFile().existsAsFile());
        if (before != nullptr)
            expectWithinAbsoluteError (before->getLoopLengthBeats().inBeats(), 4.0, 1.0e-3);
        rewind();
    }

    void notes (wwd::test::TestEngine& t)
    {
        te::HostedAudioDeviceInterface::Parameters params;
        params.sampleRate = 48000.0;
        params.blockSize = block;
        params.useMidiDevices = false;   // not this machine's own
        te::test_utilities::EnginePlayer player (t.engine, params);
        auto& dm = t.engine.getDeviceManager();
        [[maybe_unused]] const auto made = dm.createVirtualMidiDevice (wwd::computerKeyboardName);
        pumpMessages (200);
        for (auto& device : dm.getMidiInDevices())
            if (device->getName() == wwd::computerKeyboardName)
                device->setEnabled (true);
        pumpMessages (200);
        const auto file = t.folder.getChildFile ("Keys").getChildFile ("Keys.wwdsong");
        wwd::Song song (t.engine, file);
        auto& edit = song.getEdit();
        auto& cells = song.getRecorder().getCells();
        auto& transport = edit.getTransport();
        transport.ensureContextAllocated();
        auto* track = wwd::addMidiTrack (edit, {});
        wwd::setTrackInput (*track, 1);
        wwd::setArmed (*track, true);
        edit.getLaunchQuantisation().type = te::LaunchQType::bar;
        const auto play = [&] (double howManyBeats)
        {
            for (int i = 0; i < juce::roundToInt (howManyBeats * beatSamples / block / 4.0); ++i)
            {
                player.process (4 * block);
                pumpMessages (1);
                cells.look();
            }
        };
        const auto countNow = [&] { return transport.getCurrentPlaybackContext()->getSyncPoint()->monotonicBeat.v.inBeats(); };
        const auto hit = [&] (int note, double count, double length)
        {
            cells.play (*track, juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), count);
            cells.play (*track, juce::MidiMessage::noteOff (1, note), count + length);
        };

        beginTest ("Notes go into the cell: an early one at its start, a held one to its end; it plays on from the next bar, kept on disk meanwhile");
        play (0.2);
        transport.play (false);
        play (1.0);
        expect (wwd::isArmed (*track));
        expectEquals (cells.start (*track, 0, 1), juce::String());
        const auto start = countNow() - cells.progress (*track, 0)->beats;
        expect (file.getSiblingFile ("Keys.wwdsong.autosave").existsAsFile(), "the cell is on disk before anything is played");
        hit (50, start - 1.0, 0.5);    // too early to be meant
        hit (60, start - 0.1, 0.6);
        play (4.0);
        hit (62, start + 1.0, 0.5);
        cells.play (*track, juce::MidiMessage::noteOn (1, 64, (juce::uint8) 90), start + 3.5);
        juce::Thread::sleep (1050);
        play (0.5);
        wwd::TakeJournal journal (file);
        expectEquals ((int) journal.read().size(), 1);
        expect (! journal.read().empty() && journal.read()[0].notes.getNumChildren() == 2);
        play (2.2);
        auto* clip = dynamic_cast<te::MidiClip*> (wwd::cellClip (*track, 0));
        expect (clip != nullptr && wwd::cellState (*clip) == CellState::waiting, "there before the bar line, so its first note sounds");
        play (1.0);
        expect (! cells.isRecording() && ! journal.exists());
        if (clip == nullptr)
            return;
        expect (wwd::cellState (*clip) == CellState::playing);
        expectWithinAbsoluteError (clip->getLaunchHandle()->getPlayedMonotonicRange()->v.getStart().inBeats(), start + 4.0, 1.0e-3);
        expectWithinAbsoluteError (clip->getLoopLengthBeats().inBeats(), 4.0, 1.0e-3);
        const auto& all = clip->getSequence().getNotes();
        expectEquals (all.size(), 3);
        if (all.size() == 3)
        {
            expectEquals (all[0]->getNoteNumber(), 60);
            expectWithinAbsoluteError (all[0]->getStartBeat().inBeats(), 0.0, 1.0e-6);
            expectWithinAbsoluteError (all[0]->getLengthBeats().inBeats(), 0.5, 1.0e-3);
            expectWithinAbsoluteError (all[1]->getStartBeat().inBeats(), 1.0, 1.0e-3);
            expectWithinAbsoluteError (all[2]->getEndBeat().inBeats(), 4.0, 1.0e-3);
        }

        beginTest ("Nothing played: the cell stays empty");
        expectEquals (cells.start (*track, 1, 1), juce::String());
        play (4.5);
        juce::Thread::sleep (1050);
        play (1.0);
        expect (cells.isRecording() && ! journal.exists(), "cut off now, there'd be nothing to bring back");
        play (3.5);
        expect (! cells.isRecording() && wwd::cellClip (*track, 1) == nullptr);

        beginTest ("What drives other notes is turned during a take: they're heard so once it has ended, not in the middle of it");
        {
            wwd::setGroove (*clip, { "Swing 8ths", 50.0f });
            const auto macro = wwd::addSource (*track, wwd::SourceKind::macro);
            wwd::setGrooveDrives (*clip, { { macro.id(), "amount", 0.5f } });
            wwd::SongWatcher watcher (edit);
            watcher.lookAtDrives();
            expectEquals (cells.start (*track, 1, 1), juce::String());
            play (0.5);
            wwd::setValue (*macro.macro, 0.8f);
            expect (cells.isRecording() && ! watcher.lookAtDrives());
            wwd::setGrooveDrives (*clip, { { macro.id(), "amount", 0.4f } });   // and what's looked at starts afresh, still during it
            expect (! watcher.lookAtDrives());
            transport.stop (false, false);
            expect (! cells.isRecording() && watcher.lookAtDrives());
            pumpMessages (300);
            transport.play (false);
            play (1.0);
        }

        beginTest ("Stop in the last moments, its notes in the cell already: they stay, and so does what was put there meanwhile");
        const auto nearlyDone = [&] (int scene)
        {
            expectEquals (cells.start (*track, scene, 1), juce::String());
            const auto from = countNow() - cells.progress (*track, scene)->beats;
            play (from - countNow() + 0.5);
            hit (67, from, 0.25);
            return from;
        };
        auto from = nearlyDone (3);
        play (from + 3.8 - countNow());
        expect (wwd::cellClip (*track, 3) != nullptr && cells.isRecording());
        transport.stop (false, false);
        auto* kept = dynamic_cast<te::MidiClip*> (wwd::cellClip (*track, 3));
        expect (! cells.isRecording() && kept != nullptr && kept->getSequence().getNumNotes() == 1);
        pumpMessages (300);
        transport.play (false);
        play (1.0);
        from = nearlyDone (4);
        auto* put = wwd::addCell (*track, 4);
        put->setName ("Mine");
        play (1.0);
        transport.stop (false, false);
        auto* below = dynamic_cast<te::MidiClip*> (wwd::cellClip (*track, 5));
        expect (wwd::cellClip (*track, 4) != nullptr && wwd::cellClip (*track, 4)->getName() == "Mine");
        expect (below != nullptr && below->getSequence().getNumNotes() == 1);
        pumpMessages (300);
        transport.play (false);
        play (1.0);

        beginTest ("The song's playhead moved: a take ends there, with its whole bars");
        expectEquals (cells.start (*track, 2, 0), juce::String());
        const auto next = countNow() - cells.progress (*track, 2)->beats;
        play (next - countNow() + 0.5);
        hit (60, next, 0.25);
        play (4.5);
        transport.setPosition (te::TimePosition::fromSeconds (30.0));
        play (0.5);
        expect (! cells.isRecording());
        auto* cut = wwd::cellClip (*track, 2);
        expect (cut != nullptr && std::abs (cut->getLoopLengthBeats().inBeats() - 4.0) < 1.0e-3);
        transport.stop (false, false);
    }

    void crash (wwd::test::TestEngine& t)
    {
        beginTest ("Cut off by a crash, a cell's sound and a cell's notes come back in their cells, looping their whole bars");
        const auto folder = t.folder.getChildFile ("Cut");
        const auto file = folder.getChildFile ("Cut.wwdsong");
        te::EditItemID audioSlot, noteSlot;
        {
            wwd::Song song (t.engine, file);
            auto& edit = song.getEdit();
            auto* audio = wwd::addAudioTrack (edit);
            auto* midi = wwd::addMidiTrack (edit, {});
            wwd::ensureScenes (edit, 3);
            wwd::addCell (*midi, 2);
            audioSlot = audio->getClipSlotList().getClipSlots()[1]->itemID;
            noteSlot = midi->getClipSlotList().getClipSlots()[2]->itemID;
            expect (song.save());
        }
        const auto wav = folder.getChildFile ("assets").getChildFile ("Cut_1.wav");
        wav.getParentDirectory().createDirectory();
        {
            juce::AudioBuffer<float> sound (1, 10 * beatSamples);   // two bars and a half, at 120
            for (int i = 0; i < sound.getNumSamples(); ++i)
                sound.setSample (0, i, 0.25f);
            juce::WavAudioFormat format;
            std::unique_ptr<juce::AudioFormatWriter> writer (format.createWriterFor (new juce::FileOutputStream (wav), 48000.0, 1, 24, {}, 0));
            writer->writeFromAudioSampleBuffer (sound, 0, sound.getNumSamples());
        }
        {
            juce::FileOutputStream out (wav);   // its header as the last flush left it
            out.setPosition (40);
            out.writeInt (0);
        }
        wwd::TakeJournal journal (file);
        journal.add (wav, audioSlot);
        juce::ValueTree notes ("notes", { { "beats", 5.0 } });
        notes.appendChild ({ "note", { { "b", 1.0 }, { "l", 0.5 }, { "p", 60 }, { "v", 100 } } }, nullptr);
        journal.add (notes, noteSlot);
        notes.appendChild ({ "note", { { "b", 2.0 }, { "l", 0.5 }, { "p", 62 }, { "v", 100 } } }, nullptr);
        journal.add (notes, noteSlot);   // a second later
        expectEquals ((int) journal.read().size(), 2);
        {
            wwd::Song song (t.engine, file);
            expect (song.getLoadError().startsWith ("Recovered 2 takes"), song.getLoadError());
            auto* audio = te::findClipSlotForID (song.getEdit(), audioSlot)->getClip();
            auto* midi = dynamic_cast<te::MidiClip*> (wwd::cellClip (*dynamic_cast<te::AudioTrack*> (&te::findClipSlotForID (song.getEdit(), noteSlot)->track), 3));   // the next: something's in it
            expect (audio != nullptr && wwd::loops (*audio) && std::abs (audio->getLoopLengthBeats().inBeats() - 8.0) < 1.0e-3);
            expect (midi != nullptr && midi->getSequence().getNumNotes() == 2 && std::abs (midi->getLoopLengthBeats().inBeats() - 4.0) < 1.0e-3);
            expect (! journal.exists());
            expect (song.save());
        }
    }
};

CellRecordTest cellRecordTest;
} // namespace
