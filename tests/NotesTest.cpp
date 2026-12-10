#include "engine/Notes.h"
#include "engine/Grid.h"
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
            const std::vector<wwd::Note> played { { 1, 0.1, 0.3, 60, 100 }, { 2, 0.9, 0.7, 62, 100 } };
            const auto full = wwd::quantized (played, 1.0, 0.0, 1.0);
            expectWithinAbsoluteError (full[0].start, 0.0, 1e-9);
            expectWithinAbsoluteError (full[1].start, 1.0, 1e-9);
            const auto half = wwd::quantized (played, 1.0, 0.0, 0.5);
            expectWithinAbsoluteError (half[0].start, 0.05, 1e-9);
            expectWithinAbsoluteError (half[1].start, 0.95, 1e-9);
            expectEquals (full[0].length, 0.3);
            expectEquals (full[1].length, 0.7);
            // A clip whose beat 0 is at song beat 0.5: its note at 0.1 (song 0.6) goes to song 1.0, its own 0.5.
            expectWithinAbsoluteError (wwd::quantized (played, 1.0, 0.5, 1.0)[0].start, 0.5, 1e-9);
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
    }
};

const NotesTest notesTest;
} // namespace
