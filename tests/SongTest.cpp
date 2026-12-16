#include "engine/Song.h"
#include "engine/Timeline.h"
#include "engine/Transport.h"
#include "engine/Devices.h"
#include "engine/Sampler.h"
#include "TestEngine.h"

namespace
{
namespace te = tracktion;
using namespace std::literals;

using wwd::test::writeTone;

class SongTest final : public juce::UnitTest
{
public:
    SongTest() : UnitTest ("Song: save and open", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::test::TestEngine t;
        const auto file = t.folder.getChildFile ("Songs").getChildFile ("Test").getChildFile ("Test.wwdsong");

        beginTest ("A new song has the defaults and exists on disk");
        {
            wwd::Song song (t.engine, file);
            expect (file.existsAsFile());
            expectEquals (te::getAudioTracks (song.getEdit()).size(), 2);
            expectWithinAbsoluteError (song.getEdit().tempoSequence.getTempo (0)->getBpm(), 120.0, 1e-9);
            expect (! song.hasUnsavedChanges());

            auto& edit = song.getEdit();
            edit.tempoSequence.getTempo (0)->setBpm (97.0);
            edit.tempoSequence.getTimeSig (0)->setStringTimeSig ("3/4");

            const auto tone = song.getAssetsFolder().getChildFile ("tone.wav");
            writeTone (tone);
            auto clip = te::insertWaveClip (*te::getAudioTracks (edit)[1], "tone", tone,
                                            te::ClipPosition { te::TimeRange (te::TimePosition::fromSeconds (2.0),
                                                                              te::TimeDuration::fromSeconds (1.0)) },
                                            te::DeleteExistingClips::no);
            expect (clip != nullptr);
            expect (song.save());
        }

        beginTest ("Reopening gives back tracks, the clip, tempo and time signature");
        {
            wwd::Song song (t.engine, file);
            auto& edit = song.getEdit();
            const auto tracks = te::getAudioTracks (edit);
            expectEquals (tracks.size(), 2);
            expectEquals (tracks[1]->getClips().size(), 1);

            auto* clip = dynamic_cast<te::WaveAudioClip*> (tracks[1]->getClips()[0]);
            expect (clip != nullptr);
            expectWithinAbsoluteError (clip->getPosition().getStart().inSeconds(), 2.0, 1e-6);
            expectWithinAbsoluteError (clip->getPosition().getLength().inSeconds(), 1.0, 1e-6);
            expect (clip->getCurrentSourceFile() == song.getAssetsFolder().getChildFile ("tone.wav"));
            expectWithinAbsoluteError (edit.tempoSequence.getTempo (0)->getBpm(), 97.0, 1e-9);
            expectEquals (edit.tempoSequence.getTimeSig (0)->numerator.get(), 3);
        }

        beginTest ("Save As copies the folder; the copy's clip points into its own assets");
        {
            const auto copyFile = t.folder.getChildFile ("Songs").getChildFile ("Copy").getChildFile ("Copy.wwdsong");
            {
                wwd::Song song (t.engine, file);
                expect (song.saveCopyAs (copyFile) == copyFile);
            }

            file.getParentDirectory().deleteRecursively();   // the copy mustn't depend on the original
            wwd::Song copy (t.engine, copyFile);
            auto* clip = dynamic_cast<te::WaveAudioClip*> (te::getAudioTracks (copy.getEdit())[1]->getClips()[0]);
            expect (clip != nullptr && clip->getCurrentSourceFile() == copyFile.getSiblingFile ("assets").getChildFile ("tone.wav"));
            expect (clip->getCurrentSourceFile().existsAsFile());
        }

        beginTest ("A new song that's never saved is tidied away; a saved one stays");
        {
            const auto songs = t.folder.getChildFile ("Scratch");
            const auto scratch = wwd::Song::nextUntitled (songs);
            {
                wwd::Song song (t.engine, scratch);
                expect (scratch.existsAsFile());
            }
            expect (! scratch.getParentDirectory().exists());

            const auto kept = wwd::Song::nextUntitled (songs);
            {
                wwd::Song song (t.engine, kept);
                expect (song.save());
            }
            expect (kept.existsAsFile());
            {
                wwd::Song reopened (t.engine, kept);   // opening an existing song never deletes it
            }
            expect (kept.existsAsFile());

            // A new song made in a folder that already existed is never tidied away, nor is anything else in it.
            const auto shared = songs.getChildFile ("Shared");
            shared.createDirectory();
            shared.getChildFile ("mine.txt").replaceWithText ("keep");
            {
                wwd::Song song (t.engine, shared.getChildFile ("Shared.wwdsong"));
            }
            expect (shared.getChildFile ("mine.txt").existsAsFile());
            expect (shared.getChildFile ("Shared.wwdsong").existsAsFile());
        }

        beginTest ("Untitled names count up");
        {
            const auto songs = t.folder.getChildFile ("Untitled test");
            const auto first = wwd::Song::nextUntitled (songs);
            expectEquals (first.getFileName(), juce::String ("Untitled.wwdsong"));
            first.getParentDirectory().createDirectory();
            expectEquals (wwd::Song::nextUntitled (songs).getParentDirectory().getFileName(), juce::String ("Untitled 2"));
        }

        beginTest ("A song file that can't be read is never overwritten");
        {
            const auto broken = t.folder.getChildFile ("Broken").getChildFile ("Broken.wwdsong");
            broken.getParentDirectory().createDirectory();
            broken.replaceWithText ("not a song");
            {
                wwd::Song song (t.engine, broken);
                expect (song.getLoadError().isNotEmpty());
                expect (song.getFile() != broken);
                song.save();
                song.getFile().getParentDirectory().deleteRecursively();   // the fallback Untitled lives in Documents
            }
            expectEquals (broken.loadFileAsString(), juce::String ("not a song"));
        }

        beginTest ("Trim limits keep the audio in place");
        {
            // A clip at 2 s, 1 s long, showing its audio from 0.5 s in: the audio starts at 1.5 s.
            const te::ClipPosition from { te::TimeRange (te::TimePosition::fromSeconds (2.0), te::TimeDuration::fromSeconds (1.0)),
                                          te::TimeDuration::fromSeconds (0.5) };
            expectWithinAbsoluteError (wwd::trimmedStart (1.0, from, 0.1), 1.5, 1e-9);    // not before the audio
            expectWithinAbsoluteError (wwd::trimmedStart (2.95, from, 0.1), 2.9, 1e-9);   // keeps minLength
            expectWithinAbsoluteError (wwd::trimmedStart (2.4, from, 0.1), 2.4, 1e-9);
            expectWithinAbsoluteError (wwd::trimmedEnd (4.0, from, 2.0, 0.1), 3.5, 1e-9);   // not past the audio (1.5 + 2)
            expectWithinAbsoluteError (wwd::trimmedEnd (2.05, from, 2.0, 0.1), 2.1, 1e-9);
        }

        beginTest ("A clip overwrites what it covers");
        {
            auto edit = te::createEmptyEdit (t.engine, {});
            edit->ensureNumberOfAudioTracks (1);
            auto& track = *te::getAudioTracks (*edit)[0];
            const auto tone = t.folder.getChildFile ("tone.wav");
            writeTone (tone);
            const auto at = [] (double start, double length)
            {
                return te::ClipPosition { te::TimeRange (te::TimePosition::fromSeconds (start), te::TimeDuration::fromSeconds (length)) };
            };

            auto under = te::insertWaveClip (track, "old", tone, at (0.0, 1.0), te::DeleteExistingClips::no);
            auto covered = te::insertWaveClip (track, "covered", tone, at (2.0, 0.5), te::DeleteExistingClips::no);
            auto top = te::insertWaveClip (track, "new", tone, at (0.5, 2.0), te::DeleteExistingClips::no);
            wwd::overwriteUnder (*top);

            expectEquals (track.getClips().size(), 2);   // "covered" is gone, "old" is cut back to 0-0.5 s
            expectWithinAbsoluteError (under->getPosition().getEnd().inSeconds(), 0.5, 1e-6);
            expect (te::findClipForID (*edit, top->itemID) != nullptr);
        }

        beginTest ("Dropping sounds on the arrangement: end to end, copied in, overwriting; one undo step; kept on reopen");
        {
            const auto dropFile = t.folder.getChildFile ("Songs").getChildFile ("Drop").getChildFile ("Drop.wwdsong");
            const auto outside = t.folder.getChildFile ("Outside");
            writeTone (outside.getChildFile ("Kick.wav"));
            writeTone (outside.getChildFile ("Snare.wav"));
            {
                wwd::Song song (t.engine, dropFile);
                auto& edit = song.getEdit();
                edit.tempoSequence.getTempo (0)->setBpm (120.0);   // a bar of 4/4 is 2 s
                auto& track = *te::getAudioTracks (edit)[0];
                const auto old = song.getAssetsFolder().getChildFile ("old.wav");
                writeTone (old);
                auto under = te::insertWaveClip (track, "old", old,
                                                 te::ClipPosition { te::TimeRange (te::TimePosition::fromSeconds (2.5), te::TimeDuration::fromSeconds (1.0)) },
                                                 te::DeleteExistingClips::no);
                const auto tracksBefore = te::getAudioTracks (edit).size();

                auto& undo = edit.getUndoManager();
                undo.beginNewTransaction();
                expectEquals (wwd::dropAudioClips (edit, &track, te::TimePosition::fromSeconds (2.0),
                                                   { outside.getChildFile ("Kick.wav"), outside.getChildFile ("Snare.wav") }), juce::String());
                expect (te::findClipForID (edit, under->itemID) == nullptr, "the old clip is covered");
                expectEquals (track.getClips().size(), 2);
                expectWithinAbsoluteError (track.getClips()[0]->getPosition().getStart().inSeconds(), 2.0, 1e-6);
                expectWithinAbsoluteError (track.getClips()[1]->getPosition().getStart().inSeconds(), 3.0, 1e-6);
                expect (dropFile.getSiblingFile ("assets/samples/Kick.wav").existsAsFile());
                expect (dropFile.getSiblingFile ("assets/samples/Snare.wav").existsAsFile());

                undo.beginNewTransaction();
                expectEquals (wwd::dropAudioClips (edit, nullptr, te::TimePosition::fromSeconds (0.0),
                                                   { outside.getChildFile ("Snare.wav"), outside.getChildFile ("notes.txt") }),
                              juce::String ("Couldn't read notes.txt as audio."));
                const auto tracks = te::getAudioTracks (edit);
                expectEquals (tracks.size(), tracksBefore + 1);
                expectEquals (tracks.getLast()->getName(), juce::String ("Snare"));
                expectEquals (tracks.getLast()->getClips().size(), 1);

                undo.beginNewTransaction();
                undo.undo();
                expectEquals (te::getAudioTracks (edit).size(), tracksBefore, "undo removes the new track");
                expectEquals (track.getClips().size(), 2);
                undo.undo();
                expectEquals (track.getClips().size(), 1, "undo removes both clips and brings back the old one");
                expect (te::findClipForID (edit, under->itemID) != nullptr);
                undo.redo();
                expectEquals (track.getClips().size(), 2);
                expect (song.save());
            }
            wwd::Song song (t.engine, dropFile);
            auto& track = *te::getAudioTracks (song.getEdit())[0];
            expectEquals (track.getClips().size(), 2);
            if (auto* clip = dynamic_cast<te::WaveAudioClip*> (track.getClips()[1]))
                expect (clip->getSourceFileReference().getFile() == dropFile.getSiblingFile ("assets/samples/Snare.wav"));
            else
                expect (false, "a wave clip");
        }

        beginTest ("A MIDI track carries its instrument, even a missing one");
        {
            auto edit = te::createEmptyEdit (t.engine, {});
            auto* track = wwd::addMidiTrack (*edit, wwd::createHosted (*edit, wwd::test::missingInstrument()));
            expect (track != nullptr);
            expect (track->pluginList.getPluginsOfType<te::ExternalPlugin>().size() == 1);
            expect (wwd::kindOf (*track) == wwd::TrackKind::midi);
            expect (wwd::kindOf (*wwd::addAudioTrack (*edit)) == wwd::TrackKind::audio);
        }

        beginTest ("Songs from before track kinds get them on open, and keep them");
        {
            const auto kindsFile = t.folder.getChildFile ("Kinds").getChildFile ("Kinds.wwdsong");
            {
                wwd::Song old (t.engine, kindsFile);
                auto& edit = old.getEdit();
                edit.ensureNumberOfAudioTracks (4);
                auto tracks = te::getAudioTracks (edit);
                tracks[0]->state.setProperty ("bus", true, nullptr);   // how 4.4 and 5.2 marked them
                tracks[1]->state.setProperty ("beat", true, nullptr);
                tracks[2]->pluginList.insertPlugin (edit.getPluginCache().createNewPlugin (wwd::SamplerPlugin::xmlTypeName, {}), 0, nullptr);
                for (auto* track : tracks)
                    track->state.removeProperty ("kind", nullptr);
                expect (old.save());
            }

            {
                wwd::Song reopened (t.engine, kindsFile);
                const auto tracks = te::getAudioTracks (reopened.getEdit());
                expect (wwd::kindOf (*tracks[0]) == wwd::TrackKind::bus);
                expect (wwd::kindOf (*tracks[1]) == wwd::TrackKind::beat);
                expect (wwd::kindOf (*tracks[2]) == wwd::TrackKind::midi);
                expect (wwd::kindOf (*tracks[3]) == wwd::TrackKind::audio);
                expect (! tracks[0]->state.hasProperty ("bus"));

                // An empty MIDI track can't be told apart by its devices, so its stored kind must survive save and open.
                wwd::addMidiTrack (reopened.getEdit(), nullptr);
                expect (reopened.save());
            }

            wwd::Song again (t.engine, kindsFile);
            const auto tracks = te::getAudioTracks (again.getEdit());
            expect (wwd::kindOf (*tracks[0]) == wwd::TrackKind::bus);
            expect (wwd::kindOf (*tracks.getLast()) == wwd::TrackKind::midi);
            expect (wwd::deviceChain (*tracks.getLast()).isEmpty());
        }

        beginTest ("Saving while a view borrows the loop writes the song's own loop and keeps the borrowed one");
        {
            const auto loopFile = t.folder.getChildFile ("Loop").getChildFile ("Loop.wwdsong");
            const te::TimeRange own { te::TimePosition::fromSeconds (2.0), te::TimePosition::fromSeconds (6.0) };
            const te::TimeRange borrowed { te::TimePosition::fromSeconds (10.0), te::TimePosition::fromSeconds (12.0) };
            {
                wwd::Song song (t.engine, loopFile);
                auto& transport = song.getEdit().getTransport();
                transport.setLoopRange (own);
                transport.looping = false;
                expect (song.save());
                song.borrowLoop (borrowed);
                expect (! song.hasUnsavedChanges(), "a borrowed loop isn't a change to the song");
                expect (song.save());
                expect (transport.getLoopRange() == borrowed && transport.looping.get());
                const auto copy = song.saveCopyAs (t.folder.getChildFile ("Loop copy").getChildFile ("Loop copy.wwdsong"));
                expect (copy.existsAsFile());
                expect (transport.getLoopRange() == borrowed && transport.looping.get());
                song.returnLoop();
                expect (transport.getLoopRange() == own && ! transport.looping.get());
            }

            for (const auto& saved : { loopFile, t.folder.getChildFile ("Loop copy").getChildFile ("Loop copy.wwdsong") })
            {
                wwd::Song reopened (t.engine, saved);
                expect (reopened.getEdit().getTransport().getLoopRange() == own);
                expect (! reopened.getEdit().getTransport().looping.get());
            }
        }

        beginTest ("A borrowed loop's own range stays on its bars through a tempo change (timeline.md \"The loop\")");
        {
            wwd::Song song (t.engine, t.folder.getChildFile ("Borrowed").getChildFile ("Borrowed.wwdsong"));
            auto& transport = song.getEdit().getTransport();
            wwd::setLoop (song.getEdit(), { te::TimePosition::fromSeconds (2.0), te::TimePosition::fromSeconds (6.0) });   // bars 2-3 at 120
            song.borrowLoop ({ te::TimePosition::fromSeconds (10.0), te::TimePosition::fromSeconds (12.0) });
            wwd::setTempoAt (song.getEdit(), {}, 60.0);
            song.returnLoop();
            expectWithinAbsoluteError (transport.getLoopRange().getStart().inSeconds(), 4.0, 1e-9);
            expectWithinAbsoluteError (transport.getLoopRange().getEnd().inSeconds(), 12.0, 1e-9);
        }

        beginTest ("The loop's on/off and range come back when a song reopens (timeline.md)");
        {
            const auto file = t.folder.getChildFile ("Looped").getChildFile ("Looped.wwdsong");
            const te::TimeRange range { te::TimePosition::fromSeconds (4.0), te::TimePosition::fromSeconds (8.0) };
            {
                wwd::Song song (t.engine, file);
                expect (song.save());
                expect (! song.hasUnsavedChanges());
                wwd::setLoop (song.getEdit(), range);
                expect (song.hasUnsavedChanges(), "changing only the loop marks the song changed");
                expect (song.save());
                wwd::toggleLoop (song.getEdit());
                wwd::toggleLoop (song.getEdit());
                expect (song.hasUnsavedChanges());
                expect (song.save());
            }
            wwd::Song reopened (t.engine, file);
            expect (reopened.getEdit().getTransport().looping.get());
            expect (reopened.getEdit().getTransport().getLoopRange() == range);
        }

        const auto newSamplerFor = [] (te::Edit& e) { return e.getPluginCache().createNewPlugin (wwd::SamplerPlugin::xmlTypeName, {}); };
        beginTest ("An empty MIDI track takes MIDI inputs, and stays MIDI when its instrument goes or is swapped");
        {
            auto edit = te::createEmptyEdit (t.engine, {});
            auto* track = wwd::addMidiTrack (*edit, nullptr);
            expect (wwd::kindOf (*track) == wwd::TrackKind::midi);
            expect (wwd::deviceChain (*track).isEmpty());
            expect (wwd::inputNames (*track) == wwd::inputNames (*wwd::addMidiTrack (*edit, newSamplerFor (*edit))));

            const auto newSampler = [&] { return edit->getPluginCache().createNewPlugin (wwd::SamplerPlugin::xmlTypeName, {}); };
            edit->getUndoManager().beginNewTransaction();
            wwd::setInstrument (*track, newSampler());
            const auto first = wwd::deviceChain (*track)[0]->itemID;
            auto* reverb = wwd::insertDevice (*track, edit->getPluginCache().createNewPlugin (te::ReverbPlugin::xmlTypeName, {}));
            edit->getUndoManager().beginNewTransaction();
            wwd::setInstrument (*track, newSampler());
            expectEquals (wwd::deviceChain (*track).size(), 2);   // the new instrument first, the reverb kept
            expect (wwd::deviceChain (*track)[0]->itemID != first);
            expect (wwd::deviceChain (*track)[1] == reverb);

            wwd::undo (*edit);
            expect (wwd::deviceChain (*track)[0]->itemID == first);
            wwd::deviceChain (*track)[0]->deleteFromParent();
            expect (wwd::kindOf (*track) == wwd::TrackKind::midi);
        }

        beginTest ("An autosave left behind (the app didn't close) opens instead, unsaved; a clean close leaves none");
        {
            const auto file = t.folder.getChildFile ("Crash").getChildFile ("Crash.wwdsong");
            const auto autosave = file.getSiblingFile ("Crash.wwdsong.autosave");
            const auto kept = t.folder.getChildFile ("kept.autosave");
            {
                wwd::Song song (t.engine, file);
                expect (song.save());
                song.autosave();
                expect (! autosave.existsAsFile(), "nothing to autosave without changes");
                te::getAudioTracks (song.getEdit())[0]->setName ("Changed");
                song.getEdit().markAsChanged();   // Tracktion flags it asynchronously; no message loop here
                song.autosave();
                expect (autosave.existsAsFile());
                const auto written = autosave.getLastModificationTime();
                juce::Thread::sleep (20);
                song.autosave();
                expect (autosave.getLastModificationTime() == written, "unchanged since the last one: not rewritten");
                expect (autosave.copyFileTo (kept));   // what a crash would leave
            }
            expect (! autosave.existsAsFile(), "a clean close deletes it");
            expect (wwd::Song::findUnfinished (t.folder) == juce::File());

            expect (kept.moveFileTo (autosave));
            expect (wwd::Song::findUnfinished (t.folder) == file);
            {
                wwd::Song open (t.engine, file.getSiblingFile ("Other.wwdsong"));   // unrelated: no effect
                expect (wwd::Song::findUnfinished (t.folder) == file);
            }
            {
                wwd::Song recovered (t.engine, file);
                expect (recovered.getLoadError().startsWith ("Recovered"));
                expectEquals (te::getAudioTracks (recovered.getEdit())[0]->getName(), juce::String ("Changed"));
                expect (recovered.getFile() == file);
                expect (recovered.save());
                expect (! autosave.existsAsFile(), "saving deletes it");
            }
            wwd::Song reopened (t.engine, file);
            expectEquals (te::getAudioTracks (reopened.getEdit())[0]->getName(), juce::String ("Changed"));
        }

        beginTest ("A recovered song that was never saved is still tidied away when closed without saving");
        {
            const auto folder = t.folder.getChildFile ("Never");
            const auto file = folder.getChildFile ("Never.wwdsong");
            const auto kept = t.folder.getChildFile ("never.autosave");
            {
                wwd::Song song (t.engine, file);   // new: created here, never saved
                song.getEdit().markAsChanged();
                song.autosave();
                expect (file.getSiblingFile ("Never.wwdsong.autosave").copyFileTo (kept));
            }
            expect (! folder.exists());
            expect (folder.createDirectory() && file.create() && kept.moveFileTo (file.getSiblingFile ("Never.wwdsong.autosave")));
            {
                wwd::Song recovered (t.engine, file);
                expect (recovered.getLoadError().startsWith ("Recovered"));
            }
            expect (! folder.exists(), "closed without saving: tidied away");
        }
    }
};

const SongTest songTest;
} // namespace
