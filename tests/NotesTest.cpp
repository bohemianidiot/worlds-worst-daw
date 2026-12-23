#include "ui/PortalRows.h"
#include "engine/Notes.h"
#include "engine/NoteAdjust.h"
#include "engine/Timeline.h"
#include "engine/Grid.h"
#include "engine/Beat.h"
#include "engine/Clips.h"
#include "engine/MidiFiles.h"
#include "engine/Song.h"
#include "ui/NoteSelection.h"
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

        beginTest ("A note's chance: kept by add and change, a Beat view's chance survives an edit of another value, 100 leaves nothing");
        {
            NotesSong s (t.engine);
            wwd::ClipNotes source (*s.clip);
            const auto id = source.add ({ 0, 1.0, 0.5, 60, 100, 64, false, 40 });
            expectEquals (source.notes().front().chance, 40);
            auto n = source.notes().front();
            n.velocity = 80;
            source.change ({ n });
            expectEquals (source.notes().front().chance, 40, "a change of velocity keeps it");
            n = source.notes().front();
            n.chance = 100;
            source.change ({ n });
            expectEquals (source.notes().front().chance, 100);
            auto* raw = s.clip->getSequence().getNotes().getFirst();
            expect (! raw->state.hasProperty ("chance"), "the default is not written");
            expect (id != 0);
        }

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
            const auto by = [&] (double grid, double offset, double amount) { return wwd::quantized (played, { song->tempoSequence, offset, grid }, { .starts = amount }); };
            const auto full = by (1.0, 0.0, 1.0);
            expectWithinAbsoluteError (full[0].start, 0.0, 1e-9);
            expectWithinAbsoluteError (full[1].start, 1.0, 1e-9);
            const auto half = by (1.0, 0.0, 0.5);
            expectWithinAbsoluteError (half[0].start, 0.05, 1e-9);
            expectWithinAbsoluteError (half[1].start, 0.95, 1e-9);
            expectEquals (full[0].length, 0.3);
            expectEquals (full[1].length, 0.7);
            // A clip whose beat 0 is at song beat 0.5: its note at 0.1 (song 0.6) goes to song 1.0, its own 0.5.
            expectWithinAbsoluteError (by (1.0, 0.5, 1.0)[0].start, 0.5, 1e-9);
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
            expectWithinAbsoluteError (wwd::quantized (played, { song->tempoSequence, 0.0, 2.0 }, { .starts = 1.0 })[0].start, 9.0, 1e-9);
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
            wwd::setGrid (*s.edit, { wwd::Grid::Value::quarter });
            wwd::quantizeClips (*s.edit, juce::Array<te::Clip*> { s.clip.get() }, {});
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
            wwd::setGrid (*s.edit, { wwd::Grid::Value::eighth });
            expectWithinAbsoluteError (wwd::quantizeBeats (*s.edit, {}), 0.5, 1e-9);
            wwd::setGrid (*s.edit, { .value = wwd::Grid::Value::eighth, .snap = false });
            expectWithinAbsoluteError (wwd::quantizeBeats (*s.edit, {}), 0.5, 1e-9, "Snap off: the grid's value still");

            // Tracktion records on its own list of steps: the coarsest that has every line of the grid, or none.
            expectEquals (wwd::recordQuantisationType (0.75), juce::String ("1/4 beat"));   // 1/8 dotted
            expectEquals (wwd::recordQuantisationType (0.8), juce::String ("(none)"));      // 1/5
            expectWithinAbsoluteError (wwd::recordQuantizeBeats (*s.edit, {}), 0.5, 1e-9, "the song's grid");
            auto settings = wwd::notesSettingsOf (*s.edit);
            settings.recordGrid = wwd::Grid { wwd::Grid::Value::sixteenth, wwd::Grid::Feel::triplets };
            wwd::setNotesSettings (*s.edit, settings);
            expectWithinAbsoluteError (wwd::recordQuantizeBeats (*s.edit, {}), 1.0 / 6.0, 1e-9, "its own");
        }

        beginTest ("Draw in the scale: the nearest scale note, the lower of two; or the next one up or down");
        {
            const auto major = 0;
            expectEquals (wwd::fitToScale (60, 0, major), 60);
            expectEquals (wwd::fitToScale (61, 0, major), 60);
            expectEquals (wwd::fitToScale (61, 0, major, 1), 62);
            expectEquals (wwd::fitToScale (63, 0, major, -1), 62);
            expectEquals (wwd::fitToScale (61, 0, -1), 61, "no scale");
            expectEquals (wwd::fitToScale (126, 0, major, 1), 127);
            expectEquals (wwd::fitToScale (0, 1, major, -1), 0, "nothing lower: it stays");
        }

        beginTest ("A clip's own colour: kept over its track's, undone in one step, and back to its track's");
        {
            NotesSong s (t.engine);
            const auto tracks = wwd::colourIndex (*s.clip);
            expectEquals (wwd::ownColour (*s.clip), -1);
            s.edit->getUndoManager().beginNewTransaction();
            wwd::setOwnColour (*s.clip, tracks + 3);
            expectEquals (wwd::colourIndex (*s.clip), tracks + 3);
            s.edit->getUndoManager().undo();
            expectEquals (wwd::ownColour (*s.clip), -1);
            wwd::setOwnColour (*s.clip, tracks + 3);
            wwd::setOwnColour (*s.clip, -1);
            expectEquals (wwd::colourIndex (*s.clip), tracks);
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

        beginTest ("Every mode is there, listed once under Modal; the scales songs already use keep their place, and each comes back by name");
        {
            const std::array<const char*, 8> first { "Major", "Minor", "Harmonic minor", "Dorian", "Mixolydian", "Major pentatonic", "Minor pentatonic", "Blues" };
            for (size_t i = 0; i < first.size(); ++i)
                expectEquals (juce::String (wwd::scales()[i].name), juce::String (first[i]));
            const auto list = wwd::scaleList();
            expectEquals (list.order.size(), wwd::scales().size());
            expectEquals (std::set<int> (list.order.begin(), list.order.end()).size(), wwd::scales().size(), "each once");
            expect (list.names.contains (">>Modal scales"));
            // A mode is its parent scale started on another of its notes: the seven of major, melodic minor and harmonic minor.
            const auto rotated = [] (const std::array<bool, 12>& in, int by)
            {
                std::array<bool, 12> out {};
                for (int i = 0; i < 12; ++i)
                    out[(size_t) i] = in[(size_t) ((i + by) % 12)];
                return out;
            };
            for (const auto* parent : { "Major", "Melodic minor", "Harmonic minor" })
            {
                const auto from = std::find_if (wwd::scales().begin(), wwd::scales().end(), [parent] (const auto& s) { return juce::String (s.name) == parent; });
                for (int step = 0; step < 12; ++step)
                    if (from->in[(size_t) step])
                        expect (std::any_of (wwd::scales().begin(), wwd::scales().end(), [&] (const auto& s) { return s.in == rotated (from->in, step); }),
                                juce::String (parent) + " from its step " + juce::String (step));
            }
            NotesSong s (t.engine);
            for (int i = 0; i < (int) wwd::scales().size(); ++i)
            {
                auto settings = wwd::notesSettingsOf (*s.edit);
                settings.scale = i;
                wwd::setNotesSettings (*s.edit, settings);
                expectEquals (wwd::notesSettingsOf (*s.edit).scale, i, wwd::scales()[(size_t) i].name);
            }
        }

        beginTest ("The song's piano-roll settings: defaults, saved on the song, not undoable");
        {
            NotesSong s (t.engine);
            expect (wwd::notesSettingsOf (*s.edit) == wwd::NotesSettings {});
            s.edit->getUndoManager().clearUndoHistory();
            wwd::NotesSettings changed;
            changed.quantizeAmount = 0.5;
            changed.quantizeInput = true;
            changed.scaleRoot = 9;
            changed.scale = 1;
            changed.highlightScale = false;
            changed.foldToScale = changed.drawInScale = changed.noteNames = true;
            changed.recordAmount = 0.8;
            changed.recordGrid = wwd::parseGrid ("1/8T");
            changed.otherClipsFrom = { s.clip->getTrack()->itemID };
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

        const auto byStart = [] (std::vector<wwd::Note> list)
        {
            std::sort (list.begin(), list.end(), [] (auto& a, auto& b) { return a.start != b.start ? a.start < b.start : a.pitch < b.pitch; });
            return list;
        };

        beginTest ("Split, glue and paint (9.4a): each one undo step");
        {
            NotesSong s (t.engine);
            wwd::ClipNotes source (*s.clip);
            auto& undo = s.edit->getUndoManager();
            undo.beginNewTransaction();
            source.add ({ 0, 0.0, 2.0, 60, 90 });
            undo.beginNewTransaction();
            wwd::apply (source, wwd::split (source.notes(), 1.0));
            auto now = byStart (source.notes());
            expect (now.size() == 2 && now[0].length == 1.0 && now[1].start == 1.0 && now[1].length == 1.0);
            expect (now[1].velocity == 90 && now[1].pitch == 60);

            // A vertical split across three notes splits all three; a note it misses is left.
            undo.beginNewTransaction();
            source.remove ({ now[0].id, now[1].id });
            for (int p : { 60, 64, 67 })
                source.add ({ 0, 0.0, 2.0, p, 100 });
            source.add ({ 0, 1.5, 0.5, 72, 100 });
            wwd::apply (source, wwd::split (source.notes(), 1.0));
            expectEquals ((int) source.notes().size(), 7);

            // The razor's target: the sounding note nearest the pointer's row; none where nothing sounds.
            const std::vector<wwd::Note> row { { 1, 0.0, 2.0, 60, 90 }, { 2, 0.0, 2.0, 70, 90 }, { 3, 3.0, 1.0, 65, 90 } };
            expect (wwd::soundingNearest (row, 1.0, 62)->id == 1);
            expect (wwd::soundingNearest (row, 1.0, 68)->id == 2);
            expect (wwd::soundingNearest (row, 1.0, 20)->id == 1);
            expect (wwd::soundingNearest (row, 2.5, 65) == nullptr);
            expect (wwd::soundingNearest (row, 0.0, 65) == nullptr);   // an edge is not inside

            // Glue: two touching C4s become one 2-beat note with the first's velocity; a different pitch stays apart.
            NotesSong g (t.engine);
            wwd::ClipNotes glued (*g.clip);
            glued.add ({ 0, 0.0, 1.0, 60, 70 });
            glued.add ({ 0, 1.0, 1.0, 60, 120 });
            glued.add ({ 0, 1.0, 1.0, 62, 100 });
            g.edit->getUndoManager().beginNewTransaction();
            wwd::apply (glued, wwd::glue (glued.notes()));
            now = byStart (glued.notes());
            expect (now.size() == 2 && now[0].pitch == 60 && now[0].length == 2.0 && now[0].velocity == 70);
            wwd::undo (*g.edit);
            expectEquals ((int) glued.notes().size(), 3);

            // Paint over a bar at 1/16: sixteen notes, never longer than a step.
            const auto run = wwd::paint (0.0, 4.0, 0.25, 1.0, 42, 100);
            expectEquals ((int) run.size(), 16);
            expect (run.back().start == 3.75 && run.front().length == 0.25);
            expectEquals ((int) wwd::paint (0.0, 0.0, 0.25, 0.25, 42, 100).size(), 1);
        }

        beginTest ("Crop to clip (9.5, 9.9 c2): notes wholly outside go, notes across an edge are cut there, the one running into the start kept");
        {
            const std::vector<wwd::Note> notes { { 1, 0.0, 1.0, 60, 100 }, { 2, 1.5, 1.0, 62, 100 }, { 3, 3.0, 1.0, 64, 100 },
                                                 { 4, 7.5, 1.0, 65, 100 }, { 5, 9.0, 1.0, 67, 100 } };
            const auto e = wwd::cropTo (notes, { 2.0, 8.0 });
            expect (e.removed == std::vector<wwd::NoteId> { 1, 5 });
            expect (e.added.empty() && e.changed.size() == 2);
            expect (e.changed[0].id == 2 && e.changed[0].start == 2.0 && e.changed[0].length == 0.5);
            expect (e.changed[1].id == 4 && e.changed[1].start == 7.5 && e.changed[1].length == 0.5);
        }

        beginTest ("One selection (9.6): stretch, Duplicate, Delete and the early catch");
        {
            const std::vector<wwd::Note> bar1 { { 1, 0.0, 1.0, 60, 100 }, { 2, 2.0, 1.0, 62, 100 }, { 3, 3.5, 1.0, 64, 100 }, { 4, 5.0, 1.0, 65, 100 } };
            const wwd::NoteSpan first { 0.0, 4.0, true };

            // Stretching bar 1 to two bars doubles starts and lengths from the span's start; a later note stays.
            auto stretched = wwd::stretchSpan (wwd::caught (bar1, first), first, { 0.0, 8.0, true });
            expect (stretched.changed.size() == 3);
            expect (stretched.changed[1].start == 4.0 && stretched.changed[1].length == 2.0 && stretched.changed[2].start == 7.0);

            // Duplicate: bar 1 again at bar 2, with the note crossing the span's end cut; then again at bar 3.
            NotesSong s (t.engine);
            wwd::ClipNotes source (*s.clip);
            for (auto n : bar1)
                if (n.start < 4.0)
                    source.add (n);
            auto span = first;
            for (int k = 0; k < 2; ++k)
            {
                wwd::apply (source, wwd::duplicateSpan (wwd::caught (source.notes(), span), span));
                span = span.movedBy (span.length());
            }
            const auto all = byStart (source.notes());
            expectEquals ((int) all.size(), 9);
            expect (all[2].start == 3.5 && all[2].length == 1.0);   // the original keeps its tail
            expect (all[4].start == 6.0 && all[5].start == 7.5 && all[5].length == 0.5);
            expect (all[8].start == 11.5 && all[8].length == 0.5);

            // Delete on a time selection: its notes go, one running into it is cut at its start; on a note selection,
            // only the selected go.
            const wwd::NoteSpan late { 2.0, 4.0, true };
            const auto cut = wwd::deleteSelection (bar1, wwd::caught (bar1, late), late);
            expect (cut.removed.size() == 2 && cut.changed.empty());
            const wwd::NoteSpan mid { 0.5, 3.0, true };
            const auto cut2 = wwd::deleteSelection (bar1, wwd::caught (bar1, mid), mid);
            expect (cut2.removed.size() == 1 && cut2.changed.size() == 1 && cut2.changed[0].length == 0.5);
            const auto notesOnly = wwd::deleteSelection (bar1, { bar1[1] }, { 2.0, 3.0, false });
            expect (notesOnly.removed.size() == 1 && notesOnly.changed.empty());

            // A note played a 1/64 early is bar 2's, not bar 1's; one a 1/64 before bar 2 is bar 2's too.
            const std::vector<wwd::Note> played { { 1, 3.9375, 0.5, 60, 100 }, { 2, 4.5, 0.5, 62, 100 }, { 3, 7.9375, 0.5, 64, 100 } };
            const auto bar2 = wwd::caught (played, { 4.0, 8.0, true });
            expect (bar2.size() == 2 && bar2[0].id == 1 && bar2[1].id == 2);
            expect (wwd::caught (played, { 0.0, 4.0, true }).empty());

            // Copy keeps an early note early, counted from the span's start.
            const auto copied = wwd::copySpan (bar2, { 4.0, 8.0, true });
            expect (copied[0].start == -0.0625 && copied[0].id == 0);
        }

        beginTest ("A span changed by an edit comes back on undo, with its selection (9.6)");
        {
            juce::UndoManager undo;
            wwd::SpanPin shown { { 0.0, 4.0, true }, { 1, 2 }, "clip" };
            const auto before = shown;
            undo.beginNewTransaction();
            undo.perform (new wwd::SpanStep ([&] (const wwd::SpanPin& p) { shown = p; }, before, { { 0.0, 8.0, true }, { 1, 2 }, "clip" }));
            expect (shown.span.end == 8.0);
            undo.undo();
            expect (shown.span == before.span && shown.ids == before.ids);
            expect (shown.holds ({ 1, 2 }, "clip") && ! shown.holds ({ 1 }, "clip") && ! shown.holds ({ 1, 2 }, "other"));
        }
    }
};

const NotesTest notesTest;
} // namespace
