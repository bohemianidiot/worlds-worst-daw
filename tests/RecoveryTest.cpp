#include "engine/Notes.h"
#include "engine/Session.h"
#include "engine/Song.h"
#include "engine/Tracks.h"
#include "engine/WholeFile.h"
#include "KilledJam.h"
#include "PluginCheck.h"
#include "TestEngine.h"

namespace
{
namespace te = tracktion;

constexpr double rate = 48000.0;

/** A take as a killed recording leaves it: the engine's writer (BWAV start stamp, header rewritten at its last
    flush) has appended more audio since, and the process died before it closed the file. The copy is the file as
    the disk holds it at that moment (the last ~0.06 s sat in the writer's 8 KB buffer, as it does in a real kill). */
juce::File writeKilledTake (const juce::File& wav, double startSeconds, double flushedSeconds, double totalSeconds)
{
    wav.getParentDirectory().createDirectory();
    juce::StringPairArray metadata;
    metadata.addArray (juce::WavAudioFormat::createBWAVMetadata ({}, "test", {}, juce::Time::getCurrentTime(),
                                                                 (juce::int64) (startSeconds * rate), {}));
    const auto live = wav.getSiblingFile ("live-" + wav.getFileName());
    juce::WavAudioFormat format;
    std::unique_ptr<juce::AudioFormatWriter> writer (format.createWriterFor (new juce::FileOutputStream (live), rate, 1, 24, metadata, 0));

    juce::AudioBuffer<float> block (1, (int) rate);   // one second of tone per write
    for (int i = 0; i < block.getNumSamples(); ++i)
        block.setSample (0, i, 0.5f * std::sin ((float) i * 0.05f));

    for (double s = 0; s < totalSeconds; s += 1.0)
    {
        writer->writeFromAudioSampleBuffer (block, 0, block.getNumSamples());
        if (s + 1.0 == flushedSeconds)
            writer->flush();   // the engine's periodic header rewrite
    }
    live.copyFileTo (wav);   // killed here: the header is as of the flush, the audio is all there
    writer.reset();
    live.deleteFile();
    return wav;
}

double lengthOf (const juce::File& wav)
{
    juce::WavAudioFormat format;
    std::unique_ptr<juce::AudioFormatReader> reader (format.createReaderFor (new juce::FileInputStream (wav), true));
    return reader == nullptr ? 0.0 : (double) reader->lengthInSamples / reader->sampleRate;
}

class RecoveryTest final : public juce::UnitTest
{
public:
    RecoveryTest() : UnitTest ("Recovery: takes cut off mid-recording", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::test::TestEngine t;

        beginTest ("A take's header is repaired to cover the audio written after its last flush");
        {
            const auto wav = writeKilledTake (t.folder.getChildFile ("a.wav"), 2.0, 1.0, 5.0);
            expect (lengthOf (wav) < 1.5, "the header only knows the flushed second");
            const auto repaired = wwd::repairTake (wav);
            expect (repaired.has_value());
            expectWithinAbsoluteError (repaired->start.inSeconds(), 2.0, 1e-6);
            expectWithinAbsoluteError (repaired->length.inSeconds(), 5.0, 0.1);
            expectWithinAbsoluteError (lengthOf (wav), repaired->length.inSeconds(), 1e-9);

            const auto early = writeKilledTake (t.folder.getChildFile ("early.wav"), 0.0, 0.0, 3.0);   // killed before any flush
            expect (lengthOf (early) == 0.0);
            expectWithinAbsoluteError (wwd::repairTake (early)->length.inSeconds(), 3.0, 0.1);

            const auto empty = t.folder.getChildFile ("empty.wav");
            expect (empty.replaceWithText ("not audio"));
            expect (! wwd::repairTake (empty).has_value());
        }

        beginTest ("Killed mid-take on several tracks, every take comes back as a clip that plays");
        {
            const auto folder = t.folder.getChildFile ("Session");
            const auto file = folder.getChildFile ("Session.wwdsong");
            std::vector<te::EditItemID> ids;
            {
                wwd::Song song (t.engine, file);
                song.getEdit().ensureNumberOfAudioTracks (3);
                for (auto* track : te::getAudioTracks (song.getEdit()))
                    ids.push_back (track->itemID);
                expect (song.save());
            }

            wwd::TakeJournal journal (file);
            for (size_t i = 0; i < ids.size(); ++i)
            {
                journal.add (writeKilledTake (folder.getChildFile ("assets").getChildFile ("Audio " + juce::String (i + 1) + "_1.wav"),
                                              0.5 * (double) i, 1.0, 3.0), ids[i]);
            }
            expect (wwd::Song::findUnfinished (t.folder) == file, "a journal alone marks the song unfinished");

            {
                wwd::Song song (t.engine, file);
                expect (song.getLoadError().startsWith ("Recovered 3 takes"), song.getLoadError());
                expect (! journal.exists());
                const auto tracks = te::getAudioTracks (song.getEdit());
                expectEquals (tracks.size(), 3);
                for (int i = 0; i < 3; ++i)
                {
                    expectEquals (tracks[i]->getClips().size(), 1);
                    const auto position = tracks[i]->getClips()[0]->getPosition();
                    expectWithinAbsoluteError (position.getStart().inSeconds(), 0.5 * i, 1e-6);
                    expectWithinAbsoluteError (position.getLength().inSeconds(), 3.0, 0.1);
                }
                const auto heard = wwd::test::renderSecond (song.getEdit());
                expect (heard.getMagnitude (0, 0, heard.getNumSamples()) > 0.1f, "the first take plays");
                expect (song.save());
            }

            wwd::Song again (t.engine, file);
            expect (again.getLoadError().isEmpty());
            expectEquals (te::getAudioTracks (again.getEdit())[0]->getClips().size(), 1);
        }

        beginTest ("A take a clip already uses isn't added twice; a take whose track is gone goes on a new one");
        {
            const auto folder = t.folder.getChildFile ("Twice");
            const auto file = folder.getChildFile ("Twice.wwdsong");
            {
                wwd::Song song (t.engine, file);
                expect (song.save());
            }
            const auto wav = writeKilledTake (folder.getChildFile ("assets").getChildFile ("Lost_1.wav"), 1.0, 1.0, 2.0);
            wwd::TakeJournal journal (file);
            journal.add (wav, te::EditItemID::fromRawID (987654));
            {
                wwd::Song song (t.engine, file);
                expect (song.getLoadError().startsWith ("Recovered 1 take"), song.getLoadError());
                const auto tracks = te::getAudioTracks (song.getEdit());
                expectEquals (tracks.getLast()->getName(), juce::String ("Recovered"));
                expectEquals (tracks.getLast()->getClips().size(), 1);
                expect (song.save());
            }
            journal.add (wav, te::EditItemID::fromRawID (987654));   // a journal that outlived its clip
            wwd::Song song (t.engine, file);
            int clips = 0;
            for (auto* track : te::getAudioTracks (song.getEdit()))
                clips += track->getClips().size();
            expectEquals (clips, 1);
            expect (! journal.exists());
        }

        beginTest ("A punch, or a take with a count-in, comes back only where it was meant to go");
        {
            const auto file = t.folder.getChildFile ("Songs/Punched/Punched.wwdsong");
            te::EditItemID track;
            {
                wwd::Song song (t.engine, file);
                track = te::getAudioTracks (song.getEdit())[0]->itemID;
                expect (song.save());
            }
            wwd::TakeJournal journal (file);
            const auto keeps = te::TimeRange (te::TimePosition::fromSeconds (3.5), te::TimePosition::fromSeconds (4.5));
            journal.add (writeKilledTake (file.getSiblingFile ("assets").getChildFile ("Audio 1_1.wav"), 3.0, 1.0, 2.0), track, keeps);
            journal.add (writeKilledTake (file.getSiblingFile ("assets").getChildFile ("Audio 1_2.wav"), 0.0, 1.0, 2.0), track, keeps);   // killed before the punch
            wwd::Song song (t.engine, file);
            expect (song.getLoadError().startsWith ("Recovered 1 take"), song.getLoadError());
            auto* there = te::findAudioTrackForID (song.getEdit(), track);
            expect (there != nullptr);
            if (there == nullptr)
                return;
            expectEquals (there->getClips().size(), 1);
            const auto position = there->getClips()[0]->getPosition();
            expectWithinAbsoluteError (position.getStart().inSeconds(), 3.5, 0.001);
            expectWithinAbsoluteError (position.getEnd().inSeconds(), 4.5, 0.001);
            expectWithinAbsoluteError (position.getOffset().inSeconds(), 0.5, 0.001);
        }

        beginTest ("A temporary file left by a kill mid-autosave is deleted when the song opens");
        {
            const auto file = t.folder.getChildFile ("Temp").getChildFile ("Temp.wwdsong");
            { wwd::Song song (t.engine, file); expect (song.save()); }
            const auto stray = file.getSiblingFile (".Temp.wwdsong_temp5d966a70.autosave");
            expect (stray.replaceWithText ("x"));
            wwd::Song song (t.engine, file);
            expect (! stray.existsAsFile());
        }

        beginTest ("A take cut off in a song without a name comes back, and goes along when it's named");
        {
            const auto file = wwd::Song::nextUntitled (wwd::Song::untitledFolder (t.engine));
            {
                wwd::Song song (t.engine, file);
                expect (file.copyFileTo (t.folder.getChildFile ("untitled.copy")));
            }
            file.getParentDirectory().createDirectory();
            expect (t.folder.getChildFile ("untitled.copy").copyFileTo (file));   // as the killed app leaves it
            const auto wav = writeKilledTake (file.getSiblingFile ("assets").getChildFile ("Audio 1_1.wav"), 0.0, 1.0, 2.0);
            wwd::TakeJournal (file).add (wav, te::EditItemID::fromRawID (1));
            expect (wwd::Song::findUnfinished (wwd::Song::untitledFolder (t.engine)) == file);
            const auto named = t.folder.getChildFile ("Fresh").getChildFile ("Fresh.wwdsong");
            {
                wwd::Song song (t.engine, file);
                expect (song.isUntitled() && song.getLoadError().contains ("Recovered 1 take"));
                expect (song.saveAs (named));
            }
            expect (named.getSiblingFile ("assets").getChildFile ("Audio 1_1.wav").existsAsFile());
            wwd::Song::tidyUntitled (t.engine);   // the next launch
            expect (! file.getParentDirectory().exists());
        }

        beginTest ("A new song that never reached a full disk comes back from its autosave, and isn't tidied away");
        {
            const auto file = wwd::Song::nextUntitled (wwd::Song::untitledFolder (t.engine));
            const auto autosave = file.getSiblingFile (file.getFileName() + ".autosave");
            {
                wwd::Song song (t.engine, file);
                expect (file.copyFileTo (t.folder.getChildFile ("unsaved.copy")));
            }
            file.getParentDirectory().createDirectory();
            expect (t.folder.getChildFile ("unsaved.copy").copyFileTo (autosave));
            wwd::Song::tidyUntitled (t.engine);
            expect (autosave.existsAsFile());
            expect (wwd::Song::findUnfinished (wwd::Song::untitledFolder (t.engine)) == file);
            wwd::Song song (t.engine, file);
            expect (song.getLoadError().contains ("Recovered") && file.existsAsFile());
        }

        beginTest ("The app killed in the middle of a jam: opened again, the jam is in the arrangement, up to its last second");
        {
            const auto file = t.folder.getChildFile ("Jams").getChildFile ("Killed").getChildFile ("Killed.wwdsong");
            const auto kept = file.getSiblingFile ("Killed.wwdsong.jam");
            constexpr auto enough = 3.9;   // beats on disk of a cell before the kill, so what has to come back
            juce::ChildProcess app;
            expect (app.start (juce::StringArray { juce::File::getSpecialLocation (juce::File::currentExecutableFile).getFullPathName(), "--jam=" + file.getFullPathName() }));
            const auto launches = [&kept]
            {
                const auto xml = juce::XmlDocument::parse (kept);
                auto count = 0;
                if (xml != nullptr)
                    for (auto* e : xml->getChildWithTagNameIterator ("run"))
                        count += e->getDoubleAttribute ("end") - e->getDoubleAttribute ("start") >= enough ? 1 : 0;
                return count;
            };
            for (int i = 0; i < 300 && launches() < 2 && app.isRunning(); ++i)
                juce::Thread::sleep (100);
            expect (app.isRunning(), "still playing");
            expect (app.kill());
            app.waitForProcessToFinish (10000);
            expectEquals (launches(), 2);

            expect (wwd::Song::findUnfinished (t.folder.getChildFile ("Jams")) == file);
            {
                wwd::Song song (t.engine, file);
                expect (song.getLoadError().contains ("Recovered a jam"), song.getLoadError());
                expect (! kept.existsAsFile() && ! wwd::anyPlaysCells (song.getEdit()));
                auto* track = te::getAudioTracks (song.getEdit()).getLast();
                expectEquals (track->getClips().size(), 3);
                if (track->getClips().size() == 3)
                {
                    const auto beats = [&] (int i) { return track->getClips()[i]->getStartBeat().inBeats(); };
                    expectWithinAbsoluteError (beats (0), 0.0, 1.0e-2);
                    expectWithinAbsoluteError (track->getClips()[0]->getLengthInBeats().inBeats(), 4.0, 1.0e-2);   // what the jam didn't cover
                    expectWithinAbsoluteError (beats (1), 4.0, 1.0e-2);
                    expectWithinAbsoluteError (beats (2), 8.0, 1.0e-2);
                    expectEquals (track->getClips()[1]->getName(), juce::String ("One"));
                    expectEquals (track->getClips()[2]->getName(), juce::String ("Two"));
                    expectGreaterOrEqual (track->getClips()[2]->getLengthInBeats().inBeats(), enough - 1.0e-2);
                }
                expect (song.save());
            }
            wwd::Song again (t.engine, file);
            expect (again.getLoadError().isEmpty());
            expectEquals (te::getAudioTracks (again.getEdit()).getLast()->getClips().size(), 3);
        }

        beginTest ("A file that can't be written whole leaves the one before it as it was");
        {
            const auto file = t.folder.getChildFile ("whole.txt");
            expect (wwd::writeWhole (file, "the good one\n"));
            expect (! wwd::writeWhole (file, [] (juce::OutputStream& out) { out << "half of"; return false; }), "the disk filled up");
            expectEquals (file.loadFileAsString().trim(), juce::String ("the good one"));
            expectEquals (t.folder.findChildFiles (juce::File::findFiles, false, "*whole*").size(), 1, "and nothing beside it");
        }

        beginTest ("Takes found again stay in the journal until a save has worked");
        {
            const auto file = t.folder.getChildFile ("Full").getChildFile ("Full.wwdsong");
            const auto autosaved = file.getSiblingFile ("Full.wwdsong.autosave");
            { wwd::Song song (t.engine, file); expect (song.save()); }
            wwd::TakeJournal journal (file);
            journal.add (writeKilledTake (file.getSiblingFile ("assets").getChildFile ("Audio 1_1.wav"), 0.0, 1.0, 2.0), te::EditItemID::fromRawID (987654));
            expect (autosaved.createDirectory(), "in the autosave's way, as a full disk is");
            wwd::Song song (t.engine, file);
            expect (song.getLoadError().contains ("Recovered 1 take"), song.getLoadError());
            expect (journal.exists(), "its clip isn't on disk yet");
            expect (autosaved.deleteRecursively());
            expect (song.save() && ! journal.exists());
        }

        beginTest ("A second take with nothing in it leaves the first one's entry");
        {
            const auto file = t.folder.getChildFile ("Twice").getChildFile ("Twice.wwdsong");
            const auto one = file.getSiblingFile ("assets").getChildFile ("Audio 1_1.wav"), two = one.getSiblingFile ("Audio 1_2.wav");
            for (const auto& wav : { one, two })
                expect (wav.create().wasOk());
            const auto track = te::EditItemID::fromRawID (12);
            wwd::TakeJournal journal (file);
            journal.add (one, track);
            journal.add (two, track);
            journal.remove (track, two);
            expect (journal.read().size() == 1 && journal.read()[0].file == one);
            journal.remove (track);
            expect (! journal.exists());
        }

        beginTest ("A jam's file goes once its clips are in the song, and with a clean close");
        {
            const auto file = t.folder.getChildFile ("Clean").getChildFile ("Clean.wwdsong");
            const auto kept = file.getSiblingFile ("Clean.wwdsong.jam"), autosaved = file.getSiblingFile ("Clean.wwdsong.autosave");
            wwd::Song song (t.engine, file);
            song.keepJam (juce::ValueTree ("jam"));
            expect (kept.existsAsFile());
            expect (autosaved.createDirectory(), "in the autosave's way, as a full disk is");
            song.keepJam ({});
            expect (kept.existsAsFile(), "its clips aren't on disk yet");
            expect (autosaved.deleteRecursively());
            song.keepJam ({});
            expect (! kept.existsAsFile() && autosaved.existsAsFile());
        }

        beginTest ("A take or a jam still going when the song goes on as a copy goes along; the other's own stays");
        {
            const auto folder = t.folder.getChildFile ("Both");
            const auto one = folder.getChildFile ("Both.wwdsong"), copy = folder.getChildFile ("Both (copy).wwdsong");
            const auto theirs = te::EditItemID::fromRawID (1001), ours = te::EditItemID::fromRawID (1002);
            expect (folder.createDirectory() && folder.getChildFile ("a.wav").create() && folder.getChildFile ("b.wav").create());
            wwd::TakeJournal other (one);
            other.add (folder.getChildFile ("a.wav"), theirs);
            wwd::TakeJournal mine (one);
            mine.add (folder.getChildFile ("b.wav"), ours);
            mine.moveTo (copy);
            expect (other.has (theirs) && ! other.has (ours));
            expect (mine.has (ours) && ! mine.has (theirs));
            mine.remove (ours);
            expect (! mine.exists() && other.exists());

            const auto file = t.folder.getChildFile ("Jammed").getChildFile ("Jammed.wwdsong");
            wwd::Song song (t.engine, file);
            song.keepJam (juce::ValueTree ("jam"));
            auto root = juce::XmlDocument::parse (file);
            root->setAttribute ("wwdSave", "another");
            expect (file.replaceWithText (root->toString()));   // saved by someone else meanwhile
            expect (song.save() && song.getFile() != file);
            expect (! file.getSiblingFile ("Jammed.wwdsong.jam").existsAsFile());
            expect (song.getFile().getSiblingFile (song.getFile().getFileName() + ".jam").existsAsFile());
        }

        beginTest ("An autosave that can't be written says so once");
        {
            const auto file = t.folder.getChildFile ("Full").getChildFile ("Full.wwdsong");
            const auto autosaved = file.getSiblingFile ("Full.wwdsong.autosave");
            wwd::Song song (t.engine, file);
            int said = 0;
            song.onNotice = [&] (const juce::String&) { ++said; };
            expect (autosaved.createDirectory());
            song.getEdit().markAsChanged();
            expect (! song.autosave() && ! song.autosave());
            expectEquals (said, 1);
            expect (autosaved.deleteRecursively() && song.autosave());
            expectEquals (said, 1);
        }

        beginTest ("A copy left by a crash in an untitled song's folder isn't tidied away");
        {
            const auto dir = wwd::Song::untitledFolder (t.engine).getChildFile ("Untitled 77");
            const auto left = dir.getChildFile ("Untitled 77 (copy).wwdsong.autosave");
            expect (dir.createDirectory() && left.replaceWithText ("x"));
            wwd::Song::tidyUntitled (t.engine);
            expect (left.existsAsFile());
            dir.deleteRecursively();
        }
    }
};

const RecoveryTest recoveryTest;
} // namespace

int playJamUntilKilled (const juce::File& file)
{
    wwd::test::TestEngine t;
    wwd::Song song (t.engine, file);
    pumpMessages (100);   // opening has settled, as before anyone touches a song: what follows is an unsaved change
    auto& edit = song.getEdit();
    auto* track = wwd::addMidiTrack (edit, nullptr);
    wwd::ensureScenes (edit, 2);
    track->insertMIDIClip ("Under", { te::TimePosition(), te::TimePosition::fromSeconds (4.0) }, nullptr);
    juce::Array<te::Clip*> cells { wwd::addCell (*track, 0), wwd::addCell (*track, 1) };
    cells[0]->setName ("One");
    cells[1]->setName ("Two");

    te::HostedAudioDeviceInterface::Parameters params;
    params.sampleRate = rate;
    params.blockSize = 256;
    auto player = te::test_utilities::createEnginePlayer (edit, params);
    pumpMessages (500);   // the song hears of its new output, which stops playback, before it plays
    wwd::JamRecorder jam (edit);
    jam.onKeep = [&song] (const juce::ValueTree& state) { song.keepJam (state); };
    edit.getTransport().play (false);
    player->process (4800);
    jam.start (false);
    wwd::launchCell (*cells[0]);   // from bar 2
    for (int tenths = 1; tenths < 600; ++tenths)
    {
        if (tenths == 30)
            wwd::launchCell (*cells[1]);   // from bar 3
        player->process (4800);
        jam.look();
        pumpMessages (100);
    }
    return 1;
}
