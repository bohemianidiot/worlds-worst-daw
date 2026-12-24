#include "engine/Automation.h"
#include "engine/Modulation.h"
#include "engine/Mixer.h"
#include "engine/Song.h"
#include "engine/UtilityPlugin.h"
#include "ui/Selection.h"
#include "ui/SongWatcher.h"
#include "TestEngine.h"

namespace
{
namespace te = tracktion;
using wwd::AutomationPoints;

te::TimePosition at (double seconds) { return te::TimePosition::fromSeconds (seconds); }

class AutomationTest final : public juce::UnitTest
{
public:
    AutomationTest() : UnitTest ("Automation: lanes, points, playback, saving", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::test::TestEngine t;

        beginTest ("Lanes: Volume first, a track's choices, and Show automation");
        {
            auto edit = te::createEmptyEdit (t.engine, {});
            edit->ensureNumberOfAudioTracks (1);
            auto& track = *te::getAudioTracks (*edit)[0];
            auto utility = edit->getPluginCache().createNewPlugin (wwd::UtilityPlugin::xmlTypeName, {});
            wwd::insertDevice (track, utility);
            auto& gain = *utility->getAutomatableParameterByID ("gain");

            const auto choices = wwd::automatableParameters (track);
            expect (choices[0] == wwd::faderOf (track)->volParam.get() && choices[1] == wwd::faderOf (track)->panParam.get());
            expect (choices.contains (&gain));
            expectEquals (wwd::laneName (*choices[0]), juce::String ("Volume"));
            expectEquals (wwd::laneName (*choices[1]), juce::String ("Pan"));

            expect (! wwd::lanesOpen (track));
            expect (wwd::shownLanes (track) == juce::Array<te::AutomatableParameter*> { choices[0] }, "with no points: Volume");
            wwd::showLane (gain);
            expect (wwd::lanesOpen (track));
            expect (wwd::shownLanes (track) == juce::Array<te::AutomatableParameter*> { choices[0], &gain });
            expect (wwd::findLane (*edit, wwd::laneIdOf (gain)) == &gain);
        }

        beginTest ("Playback follows the lane: at points, between them, bent, before and after, and not when off");
        {
            auto edit = te::createEmptyEdit (t.engine, {});
            edit->ensureNumberOfAudioTracks (1);
            auto& track = *te::getAudioTracks (*edit)[0];
            auto utility = edit->getPluginCache().createNewPlugin (wwd::UtilityPlugin::xmlTypeName, {});
            wwd::insertDevice (track, utility);
            auto& gain = *utility->getAutomatableParameterByID ("gain");
            const auto valueAt = [&] (double s) { gain.updateToFollowCurve (at (s)); return gain.getCurrentValue(); };

            wwd::addPoint (gain, at (1.0), -24.0f);
            wwd::addPoint (gain, at (2.0), 0.0f);
            expectWithinAbsoluteError (valueAt (1.0), -24.0f, 1e-3f);
            expectWithinAbsoluteError (valueAt (2.0), 0.0f, 1e-3f);
            expectWithinAbsoluteError (valueAt (1.5), -12.0f, 1e-3f, "halfway along a straight segment: halfway between");
            expectWithinAbsoluteError (valueAt (0.2), -24.0f, 1e-3f, "before the first point: its value");
            expectWithinAbsoluteError (valueAt (9.0), 0.0f, 1e-3f, "after the last: its value");

            // Bending up (a drag up) raises the middle, rising or falling.
            wwd::bendSegment (wwd::ParameterLane (gain), 0, 0.0f, 0.3f);
            expect (valueAt (1.5) > -12.0f + 0.5f, "a rising segment bent up is above its straight line");
            wwd::bendSegment (wwd::ParameterLane (gain), 0, 0.0f, -0.3f);
            expect (valueAt (1.5) < -12.0f - 0.5f, "bent down: below");
            wwd::setCurve (wwd::ParameterLane (gain), 0, 0.0f);
            wwd::addPoint (gain, at (3.0), -24.0f);
            wwd::bendSegment (wwd::ParameterLane (gain), 1, 0.0f, 0.3f);
            expect (valueAt (2.5) > -12.0f + 0.5f, "a falling segment bent up is above its straight line too");

            expect (wwd::isAutomated (gain));
            edit->getUndoManager().beginNewTransaction();
            wwd::setLaneOn (gain, false);
            expect (! wwd::isAutomated (gain) && ! wwd::isLaneOn (gain));
            gain.setParameter (-6.0f, juce::sendNotificationSync);
            gain.updateFromAutomationSources (at (1.0));
            expectWithinAbsoluteError (gain.getCurrentValue(), -6.0f, 1e-3f, "a lane that's off leaves the parameter alone");
            edit->getUndoManager().undo();
            expect (wwd::isLaneOn (gain), "lane on/off is an undo step");
        }

        beginTest ("Point edits: move stays in order, delete, copy and paste over a range, each one undo step");
        {
            auto edit = te::createEmptyEdit (t.engine, {});
            edit->ensureNumberOfAudioTracks (1);
            auto& track = *te::getAudioTracks (*edit)[0];
            auto& pan = *wwd::faderOf (track)->panParam;
            auto& undo = edit->getUndoManager();
            const auto times = [&]
            {
                juce::Array<double> out;
                for (const auto& p : wwd::pointsOf (pan))
                    out.add (p.time.inSeconds());
                return out;
            };

            undo.beginNewTransaction();
            for (auto [s, v] : { std::pair { 1.0, -1.0f }, { 2.0, 0.0f }, { 3.0, 1.0f }, { 4.0, 0.0f } })
                wwd::addPoint (pan, at (s), v);
            expect (times() == juce::Array<double> { 1.0, 2.0, 3.0, 4.0 });

            undo.beginNewTransaction();
            const auto from = wwd::ParameterLane (pan).points();
            wwd::movePoints (wwd::ParameterLane (pan), from, { 1 }, 5.0, 0.25f);   // far past its neighbour: stops at it
            expect (times() == juce::Array<double> { 1.0, 3.0, 3.0, 4.0 }, "a point stops at its unselected neighbour");
            expectWithinAbsoluteError (wwd::pointsOf (pan)[1].value, 0.5f, 1e-4f, "a quarter of the lane is half of pan's range");
            wwd::movePoints (wwd::ParameterLane (pan), from, { 1, 2 }, 0.5, 0.0f);   // the same drag, now both selected
            expect (times() == juce::Array<double> { 1.0, 2.5, 3.5, 4.0 }, "selected points move together");
            wwd::movePoints (wwd::ParameterLane (pan), from, { 0 }, -5.0, 0.0f);
            expect (times()[0] == 0.0, "not before the song's start");
            undo.undo();
            expect (times() == juce::Array<double> { 1.0, 2.0, 3.0, 4.0 } && wwd::pointsOf (pan)[1].value == 0.0f, "a drag undoes in one step");

            undo.beginNewTransaction();
            const auto copied = wwd::copyPoints (wwd::ParameterLane (pan), { 0, 1 });
            expectEquals (copied.length, 1.0);
            const auto pasted = wwd::pastePoints (wwd::ParameterLane (pan), copied, 2.5);
            expect (times() == juce::Array<double> { 1.0, 2.0, 2.5, 3.5, 4.0 }, "paste replaces the points over its span (3.0 went)");
            expect (pasted == juce::Array<int> { 2, 3 });
            expectWithinAbsoluteError (wwd::pointsOf (pan)[2].value, -1.0f, 1e-4f);
            undo.undo();
            expect (times() == juce::Array<double> { 1.0, 2.0, 3.0, 4.0 });

            undo.beginNewTransaction();
            wwd::ParameterLane (pan).remove ({ 3, 0 });
            expect (times() == juce::Array<double> { 2.0, 3.0 });
            undo.undo();
            expect (times() == juce::Array<double> { 1.0, 2.0, 3.0, 4.0 });
        }

        beginTest ("Points and clips are never selected together");
        {
            auto edit = te::createEmptyEdit (t.engine, {});
            edit->ensureNumberOfAudioTracks (1);
            auto& track = *te::getAudioTracks (*edit)[0];
            wwd::SongWatcher watcher (*edit);
            wwd::Selection selection (*edit, watcher);
            auto* clip = track.insertMIDIClip ({ at (0.0), at (1.0) }, nullptr).get();
            auto& volume = *wwd::faderOf (track)->volParam;
            wwd::addPoint (volume, at (1.0), 0.5f);

            selection.selectClips ({ clip });
            selection.selectPoints (&volume, { 0 });
            expect (selection.getClips().isEmpty() && selection.getLane() == &volume);
            selection.selectClips ({ clip });
            expect (selection.getLane() == nullptr && selection.getPoints().isEmpty());

            selection.selectPoints (&volume, { 0 });
            wwd::ParameterLane (volume).remove ({ 0 });
            watcher.flush();
            expect (selection.getPoints().isEmpty(), "a deleted point drops out");
        }

        beginTest ("A song with automation saves and reopens with its points, curves, lanes and modes");
        {
            const auto file = t.folder.getChildFile ("Automated").getChildFile ("Automated.wwdsong");
            {
                wwd::Song song (t.engine, file);
                auto& edit = song.getEdit();
                auto& track = *te::getAudioTracks (edit)[0];
                auto utility = edit.getPluginCache().createNewPlugin (wwd::UtilityPlugin::xmlTypeName, {});
                wwd::insertDevice (track, utility);
                auto& gain = *utility->getAutomatableParameterByID ("gain");
                wwd::addPoint (gain, at (0.5), -12.0f);
                wwd::addPoint (gain, at (1.5), 3.0f);
                wwd::setCurve (wwd::ParameterLane (gain), 0, 0.25f);
                auto& pan = *wwd::faderOf (track)->panParam;
                wwd::addPoint (pan, at (2.0), -0.5f);
                wwd::setLaneOn (pan, false);
                auto& main = *wwd::faderOf (*edit.getMasterTrack())->volParam;
                wwd::addPoint (main, at (4.0), 0.2f);
                wwd::showLane (gain);
                wwd::showLane (main);
                track.automationMode = te::AutomationMode::latch;
                expect (song.save());
            }

            wwd::Song song (t.engine, file);
            auto& edit = song.getEdit();
            auto& track = *te::getAudioTracks (edit)[0];
            auto* gain = wwd::deviceChain (track)[0]->getAutomatableParameterByID ("gain").get();
            const auto points = wwd::pointsOf (*gain);
            expect (points.size() == 2);
            expectWithinAbsoluteError (points[0].time.inSeconds(), 0.5, 1e-6);
            expectWithinAbsoluteError (points[0].value, -12.0f, 1e-4f);
            expectWithinAbsoluteError (points[0].curve, 0.25f, 1e-4f);
            expectWithinAbsoluteError (points[1].value, 3.0f, 1e-4f);
            auto& pan = *wwd::faderOf (track)->panParam;
            expect (pan.getCurve().getNumPoints() == 1 && ! wwd::isLaneOn (pan), "a lane that's off stays off");
            auto& main = *wwd::faderOf (*edit.getMasterTrack())->volParam;
            expect (main.getCurve().getNumPoints() == 1, "Main's automation");
            expect (wwd::lanesOpen (track) && wwd::shownLanes (track).contains (gain), "shown lanes");
            expect (wwd::lanesOpen (*edit.getMasterTrack()) && wwd::shownLanes (*edit.getMasterTrack()).contains (&main));
            expect (track.automationMode.get() == te::AutomationMode::latch, "the track's mode");
        }

        // Recording (9.2): the song plays through Tracktion's test player, a control moves on the message thread, as
        // in the app. Stop's punch-out is called by hand (in the app the transport's change message runs it).
        struct Pass
        {
            std::unique_ptr<te::Edit> edit;
            te::AudioTrack* track = nullptr;
            te::AutomatableParameter* gain = nullptr;
            std::unique_ptr<te::test_utilities::EnginePlayer> player;
            std::unique_ptr<wwd::AutomationPasses> passes;

            Pass (te::Engine& engine, te::AutomationMode mode, bool emptyLane = false, bool modulated = false) : edit (te::createEmptyEdit (engine, {}))
            {
                edit->ensureNumberOfAudioTracks (1);
                track = te::getAudioTracks (*edit)[0];
                auto utility = edit->getPluginCache().createNewPlugin (wwd::UtilityPlugin::xmlTypeName, {});
                wwd::insertDevice (*track, utility);
                gain = utility->getAutomatableParameterByID ("gain").get();
                if (! emptyLane)
                {
                    wwd::addPoint (*gain, te::TimePosition(), 0.0f);   // a flat lane at 0 dB to write over
                    wwd::addPoint (*gain, te::TimePosition::fromSeconds (4.0), 0.0f);
                }
                if (modulated)
                {
                    const auto macro = wwd::addSource (*track, wwd::SourceKind::macro);
                    wwd::setValue (*macro.macro, 1.0f);
                    wwd::modulate (macro, *gain, 0.1f);
                    utility->updateActiveParameters();   // in the app a timer does
                }
                wwd::setMode (*track, mode);
                passes = std::make_unique<wwd::AutomationPasses> (*edit);
                edit->getUndoManager().beginNewTransaction();
                te::HostedAudioDeviceInterface::Parameters params;
                params.sampleRate = 48000.0;
                params.blockSize = 256;
                player = te::test_utilities::createEnginePlayer (*edit, params);   // plays from 0
            }
            void advance (double seconds) { player->process ((int) (seconds * 48000.0)); }
            void set (float db) { gain->setParameter (db, juce::sendNotificationSync); }
            void stop()
            {
                edit->getTransport().stop (false, false);
                edit->getAutomationRecordManager().punchOut (false);
                passes->playStopped();   // the transport's change message, which tests don't dispatch
            }
            ~Pass() { passes.reset(); }
            float valueAt (double s) const { return gain->getCurve().getValueAt (te::TimePosition::fromSeconds (s)); }
        };

        beginTest ("Touch writes from grab to release, and the lane carries on after; one undo step");
        {
            Pass pass (t.engine, te::AutomationMode::touch);
            pass.advance (0.5);
            pass.edit->getUndoManager().beginNewTransaction();   // as ParameterGesture::begin does
            pass.gain->parameterChangeGestureBegin();
            pass.set (-20.0f);
            pass.advance (0.25);
            pass.set (-10.0f);
            pass.advance (0.25);
            pass.gain->parameterChangeGestureEnd();
            pass.advance (1.0);
            pass.stop();
            expectWithinAbsoluteError (pass.valueAt (0.25), 0.0f, 0.01f, "before the grab: unchanged");
            expectWithinAbsoluteError (pass.valueAt (0.52), -20.0f, 1.0f, "while held: what was played (ramping between moves)");
            expectWithinAbsoluteError (pass.valueAt (0.95), -10.0f, 0.5f, "held to the release");
            expectWithinAbsoluteError (pass.valueAt (1.3), 0.0f, 0.01f, "250 ms after the release: back on the lane as it was");
            expectWithinAbsoluteError (pass.valueAt (2.0), 0.0f, 0.01f);
            pass.edit->getUndoManager().undo();
            expect (pass.gain->getCurve().getNumPoints() == 2, "the touch undoes in one step");
        }

        beginTest ("Latch holds the last value until Stop");
        {
            Pass pass (t.engine, te::AutomationMode::latch);
            pass.advance (0.5);
            pass.gain->parameterChangeGestureBegin();
            pass.set (-20.0f);
            pass.advance (0.25);
            pass.gain->parameterChangeGestureEnd();
            pass.advance (1.0);
            pass.stop();
            expectWithinAbsoluteError (pass.valueAt (0.25), 0.0f, 0.01f);
            expectWithinAbsoluteError (pass.valueAt (1.5), -20.0f, 0.5f, "held after the release, to Stop");
        }

        beginTest ("Write writes the pass, then the track drops to Latch");
        {
            Pass pass (t.engine, te::AutomationMode::write);
            pass.advance (0.5);
            pass.gain->parameterChangeGestureBegin();
            pass.set (-20.0f);
            pass.advance (0.25);
            pass.gain->parameterChangeGestureEnd();
            pass.stop();
            expectWithinAbsoluteError (pass.valueAt (0.6), -20.0f, 0.5f);
            expect (wwd::modeOf (*pass.track) == te::AutomationMode::latch, "a second pass won't wipe the first");
        }

        beginTest ("Read writes nothing; a controller with no grab writes in Touch");
        {
            {
                Pass pass (t.engine, te::AutomationMode::read);
                pass.advance (0.5);
                pass.set (-20.0f);
                pass.advance (0.5);
                pass.stop();
                expect (pass.gain->getCurve().getNumPoints() == 2 && pass.valueAt (0.75) == 0.0f, "Read: the lane is untouched");
            }
            Pass pass (t.engine, te::AutomationMode::touch);
            pass.advance (0.5);
            pass.set (-20.0f);   // a MIDI-mapped knob: a value, no gesture
            pass.advance (0.25);
            pass.stop();
            expectWithinAbsoluteError (pass.valueAt (0.6), -20.0f, 0.5f, "the controller's move is written");
            expectWithinAbsoluteError (pass.valueAt (0.25), 0.0f, 0.01f);
        }

        beginTest ("On an empty lane, a Touch and a Latch go back to the value from before");
        {
            {
                Pass pass (t.engine, te::AutomationMode::touch, true);
                pass.advance (0.5);
                pass.edit->getUndoManager().beginNewTransaction();
                pass.gain->parameterChangeGestureBegin();
                pass.set (-20.0f);
                pass.advance (0.25);
                pass.gain->parameterChangeGestureEnd();
                pass.advance (1.0);
                pass.stop();
                expectWithinAbsoluteError (pass.valueAt (0.3), 0.0f, 0.01f, "Touch: before the grab");
                expectWithinAbsoluteError (pass.valueAt (0.7), -20.0f, 0.5f, "Touch: held");
                expectWithinAbsoluteError (pass.valueAt (1.5), 0.0f, 0.01f, "Touch: back after the release");
            }
            Pass pass (t.engine, te::AutomationMode::latch, true);
            pass.advance (0.5);
            pass.gain->parameterChangeGestureBegin();
            pass.set (-20.0f);
            pass.advance (0.25);
            pass.gain->parameterChangeGestureEnd();
            pass.advance (0.5);
            pass.stop();
            expectWithinAbsoluteError (pass.valueAt (1.1), -20.0f, 0.5f, "Latch: held to Stop");
            expectWithinAbsoluteError (pass.valueAt (2.0), 0.0f, 0.01f, "Latch: back after Stop, not held to the song's end");
        }

        beginTest ("With modulation or without, a pass writes what the hand set, and the lane carries on after Stop");
        for (const auto mode : { te::AutomationMode::touch, te::AutomationMode::latch })
            for (const auto empty : { true, false })
                for (const auto modulated : { true, false })
                {
                    Pass pass (t.engine, mode, empty, modulated);
                    pass.advance (0.5);
                    expect (! modulated || pass.gain->getCurrentValue() > 1.0f);
                    pass.gain->parameterChangeGestureBegin();
                    pass.set (-20.0f);
                    pass.advance (0.25);
                    pass.set (-10.0f);
                    pass.advance (0.25);
                    pass.gain->parameterChangeGestureEnd();
                    pass.advance (0.5);
                    pass.stop();
                    expectWithinAbsoluteError (pass.valueAt (0.3), 0.0f, 0.05f, "before");
                    expectWithinAbsoluteError (pass.valueAt (0.52), -20.0f, 1.0f, "held");
                    expectWithinAbsoluteError (pass.valueAt (0.95), -10.0f, 0.5f, "to the release");
                    expectWithinAbsoluteError (pass.valueAt (2.5), 0.0f, 0.05f, "after");
                }

        beginTest ("Reset to default and Clear lane: one undo step each, undo restores the curve");
        {
            Pass pass (t.engine, te::AutomationMode::read, true);
            pass.stop();
            auto& gain = *pass.gain;
            wwd::addPoint (gain, te::TimePosition::fromSeconds (1.0), -12.0f);
            wwd::addPoint (gain, te::TimePosition::fromSeconds (2.0), -6.0f);
            auto& undo = pass.edit->getUndoManager();
            undo.beginNewTransaction();
            wwd::resetPoints (wwd::ParameterLane (gain), { 0, 1 });
            const auto byDefault = gain.getDefaultValue().value_or (-99.0f);
            expectWithinAbsoluteError (gain.getCurve().getPointValue (0), byDefault, 0.01f, "reset: the parameter's default");
            expectWithinAbsoluteError (gain.getCurve().getPointValue (1), byDefault, 0.01f);
            undo.undo();
            expectWithinAbsoluteError (gain.getCurve().getPointValue (0), -12.0f, 0.01f, "undo restores both");
            expectWithinAbsoluteError (gain.getCurve().getPointValue (1), -6.0f, 0.01f);
            undo.beginNewTransaction();
            gain.getCurve().clear();
            expect (gain.getCurve().getNumPoints() == 0, "clear");
            undo.undo();
            expect (gain.getCurve().getNumPoints() == 2, "undo brings the points back");
        }

        beginTest ("Automate a control: the next control moved opens its lane, then learning ends");
        {
            auto edit = te::createEmptyEdit (t.engine, {});
            edit->ensureNumberOfAudioTracks (1);
            auto& track = *te::getAudioTracks (*edit)[0];
            auto utility = edit->getPluginCache().createNewPlugin (wwd::UtilityPlugin::xmlTypeName, {});
            wwd::insertDevice (track, utility);
            auto& gain = *utility->getAutomatableParameterByID ("gain");
            auto& pan = *wwd::faderOf (track)->panParam;
            wwd::ControlLearn learn (*edit);
            te::AutomatableParameter* learnt = nullptr;
            const auto automate = [&]
            {
                learn.start ("automate", wwd::laneControls (*edit), [&] (te::AutomatableParameter& p) { learnt = &p; wwd::showLane (p); });
            };
            expect (wwd::laneControls (*edit).contains (&gain) && wwd::laneControls (*edit).contains (&pan));

            automate();   // automation playing isn't a move
            wwd::addPoint (gain, te::TimePosition(), -20.0f);
            wwd::addPoint (gain, te::TimePosition::fromSeconds (2.0), 0.0f);
            gain.updateStream();
            gain.updateToFollowCurve (te::TimePosition::fromSeconds (1.0));
            expect (learn.getPurpose() == "automate", "playback learns nothing");
            learn.stop();
            expect (learn.getPurpose().isEmpty() && learnt == nullptr, "cancelled: nothing learnt");

            automate();   // a grab counts
            pan.parameterChangeGestureBegin();
            pan.parameterChangeGestureEnd();
            expect (learn.getPurpose().isEmpty() && learnt == &pan, "grabbing a control learns it");
            expect (wwd::shownLanes (track).contains (&pan));

            automate();   // and so does a value set on one of ours
            gain.setParameter (-6.0f, juce::sendNotificationSync);
            expect (learn.getPurpose().isEmpty() && learnt == &gain, "one control, then it stops");
            expect (wwd::lanesOpen (track) && wwd::shownLanes (track).contains (&gain), "its lane is open");

            automate();   // a control outside the list (another device: the card's + learns only its own) isn't heard
            learn.start ("pin", { &gain }, [&] (te::AutomatableParameter& p) { learnt = &p; });
            learnt = nullptr;
            pan.parameterChangeGestureBegin();
            pan.parameterChangeGestureEnd();
            expect (learn.getPurpose() == "pin" && learnt == nullptr, "starting one ends the last; pan isn't on the list");
            learn.stop();

            learn.start ("pin", { &gain }, [&] (te::AutomatableParameter& p)   // as a card's + does
            {
                p.getEdit().getUndoManager().beginNewTransaction();
                wwd::setPinned (p, true);
            });
            gain.parameterChangeGestureBegin();
            gain.parameterChangeGestureEnd();
            expect (wwd::isPinned (gain) && learn.getPurpose().isEmpty(), "+ pins the control grabbed, then stops");
            edit->getUndoManager().undo();
            expect (! wwd::isPinned (gain), "one undo unpins it");
        }

        beginTest ("In Read, a lane with one point is a static value the control edits");
        {
            Pass pass (t.engine, te::AutomationMode::read, true);
            pass.stop();
            wwd::addPoint (*pass.gain, te::TimePosition::fromSeconds (1.0), -6.0f);
            pass.set (-12.0f);
            expect (pass.gain->getCurve().getNumPoints() == 1, "still one point");
            expectWithinAbsoluteError (pass.gain->getCurve().getPointValue (0), -12.0f, 0.01f, "the point takes the new value");
        }

        beginTest ("A fade-out drawn on Main is heard in the render");
        {
            auto edit = te::createEmptyEdit (t.engine, {});
            edit->ensureNumberOfAudioTracks (1);
            auto& track = *te::getAudioTracks (*edit)[0];
            const auto tone = t.folder.getChildFile ("tone.wav");
            wwd::test::writeTone (tone);
            track.insertWaveClip ("tone", tone, { { at (0.0), at (1.0) } }, false);
            wwd::ensureMainChain (*edit);   // a Song does this when it opens
            auto& main = *wwd::faderOf (*edit->getMasterTrack())->volParam;
            wwd::addPoint (main, at (0.0), te::decibelsToVolumeFaderPosition (0.0f));
            wwd::addPoint (main, at (1.0), 0.0f);   // the fader's bottom: silence

            main.updateStream();   // what Tracktion's 10 ms timer does in the app (tests run no message loop)
            const auto out = wwd::test::renderSecond (*edit);
            const auto early = out.getMagnitude (0, 2400, 4800), late = out.getMagnitude (0, 43200, 4800);
            expect (early > 0.1f, "loud at the start: " + juce::String (early));
            expect (late < early * 0.1f, "faded by the end: " + juce::String (late));
        }
    }
};

static AutomationTest automationTest;
} // namespace
