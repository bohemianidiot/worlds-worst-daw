#include "engine/Song.h"
#include "engine/Mixer.h"
#include "engine/Modulation.h"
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
                auto* before = dynamic_cast<te::WaveAudioClip*> (te::getAudioTracks (song.getEdit())[1]->getClips()[0]);
                song.getEdit().getUndoManager().beginNewTransaction();
                before->setName ("Renamed");
                expect (song.saveAs (copyFile) && song.getFile() == copyFile && ! song.hasUnsavedChanges());
                // The same open song goes on from there.
                expect (before->getCurrentSourceFile() == copyFile.getSiblingFile ("assets").getChildFile ("tone.wav"), "its sounds are the copy's");
                wwd::undo (song.getEdit());
                expect (before->getName() != "Renamed", "with its undo steps");
                expect (! song.saveAs (copyFile), "never over another");
                expect (song.getFile() == copyFile);
            }

            file.getParentDirectory().deleteRecursively();   // the copy mustn't depend on the original
            wwd::Song copy (t.engine, copyFile);
            auto* clip = dynamic_cast<te::WaveAudioClip*> (te::getAudioTracks (copy.getEdit())[1]->getClips()[0]);
            expect (clip != nullptr && clip->getCurrentSourceFile() == copyFile.getSiblingFile ("assets").getChildFile ("tone.wav"));
            expect (clip->getCurrentSourceFile().existsAsFile());
        }

        beginTest ("An untitled song lives in the app's folder until it's named, and goes if it never is");
        {
            const auto untitled = wwd::Song::untitledFolder (t.engine);
            const auto scratch = wwd::Song::nextUntitled (untitled);
            {
                wwd::Song song (t.engine, scratch);
                expect (scratch.existsAsFile() && song.isUntitled());
            }
            expect (! scratch.getParentDirectory().exists());

            const auto kept = t.folder.getChildFile ("Named").getChildFile ("Named.wwdsong");
            {
                wwd::Song song (t.engine, scratch);
                auto* track = te::getAudioTracks (song.getEdit())[0];
                const auto tone = song.getAssetsFolder().getChildFile ("take.wav");
                tone.getParentDirectory().createDirectory();
                wwd::test::writeTone (tone);
                auto clip = track->insertWaveClip ("take", tone, { { te::TimePosition(), te::TimePosition::fromSeconds (0.5) } }, false);
                expect (clip != nullptr);
                expect (song.saveAs (kept) && ! song.isUntitled());
                expect (clip->getCurrentSourceFile() == kept.getSiblingFile ("assets").getChildFile ("take.wav"));
                expect (! scratch.existsAsFile());
                expect (wwd::test::renderSecond (song.getEdit()).getMagnitude (0, 0, 20000) > 0.01f, "it plays from its new home");
                song.getEdit().markAsChanged();
                song.autosave();
                expect (kept.getSiblingFile ("Named.wwdsong.autosave").existsAsFile() && ! scratch.getSiblingFile (scratch.getFileName() + ".autosave").existsAsFile());
            }
            expect (scratch.getSiblingFile ("assets").exists(), "clips copied before it was named still paste");
            wwd::Song::tidyUntitled (t.engine);
            expect (! scratch.getParentDirectory().exists(), "nothing left behind at the next launch");
            expect (kept.existsAsFile());
            {
                wwd::Song reopened (t.engine, kept);   // opening an existing song never deletes it
                auto* clip = dynamic_cast<te::WaveAudioClip*> (te::getAudioTracks (reopened.getEdit())[0]->getClips()[0]);
                expect (clip != nullptr && clip->getCurrentSourceFile().existsAsFile());
            }
            expect (kept.existsAsFile());

            // Left by a crash: one with audio stays, one with nothing goes.
            const auto empty = untitled.getChildFile ("Empty"), takes = untitled.getChildFile ("Takes");
            expect (empty.getChildFile ("Empty.wwdsong").create() && takes.getChildFile ("Takes.wwdsong").create()
                    && takes.getChildFile ("assets").getChildFile ("take.wav").create());
            wwd::Song::tidyUntitled (t.engine);
            expect (! empty.exists() && takes.exists());
            takes.deleteRecursively();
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
                expect (song.saveAs (t.folder.getChildFile ("Loop copy").getChildFile ("Loop copy.wwdsong")));
                expect (transport.getLoopRange() == borrowed && transport.looping.get());
                song.returnLoop();
                expect (transport.getLoopRange() == own && ! transport.looping.get());
                transport.looping = true;
                song.holdLoopOff (true);   // a jam
                song.borrowLoop (borrowed);
                expect (! transport.looping.get() && transport.getLoopRange() == own, "nothing borrows it meanwhile");
                expect (song.save());
                expect (juce::ValueTree::fromXml (song.getFile().loadFileAsString()).getChildWithName (te::IDs::TRANSPORT)[te::IDs::looping], "saved as it was");
                transport.setLoopRange (borrowed);
                song.holdLoopOff (false);
                expect (transport.looping.get() && transport.getLoopRange() == borrowed, "a range set meanwhile is kept");
                song.holdLoopOff (true);
                transport.looping = true;
                transport.looping = false;
                song.holdLoopOff (false);
                expect (! transport.looping.get(), "turned on and off again meanwhile: off");
                song.holdLoopOff (true);
                transport.looping = true;
                song.holdLoopOff (false);
                expect (transport.looping.get(), "turned on meanwhile: on");
                transport.setLoopRange (own);
                transport.looping = false;
                expect (song.save());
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

        beginTest ("Turning Loop on goes round what's selected, or its own range with nothing selected; on, it only turns off");
        {
            wwd::Song song (t.engine, t.folder.getChildFile ("Loop on").getChildFile ("Loop on.wwdsong"));
            auto& edit = song.getEdit();
            const auto range = [] (double from, double to) { return te::TimeRange (te::TimePosition::fromSeconds (from), te::TimePosition::fromSeconds (to)); };
            auto& transport = edit.getTransport();
            wwd::setLoop (edit, range (1.0, 2.0));
            wwd::toggleLoop (edit, range (4.0, 6.0));
            expect (! transport.looping.get() && transport.getLoopRange() == range (1.0, 2.0));
            wwd::toggleLoop (edit, range (4.0, 6.0));
            expect (transport.looping.get() && transport.getLoopRange() == range (4.0, 6.0));
            wwd::toggleLoop (edit, {});
            wwd::toggleLoop (edit, {});
            expect (transport.looping.get() && transport.getLoopRange() == range (4.0, 6.0));
        }

        beginTest ("A loop set while a view borrows it is the song's own: it stays, it's saved, and it outlives the view");
        {
            const auto file = t.folder.getChildFile ("Set meanwhile").getChildFile ("Set meanwhile.wwdsong");
            const auto range = [] (double from, double to) { return te::TimeRange (te::TimePosition::fromSeconds (from), te::TimePosition::fromSeconds (to)); };
            wwd::Song song (t.engine, file);
            auto& edit = song.getEdit();
            auto& transport = edit.getTransport();
            const auto saved = [&]
            {
                expect (song.save());
                const auto state = juce::ValueTree::fromXml (file.loadFileAsString()).getChildWithName (te::IDs::TRANSPORT);
                return range (state[te::IDs::loopPoint1], state[te::IDs::loopPoint2]);
            };
            wwd::setLoop (edit, range (2.0, 6.0));
            song.borrowLoop (range (10.0, 12.0));
            wwd::setLoop (edit, range (4.0, 8.0));
            expect (saved() == range (4.0, 8.0), "saved before the view next refreshes");
            song.borrowLoop (range (10.0, 12.0));
            expect (transport.getLoopRange() == range (4.0, 8.0) && transport.looping.get());
            song.holdLoopOff (true);   // a jam
            song.holdLoopOff (false);
            song.borrowLoop (range (10.0, 12.0));
            expect (transport.getLoopRange() == range (4.0, 8.0) && transport.looping.get());
            song.returnLoop();
            expect (transport.getLoopRange() == range (4.0, 8.0) && saved() == range (4.0, 8.0));

            song.borrowLoop (range (10.0, 12.0));   // shown again, it borrows again
            expect (transport.getLoopRange() == range (10.0, 12.0));
            edit.getUndoManager().beginNewTransaction();
            wwd::setTempoAt (edit, {}, 60.0);
            expect (saved() != range (10.0, 12.0) && saved() != range (20.0, 24.0), "a tempo change isn't a loop set by hand");
            song.borrowLoop (range (20.0, 24.0));   // the view follows its clip
            wwd::undo (edit);
            song.returnLoop();
            expect (transport.getLoopRange().getStart().inSeconds() < 9.0, "nor is its undo");
            wwd::setLoop (edit, range (2.0, 6.0));
            song.borrowLoop (range (10.0, 12.0));
            wwd::setLoop (edit, range (4.0, 8.0));
            song.returnLoop();
            expect (transport.getLoopRange() == range (4.0, 8.0), "set and closed before a refresh");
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

        beginTest ("Saving isn't something to undo: Redo is still there after a save and an autosave");
        {
            wwd::Song song (t.engine, t.folder.getChildFile ("Redo").getChildFile ("Redo.wwdsong"));
            auto& edit = song.getEdit();
            auto& um = edit.getUndoManager();
            auto* track = wwd::addAudioTrack (edit);
            auto& volume = *wwd::faderOf (*track)->volParam;
            const auto macro = wwd::addSource (*track, wwd::SourceKind::macro);
            wwd::setValue (*macro.macro, 1.0f);
            wwd::modulate (macro, volume, -0.3f);
            um.beginNewTransaction();
            wwd::setValue (volume, 0.6f);
            wwd::undo (edit);
            volume.updateFromAutomationSources ({});
            expect (volume.getCurrentValue() < volume.getCurrentExplicitValue());
            song.autosave();
            expect (um.canRedo());
            expect (song.save());
            expect (um.canRedo());
            wwd::redo (edit);
            expectWithinAbsoluteError (wwd::baseValue (volume), 0.6f, 0.001f);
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
            expect (wwd::Song::firstFree ({ "", t.folder.getChildFile ("Gone.wwdsong").getFullPathName(), file.getFullPathName() }) == file, "the last song: the first still there");
            expect (wwd::Song::firstFree ({}) == juce::File());

            expect (kept.moveFileTo (autosave));
            expect (wwd::Song::findUnfinished (t.folder) == file);
            expect (wwd::Song::findUnfinished (juce::StringArray { file.getFullPathName() }) == file, "wherever it's kept, from the songs opened last");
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

        beginTest ("Two versions of a song: whichever was saved elsewhere stays, and yours goes in a copy (recovery.md)");
        {
            const auto file = t.folder.getChildFile ("Shared").getChildFile ("Shared.wwdsong");
            const auto theirs = t.folder.getChildFile ("theirs.wwdsong");
            const auto autosave = file.getSiblingFile ("Shared.wwdsong.autosave");
            const auto left = t.folder.getChildFile ("left.autosave");
            const auto rename = [] (wwd::Song& song, const char* name) { te::getAudioTracks (song.getEdit())[0]->setName (name); song.getEdit().markAsChanged(); };
            const auto nameIn = [&t] (const juce::File& f) { wwd::Song s (t.engine, f); return te::getAudioTracks (s.getEdit())[0]->getName(); };
            const auto copies = [&file] (const char* what) { return file.getParentDirectory().findChildFiles (juce::File::findFiles, false, juce::String ("Shared (") + what + "*.wwdsong"); };
            {
                wwd::Song song (t.engine, file);
                rename (song, "First");
                expect (song.save() && song.getFile() == file);
                rename (song, "Again");
                expect (song.save() && song.getFile() == file, "one computer, saved twice: no copy");
                rename (song, "Left");
                expect (song.autosave() && autosave.copyFileTo (left));
            }
            const auto base = t.folder.getChildFile ("base.wwdsong");
            expect (file.copyFileTo (base));
            {
                wwd::Song song (t.engine, base);   // the other computer: the same save, changed and saved
                rename (song, "Theirs");
                expect (song.save() && base.copyFileTo (theirs));
            }
            {
                wwd::Song song (t.engine, file);
                rename (song, "Mine");
                expect (theirs.copyFileTo (file), "it arrives while the song is open here");
                expect (song.save());
                expect (song.getFile() != file && song.getFile().getParentDirectory() == file.getParentDirectory());
                expect (song.save() && copies ("copy").size() == 1, "saving again goes on in the copy");
            }
            expectEquals (nameIn (file), juce::String ("Theirs"));
            expect (copies ("copy").size() == 1 && nameIn (copies ("copy")[0]) == "Mine");

            // The autosave was left by a crash before their save.
            expect (left.copyFileTo (autosave));
            {
                wwd::Song song (t.engine, file);
                expectEquals (te::getAudioTracks (song.getEdit())[0]->getName(), juce::String ("Theirs"));
                expect (! song.hasUnsavedChanges() && song.getLoadError().isEmpty());
                expect (song.getOtherVersion() == copies ("unsaved")[0] && ! autosave.existsAsFile());
            }
            const auto aside = copies ("unsaved")[0];
            expectEquals (nameIn (aside), juce::String ("Left"));
            expect (wwd::Song::openInstead (file, aside));
            {
                wwd::Song song (t.engine, file);
                expect (song.getOtherVersion() == juce::File() && song.getLoadError().startsWith ("Recovered"));
                expectEquals (te::getAudioTracks (song.getEdit())[0]->getName(), juce::String ("Left"));
            }
            expect (copies ("saved").size() == 1 && nameIn (copies ("saved")[0]) == "Theirs");
        }

        beginTest ("The first save of a song from an older version keeps the old file beside it, once");
        {
            const auto file = t.folder.getChildFile ("Old").getChildFile ("Old.wwdsong");
            const auto kept = [&file] { return file.getParentDirectory().findChildFiles (juce::File::findFiles, false, "Old (before update*.wwdsong"); };
            {
                wwd::Song song (t.engine, file);
                song.getEdit().markAsChanged();
                expect (song.save() && kept().isEmpty(), "a new song is this version's");
            }
            auto xml = juce::XmlDocument::parse (file);
            xml->removeAttribute ("wwdFormat");
            xml->removeAttribute ("wwdSave");   // as songs were before 22.1
            expect (file.replaceWithText (xml->toString()));
            const auto old = file.loadFileAsString();
            for (int i = 0; i < 2; ++i)
            {
                wwd::Song song (t.engine, file);
                song.getEdit().markAsChanged();
                expect (song.save() && song.save() && song.getFile() == file);
            }
            expectEquals (kept().size(), 1);
            expectEquals (kept()[0].loadFileAsString(), old);
        }

        beginTest ("A song open elsewhere: its autosave is left alone, and changes here go in a copy, which goes if it isn't wanted");
        {
            const auto file = t.folder.getChildFile ("Live").getChildFile ("Live.wwdsong");
            const auto autosave = file.getSiblingFile ("Live.wwdsong.autosave");
            const auto rename = [] (wwd::Song& song, const char* name) { te::getAudioTracks (song.getEdit())[0]->setName (name); song.getEdit().markAsChanged(); };
            const auto files = [&file] { return file.getParentDirectory().getNumberOfChildFiles (juce::File::findFiles, "Live (*"); };
            {
                wwd::Song song (t.engine, file);
                rename (song, "Working");
                expect (song.autosave());
            }
            juce::String live;
            {
                wwd::Song song (t.engine, file);   // another computer's autosave, in a shared folder
                rename (song, "Working");
                expect (song.autosave());
                live = autosave.loadFileAsString();
            }
            const auto xml = juce::parseXML (live);
            expect (xml != nullptr && xml->hasAttribute ("wwdWriter"));
            xml->setAttribute ("wwdWriter", "another");
            expect (autosave.replaceWithText (live = xml->toString()));
            expect (wwd::Song::findUnfinished (t.folder) != file, "not a crash of ours");
            {
                wwd::Song song (t.engine, file);
                juce::String notice;
                song.onNotice = [&] (const juce::String& n) { notice = n; };
                expect (song.getOtherVersion() == autosave && ! song.hasUnsavedChanges());
                expect (files() == 0, "only looking makes no copy");
                rename (song, "Here");
                expect (song.autosave());
                expect (song.getFile() != file && notice.contains (song.getName()), notice);
                expect (files() == 2, "the copy, and its autosave");
            }
            expect (files() == 0, "closed without saving");
            expectEquals (autosave.loadFileAsString(), live);

            expect (autosave.deleteFile());
            {
                wwd::Song song (t.engine, file);
                expect (autosave.replaceWithText (live), "it arrives while the song is open here");
            }
            expectEquals (autosave.loadFileAsString(), live, "closing leaves it");
            expect (autosave.deleteFile());
            for (const auto saving : { false, true })
            {
                wwd::Song song (t.engine, file);
                expect (autosave.replaceWithText (live));
                rename (song, "Here");
                expect (saving ? song.save() : song.autosave());
                expect (song.getFile() != file);
                expectEquals (autosave.loadFileAsString(), live);
                expect (autosave.deleteFile());
            }
            expect (autosave.replaceWithText (live));
            const auto aside = wwd::Song::setAside (file);
            expect (aside.existsAsFile() && ! autosave.existsAsFile());
            {
                wwd::Song song (t.engine, file);
                expect (song.getOtherVersion() == juce::File(), "put aside: it isn't asked again");
            }
        }

        beginTest ("A recovered song that was never named still goes when it's closed without saving");
        {
            const auto file = wwd::Song::nextUntitled (wwd::Song::untitledFolder (t.engine));
            const auto autosave = file.getSiblingFile (file.getFileName() + ".autosave");
            const auto kept = t.folder.getChildFile ("never.autosave");
            {
                wwd::Song song (t.engine, file);
                song.getEdit().markAsChanged();
                song.autosave();
                expect (autosave.copyFileTo (kept));
            }
            expect (! autosave.getParentDirectory().exists());
            expect (file.create() && kept.moveFileTo (autosave));
            expect (wwd::Song::findUnfinished (wwd::Song::untitledFolder (t.engine)) == file);
            {
                wwd::Song recovered (t.engine, file);
                expect (recovered.getLoadError().startsWith ("Recovered") && recovered.isUntitled());
            }
            expect (! autosave.getParentDirectory().exists());
        }
    }
};

const SongTest songTest;
} // namespace
