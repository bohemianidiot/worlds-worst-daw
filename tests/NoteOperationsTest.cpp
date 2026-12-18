#include "engine/Notes.h"
#include "engine/Beat.h"
#include "engine/Clips.h"
#include "engine/Groove.h"
#include "engine/MidiFiles.h"
#include "engine/Song.h"
#include "ui/NoteAdjustments.h"
#include "ui/theme/ThemeLookAndFeel.h"
#include "ui/theme/ThemeManager.h"
#include "TestEngine.h"

namespace
{
namespace te = tracktion;

/** A song at 120 BPM with one MIDI track and an empty 4-bar clip at bar 1. */
struct OpsSong
{
    explicit OpsSong (te::Engine& engine) : edit (te::createEmptyEdit (engine, {}))
    {
        wwd::applySongDefaults (*edit);
        track = wwd::addMidiTrack (*edit, nullptr);
        clip = track->insertMIDIClip (te::TimeRange (te::TimePosition(), te::TimeDuration::fromSeconds (8.0)), nullptr);
    }

    std::unique_ptr<te::Edit> edit;
    te::AudioTrack* track = nullptr;
    te::MidiClip::Ptr clip;
};

/** What a clip plays, in beats from its start: (note-on beat, pitch, velocity, note-off velocity). */
struct Played { double beat; int pitch, velocity, release; };
std::vector<Played> playedBeats (te::MidiClip& clip)
{
    auto sequence = wwd::playbackSequence (clip.getSequenceLooped(), clip, te::MidiList::TimeBase::beats, false);
    sequence.updateMatchedPairs();
    std::vector<Played> out;
    for (auto* e : sequence)
        if (e->message.isNoteOn() && e->noteOffObject != nullptr)
            out.push_back ({ e->message.getTimeStamp(), e->message.getNoteNumber(), e->message.getVelocity(), e->noteOffObject->message.getVelocity() });
    std::sort (out.begin(), out.end(), [] (auto& a, auto& b) { return a.beat < b.beat; });
    return out;
}

const wwd::Note* at (const std::vector<wwd::Note>& notes, double start, int pitch)
{
    for (const auto& n : notes)
        if (std::abs (n.start - start) < 1e-9 && n.pitch == pitch)
            return &n;
    return nullptr;
}

class NoteOperationsTest final : public juce::UnitTest
{
public:
    NoteOperationsTest() : UnitTest ("Notes: operations, groove and release velocity (midi-tools.md 9.4b)", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::test::TestEngine t;

        beginTest ("Legato: each note reaches the next start, a chord stays a chord, the last keeps its length");
        {
            const std::vector<wwd::Note> notes { { 1, 0.0, 0.25, 60, 100 }, { 2, 0.0, 0.5, 64, 100 }, { 3, 1.0, 0.25, 62, 100 }, { 4, 3.0, 0.5, 65, 100 } };
            const auto out = wwd::legato (notes, 0.0);
            expectEquals (out[0].length, 1.0);
            expectEquals (out[1].length, 1.0);
            expectEquals (out[2].length, 2.0);
            expectEquals (out[3].length, 0.5);
            const auto gapped = wwd::legato (notes, -1.0 / 32.0), overlapped = wwd::legato (notes, 1.0 / 32.0);
            expectWithinAbsoluteError (gapped[2].length, 2.0 - 1.0 / 32.0, 1e-9);
            expectWithinAbsoluteError (overlapped[2].length, 2.0 + 1.0 / 32.0, 1e-9);
        }

        beginTest ("Operations panel (9.7, 9.11 a): a preview writes the notes live from where they began, Discard puts them back, Apply and leaving keep them");
        {
            OpsSong song (t.engine);
            std::vector<wwd::Note> notes { { 1, 0.0, 0.5, 60, 60 }, { 2, 1.0, 0.5, 62, 80 } };
            std::vector<wwd::Note> before;   // what Discard puts back
            int kept = 0, begun = 0;
            wwd::NoteAdjustments::Host host;
            host.targets = [&] { return notes; };
            host.begin = [&] { before = notes; ++begun; };
            host.preview = [&] (const std::vector<wwd::Note>&, const std::vector<wwd::Note>& to) { notes = to; };
            host.keep = [&] { ++kept; };
            host.revert = [&] { notes = before; };
            host.gridStep = [] { return 0.25; };
            host.songOffset = [] { return 0.0; };
            host.clip = [&] { return song.clip.get(); };
            host.actsOn = [] { return juce::String ("whole clip"); };
            wwd::ActionScope app;
            wwd::Actions actions (app);
            wwd::ThemeLookAndFeel lookAndFeel;   // as the app sets before any window exists
            lookAndFeel.apply (wwd::ThemeManager::graphite());
            juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
            {
                wwd::NoteAdjustments tabs (*song.edit, actions, app, host);

                tabs.setAmount ("velocity", 0, 10.0);
                tabs.setAmount ("velocity", 0, 20.0);   // from the same notes: +20, not +30
                expect (tabs.isPreviewing());
                expectEquals (tabs.previewTab(), juce::String ("velocity"));
                expectEquals (notes[0].velocity, 80, "the notes change as the slider moves");
                expectEquals (begun, 1, "one undo step for the whole drag");
                tabs.discard();
                expect (! tabs.isPreviewing() && kept == 0);
                expectEquals (notes[0].velocity, 60);
                expectEquals (tabs.amount ("velocity", 0), 0.0, "Discard sets the controls back to neutral");

                tabs.setAmount ("velocity", 0, 10.0);
                tabs.applyNow();
                expectEquals (kept, 1);
                expectEquals (notes[0].velocity, 70);
                expectEquals (tabs.amount ("velocity", 0), 0.0, "Apply sets the controls back to neutral");
                tabs.applyNow();            // nothing moved since: nothing applied twice
                expectEquals (kept, 1);

                tabs.setAmount ("velocity", 0, 5.0);
                tabs.setAmount ("quantize", 0, 0.0);   // another tab's control keeps the first tab's preview (several tabs open at once)
                expectEquals (kept, 2);
                expectEquals (notes[0].velocity, 75);
                expectEquals (tabs.amount ("velocity", 0), 0.0);
                expectEquals (notes[0].start, 0.0, "Quantize starts at 0% changes nothing");
                tabs.discard();

                tabs.setAmount ("length", 0, 50.0);   // Legato halfway: the first note reaches half of the way to beat 1
                expectWithinAbsoluteError (notes[0].length, 0.75, 1e-9);
                tabs.discard();
                expectEquals (notes[0].length, 0.5);
                tabs.setAmount ("length", 1, -4.0);   // the gap alone: fully legato, a 1/32 short of the next note
                expectWithinAbsoluteError (notes[0].length, 1.0 - 0.125, 1e-9);   // a 1/32 is an eighth of a beat
                tabs.refresh ({});          // the notes changed from outside: the preview ends where it is
                expect (! tabs.isPreviewing());

                // The tabs as the Properties panel shows them: five, each with Apply and Discard (Groove: Commit and From this clip).
                const auto described = tabs.tabs();
                expectEquals ((int) described.size(), 5);
                expectEquals (described[0].id, juce::String ("groove"));
                expectEquals (described[0].rows.back().buttons[0].name, juce::String ("Commit"));
                expectEquals (described[3].rows.back().buttons[0].name, juce::String ("Apply"));
            }
            juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        }

        beginTest ("Fixed length at 1/8; Remove overlaps cuts per pitch and leaves a chord");
        {
            const std::vector<wwd::Note> notes { { 1, 0.0, 2.0, 60, 100 }, { 2, 1.0, 1.0, 60, 100 }, { 3, 0.0, 2.0, 64, 100 }, { 4, 0.0, 2.0, 67, 100 } };
            for (const auto& n : wwd::fixedLength (notes, 0.5))
                expectEquals (n.length, 0.5);
            const auto out = wwd::removeOverlaps (notes);
            expectEquals (out[0].length, 1.0, "the C running into the next C is cut there");
            expectEquals (out[1].length, 1.0);
            expectEquals (out[2].length, 2.0, "the chord's other notes are untouched");
            expectEquals (out[3].length, 2.0);
        }

        beginTest ("Quantize ends: to the nearest 1/16, by the amount, never shorter than a step");
        {
            OpsSong s (t.engine);
            const std::vector<wwd::Note> notes { { 1, 0.0, 0.3, 60, 100 }, { 2, 1.0, 0.05, 60, 100 } };
            const auto full = wwd::quantizedEnds (notes, s.edit->tempoSequence, 0.25, 0.0, 1.0);
            expectWithinAbsoluteError (full[0].length, 0.25, 1e-9);
            expectWithinAbsoluteError (full[1].length, 0.25, 1e-9, "a note shorter than a step becomes one step");
            const auto half = wwd::quantizedEnds (notes, s.edit->tempoSequence, 0.25, 0.0, 0.5);
            expectWithinAbsoluteError (half[0].length, 0.275, 1e-9);
            expectEquals (full[0].start, 0.0, "starts stay");
            const auto none = wwd::quantizedEnds (notes, s.edit->tempoSequence, 0.25, 0.0, 0.0);
            expectWithinAbsoluteError (none[1].length, 0.05, 1e-9, "amount 0 changes nothing");
        }

        beginTest ("Velocity: add and uniformity (0 leaves them, 100 all the average, negative spreads), clamped to 1-127");
        {
            const std::vector<wwd::Note> notes { { 1, 0.0, 1.0, 60, 60 }, { 2, 1.0, 1.0, 60, 100 } };   // average 80
            auto out = wwd::velocityScaled (notes, 0, 50);
            expectEquals (out[0].velocity, 70);
            expectEquals (out[1].velocity, 90);
            out = wwd::velocityScaled (notes, 10, -50);
            expectEquals (out[0].velocity, 60);
            expectEquals (out[1].velocity, 120);
            out = wwd::velocityScaled (notes, 64, 0);
            expectEquals (out[1].velocity, 127);
            out = wwd::velocityScaled (notes, 0, 100);
            expectEquals (out[0].velocity, 80);
            out = wwd::velocityScaled (notes, -64, 0);
            expectEquals (out[0].velocity, 1);
        }

        beginTest ("Humanize stays within its bounds and is the same for the same seed");
        {
            std::vector<wwd::Note> notes;
            for (int i = 0; i < 64; ++i)
                notes.push_back ({ i + 1, i * 0.25, 0.25, 60, 100 });
            const auto a = wwd::humanized (notes, 0.1, 8, 42), b = wwd::humanized (notes, 0.1, 8, 42);
            expect (a == b);
            auto moved = 0;
            for (size_t i = 0; i < notes.size(); ++i)
            {
                expect (std::abs (a[i].start - notes[i].start) <= 0.1 * 0.25 + 1e-9);
                expect (std::abs (a[i].velocity - 100) <= 8);
                expect (a[i].start >= 0.0);
                moved += a[i].start != notes[i].start ? 1 : 0;
            }
            expect (moved > 32);
        }

        beginTest ("Mute: a muted note stays, isn't played, and isn't exported; toggling plays it again");
        {
            OpsSong s (t.engine);
            wwd::ClipNotes source (*s.clip);
            source.add ({ 0, 0.0, 1.0, 60, 100 });
            source.add ({ 0, 1.0, 1.0, 62, 100 });
            source.change (wwd::muteToggled ({ *at (source.notes(), 0.0, 60) }));
            expect (at (source.notes(), 0.0, 60)->muted);
            expectEquals ((int) source.notes().size(), 2);
            const auto played = playedBeats (*s.clip);
            expectEquals ((int) played.size(), 1);
            expectEquals (played[0].pitch, 62);

            const auto file = t.folder.getChildFile ("muted.mid");
            expect (wwd::exportMidiFile (*s.clip, file).isEmpty());
            OpsSong other (t.engine);
            const auto back = wwd::importMidiFile (*other.edit, other.track, file, {});
            expectEquals ((int) wwd::ClipNotes (*back.clips.getFirst()).notes().size(), 1);

            source.change (wwd::muteToggled (source.notes()));   // one muted, one not: all muted
            expectEquals ((int) playedBeats (*s.clip).size(), 0);
            source.change (wwd::muteToggled (source.notes()));   // all muted: all play
            expectEquals ((int) playedBeats (*s.clip).size(), 2);
        }

        beginTest ("Release velocity: 100 goes out as the note-off's velocity, an old note reads 64, a MIDI file keeps it");
        {
            OpsSong s (t.engine);
            wwd::ClipNotes source (*s.clip);
            s.clip->getSequence().addNote (60, te::BeatPosition(), te::BeatDuration::fromBeats (1.0), 100, 0, nullptr);   // as an old song has it
            expectEquals (source.notes()[0].release, 64);
            wwd::Note n { 0, 1.0, 1.0, 62, 90 };
            n.release = 100;
            source.add (n);
            const auto played = playedBeats (*s.clip);
            expectEquals ((int) played.size(), 2);
            expectEquals (played[0].release, 64);
            expectEquals (played[1].release, 100);

            const auto file = t.folder.getChildFile ("release.mid");
            expect (wwd::exportMidiFile (*s.clip, file).isEmpty());
            OpsSong other (t.engine);
            const auto back = wwd::importMidiFile (*other.edit, other.track, file, {});
            const auto notes = wwd::ClipNotes (*back.clips.getFirst()).notes();
            expectEquals (at (notes, 1.0, 62)->release, 100);
            expectEquals (at (notes, 0.0, 60)->release, 64);
        }

        beginTest ("Groove: a groove extracted from off-16ths 20 ticks late plays a straight clip 20 ticks late there at 100%");
        {
            OpsSong played (t.engine);
            constexpr double late = 20.0 / 960.0;
            {
                wwd::ClipNotes source (*played.clip);
                for (int i = 0; i < 16; ++i)
                    source.add ({ 0, i * 0.25 + (i % 2 != 0 ? late : 0.0), 0.2, 42, i % 2 != 0 ? 70 : 110 });
            }
            const auto groove = wwd::extractGroove (wwd::ClipNotes (*played.clip).notes(), "Played");
            expectWithinAbsoluteError (groove.late[1], late, 1e-6);
            expectWithinAbsoluteError (groove.late[0], 0.0, 1e-6);
            expectWithinAbsoluteError (groove.velocity[1], -20.0, 1e-4, "off steps 20 under the average");

            const wwd::GroovePlay play (groove, { "Played", 100.0f, 100.0f, 0.0f }, 0);
            expectWithinAbsoluteError (play.start (0.25, 60), 0.25 + late, 1e-9);
            expectWithinAbsoluteError (play.start (0.5, 60), 0.5, 1e-9);
            expectEquals (play.velocity (0.25, 60, 100), 80);
            expectEquals (play.velocity (0.5, 60, 100), 120);
            const wwd::GroovePlay half (groove, { "Played", 50.0f, 0.0f, 0.0f }, 0);
            expectWithinAbsoluteError (half.start (0.25, 60), 0.25 + late / 2, 1e-9);
            expectEquals (half.velocity (0.25, 60, 100), 100, "velocity amount 0: unchanged");
        }

        beginTest ("Groove: Swing 16ths at 100% is the triplet (as 9.0b's swing); between steps a note moves in proportion");
        {
            const wwd::GroovePlay swing (*std::find_if (wwd::builtInGrooves().begin(), wwd::builtInGrooves().end(), [] (auto& g) { return g.name == "Swing 16ths"; }),
                                         { "Swing 16ths", 100.0f }, 0);
            expectWithinAbsoluteError (swing.start (0.25, 60), 0.25 + 1.0 / 12.0, 1e-9);
            expectWithinAbsoluteError (swing.start (1.0, 60), 1.0, 1e-9);
            expectWithinAbsoluteError (swing.start (0.375, 60), 0.375 + 0.5 / 12.0, 1e-9);
            const wwd::GroovePlay eighths (*std::find_if (wwd::builtInGrooves().begin(), wwd::builtInGrooves().end(), [] (auto& g) { return g.name == "Swing 8ths"; }),
                                           { "Swing 8ths", 100.0f }, 0);
            expectWithinAbsoluteError (eighths.start (0.5, 60), 0.5 + 1.0 / 6.0, 1e-9);
        }

        beginTest ("Groove: Random is seeded (the same every play) and within +-10% of a 1/16");
        {
            const wwd::GroovePlay loose ({ "Straight", 4, std::vector<double> (16, 0.0), std::vector<double> (16, 0.0) }, { "Straight", 0.0f, 0.0f, 10.0f }, 7);
            auto differs = 0;
            for (int i = 0; i < 32; ++i)
            {
                const auto b = loose.start (i * 0.25, 60);
                expect (std::abs (b - i * 0.25) <= 0.025 + 1e-9);
                expectEquals (b, loose.start (i * 0.25, 60));
                differs += b != i * 0.25 ? 1 : 0;
            }
            expect (differs > 16);
        }

        beginTest ("Commit writes what the groove plays into the notes and sets None; the clip plays the same");
        {
            OpsSong s (t.engine);
            wwd::ClipNotes source (*s.clip);
            for (int i = 0; i < 8; ++i)
                source.add ({ 0, i * 0.25, 0.2, 60, 100 });
            wwd::setGroove (*s.clip, { "Swing 16ths", 60.0f });
            const auto before = playedBeats (*s.clip);
            expectWithinAbsoluteError (before[1].beat, 0.25 + 0.6 / 12.0, 1e-6);
            s.edit->getUndoManager().beginNewTransaction();
            wwd::commitGroove (*s.clip);
            expect (wwd::grooveOf (*s.clip).isOff());
            expect (at (source.notes(), 0.25 + 0.6 / 12.0, 60) != nullptr);
            const auto after = playedBeats (*s.clip);
            expectEquals ((int) after.size(), (int) before.size());
            for (size_t i = 0; i < after.size(); ++i)
                expectWithinAbsoluteError (after[i].beat, before[i].beat, 1e-6);
            wwd::undo (*s.edit);
            expect (wwd::grooveOf (*s.clip) == wwd::GrooveSettings { "Swing 16ths", 60.0f }, "one undo step brings the groove back");
            expect (at (source.notes(), 0.25, 60) != nullptr);

            wwd::setGroove (*s.clip, { "From another song", 80.0f });   // a clip pasted from a song with that groove
            expect (wwd::grooveOf (*s.clip).isOff(), "a groove this song lacks reads as None");
            expect (! wwd::GroovePlay (*s.clip).isActive(), "and plays straight");
        }

        beginTest ("The song's grooves: extracted, renamed, used by a clip, deleted; they and the clip's groove survive save and open");
        {
            const auto file = t.folder.getChildFile ("Songs/Grooves/Grooves.wwdsong");
            {
                wwd::Song song (t.engine, file);
                auto& edit = song.getEdit();
                auto* track = wwd::addMidiTrack (edit, nullptr);
                auto clip = track->insertMIDIClip ("Drums", te::TimeRange (te::TimePosition(), te::TimeDuration::fromSeconds (2.0)), nullptr);
                wwd::ClipNotes source (*clip);
                for (int i = 0; i < 16; ++i)
                    source.add ({ 0, i * 0.25 + (i % 2 != 0 ? 0.02 : 0.0), 0.2, 42, 100 });
                expectEquals (wwd::extractGroove (*clip), juce::String ("Drums"));
                expectEquals (wwd::extractGroove (*clip), juce::String ("Drums 2"), "a second gets its own name");
                expect (wwd::renameGroove (edit, "Drums 2", "Loose"));
                expect (! wwd::renameGroove (edit, "Loose", "Swing 16ths"), "a built-in's name is taken");
                wwd::setGroove (*clip, { "Loose", 80.0f, -20.0f, 2.5f });
                wwd::setGroove (*track->insertMIDIClip ("Other", te::TimeRange (te::TimePosition::fromSeconds (2.0), te::TimeDuration::fromSeconds (2.0)), nullptr),
                                { "Drums", 50.0f });
                wwd::deleteGroove (edit, "Drums");
                expect (wwd::grooveOf (*track->getClips()[1]).isOff(), "a clip on a deleted groove goes to none");
                expect (song.save());
            }
            {
                wwd::Song song (t.engine, file);
                auto& edit = song.getEdit();
                const auto own = wwd::songGrooves (edit);
                expectEquals ((int) own.size(), 1);
                expectEquals (own[0].name, juce::String ("Loose"));
                expectWithinAbsoluteError (own[0].late[1], 0.02, 1e-5);
                auto* track = te::getAudioTracks (edit).getLast();
                expect (wwd::grooveOf (*track->getClips()[0]) == wwd::GrooveSettings { "Loose", 80.0f, -20.0f, 2.5f });
            }
        }

        beginTest ("Migration: a clip saved with swing opens on Swing 16ths at the same amount, playing the same note-on times");
        {
            OpsSong s (t.engine);
            wwd::ClipNotes source (*s.clip);
            for (int i = 0; i < 8; ++i)
                source.add ({ 0, i * 0.25, 0.2, 60, 100 });
            s.clip->state.setProperty ("swing", 40.0f, nullptr);   // as 9.0b-9.4a saved it
            wwd::migrateSwing (*s.edit);
            expect (wwd::grooveOf (*s.clip) == wwd::GrooveSettings { "Swing 16ths", 40.0f });
            expect (! s.clip->state.hasProperty ("swing"));
            const auto played = playedBeats (*s.clip);
            for (int i = 0; i < 8; ++i)   // 9.0b's swing: an off 16th late by amount x a third of a 16th
                expectWithinAbsoluteError (played[(size_t) i].beat, i * 0.25 + (i % 2 != 0 ? 0.4 * 0.25 / 3.0 : 0.0), 1e-6);
        }
    }
};

static NoteOperationsTest noteOperationsTest;
} // namespace
