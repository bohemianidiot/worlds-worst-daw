#include "engine/Notes.h"
#include "engine/Timeline.h"
#include "engine/Grid.h"
#include "engine/Beat.h"
#include "engine/Clips.h"
#include "engine/MidiFiles.h"
#include "engine/Song.h"
#include "TestEngine.h"

namespace
{
namespace te = tracktion;

/** A song at 120 BPM with one MIDI track and an empty 4-bar clip at bar 1. */
struct NotesSong
{
    explicit NotesSong (te::Engine& engine) : edit (te::createEmptyEdit (engine, {}))
    {
        wwd::applySongDefaults (*edit);
        track = wwd::addMidiTrack (*edit, nullptr);
        clip = track->insertMIDIClip (te::TimeRange (te::TimePosition(), te::TimeDuration::fromSeconds (8.0)), nullptr);
    }

    std::unique_ptr<te::Edit> edit;
    te::AudioTrack* track = nullptr;
    te::MidiClip::Ptr clip;
};

class NotesTest final : public juce::UnitTest
{
public:
    NotesTest() : UnitTest ("Notes: the piano roll's edits", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::test::TestEngine t;

        beginTest ("Add, move, resize and delete: each one undo step, undo restores the notes exactly");
        {
            NotesSong s (t.engine);
            wwd::ClipNotes source (*s.clip);
            auto& undo = s.edit->getUndoManager();
            const auto sorted = [&]
            {
                auto list = source.notes();
                std::sort (list.begin(), list.end(), [] (auto& a, auto& b) { return a.start < b.start; });
                return list;
            };

            undo.beginNewTransaction();
            const auto a = source.add ({ 0, 0.0, 1.0, 60, 100 });
            source.add ({ 0, 1.0, 0.5, 64, 90 });
            source.add ({ 0, 2.0, 0.25, 67, 80 });
            expectEquals ((int) source.notes().size(), 3);
            const auto before = sorted();

            undo.beginNewTransaction();
            const auto two = std::vector<wwd::Note> { before[0], before[1] };
            source.change (wwd::moved (two, 1.0, 2, source.pitches()));
            auto now = sorted();
            expectEquals (now[0].start, 1.0);
            expectEquals (now[0].pitch, 62);
            expectEquals (now[1].start, 2.0);
            expectEquals (now[1].pitch, 66);

            undo.beginNewTransaction();
            auto longer = now[0];
            longer.length = 3.0;
            source.change ({ longer });
            const auto resized = source.notes();
            expect (std::any_of (resized.begin(), resized.end(), [] (auto& n) { return n.length == 3.0; }));

            undo.beginNewTransaction();
            source.remove ({ a });
            expectEquals ((int) source.notes().size(), 2);

            wwd::undo (*s.edit);   // the delete
            wwd::undo (*s.edit);   // the resize
            wwd::undo (*s.edit);   // the move
            auto restored = sorted();
            expectEquals ((int) restored.size(), 3);
            for (size_t i = 0; i < restored.size(); ++i)
            {
                expectEquals (restored[i].start, before[i].start);
                expectEquals (restored[i].length, before[i].length);
                expectEquals (restored[i].pitch, before[i].pitch);
                expectEquals (restored[i].velocity, before[i].velocity);
            }
            wwd::undo (*s.edit);   // the adds
            expect (source.notes().empty());
        }

        beginTest ("A group move never takes a note before 0 or off the keyboard");
        {
            const std::vector<wwd::Note> group { { 1, 0.5, 1.0, 120, 100 }, { 2, 2.0, 1.0, 60, 100 } };
            const auto m = wwd::moved (group, -3.0, 12, { 0, 128 });
            expectEquals (m[0].start, 0.0);
            expectEquals (m[1].start, 1.5);
            expectEquals (m[0].pitch, 127);
            expectEquals (m[1].pitch, 67);
        }

        beginTest ("A velocity change by delta keeps each note to 1-127");
        {
            const std::vector<wwd::Note> group { { 1, 0.0, 1.0, 60, 120 }, { 2, 0.0, 1.0, 60, 5 } };
            auto up = wwd::withVelocityDelta (group, 20);
            expectEquals (up[0].velocity, 127);
            expectEquals (up[1].velocity, 25);
            auto down = wwd::withVelocityDelta (group, -20);
            expectEquals (down[1].velocity, 1);
        }

        beginTest ("A trimmed clip's notes keep their content beats; the range follows the trim");
        {
            NotesSong s (t.engine);
            wwd::ClipNotes source (*s.clip);
            source.add ({ 0, 4.0, 1.0, 60, 100 });
            s.clip->setStart (te::TimePosition::fromSeconds (1.0), true, false);   // trim 2 beats off the start
            expectEquals (source.notes().front().start, 4.0);
            expectWithinAbsoluteError (source.range().getStart(), 2.0, 1e-9);
            expectWithinAbsoluteError (source.songOffset() + source.notes().front().start, 4.0, 1e-9);
        }

        beginTest ("Pitch names: Middle C is C4");
        expectEquals (wwd::pitchName (60), juce::String ("C4"));
        expect (wwd::isBlackKey (61) && ! wwd::isBlackKey (64));

        beginTest ("Quantize: starts to the nearest line by the amount, lengths kept, lines counted from the song's beat 0");
        {
            auto song = te::createEmptyEdit (t.engine, {});
            wwd::applySongDefaults (*song);
            const std::vector<wwd::Note> played { { 1, 0.1, 0.3, 60, 100 }, { 2, 0.9, 0.7, 62, 100 } };
            const auto full = wwd::quantized (played, song->tempoSequence, 1.0, 0.0, 1.0);
            expectWithinAbsoluteError (full[0].start, 0.0, 1e-9);
            expectWithinAbsoluteError (full[1].start, 1.0, 1e-9);
            const auto half = wwd::quantized (played, song->tempoSequence, 1.0, 0.0, 0.5);
            expectWithinAbsoluteError (half[0].start, 0.05, 1e-9);
            expectWithinAbsoluteError (half[1].start, 0.95, 1e-9);
            expectEquals (full[0].length, 0.3);
            expectEquals (full[1].length, 0.7);
            // A clip whose beat 0 is at song beat 0.5: its note at 0.1 (song 0.6) goes to song 1.0, its own 0.5.
            expectWithinAbsoluteError (wwd::quantized (played, song->tempoSequence, 1.0, 0.5, 1.0)[0].start, 0.5, 1e-9);
        }

        beginTest ("Quantize counts from each bar: after a bar of 3/4, half notes land on the new bar's beats");
        {
            auto song = te::createEmptyEdit (t.engine, {});
            wwd::applySongDefaults (*song);
            wwd::addSignatureChange (*song, te::TimePosition::fromSeconds (2.0));
            wwd::setSignatureAt (*song, te::TimePosition::fromSeconds (2.0), 3);   // bar 2 is 3/4: bar 3 starts at beat 7
            wwd::addSignatureChange (*song, te::TimePosition::fromSeconds (3.5));
            wwd::setSignatureAt (*song, te::TimePosition::fromSeconds (3.5), 4);
            const std::vector<wwd::Note> played { { 1, 8.8, 0.5, 60, 100 } };   // near beat 9 = bar 3's beat 3
            expectWithinAbsoluteError (wwd::quantized (played, song->tempoSequence, 2.0, 0.0, 1.0)[0].start, 9.0, 1e-9);
            const auto lines = wwd::gridLinesInBars (song->tempoSequence, 4.0, 11.0, 2.0);
            expect (lines == std::vector<double> { 6.0, 9.0 }, "bar 2 (beats 4-7): 6; bar 3 (7-11): 9");
            expectWithinAbsoluteError (wwd::snapBeat (song->tempoSequence, 8.9, 2.0, true), 7.0, 1e-9, "floor: the line at or before");
        }

        beginTest ("Quantize from the arrangement: every note of the selected MIDI clips, one undo step");
        {
            NotesSong s (t.engine);
            wwd::ClipNotes source (*s.clip);
            source.add ({ 0, 0.1, 0.5, 60, 100 });
            source.add ({ 0, 2.2, 0.5, 64, 100 });
            wwd::setGrid (*s.edit, { wwd::Grid::Value::quarter, false });
            wwd::quantizeClips (*s.edit, juce::Array<te::Clip*> { s.clip.get() });
            auto starts = std::vector<double>();
            for (const auto& n : source.notes())
                starts.push_back (n.start);
            std::sort (starts.begin(), starts.end());
            expectWithinAbsoluteError (starts[0], 0.0, 1e-9);
            expectWithinAbsoluteError (starts[1], 2.0, 1e-9);
            s.edit->getUndoManager().undo();
            auto restored = source.notes();
            expect (std::any_of (restored.begin(), restored.end(), [] (const wwd::Note& n) { return std::abs (n.start - 0.1) < 1e-9; }));
        }

        beginTest ("Input quantize: a 1/16 grid is Tracktion's \"1/4 beat\", at the song's amount");
        {
            expectEquals (wwd::recordQuantisationType (0.25), juce::String ("1/4 beat"));
            expectEquals (wwd::recordQuantisationType (0.5), juce::String ("1/2 beat"));
            expectEquals (wwd::recordQuantisationType (1.0 / 6.0), juce::String ("1/6 beat"));   // 1/16 triplets
            expectEquals (wwd::recordQuantisationType (4.0), juce::String ("1 beat"));           // a bar: as coarse as it goes
            NotesSong s (t.engine);
            expectWithinAbsoluteError (wwd::quantizeBeats (*s.edit, {}), 0.25, 1e-9);   // Auto: 1/16
            wwd::setGrid (*s.edit, { wwd::Grid::Value::eighth, false });
            expectWithinAbsoluteError (wwd::quantizeBeats (*s.edit, {}), 0.5, 1e-9);
        }

        beginTest ("Scales: C major holds C, D, E and not C#; A minor's root is A; no scale holds nothing");
        {
            const auto major = 0, minor = 1;
            expectEquals (juce::String (wwd::scales()[major].name), juce::String ("Major"));
            expect (wwd::inScale (60, 0, major) && wwd::inScale (62, 0, major) && wwd::inScale (64, 0, major));
            expect (! wwd::inScale (61, 0, major));
            expect (wwd::inScale (57, 9, minor) && wwd::inScale (60, 9, minor) && ! wwd::inScale (61, 9, minor));
            expect (! wwd::inScale (60, 0, -1));
        }

        beginTest ("The song's piano-roll settings: defaults, saved on the song, not undoable");
        {
            NotesSong s (t.engine);
            expect (wwd::notesSettingsOf (*s.edit) == wwd::NotesSettings {});
            s.edit->getUndoManager().clearUndoHistory();
            wwd::NotesSettings changed { 0.5, true, 9, 1, false };
            wwd::setNotesSettings (*s.edit, changed);
            expect (wwd::notesSettingsOf (*s.edit) == changed);
            expect (! s.edit->getUndoManager().canUndo());
        }

        beginTest ("A beat clip in the Notes panel: a lane per row, named, lowest at the bottom; a note with no row is named by its note");
        {
            NotesSong s (t.engine);
            auto* track = wwd::addBeatTrack (*s.edit);
            auto* clip = wwd::addClip (*track, { te::TimePosition(), te::TimePosition::fromSeconds (8.0) });
            wwd::setStepOn (*clip, 36, 0, true);
            wwd::setStepOn (*clip, 37, 4, true);
            wwd::setValue (*wwd::stepNote (*clip, 37, 4), wwd::StepValue::pitch, 2, nullptr);
            wwd::ClipNotes source (*clip);
            expect (source.pitches() == juce::Range<int> (36, 40), "the four rows");
            expectEquals (source.laneName (36), juce::String ("Empty"));
            source.add ({ 0, 2.0, 0.5, 42, 90 });
            expect (source.pitches() == juce::Range<int> (36, 43));
            expectEquals (source.laneName (42), wwd::pitchName (42));

            // Moving a note in the panel keeps its Pitch and Chance; it's a MIDI note like any other.
            auto notes = source.notes();
            auto it = std::find_if (notes.begin(), notes.end(), [] (auto& n) { return n.pitch == 37; });
            source.change ({ { it->id, 1.25, 0.25, 38, 100 } });
            expect (wwd::stepNote (*clip, 38, 5) != nullptr && wwd::getValue (*wwd::stepNote (*clip, 38, 5), wwd::StepValue::pitch) == 2);
            expect (! wwd::isStepOn (*clip, 37, 4));
        }

        beginTest ("MIDI file round trip: format 1, 2 tracks, 960 PPQ; notes, velocities and lengths to the tick");
        {
            const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("WorldsWorstDAW-midi", {});
            folder.createDirectory();
            NotesSong s (t.engine);
            wwd::ClipNotes source (*s.clip);
            const auto tick = 1.0 / wwd::midiFileTicks;
            source.add ({ 0, 7 * tick, 333 * tick, 61, 17 });
            source.add ({ 0, 1.0 + 481 * tick, 5 * tick, 72, 127 });
            source.add ({ 0, 3.0, 2.0, 48, 64 });
            s.clip->setEnd (te::TimePosition::fromSeconds (7.0), true);   // 14 beats: not whole bars
            const auto file = folder.getChildFile ("part.mid");
            expect (wwd::exportMidiFile (*s.clip, file).isEmpty());

            juce::MemoryBlock bytes;
            file.loadFileAsData (bytes);
            const auto* b = static_cast<const juce::uint8*> (bytes.getData());
            expect (bytes.getSize() > 14 && juce::String::fromUTF8 ((const char*) b, 4) == "MThd");
            expectEquals ((b[8] << 8) | b[9], 1);      // format
            expectEquals ((b[10] << 8) | b[11], 2);    // tracks
            expectEquals ((b[12] << 8) | b[13], 960);  // ticks per quarter note

            NotesSong other (t.engine);
            other.edit->getUndoManager().beginNewTransaction();
            const auto result = wwd::importMidiFile (*other.edit, other.track, file, {});
            expect (result.problem.isEmpty());
            expectEquals (result.clips.size(), 1);
            const auto ticks = [] (const std::vector<wwd::Note>& list)
            {
                std::vector<std::array<int, 4>> out;
                for (const auto& n : list)
                    out.push_back ({ juce::roundToInt (n.start * 960), juce::roundToInt (n.length * 960), n.pitch, n.velocity });
                std::sort (out.begin(), out.end());
                return out;
            };
            if (! result.clips.isEmpty())
            {
                expect (result.clips[0]->getTrack() == other.track);
                expect (ticks (wwd::ClipNotes (*result.clips[0]).notes()) == ticks (source.notes()));
                // Its own length comes back, not rounded to whole bars.
                expectWithinAbsoluteError (result.clips[0]->getPosition().getLength().inSeconds(), 7.0, 1e-6);
            }

            // A beat clip exports what it plays (its loop's repeats) on the drum channel, rows on their notes.
            auto* beat = wwd::addBeatTrack (*other.edit);
            auto* beatClip = wwd::addClip (*beat, { te::TimePosition(), te::TimePosition::fromSeconds (8.0) });
            wwd::setStepOn (*beatClip, 36, 0, true);
            wwd::setStepOn (*beatClip, 38, 4, true);
            const auto beatFile = folder.getChildFile ("beat.mid");
            expect (beatClip != nullptr && wwd::exportMidiFile (*beatClip, beatFile).isEmpty());
            {
                juce::FileInputStream in (beatFile);
                juce::MidiFile read;
                expect (read.readFrom (in));
                expectEquals (read.getNumTracks(), 2);   // tempo, the drums
                std::map<int, int> ons;   // note: count
                for (auto* e : *read.getTrack (1))
                    if (e->message.isNoteOn())
                    {
                        expectEquals (e->message.getChannel(), 10);
                        ++ons[e->message.getNoteNumber()];
                    }
                expect (ons == std::map<int, int> { { 36, 4 }, { 38, 4 } });   // the 4-bar clip plays its 1-bar loop 4 times

                // Onto a MIDI track it imports as one clip, the rows on their notes.
                auto back = wwd::importMidiFile (*other.edit, nullptr, beatFile, te::TimePosition());
                expectEquals (back.clips.size(), 1);
                if (! back.clips.isEmpty())
                {
                    std::set<int> pitches;
                    for (const auto& n : wwd::ClipNotes (*back.clips[0]).notes())
                        pitches.insert (n.pitch);
                    expect (pitches == std::set<int> { 36, 38 });
                }
            }

            // A file with notes 36, 38 and 50 dropped on a beat track with rows 36-39: one clip on it, one new row (50).
            {
                juce::MidiMessageSequence drums, more;
                drums.addEvent (juce::MidiMessage::noteOn (10, 36, (juce::uint8) 100), 0);
                drums.addEvent (juce::MidiMessage::noteOff (10, 36), 240);
                drums.addEvent (juce::MidiMessage::noteOn (10, 38, (juce::uint8) 100), 960);
                drums.addEvent (juce::MidiMessage::noteOff (10, 38), 1200);
                more.addEvent (juce::MidiMessage::noteOn (10, 50, (juce::uint8) 100), 480);
                more.addEvent (juce::MidiMessage::noteOff (10, 50), 720);
                juce::MidiFile drumFile;
                drumFile.setTicksPerQuarterNote (960);
                drumFile.addTrack (drums);
                drumFile.addTrack (more);
                const auto drop = folder.getChildFile ("drums.mid");
                {
                    juce::FileOutputStream out (drop);
                    drumFile.writeTo (out, 1);
                }
                const auto clipsBefore = beat->getClips().size();
                auto onto = wwd::importMidiFile (*other.edit, beat, drop, te::TimePosition::fromSeconds (16.0));
                expectEquals (onto.clips.size(), 1);
                expect (! onto.clips.isEmpty() && onto.clips[0]->getTrack() == beat);
                expectEquals (beat->getClips().size(), clipsBefore + 1);
                expectEquals (wwd::rowsOf (*beat).size(), 5);
                expect (wwd::rowFor (*beat, 50) != nullptr);
            }

            // A type 0 file (one track, tempo and notes together) imports too.
            juce::MidiMessageSequence one;
            one.addEvent (juce::MidiMessage::tempoMetaEvent (500000));
            one.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 90), 480);
            one.addEvent (juce::MidiMessage::noteOff (1, 60), 960);
            juce::MidiFile type0;
            type0.setTicksPerQuarterNote (480);
            type0.addTrack (one);
            const auto zero = folder.getChildFile ("zero.mid");
            {
                juce::FileOutputStream out (zero);
                type0.writeTo (out, 0);
            }
            const auto imported = wwd::importMidiFile (*other.edit, nullptr, zero, {});
            expectEquals (imported.clips.size(), 1);
            if (! imported.clips.isEmpty())
            {
                const auto notes = wwd::ClipNotes (*imported.clips[0]).notes();
                expect (notes.size() == 1 && notes[0].start == 1.0 && notes[0].length == 1.0 && notes[0].velocity == 90);
            }

            // Not a MIDI file: refused, nothing added.
            const auto text = folder.getChildFile ("not.mid");
            text.replaceWithText ("hello");
            const auto clipsBefore = other.track->getClips().size();
            const auto refused = wwd::importMidiFile (*other.edit, other.track, text, {});
            expect (refused.problem.isNotEmpty() && refused.clips.isEmpty());
            expectEquals (other.track->getClips().size(), clipsBefore);
            folder.deleteRecursively();
        }
    }
};

const NotesTest notesTest;
} // namespace
