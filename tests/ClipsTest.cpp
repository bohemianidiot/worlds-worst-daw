#include "engine/Clips.h"
#include "engine/Beat.h"
#include "engine/Song.h"
#include "ui/Selection.h"
#include "TestEngine.h"

namespace
{
namespace te = tracktion;

te::TimePosition seconds (double s) { return te::TimePosition::fromSeconds (s); }

/** The note-on times (seconds) the clip's playback sends, as the engine builds it. */
std::vector<double> noteOns (te::MidiClip& clip)
{
    const auto sequence = clip.getSequenceLooped().exportToPlaybackMidiSequence (clip, te::MidiList::TimeBase::seconds, false);
    std::vector<double> times;
    for (auto* e : sequence)
        if (e->message.isNoteOn())
            times.push_back (e->message.getTimeStamp());
    std::sort (times.begin(), times.end());
    return times;
}

std::vector<std::pair<double, int>> played (te::MidiClip& clip)
{
    std::vector<std::pair<double, int>> list;
    for (const auto& n : wwd::playedNotes (clip))
        list.push_back ({ n.start, n.pitch });
    std::sort (list.begin(), list.end());
    return list;
}

class ClipsTest final : public juce::UnitTest
{
public:
    ClipsTest() : UnitTest ("Clips: one model, loops, new clips", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::test::TestEngine t;

        // 120 BPM, 4/4: a bar is 4 beats, 2 seconds.
        const auto midiSong = [&]
        {
            auto edit = te::createEmptyEdit (t.engine, {});
            wwd::applySongDefaults (*edit);
            wwd::addMidiTrack (*edit, nullptr);
            return edit;
        };

        beginTest ("A one-bar loop extended to four bars plays four times; unlooped it plays once");
        {
            auto edit = midiSong();
            auto* track = te::getAudioTracks (*edit).getLast();
            auto clip = track->insertMIDIClip ({ seconds (0.0), seconds (2.0) }, nullptr);
            clip->getSequence().addNote (60, te::BeatPosition::fromBeats (0.0), te::BeatDuration::fromBeats (0.5), 100, 0, nullptr);

            wwd::setLooping (*clip, true);
            expect (wwd::loops (*clip));
            expect (wwd::loopBeats (*clip) == juce::Range<double> (0.0, 4.0));
            clip->setEnd (seconds (8.0), true);
            const auto looped = noteOns (*clip);
            expectEquals ((int) looped.size(), 4);
            for (size_t i = 0; i < looped.size(); ++i)
                expectWithinAbsoluteError (looped[i], 2.0 * (double) i, 1e-6);
            expectEquals ((int) wwd::playedNotes (*clip).size(), 4);
            expectEquals ((int) wwd::repeatStarts (*clip).size(), 3);

            auto plain = track->insertMIDIClip ({ seconds (10.0), seconds (12.0) }, nullptr);
            plain->getSequence().addNote (60, te::BeatPosition::fromBeats (0.0), te::BeatDuration::fromBeats (0.5), 100, 0, nullptr);
            plain->setEnd (seconds (18.0), true);
            expectEquals ((int) noteOns (*plain).size(), 1);
            expect (wwd::repeatStarts (*plain).empty());
        }

        beginTest ("Turning Loop on and off keeps every note where it plays, and the extent");
        {
            auto edit = midiSong();
            auto* track = te::getAudioTracks (*edit).getLast();
            auto clip = track->insertMIDIClip ({ seconds (2.0), seconds (6.0) }, nullptr);
            for (int beat = 0; beat < 12; ++beat)
                clip->getSequence().addNote (60 + beat, te::BeatPosition::fromBeats (beat), te::BeatDuration::fromBeats (0.5), 100, 0, nullptr);
            clip->setStart (seconds (3.0), true, false);   // trimmed: it starts 2 beats into its content
            const auto before = played (*clip);
            expectEquals ((int) before.size(), 6);

            wwd::setLooping (*clip, true);
            expect (wwd::loopBeats (*clip) == juce::Range<double> (2.0, 8.0));
            expect (played (*clip) == before);
            expectWithinAbsoluteError (clip->getPosition().getStart().inSeconds(), 3.0, 1e-9);
            expectWithinAbsoluteError (clip->getPosition().getEnd().inSeconds(), 6.0, 1e-9);

            // Moving the loop's start a beat later, then back off: the clip shows its content from the loop's start.
            wwd::setLoopBeats (*clip, { 3.0, 9.0 });
            wwd::setLooping (*clip, false);
            expect (! wwd::loops (*clip));
            expectWithinAbsoluteError (clip->getPosition().getEnd().inSeconds(), 6.0, 1e-9);
            expectWithinAbsoluteError (wwd::extentBeats (*clip).getStart(), 3.0, 1e-9);
            expectEquals (played (*clip).front().second, 63);
        }

        beginTest ("A looping audio clip extends past its file's end");
        {
            auto edit = te::createEmptyEdit (t.engine, {});
            wwd::applySongDefaults (*edit);
            const auto tone = t.folder.getChildFile ("tone.wav");
            wwd::test::writeTone (tone);
            auto* track = wwd::addAudioTrack (*edit);
            auto clip = te::insertWaveClip (*track, "tone", tone, te::ClipPosition { { seconds (0.0), te::TimeDuration::fromSeconds (1.0) } },
                                            te::DeleteExistingClips::no);
            expect (clip->canLoop());
            wwd::setLooping (*clip, true);
            expect (wwd::loops (*clip));
            clip->setEnd (seconds (3.0), true);
            expectWithinAbsoluteError (clip->getPosition().getEnd().inSeconds(), 3.0, 1e-6);
            expectEquals ((int) wwd::repeatStarts (*clip).size(), 2);
            wwd::setLooping (*clip, false);
            expect (! wwd::loops (*clip));
        }

        beginTest ("New clips: the bar under the click, Loop per track kind, refused on audio lanes, one undo step");
        {
            auto edit = midiSong();
            auto* midi = te::getAudioTracks (*edit).getLast();
            const auto range = wwd::newClipRange (*edit, seconds (4.5));   // bar 3, beat 2
            expectWithinAbsoluteError (range.getStart().inSeconds(), 4.0, 1e-9);
            expectWithinAbsoluteError (range.getEnd().inSeconds(), 6.0, 1e-9);

            edit->getUndoManager().beginNewTransaction();
            auto* clip = wwd::addClip (*midi, range);
            expect (clip != nullptr);
            expect (! wwd::loops (*clip));
            expectEquals (clip->getName(), midi->getName() + " 1");
            expectEquals (wwd::addClip (*midi, wwd::newClipRange (*edit, seconds (8.0)))->getName(), midi->getName() + " 2");

            auto* beat = wwd::addBeatTrack (*edit);
            auto* beatClip = wwd::addClip (*beat, { seconds (8.0), seconds (16.0) });
            expect (beatClip != nullptr && wwd::loops (*beatClip));
            expect (wwd::loopBeats (*beatClip) == juce::Range<double> (0.0, 4.0));

            auto* audio = wwd::addAudioTrack (*edit);
            expect (! wwd::takesNewClips (*audio));
            expect (wwd::addClip (*audio, range) == nullptr);

            edit->getUndoManager().beginNewTransaction();
            auto* another = wwd::addClip (*midi, wwd::newClipRange (*edit, seconds (12.0)));
            expect (another != nullptr);
            const auto count = midi->getClips().size();
            edit->getUndoManager().undo();
            expectEquals (midi->getClips().size(), count - 1);
        }

        beginTest ("The clip being edited: selecting another clip doesn't change it; deleting it clears it");
        {
            auto edit = midiSong();
            auto* track = te::getAudioTracks (*edit).getLast();
            auto a = track->insertMIDIClip ({ seconds (0.0), seconds (2.0) }, nullptr);
            auto b = track->insertMIDIClip ({ seconds (4.0), seconds (6.0) }, nullptr);
            wwd::SongWatcher watcher (*edit);
            wwd::Selection selection (*edit, watcher);
            selection.editClip (a.get());
            selection.selectClips ({ b.get() });
            expect (selection.getEditedClip() == a.get());
            a->removeFromParent();
            watcher.flush();
            expect (selection.getEditedClip() == nullptr);
        }

        beginTest ("Looped and unlooped clips survive save and open");
        {
            const auto file = t.folder.getChildFile ("Songs").getChildFile ("Clips").getChildFile ("Clips.wwdsong");
            {
                wwd::Song song (t.engine, file);
                auto& edit = song.getEdit();
                auto* track = wwd::addMidiTrack (edit, nullptr);
                auto a = track->insertMIDIClip ({ seconds (0.0), seconds (2.0) }, nullptr);
                a->getSequence().addNote (64, te::BeatPosition::fromBeats (1.0), te::BeatDuration::fromBeats (1.0), 90, 0, nullptr);
                wwd::setLooping (*a, true);
                wwd::setLoopBeats (*a, { 1.0, 3.0 });
                a->setEnd (seconds (7.0), true);
                auto b = track->insertMIDIClip ({ seconds (8.0), seconds (10.0) }, nullptr);
                b->setStart (seconds (8.5), true, false);
                expect (song.save());
            }
            wwd::Song song (t.engine, file);
            auto* track = te::getAudioTracks (song.getEdit()).getLast();
            auto* a = dynamic_cast<te::MidiClip*> (track->getClips()[0]);
            auto* b = dynamic_cast<te::MidiClip*> (track->getClips()[1]);
            expect (a != nullptr && b != nullptr);
            expect (wwd::loops (*a));
            expect (wwd::loopBeats (*a) == juce::Range<double> (1.0, 3.0));
            expectWithinAbsoluteError (a->getPosition().getEnd().inSeconds(), 7.0, 1e-6);
            expectEquals ((int) wwd::playedNotes (*a).size(), 7);
            expect (! wwd::loops (*b));
            expectWithinAbsoluteError (b->getPosition().getOffset().inSeconds(), 0.5, 1e-6);
        }

        beginTest ("Notes started before a clip's start: one running into it plays unless the clip says not (9.5)");
        {
            // The clip shows from 2.5 s (beat 5); its content starts at 2 s (beat 4). One note ends before the start,
            // one runs into it, one starts inside.
            auto edit = midiSong();
            auto* track = te::getAudioTracks (*edit).getLast();
            auto clip = track->insertMIDIClip ({ seconds (2.0), seconds (6.0) }, nullptr);
            for (auto [beat, length] : { std::pair { 0.0, 0.25 }, { 0.5, 1.0 }, { 2.0, 1.0 } })
                clip->getSequence().addNote (60, te::BeatPosition::fromBeats (beat), te::BeatDuration::fromBeats (length), 100, 0, nullptr);
            clip->setStart (seconds (2.5), true, false);
            const auto ons = [&]
            {
                int count = 0;
                for (auto* e : wwd::playbackSequence (clip->getSequence(), *clip, te::MidiList::TimeBase::seconds, false))
                    count += e->message.isNoteOn() ? 1 : 0;
                return count;
            };
            expect (wwd::playsEarlyNotes (*clip));
            expectEquals (ons(), 2);
            expectEquals ((int) wwd::playedNotes (*clip).size(), 2);
            edit->getUndoManager().beginNewTransaction();
            wwd::setPlaysEarlyNotes (*clip, false);
            expectEquals (ons(), 1);
            expectEquals ((int) wwd::playedNotes (*clip).size(), 1);
            edit->getUndoManager().undo();
            expect (wwd::playsEarlyNotes (*clip));
        }
    }
};

static ClipsTest clipsTest;
} // namespace
