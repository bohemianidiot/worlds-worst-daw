#include "engine/Beat.h"
#include "engine/Clips.h"
#include "engine/Editing.h"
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
            wwd::ClipClipboard board;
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
            wwd::ClipClipboard clipboard;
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
            wwd::ClipClipboard clipboard;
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
            wwd::ClipClipboard clipboard;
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
    }
};

const EditingTest editingTest;
} // namespace
