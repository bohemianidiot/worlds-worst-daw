#include "TestEngine.h"
#include "engine/SongPiece.h"
#include "engine/Presets.h"
#include "engine/Racks.h"
#include "engine/Session.h"
#include "engine/Song.h"
#include "engine/Takes.h"
#include "engine/Timeline.h"
#include "engine/Tracks.h"
#include "ui/DevicePanel.h"
#include "ui/Workspace.h"
#include "ui/ParameterRows.h"
#include "ui/SessionView.h"
#include "ui/theme/ThemeLookAndFeel.h"
#include "ui/theme/ThemeManager.h"

namespace
{
namespace te = tracktion;

/** What can be picked besides clips, notes and tracks (racks.md, modulation.md, takes.md): devices, racks and sources in
    the Devices panel, takes in the arrangement; and the named actions that act on them. */
class SelectedPartsTest final : public juce::UnitTest
{
public:
    SelectedPartsTest() : UnitTest ("Selected racks, sources and takes, and their actions", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::ThemeLookAndFeel lookAndFeel;
        lookAndFeel.apply (wwd::ThemeManager::graphite());
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        wwd::test::TestEngine t;
        devices (t);
        takes (t);
        cells (t);
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    }

private:
    struct NoScope final : wwd::ActionScope {};

    void devices (wwd::test::TestEngine& t)
    {
        wwd::Song song (t.engine, t.folder.getChildFile ("D").getChildFile ("D.wwdsong"));
        auto& edit = song.getEdit();
        auto& track = *wwd::addMidiTrack (edit, {});
        const auto add = [&] (const char* name) -> te::Plugin*
        {
            for (const auto& device : wwd::stockDevices())
                if (juce::String (device.name) == name)
                    return wwd::insertDevice (track, wwd::createStock (edit, device.type));
            return nullptr;
        };
        const auto order = [&]
        {
            juce::StringArray words;
            for (auto* plugin : wwd::deviceChain (track))
                words.add (juce::String (wwd::racksAround (*plugin).size()) + plugin->getName());
            return words.joinIntoString (" ");
        };
        add ("Synth");
        auto* filter = add ("Filter");
        auto* reverb = add ("Reverb");
        add ("Delay");
        wwd::makeRack (track, { filter, reverb });

        wwd::SongWatcher watcher { edit };
        wwd::Selection selection { edit, watcher };
        NoScope app;
        wwd::Actions actions { app };
        selection.selectTrack (&track);
        wwd::SongPiece clipboard;
        wwd::DevicePanel panel (selection, watcher, song.getControlLearn(), actions, clipboard);
        actions.focused = [&panel] { return &panel; };
        panel.setBounds (0, 0, 1600, 260);
        const auto rack = [&] { return wwd::racksOf (track)[0]; };

        beginTest ("Next and previous go through the devices and the racks as they stand; a folded rack is one step");
        {
            juce::StringArray seen;
            for (int i = 0; i < 6; ++i)
            {
                actions.run ("device.next");
                seen.add (panel.chosenRack() ? panel.chosenRack().name() : panel.chosen()->getName());
            }
            expectEquals (seen.joinIntoString (" "), juce::String ("Synth Rack 1 Filter Reverb Delay Delay"));
            actions.run ("device.previous");
            actions.run ("device.previous");
            actions.run ("device.previous");
            expect (panel.chosenRack() == rack());
            expect (actions.run ("rack.fold") && rack().isFolded() && actions.isTicked ("rack.fold"));
            actions.run ("device.next");
            expectEquals (panel.chosen()->getName(), juce::String ("Delay"));
            wwd::setFolded (rack(), false);
        }

        beginTest ("Moving along the chain: a device goes past a rack whole, stays in its own, and MIDI, instrument and effects keep their places");
        {
            actions.run ("device.moveEarlier");
            expectEquals (order(), juce::String ("0Synth 0Delay 1Filter 1Reverb"));
            expect (! actions.isEnabled ("device.moveEarlier"), "not before the instrument");
            panel.pickRack (rack());
            actions.run ("device.moveEarlier");
            expectEquals (order(), juce::String ("0Synth 1Filter 1Reverb 0Delay"));
            panel.highlight (reverb);
            expect (! actions.isEnabled ("device.moveLater"), "not out of its rack");
            actions.run ("device.moveEarlier");
            expectEquals (order(), juce::String ("0Synth 1Reverb 1Filter 0Delay"));
            wwd::undo (edit);
            expectEquals (order(), juce::String ("0Synth 1Filter 1Reverb 0Delay"));
        }

        beginTest ("Copy, cut, paste and duplicate from the keys: after what's picked, a rack whole, each one undo step");
        {
            panel.highlight (reverb);
            expect (! actions.isEnabled ("edit.paste"), "nothing copied yet");
            expect (actions.run ("edit.duplicate"));
            expectEquals (order(), juce::String ("0Synth 1Filter 1Reverb 1Reverb 0Delay"));
            expect (panel.chosen() != nullptr && panel.chosen() != reverb && panel.chosen()->getName() == "Reverb", "the copy is picked");
            wwd::undo (edit);
            expectEquals (order(), juce::String ("0Synth 1Filter 1Reverb 0Delay"));
            panel.pickRack (rack());
            expect (actions.run ("edit.copy") && actions.run ("edit.paste"));
            expectEquals (order(), juce::String ("0Synth 1Filter 1Reverb 1Filter 1Reverb 0Delay"));
            expect (wwd::racksOf (track).size() == 2 && panel.chosenRack() == wwd::racksOf (track)[1]);
            wwd::undo (edit);
            expectEquals (order(), juce::String ("0Synth 1Filter 1Reverb 0Delay"));
            panel.pickRack (rack());
            expect (actions.run ("edit.cut"));
            expectEquals (order(), juce::String ("0Synth 0Delay"));
            wwd::undo (edit);
            expectEquals (order(), juce::String ("0Synth 1Filter 1Reverb 0Delay"));
            panel.highlight (wwd::deviceChain (track).getFirst());
            expect (! actions.isEnabled ("edit.duplicate"), "one instrument to a track");
        }

        beginTest ("A rack is switched, wrapped, unpacked and deleted from the keys, each one undo step; rack commands need a rack");
        {
            panel.highlight (filter);
            expect (! actions.isEnabled ("rack.unpack") && ! actions.isEnabled ("rack.fold") && actions.isEnabled ("device.takeOut"));
            panel.pickRack (rack());
            expect (actions.isEnabled ("rack.savePreset") && ! actions.isEnabled ("device.takeOut") && ! actions.isEnabled ("device.nextPreset"));
            actions.run ("device.toggle");
            expect (! filter->isEnabled() && ! reverb->isEnabled() && ! actions.isTicked ("device.toggle"));
            wwd::undo (edit);
            expect (filter->isEnabled() && reverb->isEnabled());
            actions.run ("device.rack");
            expectEquals (order(), juce::String ("0Synth 2Filter 2Reverb 0Delay"));
            expect (panel.chosenRack() && panel.chosenRack().parent().isEmpty(), "the new one is picked");
            actions.run ("rack.unpack");
            expectEquals (order(), juce::String ("0Synth 1Filter 1Reverb 0Delay"));
            expect (! panel.chosenRack() && ! actions.isEnabled ("edit.delete"), "nothing is picked once it's gone");
            panel.pickRack (rack());
            actions.run ("edit.delete");
            expectEquals (order(), juce::String ("0Synth 0Delay"));
            wwd::undo (edit);
            expectEquals (order(), juce::String ("0Synth 1Filter 1Reverb 0Delay"));
        }

        beginTest ("Sources: next shows its card, Delete removes the one picked and not a device");
        {
            const auto lfo = wwd::addSource (track, wwd::SourceKind::lfo), steps = wwd::addSource (track, wwd::SourceKind::steps);
            panel.highlight (reverb);
            actions.run ("modulation.next");
            expect (panel.chosenSource() == lfo && wwd::shownSource (track) == lfo && panel.chosen() == nullptr);
            actions.run ("modulation.next");
            expect (panel.chosenSource() == steps);
            edit.getUndoManager().beginNewTransaction();
            actions.run ("edit.delete");
            expectEquals ((int) wwd::sourcesOf (track).size(), 1);
            expectEquals (wwd::deviceChain (track).size(), 4);
            wwd::undo (edit);
            expectEquals ((int) wwd::sourcesOf (track).size(), 2);
            selection.selectTrack (te::getAudioTracks (edit).getFirst());
            expect (! panel.chosenSource() && ! actions.isEnabled ("modulation.remove"), "another track's isn't picked");
            selection.selectTrack (&track);
        }

        beginTest ("A knob with the keys: Up is one undo step a press, a typed value is in its own units, words are ignored");
        {
            te::AutomatableParameter::Ptr param;
            for (auto* p : wwd::shownParameters (*filter))
                if (! wwd::hasTwoStates (*p) && wwd::choicesOf (*p).isEmpty() && param == nullptr)
                    param = p;
            expect (param != nullptr);
            param->setNormalisedParameter (0.5f, juce::sendNotification);
            wwd::Knob knob (*param);
            knob.setBounds (0, 0, 80, 90);
            expect (knob.keyPressed (juce::KeyPress (juce::KeyPress::upKey)));
            knob.keyStateChanged (false);
            expectWithinAbsoluteError (wwd::baseNormalised (*param), 0.51f, 0.001f);
            knob.keyPressed (juce::KeyPress (juce::KeyPress::downKey, juce::ModifierKeys::commandModifier, 0));
            knob.keyStateChanged (false);
            expectWithinAbsoluteError (wwd::baseNormalised (*param), 0.509f, 0.0005f);
            wwd::undo (edit);
            expectWithinAbsoluteError (wwd::baseNormalised (*param), 0.51f, 0.001f);
            const auto range = param->getValueRange();
            const auto middle = std::round ((range.getStart() + range.getEnd()) / 2.0f);
            const auto to = wwd::parseParameter (*param, " " + juce::String (middle) + " Hz");
            expect (to.has_value());
            expectWithinAbsoluteError (param->valueRange.convertFrom0to1 ((float) to.value_or (0.0)), middle, middle * 0.001f + 0.001f);
            expectEquals (wwd::parseParameter (*param, "1000000000").value_or (0.0), 1.0, "kept in its range");
            expect (! wwd::parseParameter (*param, "loud").has_value());
            auto shows = [&] (std::function<juce::String (float)> text, juce::NormalisableRange<float> range, float now, const juce::String& typed)
            {
                te::AutomatableParameter::Ptr p = new te::AutomatableParameter ("spelt", "Spelt", *filter, range);
                p->valueToStringFunction = std::move (text);
                p->setParameter (now, juce::sendNotificationSync);
                const auto to = range.convertFrom0to1 ((float) wwd::parseParameter (*p, typed).value_or (0.0));
                return to;
            };
            const auto share = [] (float v) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; };
            const auto time = [] (float v) { return v < 1.0f ? juce::String (juce::roundToInt (v * 1000.0f)) + " ms" : juce::String (v, 1) + " s"; };
            const auto offBelow = [] (float v) { return v < 30.0f ? juce::String ("Off") : v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz"; };
            const auto pan = [] (float v) { return juce::roundToInt (v) == 0 ? juce::String ("C") : juce::String (juce::roundToInt (std::abs (v))) + (v < 0.0f ? "L" : "R"); };
            expectWithinAbsoluteError (shows (share, { 0.0f, 1.0f }, 0.2f, "50"), 0.5f, 0.001f, "a share said in %");
            expectWithinAbsoluteError (shows (share, { 0.0f, 1.0f }, 0.2f, "100%"), 1.0f, 1.0e-6f);
            expectWithinAbsoluteError (shows (time, { 0.0f, 10.0f }, 0.2f, "350"), 0.35f, 0.001f, "in the unit showing");
            expectWithinAbsoluteError (shows (time, { 0.0f, 10.0f }, 0.2f, "2 s"), 2.0f, 0.01f);
            expectWithinAbsoluteError (shows (offBelow, { 20.0f, 20000.0f }, 1200.0f, "1.5"), 1500.0f, 5.0f);
            expectWithinAbsoluteError (shows (offBelow, { 20.0f, 20000.0f }, 1200.0f, "440 Hz"), 440.0f, 1.0f);
            expectWithinAbsoluteError (shows (pan, { -100.0f, 100.0f }, 10.0f, "30L"), -30.0f, 0.1f);
            expectWithinAbsoluteError (shows (pan, { -100.0f, 100.0f }, 10.0f, "C"), 0.0f, 0.1f);
            expect (knob.keyPressed (juce::KeyPress (juce::KeyPress::deleteKey)), "Delete isn't the device's while a knob has the keys");
        }
    }

    void takes (wwd::test::TestEngine& t)
    {
        wwd::Song song (t.engine, t.folder.getChildFile ("T").getChildFile ("T.wwdsong"));
        auto& edit = song.getEdit();
        auto& track = *te::getAudioTracks (edit).getFirst();
        const auto tone = t.folder.getChildFile ("tone.wav");
        wwd::test::writeTone (tone);
        auto clip = te::insertWaveClip (track, "Take", tone, { { te::TimePosition(), te::TimePosition::fromSeconds (1.0) } }, te::DeleteExistingClips::no);
        const auto first = wwd::takes::keep (track, clip->state), second = wwd::takes::keep (track, clip->state);
        wwd::takes::setShown (track, true);
        wwd::SongWatcher watcher { edit };
        wwd::Selection selection { edit, watcher };

        beginTest ("Sections are picked several at once, a tempo tag one at a time; each drops the other, and what goes away drops out");
        {
            auto* first = wwd::addSection (edit, edit.tempoSequence.toTime (te::BeatPosition::fromBeats (0.0)));
            auto* second = wwd::addSection (edit, edit.tempoSequence.toTime (te::BeatPosition::fromBeats (32.0)));
            selection.selectTimelineItem (first);
            selection.toggleSection (*second);
            expectEquals ((int) selection.getSections().size(), 2);
            selection.toggleSection (*second);
            expectEquals ((int) selection.getSections().size(), 1);
            selection.toggleSection (*second);
            first->removeFromParent();
            watcher.flush();
            expect (selection.getSections() == std::vector<te::ArrangerClip*> { second }, "the one left stays");
            const auto change = wwd::addTempoChange (edit, edit.tempoSequence.toTime (te::BeatPosition::fromBeats (16.0))).getStartBeat().inBeats();
            selection.selectTempoMark ({ true, change });
            expect (selection.getSections().empty() && selection.getTempoMark().has_value());
            wwd::removeTempoChange (wwd::tempoChangeAt (edit, edit.tempoSequence.toTime (te::BeatPosition::fromBeats (change))));
            watcher.flush();
            expect (! selection.getTempoMark().has_value(), "deleted, so no longer picked");
            selection.selectTempoMark ({ true, 0.0 });
            selection.selectTimelineItem (second);
            expect (! selection.getTempoMark().has_value());
            selection.selectTrack (&track);
            expect (selection.getSections().empty(), "picking a track drops the sections, so Delete is the track's");
            selection.selectTempoMark ({ true, 0.0 });
            selection.selectTrack (&track);
            expect (! selection.getTempoMark().has_value(), "and the tempo change");
        }

        beginTest ("A take is picked alone: it drops the clips and they drop it; hidden or gone it isn't picked");
        {
            selection.selectClips ({ clip.get() });
            selection.selectTake (track, wwd::takes::idOf (second));
            expect (selection.isSelected (second) && ! selection.isSelected (first) && selection.getClips().isEmpty() && selection.getTrack() == &track);
            selection.selectClips ({ clip.get() });
            expect (! selection.getTake().has_value());
            selection.selectTake (track, wwd::takes::idOf (second));
            selection.selectTrack (&track);
            expect (! selection.getTake().has_value(), "a click on its track's name");
            selection.selectTake (track, wwd::takes::idOf (second));
            wwd::takes::setShown (track, false);
            expect (! selection.getTake().has_value(), "never one that can't be seen");
            wwd::takes::setShown (track, true);
            expect (selection.getTake().has_value());
            wwd::takes::remove (track, second);
            expect (! selection.getTake().has_value());
        }
    }

    void cells (wwd::test::TestEngine& t)
    {
        wwd::Song song (t.engine, t.folder.getChildFile ("C").getChildFile ("C.wwdsong"));
        auto& edit = song.getEdit();
        auto& track = *wwd::addMidiTrack (edit, {});
        auto* cell = wwd::addCell (track, 0);
        wwd::SongWatcher watcher { edit };
        wwd::Selection selection { edit, watcher };
        wwd::SongPiece clipboard;
        NoScope app;
        wwd::Actions actions { app };
        wwd::SessionView view (edit, *t.storage, selection, watcher, actions, clipboard);
        actions.focused = [&view] { return &view; };
        view.setBounds (0, 0, 800, 600);
        selection.selectClips ({ cell });

        beginTest ("Launch at is an action for each wait, ticked on the one that holds; Go to Properties opens them");
        {
            expect (actions.isTicked ("session.launchAtGrid"));
            expect (actions.run ("session.launchAt2Bars") && actions.isTicked ("session.launchAt2Bars") && ! actions.isTicked ("session.launchAtGrid"));
            expect (cell->getLaunchQuantisation()->type == te::LaunchQType::twoBars);
            wwd::undo (edit);
            expect (actions.isTicked ("session.launchAtGrid"));
            expect (! view.propertiesShown() || actions.run ("view.properties"));
            expect (actions.run ("notes.focusProperties") && view.propertiesShown());
        }
    }
};

SelectedPartsTest selectedPartsTest;
class PinTest final : public juce::UnitTest
{
    struct NoScope final : wwd::ActionScope {};
public:
    PinTest() : UnitTest ("Workspaces: the Devices panel held on a track", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::test::TestEngine t;
        wwd::ThemeLookAndFeel lookAndFeel;
        lookAndFeel.apply (wwd::ThemeManager::graphite());
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const juce::ScopeGuard done { [] { juce::LookAndFeel::setDefaultLookAndFeel (nullptr); } };
        beginTest ("Held on Main it stays on Main, survives saving the layout and another song, and lets go for a mixer strip");
        wwd::Layout saved;
        for (const auto* name : { "One", "Two" })
        {
            wwd::Song song (t.engine, t.folder.getChildFile (name).getChildFile (juce::String (name) + ".wwdsong"));
            auto& edit = song.getEdit();
            auto& track = *tracktion::getAudioTracks (edit)[0];
            wwd::SongWatcher watcher (edit);
            wwd::Selection selection (edit, watcher);
            NoScope app;
            wwd::Actions actions (app);
            selection.selectTrack (&track);
            wwd::SongPiece clipboard;
            wwd::DevicePanel panel (selection, watcher, song.getControlLearn(), actions, clipboard);
            if (saved.inner.empty())
                for (const auto& p : wwd::shippedPresets())
                    if (p.name == "Mastering")
                        saved = wwd::layoutFile::fromVar (juce::JSON::parse (juce::JSON::toString (wwd::layoutFile::toVar (p.layout))));
            panel.setInnerLayout (saved.inner.at ("devices"));
            expect (*panel.heldOn());
            expect (panel.innerLayout() == juce::String ("{\"pin\": \"main\"}"), panel.innerLayout());
            panel.showingTrack (track);
            expect (! *panel.heldOn() && panel.innerLayout().isEmpty(), "a strip's device is shown");
            panel.setHeld (true);
            expect (panel.innerLayout().isEmpty(), "held on a song's own track: not saved");
        }
    }
};

PinTest pinTest;
} // namespace
