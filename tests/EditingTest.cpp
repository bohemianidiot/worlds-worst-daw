#include "engine/Beat.h"
#include "engine/Clips.h"
#include "engine/SongPiece.h"
#include "engine/NoteLayers.h"
#include "engine/Notes.h"
#include "engine/Devices.h"
#include "engine/MidiEffects.h"
#include "engine/Mixer.h"
#include "engine/Racks.h"
#include "engine/Sampler.h"
#include "engine/Song.h"
#include "engine/Timeline.h"
#include "TestEngine.h"

namespace
{
namespace te = tracktion;

te::ClipPosition at (double start, double length)
{
    return { te::TimeRange (te::TimePosition::fromSeconds (start), te::TimeDuration::fromSeconds (length)) };
}

te::TimePosition seconds (double s) { return te::TimePosition::fromSeconds (s); }

class EditingTest final : public juce::UnitTest
{
public:
    EditingTest() : UnitTest ("Editing: several clips, clipboard", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::test::TestEngine t;
        const auto tone = t.folder.getChildFile ("tone.wav");
        wwd::test::writeTone (tone);

        const auto threeTracks = [&] (te::Edit& edit)
        {
            for (int i = 0; i < 3; ++i)
                wwd::addAudioTrack (edit);
            return te::getAudioTracks (edit);
        };

        beginTest ("Moving two clips keeps their spacing and moves both one track down; undo puts both back");
        {
            auto edit = te::createEmptyEdit (t.engine, {});
            const auto tracks = threeTracks (*edit);
            auto a = te::insertWaveClip (*tracks[0], "a", tone, at (0.0, 0.5), te::DeleteExistingClips::no);
            auto b = te::insertWaveClip (*tracks[1], "b", tone, at (1.0, 0.5), te::DeleteExistingClips::no);
            edit->getUndoManager().beginNewTransaction();
            wwd::moveClips (wwd::clipsFrom ({ a.get(), b.get() }), te::TimeDuration::fromSeconds (0.5), 1);
            expect (a->getTrack() == tracks[1] && b->getTrack() == tracks[2]);
            expectWithinAbsoluteError (a->getPosition().getStart().inSeconds(), 0.5, 1e-9);
            expectWithinAbsoluteError (b->getPosition().getStart().inSeconds(), 1.5, 1e-9);

            wwd::undo (*edit);
            const auto clips0 = tracks[0]->getClips(), clips1 = tracks[1]->getClips();
            expect (clips0.size() == 1 && clips1.size() == 1);
            expectWithinAbsoluteError (clips1[0]->getPosition().getStart().inSeconds(), 1.0, 1e-9);
        }

        beginTest ("Notes moved, duplicated or pasted where the tempo is another stay as many beats long; a sound stays as many seconds");
        {
            wwd::Song song (t.engine, t.folder.getChildFile ("Tempos").getChildFile ("Tempos.wwdsong"));
            auto& edit = song.getEdit();
            auto* notes = wwd::addMidiTrack (edit, nullptr);
            auto* audio = wwd::addAudioTrack (edit);
            wwd::addTempoChange (edit, te::TimePosition::fromSeconds (2.0)).setBpm (60.0);   // 120 before, 60 from bar 2
            auto* clip = wwd::addClip (*notes, { te::TimePosition(), te::TimePosition::fromSeconds (2.0) });
            auto sound = te::insertWaveClip (*audio, "a", tone, at (0.0, 0.5), te::DeleteExistingClips::no);
            wwd::SongPiece board;
            board.copy (juce::Array<te::Clip*> { clip });
            const auto pasted = board.paste (edit, *notes, te::TimePosition::fromSeconds (20.0));
            expect (pasted.size() == 1);
            expectWithinAbsoluteError (pasted[0]->getPosition().getLength().inSeconds(), 4.0, 1e-4);
            const auto copies = wwd::duplicateClips ({ clip });
            expect (copies.size() == 1);
            expectWithinAbsoluteError (copies[0]->getPosition().getLength().inSeconds(), 4.0, 1e-4);
            wwd::moveClips (wwd::clipsFrom ({ clip, sound.get() }), te::TimeDuration::fromSeconds (10.0), 0);
            expectWithinAbsoluteError (clip->getPosition().getLength().inSeconds(), 4.0, 1e-4);
            expectWithinAbsoluteError (sound->getPosition().getLength().inSeconds(), 0.5, 1e-6);
        }

        beginTest ("Sounds side by side, pasted where the song is faster, end where the next begins and none is lost");
        {
            wwd::Song song (t.engine, t.folder.getChildFile ("Faster").getChildFile ("Faster.wwdsong"));
            auto& edit = song.getEdit();
            auto* audio = wwd::addAudioTrack (edit);
            wwd::addTempoChange (edit, te::TimePosition::fromSeconds (8.0)).setBpm (300.0);   // 120 before
            auto a = te::insertWaveClip (*audio, "a", tone, at (0.0, 0.5), te::DeleteExistingClips::no);
            auto b = te::insertWaveClip (*audio, "b", tone, at (0.5, 0.1), te::DeleteExistingClips::no);
            wwd::SongPiece board;
            board.copy (juce::Array<te::Clip*> { a.get(), b.get() });
            const auto pasted = board.paste (edit, *audio, te::TimePosition::fromSeconds (20.0));
            expectEquals (pasted.size(), 2);
            expectEquals (audio->getClips().size(), 4);
            if (pasted.size() == 2)
            {
                expectWithinAbsoluteError (pasted[0]->getPosition().getEnd().inSeconds(), 20.2, 1e-4);
                expectWithinAbsoluteError (pasted[1]->getPosition().getStart().inSeconds(), 20.2, 1e-4);
                expectWithinAbsoluteError (pasted[1]->getPosition().getLength().inSeconds(), 0.1, 1e-4);
            }
        }

        beginTest ("Dragging a group left past the start stops the earliest clip at 0 and keeps the spacing");
        {
            auto edit = te::createEmptyEdit (t.engine, {});
            const auto tracks = threeTracks (*edit);
            auto a = te::insertWaveClip (*tracks[0], "a", tone, at (1.0, 0.5), te::DeleteExistingClips::no);
            auto b = te::insertWaveClip (*tracks[1], "b", tone, at (2.0, 0.5), te::DeleteExistingClips::no);
            wwd::moveClips (wwd::clipsFrom ({ a.get(), b.get() }), te::TimeDuration::fromSeconds (-5.0), 0);
            expectWithinAbsoluteError (a->getPosition().getStart().inSeconds(), 0.0, 1e-9);
            expectWithinAbsoluteError (b->getPosition().getStart().inSeconds(), 1.0, 1e-9);
        }

        beginTest ("A clip only moves onto a track that takes it");
        {
            auto edit = te::createEmptyEdit (t.engine, {});
            auto* audio = wwd::addAudioTrack (*edit);
            wwd::addMidiTrack (*edit, nullptr);
            auto a = te::insertWaveClip (*audio, "a", tone, at (0.0, 0.5), te::DeleteExistingClips::no);
            wwd::moveClips (wwd::clipsFrom ({ a.get() }), {}, 1);
            expect (a->getTrack() == audio);
        }

        beginTest ("A beat clip pastes and moves onto another beat track, adding a row for a note it has none for");
        {
            auto edit = te::createEmptyEdit (t.engine, {});
            auto* first = wwd::addBeatTrack (*edit);
            auto* second = wwd::addBeatTrack (*edit);
            auto* clip = wwd::addClip (*first, { te::TimePosition(), te::TimePosition::fromSeconds (2.0) });
            wwd::addRow (*first);   // a fifth row, on 40: the second track has rows 36-39 only
            wwd::setStepOn (*clip, 40, 0, true);
            wwd::setValue (*wwd::rowFor (*first, 40)->tune, 5.0f);
            wwd::SongPiece clipboard;
            wwd::CurveClipboard points;
            points.points.push_back ({});
            clipboard.copyPoints (points);
            clipboard.copy ({ clip });
            expect (clipboard.getPoints().isEmpty(), "one clipboard: the last copy is what pastes");
            clipboard.copy ({ clip });
            const auto pasted = clipboard.paste (*edit, *second, te::TimePosition::fromSeconds (8.0));
            expectEquals (pasted.size(), 1);
            expect (pasted.size() == 1 && pasted[0]->getTrack() == second);
            expect (wwd::rowFor (*second, 40) != nullptr, "the pasted clip's fifth row comes too");
            expectEquals (wwd::rowFor (*second, 40)->tune->getCurrentBaseValue(), 5.0f, "with its settings");
            expectEquals (wwd::rowsOf (*second).size(), 5);
            wwd::moveClips (wwd::clipsFrom ({ clip }), {}, 1);
            expect (clip->getTrack() == second);
        }

        beginTest ("Split two clips at 1.5 s: the right halves start there and continue the audio");
        {
            auto edit = te::createEmptyEdit (t.engine, {});
            const auto tracks = threeTracks (*edit);
            auto a = te::insertWaveClip (*tracks[0], "a", tone, at (1.0, 1.0), te::DeleteExistingClips::no);
            auto b = te::insertWaveClip (*tracks[1], "b", tone, at (1.2, 0.8), te::DeleteExistingClips::no);
            const auto right = wwd::splitClips ({ a.get(), b.get() }, te::TimePosition::fromSeconds (1.5));
            expectEquals (right.size(), 2);
            expectEquals (tracks[0]->getClips().size() + tracks[1]->getClips().size(), 4);
            for (auto* clip : right)
                expectWithinAbsoluteError (clip->getPosition().getStart().inSeconds(), 1.5, 1e-9);
            expectWithinAbsoluteError (right[0]->getPosition().getOffset().inSeconds(), 0.5, 1e-6);
        }

        beginTest ("A time range copies exactly its part, clears it, and splits at both ends");
        {
            wwd::Song song (t.engine, t.folder.getChildFile ("Range").getChildFile ("Range.wwdsong"));
            auto* edit = &song.getEdit();
            const auto tracks = threeTracks (*edit);
            te::insertWaveClip (*tracks[0], "a", tone, at (1.0, 1.0), te::DeleteExistingClips::no);
            const juce::Array<te::Track*> both { tracks[0], tracks[1] };
            const te::TimeRange range (te::TimePosition::fromSeconds (1.25), te::TimePosition::fromSeconds (1.75));
            wwd::SongPiece clipboard;
            clipboard.copy (both, range);
            expectWithinAbsoluteError (clipboard.getLength().inSeconds(), 0.5, 1e-9);
            const auto pasted = clipboard.paste (*edit, *tracks[1], te::TimePosition::fromSeconds (5.0));
            expectEquals (pasted.size(), 1);
            expectWithinAbsoluteError (pasted[0]->getPosition().getStart().inSeconds(), 5.0, 1e-6);
            expectWithinAbsoluteError (pasted[0]->getPosition().getLength().inSeconds(), 0.5, 1e-6);
            expectWithinAbsoluteError (pasted[0]->getPosition().getOffset().inSeconds(), 0.25, 1e-6);

            wwd::splitAtRange (both, range);
            expectEquals (tracks[0]->getClips().size(), 3);
            wwd::clearRange (both, range);
            expectEquals (tracks[0]->getClips().size(), 2);
            for (auto* clip : tracks[0]->getClips())
                expect (! clip->getEditTimeRange().overlaps (range));
        }

        beginTest ("Duplicate copies the clips after the last one ends, keeping their layout");
        {
            auto edit = te::createEmptyEdit (t.engine, {});
            const auto tracks = threeTracks (*edit);
            auto a = te::insertWaveClip (*tracks[0], "a", tone, at (0.0, 1.0), te::DeleteExistingClips::no);
            auto b = te::insertWaveClip (*tracks[1], "b", tone, at (2.0, 1.0), te::DeleteExistingClips::no);
            const auto copies = wwd::duplicateClips ({ a.get(), b.get() });
            expectEquals (copies.size(), 2);
            expectWithinAbsoluteError (copies[0]->getPosition().getStart().inSeconds(), 3.0, 1e-9);
            expectWithinAbsoluteError (copies[1]->getPosition().getStart().inSeconds(), 5.0, 1e-9);
            expect (copies[0]->getTrack() == tracks[0] && copies[1]->getTrack() == tracks[1]);
        }

        beginTest ("Paste lands the copied layout at the playhead on the chosen track, and into another song's assets");
        {
            const auto fromFile = t.folder.getChildFile ("From").getChildFile ("From.wwdsong");
            const auto toFile = t.folder.getChildFile ("To").getChildFile ("To.wwdsong");
            wwd::SongPiece clipboard;
            {
                wwd::Song from (t.engine, fromFile);
                auto& edit = from.getEdit();
                const auto tracks = threeTracks (edit);
                const auto files = juce::Array<juce::File> { tone };
                wwd::dropAudioClips (edit, tracks[0], te::TimePosition::fromSeconds (1.0), files);
                wwd::dropAudioClips (edit, tracks[1], te::TimePosition::fromSeconds (1.5), files);
                clipboard.copy ({ tracks[0]->getClips()[0], tracks[1]->getClips()[0] });

                const auto pasted = clipboard.paste (edit, *tracks[1], te::TimePosition::fromSeconds (8.0));
                expectEquals (pasted.size(), 2);
                expect (pasted[0]->getTrack() == tracks[1] && pasted[1]->getTrack() == tracks[2]);
                expectWithinAbsoluteError (pasted[1]->getPosition().getStart().inSeconds(), 8.5, 1e-9);
                expect (pasted[0]->itemID != tracks[0]->getClips()[0]->itemID);
                expect (from.save());   // a never-saved song takes its folder, assets and all, when it closes
            }

            wwd::Song to (t.engine, toFile);
            auto* track = te::getAudioTracks (to.getEdit())[0];
            const auto pasted = clipboard.paste (to.getEdit(), *track, te::TimePosition::fromSeconds (0.0));
            expect (! pasted.isEmpty());
            if (auto* wave = dynamic_cast<te::WaveAudioClip*> (pasted[0]))
                expect (wave->getSourceFileReference().getFile().isAChildOf (toFile.getSiblingFile ("assets")));
            else
                expect (false, "a wave clip");
        }

        beginTest ("A fade in is an equal-power curve of the set length; zero removes it");
        {
            auto edit = te::createEmptyEdit (t.engine, {});
            auto* track = wwd::addAudioTrack (*edit);
            auto a = te::insertWaveClip (*track, "a", tone, at (0.0, 1.0), te::DeleteExistingClips::no);
            wwd::setFadeIn (*a, te::TimeDuration::fromSeconds (0.1));
            expectWithinAbsoluteError (a->getFadeIn().inSeconds(), 0.1, 1e-9);
            expect (a->getFadeInType() == te::AudioFadeCurve::convex);
            wwd::setFadeIn (*a, {});
            expectWithinAbsoluteError (a->getFadeIn().inSeconds(), 0.0, 1e-9);
        }

        beginTest ("A rendered 100 ms fade in rises from silence and reaches full level by 100 ms");
        {
            auto edit = te::createEmptyEdit (t.engine, {});
            auto* track = wwd::addAudioTrack (*edit);
            auto a = te::insertWaveClip (*track, "a", tone, at (0.0, 1.0), te::DeleteExistingClips::no);
            wwd::setFadeIn (*a, te::TimeDuration::fromSeconds (0.1));
            const auto out = wwd::test::renderSecond (*edit);
            const auto full = out.getRMSLevel (0, 7200, 4800);    // 150-250 ms
            expect (full > 0.1f, "the tone plays");
            expect (out.getRMSLevel (0, 0, 480) < full * 0.1f, "silent at the start");
            expect (out.getRMSLevel (0, 2400, 240) < full * 0.9f, "still rising at 50 ms");
            expectWithinAbsoluteError (out.getRMSLevel (0, 4800, 2400), full, full * 0.05f);   // full from 100 ms
        }

        beginTest ("A crossfade at a join overlaps both clips and survives moving the right one away and back");
        {
            auto edit = te::createEmptyEdit (t.engine, {});
            auto* track = wwd::addAudioTrack (*edit);
            auto left = te::insertWaveClip (*track, "left", tone, at (0.0, 0.5), te::DeleteExistingClips::no);
            auto right = te::insertWaveClip (*track, "right", tone, at (0.5, 0.4), te::DeleteExistingClips::no);
            right->setOffset (te::TimeDuration::fromSeconds (0.2));   // audio to grow back into
            expect (wwd::clipBefore (*right) == left.get());

            wwd::crossfade (*left, *right, wwd::joinOf (*left, *right), te::TimeDuration::fromSeconds (0.02));
            expectWithinAbsoluteError (left->getPosition().getEnd().inSeconds(), 0.51, 1e-9);
            expectWithinAbsoluteError (right->getPosition().getStart().inSeconds(), 0.49, 1e-9);
            expect (left->getAutoCrossfade() && right->getAutoCrossfade());
            expect (wwd::clipBefore (*right) == left.get());

            const auto from = wwd::clipsFrom ({ right.get() });
            wwd::moveClips (from, te::TimeDuration::fromSeconds (0.5), 0);
            wwd::moveClips (from, {}, 0);
            wwd::overwriteUnder (*right);
            expectEquals (track->getClips().size(), 2);
            expectWithinAbsoluteError (left->getPosition().getEnd().inSeconds(), 0.51, 1e-9);

            expect (left->getFadeOutType() == te::AudioFadeCurve::convex && right->getFadeInType() == te::AudioFadeCurve::convex);
            wwd::crossfade (*left, *right, wwd::joinOf (*left, *right), te::TimeDuration::fromSeconds (10.0));
            expect (left->getPosition().getEnd() < right->getPosition().getEnd(), "never past each other");

            wwd::crossfade (*left, *right, te::TimePosition::fromSeconds (0.5), {});
            expect (! left->getAutoCrossfade());
            expectWithinAbsoluteError (left->getPosition().getEnd().inSeconds(), 0.5, 1e-9);
            expectWithinAbsoluteError (right->getPosition().getStart().inSeconds(), 0.5, 1e-9);
        }

        beginTest ("Slip: a clip's edges stay and what it plays moves, as far as there's any; a loop goes round; several go together");
        {
            wwd::Song song (t.engine, t.folder.getChildFile ("Slip").getChildFile ("Slip.wwdsong"));
            auto& edit = song.getEdit();
            auto* track = wwd::addAudioTrack (edit);
            const auto s = [] (double v) { return te::TimeDuration::fromSeconds (v); };
            const auto offset = [] (te::Clip& c) { return c.getPosition().getOffset().inSeconds(); };
            auto sound = te::insertWaveClip (*track, "sound", tone, { at (1.0, 0.4).time, s (0.2) }, te::DeleteExistingClips::no);   // of a second
            const auto edges = sound->getEditTimeRange();
            edit.getUndoManager().beginNewTransaction();
            expectWithinAbsoluteError (wwd::slipClips ({ sound.get() }, s (0.1)).inSeconds(), 0.1, 1e-9);
            expectWithinAbsoluteError (offset (*sound), 0.1, 1e-9, "later: from nearer the file's start");
            expectWithinAbsoluteError (wwd::slipClips ({ sound.get() }, s (5.0)).inSeconds(), 0.1, 1e-9);
            expectWithinAbsoluteError (offset (*sound), 0.0, 1e-9, "the file starts there");
            wwd::slipClips ({ sound.get() }, s (-5.0));
            expectWithinAbsoluteError (offset (*sound), 0.6, 1e-6, "and ends there");
            expect (sound->getEditTimeRange() == edges);
            wwd::undo (edit);
            expectWithinAbsoluteError (offset (*sound), 0.2, 1e-9, "one step");

            auto second = te::insertWaveClip (*track, "second", tone, { at (2.0, 0.4).time, s (0.05) }, te::DeleteExistingClips::no);
            expectWithinAbsoluteError (wwd::slipClips ({ sound.get(), second.get() }, s (0.15)).inSeconds(), 0.05, 1e-9);
            expectWithinAbsoluteError (offset (*sound), 0.15, 1e-9, "both stop where the first of them does");

            wwd::setLooping (*second, true);
            wwd::slipClips ({ second.get() }, s (0.1));
            expectWithinAbsoluteError (offset (*second), 0.3, 1e-6, "round the loop");

            auto* midi = wwd::addMidiTrack (edit, nullptr);
            auto* clip = wwd::addClip (*midi, at (4.0, 2.0).time);   // four beats at 120
            clip->getSequence().addNote (60, te::BeatPosition::fromBeats (1.0), te::BeatDuration::fromBeats (1.0), 100, 0, nullptr);
            const auto plays = [&] { const auto all = wwd::playedNotes (*clip); return all.empty() ? -1.0 : all[0].start - clip->getStartBeat().inBeats(); };
            edit.getUndoManager().beginNewTransaction();
            wwd::slipClips ({ clip }, s (0.5));
            expectWithinAbsoluteError (plays(), 2.0, 1e-6, "notes go later than the clip's first beat allows");
            wwd::slipClips ({ clip }, s (-0.75));
            expectWithinAbsoluteError (plays(), 0.5, 1e-6);
            expectWithinAbsoluteError (wwd::slipClips ({ clip }, s (-9.0)).inSeconds(), -0.75, 1e-6, "till they'd be gone");
            expect (clip->getEditTimeRange() == at (4.0, 2.0).time);
            wwd::undo (edit);
            expectWithinAbsoluteError (plays(), 1.0, 1e-6);

            auto* empty = wwd::addClip (*midi, at (8.0, 2.0).time);
            wwd::addLayer (*clip, { .kind = "quantize", .values = { { "starts", 100.0 }, { "grid", 3.0 } } }, { wwd::ClipNotes (*clip).notes()[0].id });   // 1/4
            wwd::slipClips ({ clip, empty }, s (0.55));   // 1.1 beats
            expectWithinAbsoluteError (plays(), 2.0, 1e-6, "quantized where it is now; an empty clip holds nobody back");
        }

        beginTest ("Stretch: a MIDI clip's notes, pitch lines, controllers and loop spread with it, from either end; an adjustment works on what they become");
        {
            wwd::Song song (t.engine, t.folder.getChildFile ("Spread").getChildFile ("Spread.wwdsong"));
            auto& edit = song.getEdit();
            auto* clip = wwd::addClip (*wwd::addMidiTrack (edit, nullptr), at (4.0, 2.0).time);
            const auto beat = [] (double v) { return te::BeatPosition::fromBeats (v); };
            wwd::ClipNotes notes (*clip);
            wwd::Note low, high;
            low.start = 1.1; low.length = 0.5; low.pitch = 60;
            high.start = 3.0; high.length = 0.5; high.pitch = 64; high.line = { { 0.0, 0.0f }, { 0.5, 2.0f } };
            const auto lowId = notes.add (low), highId = notes.add (high);
            clip->getSequence().addControllerEvent (beat (2.0), 1, 64 << 7, &edit.getUndoManager());
            wwd::addLayer (*clip, { .kind = "quantize", .values = { { "starts", 100.0 }, { "grid", 3.0 } } }, { lowId });
            const auto of = [&] (wwd::NoteId id) { for (const auto& n : notes.notes()) if (n.id == id) return n; return wwd::Note(); };
            expect (std::abs (of (lowId).start - 1.1) > 0.01, "adjusted: " + juce::String (of (lowId).start));

            edit.getUndoManager().beginNewTransaction();
            for (const auto to : { 6.5, 9.0, 8.0 })   // as a drag gets there
                wwd::stretchClip (*clip, true, seconds (to));
            expectWithinAbsoluteError (of (highId).start, 6.0, 1e-6);
            expectWithinAbsoluteError (of (highId).length, 1.0, 1e-6);
            expect (of (highId).line.size() == 2 && std::abs (of (highId).line[1].time - 1.0) < 1e-6);
            expectWithinAbsoluteError (clip->getSequence().getControllerEvents()[0]->getBeatPosition().inBeats(), 4.0, 1e-6);
            for (const auto& stage : wwd::stagesOf (*clip, 0))
                if (stage.layered)
                    expectWithinAbsoluteError (stage.written.start, 2.2, 1e-6, "where it was written spreads too");
            wwd::undo (edit);
            expect (clip->getEditTimeRange() == at (4.0, 2.0).time && std::abs (of (highId).start - 3.0) < 1e-6, "one step");

            wwd::setLooping (*clip, true);
            wwd::stretchClip (*clip, false, seconds (5.0));
            expectWithinAbsoluteError (wwd::loopBeats (*clip).getLength(), 2.0, 1e-6);
            expect (clip->getEditTimeRange() == at (5.0, 1.0).time);
        }

        beginTest ("A copied automated chorus sounds as the first did, and the lane outside it stays");
        {
            wwd::Song song (t.engine, t.folder.getChildFile ("Chorus").getChildFile ("Chorus.wwdsong"));
            auto& edit = song.getEdit();
            auto* track = wwd::addAudioTrack (edit);
            te::insertWaveClip (*track, "vox", tone, at (2.0, 1.0), te::DeleteExistingClips::no);
            auto& gain = *track->getVolumePlugin()->volParam;
            auto& curve = gain.getCurve();
            const auto low = te::decibelsToVolumeFaderPosition (-30.0f), high = te::decibelsToVolumeFaderPosition (0.0f);
            curve.addPoint (seconds (1.0), high, 0.0f);
            curve.addPoint (seconds (2.2), low, 0.0f);
            curve.addPoint (seconds (2.8), high, 0.3f);
            curve.addPoint (seconds (6.0), low, 0.0f);
            const auto sameAs = [&] (double from, double to)
            {
                for (double x = 0.0; x < 0.99; x += 0.05)
                    if (std::abs (curve.getValueAt (seconds (from + x)) - curve.getValueAt (seconds (to + x))) > 0.01f)
                        return false;
                return true;
            };
            const auto after = curve.getValueAt (seconds (9.5));

            edit.getUndoManager().beginNewTransaction();
            wwd::SongPiece piece;
            piece.copy ({ track }, te::TimeRange (seconds (2.0), seconds (3.0)));
            const auto pasted = piece.paste (edit, *track, seconds (8.0));
            expectEquals (pasted.size(), 1);
            expect (sameAs (2.0, 8.0));
            expectWithinAbsoluteError (curve.getValueAt (seconds (9.5)), after, 0.001f);
            expectWithinAbsoluteError (curve.getValueAt (seconds (7.9)), low, 0.001f);
            gain.updateStream();   // Tracktion's 10 ms timer does it in the app
            const auto sound = wwd::test::renderSeconds (edit, 9);
            const auto levels = [&sound] (int from)
            {
                std::vector<float> found;
                for (int i = 0; i < 10; ++i)
                    found.push_back (sound.getRMSLevel (0, from * 48000 + i * 4800, 4800));
                return found;
            };
            const auto first = levels (2), second = levels (8);
            expect (first.size() > 5 && first.size() == second.size());
            for (size_t i = 0; i < std::min (first.size(), second.size()); ++i)
                expectWithinAbsoluteError (second[i], first[i], 0.01f);
            expect (first.size() > 5 && *std::max_element (first.begin(), first.end()) > 3.0f * *std::min_element (first.begin(), first.end()), "the lane is heard");

            wwd::undo (edit);
            expect (curve.getNumPoints() == 4 && track->getClips().size() == 1, "one undo step");

            edit.getUndoManager().beginNewTransaction();
            auto* clip = track->getClips()[0];
            expect (wwd::duplicateClips ({ clip }).size() == 1 && curve.getNumPoints() == 4, "clips alone leave it");
            wwd::undo (edit);
            clip = track->getClips()[0];
            const auto was = curve.getValueAt (seconds (2.2));
            const auto from = wwd::clipsFrom ({ clip });
            wwd::moveClips (from, te::TimeDuration::fromSeconds (6.0), 0);
            wwd::bringAutomation (from);
            expectWithinAbsoluteError (curve.getValueAt (seconds (8.2)), was, 0.001f, "a moved clip takes its lane");
            expect (curve.getValueAt (seconds (2.2)) > was + 0.1f, "which leaves where it was");
        }

        beginTest ("A lane pasted on another track goes to the same control, whose setting stays outside it");
        {
            auto edit = te::createEmptyEdit (t.engine, {});
            const auto tracks = threeTracks (*edit);
            tracks[0]->getVolumePlugin()->panParam->getCurve().addPoint (seconds (0.5), -1.0f, 0.0f);
            wwd::setValue (*tracks[1]->getVolumePlugin()->panParam, 0.5f);
            wwd::SongPiece piece;
            piece.copy ({ tracks[0] }, te::TimeRange (seconds (0.0), seconds (1.0)));
            piece.paste (*edit, *tracks[1], seconds (4.0));
            auto& pan = tracks[1]->getVolumePlugin()->panParam->getCurve();
            expectWithinAbsoluteError (pan.getValueAt (seconds (4.5)), -1.0f, 0.001f);
            expectWithinAbsoluteError (pan.getValueAt (seconds (3.0)), 0.5f, 0.001f);
            expectWithinAbsoluteError (pan.getValueAt (seconds (6.0)), 0.5f, 0.001f);

            auto* midi = wwd::addMidiTrack (*edit, nullptr);
            auto clip = te::insertWaveClip (*tracks[0], "a", tone, at (0.0, 1.0), te::DeleteExistingClips::no);
            piece.copy ({ clip.get() }, true);
            expect (piece.paste (*edit, *midi, seconds (4.0)).isEmpty());
            expectEquals (midi->getVolumePlugin()->panParam->getCurve().getNumPoints(), 0, "no clip, no lane");
        }

        beginTest ("Duplicate track brings clips, lanes, sends, output and colour; without clips, neither clips nor lanes");
        {
            wwd::Song song (t.engine, t.folder.getChildFile ("Twice").getChildFile ("Twice.wwdsong"));
            auto& edit = song.getEdit();
            auto* track = wwd::addAudioTrack (edit);
            track->setName ("Vox");
            auto* bus = wwd::addBus (edit);
            wwd::addSend (*track, *bus);
            wwd::routeTo (*track, bus);
            te::insertWaveClip (*track, "vox", tone, at (0.0, 1.0), te::DeleteExistingClips::no);
            track->getVolumePlugin()->volParam->getCurve().addPoint (seconds (0.5), 0.3f, 0.0f);
            edit.getUndoManager().beginNewTransaction();
            const auto made = wwd::duplicateTracks (edit, { track }, true);
            expect (made.size() == 1 && te::getAudioTracks (edit).indexOf (dynamic_cast<te::AudioTrack*> (made[0])) == te::getAudioTracks (edit).indexOf (track) + 1, "just below");
            auto* copy = dynamic_cast<te::AudioTrack*> (made[0]);
            expect (copy->getName() == "Vox copy" && copy->itemID != track->itemID && copy->getClips().size() == 1);
            expect (copy->getClips()[0]->itemID != track->getClips()[0]->itemID);
            expectEquals (copy->getVolumePlugin()->volParam->getCurve().getNumPoints(), 1);
            expect (wwd::outputOf (*copy) == bus && wwd::sendsOf (*copy).size() == 1 && wwd::busOf (*wwd::sendsOf (*copy)[0]) == bus);
            const auto empty = wwd::duplicateTracks (edit, { track }, false);
            auto* plain = dynamic_cast<te::AudioTrack*> (empty[0]);
            expect (plain->getClips().isEmpty() && plain->getVolumePlugin()->volParam->getCurve().getNumPoints() == 0 && wwd::sendsOf (*plain).size() == 1);

            edit.getUndoManager().beginNewTransaction();
            const auto before = te::getAudioTracks (edit).size();
            const auto both = wwd::duplicateTracks (edit, { track, bus }, true);   // the copy plays into the bus's copy
            expect (both.size() == 2);
            for (auto* one : both)
                if (auto* audio = dynamic_cast<te::AudioTrack*> (one); wwd::sendsOf (*audio).size() == 1)
                    expect (both.contains (wwd::busOf (*wwd::sendsOf (*audio)[0])) && both.contains (wwd::outputOf (*audio)));
            wwd::undo (edit);
            expectEquals (te::getAudioTracks (edit).size(), before, "one undo step for both");
        }

        beginTest ("Devices copied: settings, racks, macros and what moves them, but no points; after the one picked, in its rack");
        {
            wwd::Song song (t.engine, t.folder.getChildFile ("Copied").getChildFile ("Copied.wwdsong"));
            auto& edit = song.getEdit();
            auto& vox = *wwd::addAudioTrack (edit);
            auto& bass = *wwd::addAudioTrack (edit);
            const auto add = [] (te::Track& track, const char* type) { return wwd::insertDevice (track, wwd::createStock (track.edit, type)); };
            const auto names = [] (te::Track& track)
            {
                juce::StringArray words;
                for (auto* plugin : wwd::deviceChain (track))
                    words.add (juce::String (wwd::racksAround (*plugin).size()) + plugin->getName());
                return words.joinIntoString (" ");
            };
            auto* eq = add (vox, wwd::EqPlugin::xmlTypeName);
            auto* delay = add (vox, wwd::DelayPlugin::xmlTypeName);
            const auto rack = wwd::makeRack (vox, { eq, delay });
            wwd::renameRack (vox, rack, "Space");
            auto& moved = *delay->getAutomatableParameters()[0];
            auto& other = *delay->getAutomatableParameters()[1];
            const auto macro = wwd::addMacro (vox, rack);
            const auto lfo = wwd::addSource (vox, wwd::SourceKind::lfo);
            wwd::modulate (macro, moved, 0.25f);
            wwd::modulate (lfo, other, 0.5f);
            wwd::setValue (moved, moved.getValueRange().getEnd() * 0.5f);
            const auto wanted = moved.getCurrentBaseValue();
            moved.getCurve().addPoint (seconds (1.0), 0.0f, 0.0f);

            // A device alone, on its own track: the same sources go on moving it.
            edit.getUndoManager().beginNewTransaction();
            wwd::SongPiece piece;
            piece.copy (vox, { delay });
            const auto alone = piece.pasteDevices (vox, delay, rack.id());
            expectEquals (names (vox), juce::String ("1EQ 1Delay 1Delay"));
            expectEquals ((int) wwd::sourcesOf (vox).size(), 2);
            expectEquals ((int) wwd::targetsOf (lfo).size(), 2);
            expectEquals ((int) wwd::targetsOf (macro).size(), 2);
            expect (alone.size() == 1 && alone[0]->itemID != delay->itemID && alone[0]->getAutomatableParameters()[0]->getCurve().getNumPoints() == 0);
            expectWithinAbsoluteError (alone[0]->getAutomatableParameters()[0]->getCurrentBaseValue(), wanted, 1.0e-4f);
            wwd::undo (edit);
            expectEquals (names (vox), juce::String ("1EQ 1Delay"));
            expectEquals ((int) wwd::targetsOf (lfo).size(), 1);

            // The rack, on another track: everything that moves it is copied.
            piece.copy (vox, wwd::devicesIn (vox, rack), rack);
            auto* first = add (bass, wwd::CompressorPlugin::xmlTypeName);
            add (bass, wwd::ReverbPlugin::xmlTypeName);
            expectEquals (piece.pasteDevices (bass, first).size(), 2);
            expectEquals (names (bass), juce::String ("0Compressor 1EQ 1Delay 0Reverb"));
            expectEquals (wwd::racksOf (bass)[0].name(), juce::String ("Space"));
            expectEquals ((int) wwd::macrosOf (bass, wwd::racksOf (bass)[0]).size(), 1);
            const auto sources = wwd::sourcesOf (bass);
            expectEquals ((int) sources.size(), 2);
            for (const auto& source : sources)
                expect (wwd::targetsOf (source).size() == 1 && wwd::targetsOf (source)[0]->getTrack() == &bass);
            expect (wwd::targetsOf (lfo).size() == 1 && wwd::targetsOf (macro).size() == 1, "the first ones' stay");

            // A lone device that has a rack to itself comes without it.
            auto* only = add (bass, wwd::EqPlugin::xmlTypeName);
            wwd::makeRack (bass, { only });
            piece.copy (bass, { only });
            piece.pasteDevices (vox);
            expect (names (vox).endsWith ("0EQ"));

            // Into another song.
            wwd::Song second (t.engine, t.folder.getChildFile ("Copied 2").getChildFile ("Copied 2.wwdsong"));
            auto& there = *wwd::addAudioTrack (second.getEdit());
            piece.copy (vox, wwd::devicesIn (vox, rack), rack);
            piece.pasteDevices (there);
            expectEquals (names (there), juce::String ("1EQ 1Delay"));
            expectEquals ((int) wwd::sourcesOf (there).size(), 2);
        }

        beginTest ("Instruments and rows: an instrument replaces the track's own, a Sampler is a new row on a beat track with its sound; what doesn't fit doesn't go");
        {
            wwd::Song song (t.engine, t.folder.getChildFile ("Rows").getChildFile ("Rows.wwdsong"));
            auto& edit = song.getEdit();
            auto& beat = *wwd::addBeatTrack (edit);
            auto& keys = *wwd::addMidiTrack (edit, wwd::createStock (edit, wwd::SamplerPlugin::xmlTypeName));
            auto& audio = *wwd::addAudioTrack (edit);
            auto* row = wwd::rowsOf (beat)[0];
            expect (wwd::loadSample (*row, tone).isEmpty());
            const auto rows = wwd::rowsOf (beat).size();
            wwd::SongPiece piece;
            piece.copy (beat, { row });
            expect (! piece.devicesFit (audio) && piece.devicesFit (keys) && piece.devicesFit (beat));
            expect (piece.pasteDevices (audio).isEmpty());
            piece.pasteDevices (beat);
            expectEquals (wwd::rowsOf (beat).size(), rows + 1);
            expectEquals (wwd::rowsOf (beat).getLast()->getSamplePath(), row->getSamplePath());
            expect (wwd::rowsOf (beat).getLast()->getRowNote() != row->getRowNote());
            wwd::insertDevice (beat, wwd::createStock (edit, wwd::EqPlugin::xmlTypeName));
            const auto all = wwd::deviceChain (beat);
            const auto kit = wwd::makeRack (beat, all);
            wwd::SongPiece kitPiece;
            kitPiece.copy (beat, wwd::devicesIn (beat, kit), kit);
            expect (kitPiece.devicesFit (beat) && ! kitPiece.devicesFit (keys), "one instrument to a MIDI track");
            const auto kitMade = kitPiece.pasteDevices (beat);
            expect (kitMade.size() == all.size());
            const auto inner = wwd::rackOf (*kitMade.getLast());
            expect (inner && ! (inner == kit) && wwd::devicesIn (beat, inner) == kitMade, "the copied rack is whole");
            while (kitPiece.devicesFit (beat))
                kitPiece.pasteDevices (beat);
            expect (wwd::rowsOf (beat).size() <= wwd::maxRows);

            piece.pasteDevices (keys);
            const auto chain = wwd::deviceChain (keys);
            auto* sampler = dynamic_cast<wwd::SamplerPlugin*> (chain.getFirst());
            expect (chain.size() == 1 && sampler != nullptr && sampler->getRowNote() == -1 && sampler->getSamplePath() == row->getSamplePath());

            wwd::insertDevice (keys, wwd::createStock (edit, wwd::ArpPlugin::xmlTypeName));
            piece.copy (keys, wwd::deviceChain (keys));
            expect (piece.devicesFit (keys) && ! piece.devicesFit (beat) == ! wwd::playsMidi (beat) && ! piece.devicesFit (audio));

            wwd::Song second (t.engine, t.folder.getChildFile ("Rows 2").getChildFile ("Rows 2.wwdsong"));
            auto& there = *wwd::addMidiTrack (second.getEdit(), nullptr);
            piece.pasteDevices (there);
            auto* brought = dynamic_cast<wwd::SamplerPlugin*> (wwd::deviceChain (there).getLast());
            expect (brought != nullptr && wwd::songFolder (second.getEdit()).getChildFile (brought->getSamplePath()).existsAsFile(), "its sound comes along");
        }

        beginTest ("Insert time moves everything after it later, tempo too; Delete time puts it all back");
        {
            auto edit = te::createEmptyEdit (t.engine, {});
            auto* track = wwd::addMidiTrack (*edit, nullptr);
            auto* clip = wwd::addClip (*track, at (0.0, 4.0).time);   // bars 1 and 2
            auto* later = wwd::addClip (*track, at (6.0, 2.0).time);
            juce::ignoreUnused (clip);
            wwd::addTempoChange (*edit, seconds (4.0)).setBpm (60.0);
            wwd::addMarker (*edit, seconds (8.0));
            wwd::addSection (*edit, seconds (0.0), 2);
            auto& curve = track->getVolumePlugin()->volParam->getCurve();
            curve.addPoint (seconds (4.0), 0.2f, 0.0f);
            const auto beat = [&] (te::TimePosition time) { return edit->tempoSequence.toBeats (time).inBeats(); };
            const auto laterBeat = beat (later->getPosition().getStart()), markerBeat = beat (wwd::markers (*edit)[0]->getPosition().getStart());
            const te::TimeRange bar (seconds (2.0), seconds (4.0));

            wwd::insertTime (*edit, bar);
            expectEquals (track->getClips().size(), 3, "cut where the time went in");
            expectWithinAbsoluteError (beat (later->getPosition().getStart()), laterBeat + 4.0, 1e-4);
            expectWithinAbsoluteError (beat (wwd::markers (*edit)[0]->getPosition().getStart()), markerBeat + 4.0, 1e-4);
            expectWithinAbsoluteError (edit->tempoSequence.getTempo (1)->startBeatNumber.get().inBeats(), 12.0, 1e-6);
            expectWithinAbsoluteError (beat (wwd::sections (*edit)[0]->getPosition().getEnd()), 12.0, 1e-4);

            wwd::deleteTime (*edit, bar);
            expectEquals (track->getClips().size(), 3);
            expectWithinAbsoluteError (beat (later->getPosition().getStart()), laterBeat, 1e-4);
            expectWithinAbsoluteError (beat (wwd::markers (*edit)[0]->getPosition().getStart()), markerBeat, 1e-4);
            expectWithinAbsoluteError (edit->tempoSequence.getTempo (1)->startBeatNumber.get().inBeats(), 8.0, 1e-6);
            expectWithinAbsoluteError (beat (wwd::sections (*edit)[0]->getPosition().getEnd()), 8.0, 1e-4);

            wwd::deleteTime (*edit, te::TimeRange (seconds (2.0), seconds (6.0)));   // the tempo change inside it holds from there on
            expectWithinAbsoluteError (edit->tempoSequence.getTempo (1)->startBeatNumber.get().inBeats(), 4.0, 1e-6);
            expectWithinAbsoluteError (edit->tempoSequence.getBpmAt (seconds (3.0)), 60.0, 1e-6);
            expectWithinAbsoluteError (beat (wwd::sections (*edit)[0]->getPosition().getEnd()), 4.0, 1e-4);

            wwd::deleteTime (*edit, te::TimeRange (seconds (0.0), seconds (2.0)));   // up to the change: the song starts with it
            expectEquals (edit->tempoSequence.getNumTempos(), 1);
            expectWithinAbsoluteError (edit->tempoSequence.getBpmAt (seconds (0.0)), 60.0, 1e-6);
        }
    }
};

const EditingTest editingTest;
} // namespace
