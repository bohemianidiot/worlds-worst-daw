#include "engine/Bounce.h"
#include "engine/Clips.h"
#include "engine/Controllers.h"
#include "engine/Editing.h"
#include "engine/Groove.h"
#include "engine/Join.h"
#include "engine/Mixer.h"
#include "engine/Notes.h"
#include "engine/Session.h"
#include "engine/Slicing.h"
#include "engine/Song.h"
#include "engine/Takes.h"
#include "engine/Tracks.h"
#include "TestEngine.h"

namespace
{
namespace te = tracktion;

juce::AudioBuffer<float> samplesOf (const juce::File& file)
{
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatReader> reader (wav.createReaderFor (file.createInputStream().release(), true));
    if (reader == nullptr)
        return {};
    juce::AudioBuffer<float> buffer ((int) reader->numChannels, (int) reader->lengthInSamples);
    reader->read (&buffer, 0, (int) reader->lengthInSamples, 0, true, true);
    return buffer;
}

float peak (const juce::AudioBuffer<float>& b, double from, double to)
{
    const auto a = juce::jlimit (0, b.getNumSamples(), (int) (from * 48000.0)), z = juce::jlimit (a, b.getNumSamples(), (int) (to * 48000.0));
    return b.getMagnitude (a, z - a);
}

/** Clip mute and Join (tools.md step 3). */
class JoinTest final : public juce::UnitTest
{
public:
    JoinTest() : UnitTest ("Muted clips, and clips joined (tools.md)", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::test::TestEngine t;
        const auto tone = t.folder.getChildFile ("tone.wav");
        wwd::test::writeTone (tone);
        const auto seconds = [] (double s) { return te::TimePosition::fromSeconds (s); };
        const auto run = [&] (const std::vector<te::Renderer::Parameters>& renders, te::Edit& edit)
        {
            std::atomic<float> progress { 0.0f };
            std::atomic<bool> cancel { false };
            const te::Edit::ScopedRenderStatus status (edit, true);
            wwd::RenderBatch batch (renders);
            expectEquals (batch.run (progress, cancel), juce::String());
        };
        const auto mix = [&] (te::Edit& edit, const juce::String& name)
        {
            const auto renders = wwd::exportRenders (edit, t.folder.getChildFile ("out"), name, {}, false, 32, 48000.0);
            run (renders, edit);
            return samplesOf (renders.front().destFile);
        };
        const auto wave = [&] (te::AudioTrack& track, double from, double to)
        {
            return te::insertWaveClip (track, "a", tone, { { seconds (from), seconds (to) }, {} }, te::DeleteExistingClips::no);
        };

        beginTest ("A muted audio clip is silent in an export and a freeze, comes back, undoes and is saved");
        {
            const auto file = t.folder.getChildFile ("A").getChildFile ("A.wwdsong");
            {
                wwd::Song song (t.engine, file);
                auto& edit = song.getEdit();
                auto* track = wwd::addAudioTrack (edit);
                wave (*track, 0.0, 0.5);   // not kept hold of: the engine would give the old object back on unfreezing
                wave (*track, 0.5, 1.0);
                edit.getUndoManager().beginNewTransaction();
                wwd::toggleMuted ({ track->getClips()[0] });
                const auto quiet = mix (edit, "quiet");
                expect (peak (quiet, 0.05, 0.45) < 1.0e-4f && peak (quiet, 0.55, 0.95) > 0.1f, "only the muted one is silent");

                {
                    wwd::TrackRender render (edit, { track }, {}, 48000.0);
                    run (render.renders, edit);
                    const auto frozen = samplesOf (render.renders[0].destFile);
                    expect (peak (frozen, 0.05, 0.45) < 1.0e-4f && peak (frozen, 0.55, 0.95) > 0.1f);
                    wwd::freeze (*track, render.renders[0].destFile, render.renders[0].time.getStart());
                }
                wwd::toggleMuted ({ track->getClips()[0] });
                expect (! track->getClips()[0]->isMuted(), "a frozen track's clips are left alone");
                wwd::unfreeze (*track);
                expect (track->getClips()[0]->isMuted() && ! track->getClips()[1]->isMuted(), "unfrozen as it was");

                auto both = juce::Array<te::Clip*> { track->getClips()[0], track->getClips()[1] };
                wwd::toggleMuted (both);
                expect (both[0]->isMuted() && both[1]->isMuted(), "one of them sounded: all go silent");
                wwd::toggleMuted (both);
                expect (! both[0]->isMuted() && ! both[1]->isMuted());
                edit.getUndoManager().beginNewTransaction();
                wwd::toggleMuted ({ both[1] });
                wwd::undo (edit);
                expect (! track->getClips()[1]->isMuted());
                wwd::toggleMuted ({ track->getClips()[1] });
                expect (song.save());
            }
            wwd::Song again (t.engine, file);
            const auto clips = te::getAudioTracks (again.getEdit()).getLast()->getClips();
            expect (clips.size() == 2 && ! clips[0]->isMuted() && clips[1]->isMuted(), "saved");
        }

        beginTest ("A muted clip is silent as it plays: MIDI, looped or not");
        for (const auto looped : { false, true })
        {
            wwd::Song song (t.engine, t.folder.getChildFile (looped ? "B2" : "B").getChildFile ("B.wwdsong"));
            auto& edit = song.getEdit();
            auto* track = wwd::addMidiTrack (edit, edit.getPluginCache().createNewPlugin ("wwdSynth", {}));
            auto* clip = wwd::addClip (*track, { seconds (0.0), seconds (2.0) });
            wwd::setLooping (*clip, looped);
            wwd::ClipNotes (*clip).add ({ .start = 0.0, .length = 2.0 });
            const auto loud = mix (edit, "loud");
            wwd::toggleMuted ({ clip });
            const auto quiet = mix (edit, "midi");
            expect (peak (loud, 0.0, 2.0) > 0.01f, "it sounds at all");
            expect (peak (quiet, 0.0, 2.0) < 1.0e-4f, "and muted doesn't");
        }

        beginTest ("A take kept from a muted clip isn't muted: choosing it plays it");
        {
            wwd::Song song (t.engine, t.folder.getChildFile ("C").getChildFile ("C.wwdsong"));
            auto* track = wwd::addAudioTrack (song.getEdit());
            auto clip = wave (*track, 0.0, 1.0);
            clip->setMuted (true);
            const auto lane = wwd::takes::keep (*track, clip->state);
            const auto made = wwd::takes::useAll (*track, lane);
            expect (made.size() == 1 && ! made[0]->isMuted());
            made[0]->setMuted (true);
            const auto again = wwd::takes::use (*track, lane, { seconds (0.0), seconds (1.0) });
            expect (again.size() == 1 && ! again[0]->isMuted() && track->getClips().size() == 1, "chosen again: heard again");
        }

        beginTest ("The clip slicing silences comes back");
        {
            wwd::Song song (t.engine, t.folder.getChildFile ("D").getChildFile ("D.wwdsong"));
            auto* track = wwd::addAudioTrack (song.getEdit());
            auto clip = wave (*track, 0.0, 1.0);
            juce::String problem;
            expect (wwd::sliceToBeat (dynamic_cast<te::WaveAudioClip&> (*clip), { 0.5 }, problem) != nullptr, problem);
            expect (clip->isMuted());
            wwd::toggleMuted ({ clip.get() });
            expect (! clip->isMuted());
        }

        beginTest ("Joined audio sounds as the clips did: gain, fades and the gap; a muted track's too; one undo step");
        {
            wwd::Song song (t.engine, t.folder.getChildFile ("E").getChildFile ("E.wwdsong"));
            auto& edit = song.getEdit();
            auto* track = wwd::addAudioTrack (edit);
            wwd::faderOf (*track)->setVolumeDb (-6.0f);
            auto first = wave (*track, 0.0, 0.5), second = wave (*track, 0.75, 1.5);
            dynamic_cast<te::AudioClipBase&> (*first).setGainDB (-6.0f);
            wwd::setFadeIn (dynamic_cast<te::AudioClipBase&> (*second), te::TimeDuration::fromSeconds (0.2));
            const auto before = mix (edit, "before");
            expect (wwd::joinsOf ({ first.get() }).empty(), "one clip is nothing to join");
            auto joins = wwd::joinsOf ({ first.get(), second.get() });
            expectEquals ((int) joins.size(), 1);
            wwd::toggleMute (*track);
            edit.getUndoManager().beginNewTransaction();
            {
                wwd::JoinRender render (joins);
                run (render.renders, edit);
                expectEquals (render.place().size(), 1);
            }
            wwd::toggleMute (*track);
            wwd::updateAudibility (edit);
            expect (track->getClips().size() == 1 && std::abs (track->getClips()[0]->getEditTimeRange().getEnd().inSeconds() - 1.5) < 1.0e-6);
            const auto after = mix (edit, "after");
            auto most = 0.0f;
            constexpr int lag = 2;   // samples: what the engine's reader adds each time a file is played, so to any bounce
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i + lag < std::min (before.getNumSamples(), after.getNumSamples()); ++i)
                    most = std::max (most, std::abs (before.getSample (c, i) - after.getSample (c, i + lag)));
            expect (before.getNumSamples() > 48000 && most < 1.0e-3f, "differs by " + juce::String (most));
            expect (peak (after, 0.55, 0.7) < 1.0e-4f, "the gap");
            wwd::undo (edit);
            expectEquals (track->getClips().size(), 2);
        }

        beginTest ("A stretch of time joins what's inside it, exactly that long, leaving the rest");
        {
            wwd::Song song (t.engine, t.folder.getChildFile ("F").getChildFile ("F.wwdsong"));
            auto& edit = song.getEdit();
            auto* track = wwd::addAudioTrack (edit);
            wave (*track, 0.0, 1.0);
            auto joins = wwd::joinsOf ({ track }, { seconds (0.5), seconds (2.0) });
            expectEquals ((int) joins.size(), 1);
            wwd::JoinRender render (joins);
            run (render.renders, edit);
            render.place();
            const auto clips = track->getClips();
            expectEquals (clips.size(), 2);
            expectWithinAbsoluteError (clips[0]->getEditTimeRange().getEnd().inSeconds(), 0.5, 1.0e-6);
            expectWithinAbsoluteError (clips[1]->getEditTimeRange().getLength().inSeconds(), 1.5, 1.0e-6);
        }

        beginTest ("A clip crossfaded with the joined ones, but not chosen, stays whole; a missing file isn't joined");
        {
            wwd::Song song (t.engine, t.folder.getChildFile ("H").getChildFile ("H.wwdsong"));
            auto& edit = song.getEdit();
            auto* track = wwd::addAudioTrack (edit);
            auto first = wave (*track, 0.0, 0.5), second = wave (*track, 0.5, 1.0), beside = wave (*track, 0.9, 1.8);
            const auto joins = wwd::joinsOf ({ first.get(), second.get() });
            expect (joins.size() == 1 && joins[0].clips.size() == 2 && joins[0].hasItsFiles());
            wwd::JoinRender render (joins);
            run (render.renders, edit);
            render.place();
            expectEquals (track->getClips().size(), 2);
            expectWithinAbsoluteError (beside->getEditTimeRange().getStart().inSeconds(), 0.9, 1.0e-6);

            const auto gone = t.folder.getChildFile ("gone.wav");
            tone.copyFileTo (gone);
            te::insertWaveClip (*track, "gone", gone, { { seconds (3.0), seconds (4.0) }, {} }, te::DeleteExistingClips::no);
            gone.deleteFile();
            const auto broken = wwd::joinsOf ({ track }, { seconds (2.5), seconds (4.5) });
            expect (broken.size() == 1 && ! broken[0].hasItsFiles());
        }

        beginTest ("Joined MIDI plays the same notes: repeats, a groove, a muted clip's notes muted; its lanes hold between clips");
        {
            wwd::Song song (t.engine, t.folder.getChildFile ("G").getChildFile ("G.wwdsong"));
            auto& edit = song.getEdit();   // 120 BPM: a beat is half a second
            auto* track = wwd::addMidiTrack (edit, edit.getPluginCache().createNewPlugin ("wwdSynth", {}));
            auto *looped = wwd::addClip (*track, { seconds (0.0), seconds (2.0) }), *plain = wwd::addClip (*track, { seconds (3.0), seconds (5.0) }),
                 *silent = wwd::addClip (*track, { seconds (5.0), seconds (6.0) });
            wwd::ClipNotes (*looped).add ({ .start = 0.25, .length = 0.25, .pitch = 60 });
            wwd::setLooping (*looped, true);
            wwd::setLoopBeats (*looped, { 0.0, 1.0 });
            wwd::ClipNotes (*plain).add ({ .start = 0.25, .length = 0.5, .pitch = 64, .chance = 50 });
            wwd::setGroove (*plain, { .name = "Swing 16ths", .amount = 100.0f });
            wwd::ClipNotes (*silent).add ({ .start = 0.0, .length = 1.0, .pitch = 67 });
            wwd::ControllerLane (*plain, 1).add ({ 0.0, 0.5f, 0.0f, true });
            silent->setMuted (true);
            std::vector<std::pair<double, int>> before, after;
            for (auto* clip : { looped, plain })
                for (const auto& note : wwd::notesAsPlayed (*clip, { 0.0, 12.0 }))
                    before.emplace_back (note.start, note.pitch);
            expectEquals ((int) before.size(), 5, "four repeats and one");
            expect (before.back().first > 6.25 + 0.01, "swung: " + juce::String (before.back().first));

            const auto joins = wwd::joinsOf ({ looped, silent });
            expect (joins.size() == 1 && joins[0].clips.size() == 3, "what lies between comes too");
            auto* made = wwd::joinMidi (joins[0]);
            expect (made != nullptr && track->getClips().size() == 1 && ! wwd::loops (*made));
            auto muted = 0;
            for (const auto& note : wwd::ClipNotes (*made).notes())
                if (note.muted)
                    ++muted;
                else
                {
                    after.emplace_back (note.start, note.pitch);
                    expect (note.pitch != 64 || note.chance == 50, "chance stays a chance");
                }
            expectEquals (muted, 1);
            std::sort (before.begin(), before.end());
            std::sort (after.begin(), after.end());
            expect (before.size() == after.size() && std::equal (before.begin(), before.end(), after.begin(), [] (auto& a, auto& b) { return std::abs (a.first - b.first) < 1.0e-3 && a.second == b.second; }));
            const auto points = wwd::ControllerLane (*made, 1).points();
            expect (! points.empty() && std::abs (points.front().time - 6.0) < 1.0e-3 && std::abs (points.front().value - 0.5f) < 0.01f);
        }
    }
};

JoinTest joinTest;
} // namespace
