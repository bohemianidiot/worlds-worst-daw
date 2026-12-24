#include "engine/Bounce.h"
#include "engine/ClipTime.h"
#include "engine/Devices.h"
#include "engine/Editing.h"
#include "engine/Mixer.h"
#include "engine/Modulation.h"
#include "engine/Song.h"
#include "engine/Timeline.h"
#include "engine/UtilityPlugin.h"
#include "TestEngine.h"

namespace
{
namespace te = tracktion;

float peakOf (const juce::File& file)
{
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatReader> reader (wav.createReaderFor (file.createInputStream().release(), true));
    if (reader == nullptr)
        return -1.0f;
    juce::AudioBuffer<float> buffer ((int) reader->numChannels, (int) reader->lengthInSamples);
    reader->read (&buffer, 0, (int) reader->lengthInSamples, 0, true, true);
    return buffer.getMagnitude (0, buffer.getNumSamples());
}

class BounceTest final : public juce::UnitTest
{
public:
    BounceTest() : UnitTest ("Bounce in place and freeze", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::test::TestEngine t;
        const auto tone = t.folder.getChildFile ("tone.wav");
        wwd::test::writeTone (tone);
        const auto seconds = [] (double s) { return te::TimePosition::fromSeconds (s); };

        // A tone through a device, into a bus, its fader down, the track muted: none of the last three may be heard in the file.
        const auto make = [&] (wwd::Song& song)
        {
            auto& edit = song.getEdit();
            auto* track = wwd::addAudioTrack (edit);
            track->setName ("Vox");
            te::insertWaveClip (*track, "a", tone, { { seconds (1.0), seconds (2.0) }, {} }, te::DeleteExistingClips::no);
            auto device = edit.getPluginCache().createNewPlugin (wwd::UtilityPlugin::xmlTypeName, {});
            wwd::setRole (*device, wwd::PluginRole::device);
            track->pluginList.insertPlugin (device, 0, nullptr);
            wwd::setOutput (*track, wwd::addBus (edit));
            wwd::faderOf (*track)->setVolumeDb (-40.0f);
            return track;
        };
        const auto run = [&] (wwd::TrackRender& bounce, te::Edit& edit)
        {
            std::atomic<float> progress { 0.0f };
            std::atomic<bool> cancel { false };
            const te::Edit::ScopedRenderStatus status (edit, true);
            wwd::RenderBatch batch (bounce.renders);
            expectEquals (batch.run (progress, cancel), juce::String());
        };

        beginTest ("The file is the clips through the devices, before the fader; the song is as it was after");
        {
            wwd::Song song (t.engine, t.folder.getChildFile ("A").getChildFile ("A.wwdsong"));
            auto& edit = song.getEdit();
            auto* track = make (song);
            auto* bus = wwd::outputOf (*track);
            wwd::toggleMute (*track);
            juce::File file;
            {
                wwd::TrackRender bounce (edit, { track }, {}, 48000.0);
                expectEquals ((int) bounce.renders.size(), 1);
                run (bounce, edit);
                file = bounce.renders[0].destFile;
                expectWithinAbsoluteError (bounce.renders[0].time.getStart().inSeconds(), 1.0, 1e-6);
            }
            expectGreaterThan (peakOf (file), 0.1f);
            expect (wwd::outputOf (*track) == bus && track->isMuted (false));
            for (auto* plugin : track->pluginList)
                expect (plugin->isEnabled());
        }

        beginTest ("Bounce goes on a new track under it with its level and output, and mutes the source; one undo");
        {
            wwd::Song song (t.engine, t.folder.getChildFile ("B").getChildFile ("B.wwdsong"));
            auto& edit = song.getEdit();
            auto* track = make (song);
            wwd::addSend (*track, *wwd::addBus (edit));
            const auto count = te::getAudioTracks (edit).size();
            edit.getUndoManager().beginNewTransaction();
            auto* made = wwd::placeBounce (*track, tone, seconds (1.0), {});
            const auto all = te::getAudioTracks (edit);
            expect (made != nullptr && all.indexOf (made) == all.indexOf (track) + 1);
            expect (wwd::outputOf (*made) == wwd::outputOf (*track));
            expectWithinAbsoluteError (wwd::faderOf (*made)->getVolumeDb(), -40.0f, 0.1f);
            expectEquals (wwd::sendsOf (*made).size(), 1);
            expect (wwd::isMuted (*track));
            wwd::undo (edit);
            expectEquals (te::getAudioTracks (edit).size(), count);
            expect (! wwd::isMuted (*track));
        }

        beginTest ("Bouncing a stretch empties it in the source, which isn't muted; tracks with nothing there are left out");
        {
            wwd::Song song (t.engine, t.folder.getChildFile ("D").getChildFile ("D.wwdsong"));
            auto& edit = song.getEdit();
            auto* track = make (song);
            const te::TimeRange part (seconds (1.25), seconds (1.5)), nothing (seconds (5.0), seconds (6.0));
            expect (wwd::TrackRender (edit, { track }, nothing, 48000.0).renders.empty());
            expectEquals ((int) wwd::TrackRender (edit, { track }, part, 48000.0).renders.size(), 1);
            wwd::placeBounce (*track, tone, part.getStart(), part);
            expect (! wwd::isMuted (*track));
            expectEquals (track->getClips().size(), 2);
        }

        beginTest ("A fader that moves is in the bounced file, and the new one starts at 0 dB; a soloed track's bounce is heard");
        {
            wwd::Song song (t.engine, t.folder.getChildFile ("E").getChildFile ("E.wwdsong"));
            auto& edit = song.getEdit();
            auto* track = make (song);
            const auto still = [&] { wwd::TrackRender bounce (edit, { track }, {}, 48000.0, true); run (bounce, edit); return peakOf (bounce.renders[0].destFile); };
            expectGreaterThan (still(), 0.1f, "a still fader isn't in it");
            wwd::modulate (wwd::addSource (*track, wwd::SourceKind::lfo), *wwd::faderOf (*track)->volParam, 0.01f);
            expect (juce::isPositiveAndBelow (still(), 0.1f), "a moving one is, at -40 dB");
            wwd::toggleSolo (*track);
            auto* made = wwd::placeBounce (*track, tone, seconds (1.0), {});
            expectWithinAbsoluteError (wwd::faderOf (*made)->getVolumeDb(), 0.0f, 0.1f);
            expect (wwd::heardBySolo (edit).contains (made));
        }

        beginTest ("Automation of the fader comes along on the new one, not in the file its pre-fader sends would play");
        {
            wwd::Song song (t.engine, t.folder.getChildFile ("F").getChildFile ("F.wwdsong"));
            auto& edit = song.getEdit();
            auto* track = make (song);
            auto& volume = *wwd::faderOf (*track)->volParam;
            volume.getCurve().addPoint (seconds (1.0), 0.2f, 0.0f);
            volume.getCurve().addPoint (seconds (2.0), 0.6f, 0.0f);
            {
                wwd::TrackRender bounce (edit, { track }, {}, 48000.0, true);
                run (bounce, edit);
                expectGreaterThan (peakOf (bounce.renders[0].destFile), 0.1f);
            }
            edit.getUndoManager().beginNewTransaction();
            auto* made = wwd::placeBounce (*track, tone, seconds (1.0), {});
            auto& curve = wwd::faderOf (*made)->volParam->getCurve();
            expectEquals (curve.getNumPoints(), 2);
            expectWithinAbsoluteError (curve.getValueAt (seconds (1.5)), volume.getCurve().getValueAt (seconds (1.5)), 0.001f);
            expect (curve.getOwnerParameter() == wwd::faderOf (*made)->volParam.get());
            wwd::undo (edit);
            expectEquals (volume.getCurve().getNumPoints(), 2);
        }

        beginTest ("Freeze puts the file in place of the clips with the devices off; unfreezing brings both back");
        {
            wwd::Song song (t.engine, t.folder.getChildFile ("C").getChildFile ("C.wwdsong"));
            auto& edit = song.getEdit();
            auto* track = make (song);
            const auto clip = track->getClips()[0]->itemID;
            edit.getUndoManager().beginNewTransaction();
            wwd::freeze (*track, tone, seconds (1.0));
            expect (wwd::isFrozen (*track));
            expectEquals (track->getClips().size(), 1);
            expect (track->getClips()[0]->itemID != clip);
            expect (! wwd::deviceChain (*track)[0]->isEnabled());
            expect (! wwd::takesSounds (*track) && ! wwd::takesClip (*track, track->getClips()[0]->state));

            wwd::undo (edit);
            expect (! wwd::isFrozen (*track) && track->getClips()[0]->itemID == clip && wwd::deviceChain (*track)[0]->isEnabled());
            wwd::redo (edit);
            expect (wwd::isFrozen (*track));

            edit.getUndoManager().beginNewTransaction();
            wwd::unfreeze (*track);
            expect (! wwd::isFrozen (*track));
            expectEquals (track->getClips().size(), 1);
            expect (track->getClips()[0]->itemID == clip);
            expect (wwd::deviceChain (*track)[0]->isEnabled());
        }

        beginTest ("A clip that follows the tempo, unfrozen after a tempo change, is as long as one never frozen");
        {
            wwd::Song song (t.engine, t.folder.getChildFile ("D").getChildFile ("D.wwdsong"));
            auto& edit = song.getEdit();
            auto* frozen = make (song);
            auto* left = make (song);
            for (auto* track : { frozen, left })
                wwd::setFollowsTempo (*dynamic_cast<te::AudioClipBase*> (track->getClips()[0]), true);
            edit.getUndoManager().beginNewTransaction();
            wwd::freeze (*frozen, tone, seconds (1.0));
            expect (wwd::isFrozen (*frozen));
            wwd::setTempoAt (edit, te::TimePosition(), 60.0);
            edit.getUndoManager().beginNewTransaction();
            wwd::unfreeze (*frozen);
            const auto a = frozen->getClips()[0]->getPosition(), b = left->getClips()[0]->getPosition();
            expectWithinAbsoluteError (a.getStart().inSeconds(), b.getStart().inSeconds(), 0.001);
            expectWithinAbsoluteError (a.getEnd().inSeconds(), b.getEnd().inSeconds(), 0.001);
            expectWithinAbsoluteError (b.getLength().inSeconds(), 2.0, 0.001);   // the two beats it was, now at 60
        }
    }
};

BounceTest bounceTest;
} // namespace
