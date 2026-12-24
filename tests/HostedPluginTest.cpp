#include "engine/Automation.h"
#include "engine/MidiLearn.h"
#include "engine/Modulation.h"
#include "engine/Presets.h"
#include "engine/Song.h"
#include "engine/SongParts.h"
#include "engine/UtilityPlugin.h"
#include "engine/Editing.h"
#include "engine/Mixer.h"
#include "FakePlugin.h"
#include "PluginCheck.h"

namespace
{
namespace te = tracktion;
using wwd::test::FakePlugin;

/** A hosted plugin's settings through everything that can lose them (devices.md, recovery.md). */
class HostedPluginTest final : public juce::UnitTest
{
public:
    HostedPluginTest() : UnitTest ("Hosted plugins keep their settings", "WorldsWorstDAW") {}

    static te::Plugin& fakeOn (te::Track& track)
    {
        for (auto* plugin : wwd::deviceChain (track))
            if (wwd::isHosted (*plugin))
                return *plugin;
        jassertfalse;
        std::abort();
    }
    static te::AutomatableParameter& control (te::Plugin& plugin, int index) { return *plugin.getAutomatableParameter (2 + index); }   // after dry and wet
    static void play (te::AutomatableParameter& param) { param.updateFromAutomationSources ({}); }
    /** Tracktion looks at a changed curve 10 ms later, its track there or not. Timers go off in order, so once one started now
        has, theirs have: a fixed wait was too short on a busy Mac. */
    void letCurvesSettle()
    {
        auto done = false;
        te::LambdaTimer after { [&done] { done = true; } };
        after.startTimer (20);
        const auto deadline = juce::Time::getMillisecondCounter() + 10000;
        while (! done && juce::Time::getMillisecondCounter() < deadline)
            pumpMessages (10);
        expect (done);
    }

    /** What Tracktion does within a second of a plugin leaving the song, and what holds it then lets go. */
    void letGo (te::Edit& edit)
    {
        const auto before = edit.getPluginCache().getPlugins().size();
        const auto deadline = juce::Time::getMillisecondCounter() + 5000;
        while (edit.getPluginCache().getPlugins().size() >= before && juce::Time::getMillisecondCounter() < deadline)
            pumpMessages (50);
        expect (edit.getPluginCache().getPlugins().size() < before, "Tracktion let go of it, so the undo makes a new one");
    }

    void runTest() override
    {
        wwd::test::TestEngine t;
        FakePlugin::addTo (t.engine);
        const auto fileOf = [&] (const juce::String& song) { return t.folder.getChildFile (song).getChildFile (song + ".wwdsong"); };

        for (const auto wholeTrack : { false, true })
        {
            beginTest (wholeTrack ? "Its track deleted and brought back: it comes back as it was, not as last saved"
                                  : "Deleted and brought back: it comes back as it was, not as last saved");
            wwd::Song song (t.engine, fileOf (wholeTrack ? "Track" : "Device"));
            auto& edit = song.getEdit();
            auto* track = wwd::addAudioTrack (edit);
            wwd::insertPlugin (*track, FakePlugin::description());
            {
                const auto macro = wwd::addSource (*track, wwd::SourceKind::macro);   // let go of before its track goes
                auto& fake = fakeOn (*track);
                wwd::modulate (macro, control (fake, 1), 0.5f);
                expect (song.save());
                FakePlugin::in (fake).hidden = 0.7f;
                wwd::setValue (control (fake, 0), 0.6f);
                wwd::setValue (control (fake, 1), 0.2f);
                wwd::setValue (*macro.macro, 1.0f);
                play (*macro.macro);
                play (control (fake, 1));
                expectWithinAbsoluteError (FakePlugin::in (fake).getParameters()[1]->getValue(), 0.7f, 0.001f);
            }
            letCurvesSettle();
            {
                auto& fake = fakeOn (*track);
                edit.getUndoManager().beginNewTransaction();
                wholeTrack ? wwd::deleteTrack (*track) : wwd::removeDevice (fake);
            }
            letGo (edit);
            wwd::undo (edit);
            track = te::getAudioTracks (edit).getLast();
            auto& back = fakeOn (*track);
            expectWithinAbsoluteError (FakePlugin::in (back).hidden, 0.7f, 0.001f);
            expectWithinAbsoluteError (control (back, 0).getCurrentValue(), 0.6f, 0.001f);
            expectWithinAbsoluteError (wwd::baseValue (control (back, 1)), 0.2f, 0.001f);
            expectEquals ((int) wwd::modulationsOf (control (back, 1)).size(), 1);
        }

        beginTest ("A save asks it once, and takes no Redo away");
        {
            wwd::Song song (t.engine, fileOf ("Once"));
            auto& edit = song.getEdit();
            auto* track = wwd::addAudioTrack (edit);
            wwd::insertPlugin (*track, FakePlugin::description());
            wwd::rename (*track, "One");
            wwd::undo (edit);
            FakePlugin::in (fakeOn (*track)).hidden = 0.3f;
            FakePlugin::timesAsked = 0;
            expect (song.save());
            expectEquals (FakePlugin::timesAsked, 1);
            expect (edit.getUndoManager().canRedo());
            expect (! song.hasUnsavedChanges());
            wwd::Song reopened (t.engine, song.getFile());
            expectWithinAbsoluteError (FakePlugin::in (fakeOn (*te::getAudioTracks (reopened.getEdit()).getLast())).hidden, 0.3f, 0.001f);
        }

        beginTest ("Missing on this machine: a save keeps what its moved controls were set to");
        {
            const auto file = fileOf ("Missing");
            {
                wwd::Song song (t.engine, file);
                auto* track = wwd::addAudioTrack (song.getEdit());
                wwd::insertPlugin (*track, FakePlugin::description());
                const auto macro = wwd::addSource (*track, wwd::SourceKind::macro);
                auto& moved = control (fakeOn (*track), 1);
                wwd::modulate (macro, moved, 0.5f);
                wwd::setValue (moved, 0.2f);
                wwd::setValue (*macro.macro, 1.0f);
                play (*macro.macro);
                play (moved);
                expect (song.save());
            }
            auto& known = t.engine.getPluginManager().knownPluginList;
            known.clear();
            {
                wwd::Song song (t.engine, file);
                expect (song.save());
            }
            known.addType (FakePlugin::description());
            wwd::Song song (t.engine, file);
            expectWithinAbsoluteError (wwd::baseValue (control (fakeOn (*te::getAudioTracks (song.getEdit()).getLast()), 1)), 0.2f, 0.001f);
        }

        beginTest ("A controller learnt to one of its knobs still moves it after a delete and an undo");
        {
            wwd::Song song (t.engine, fileOf ("Learnt"));
            auto& edit = song.getEdit();
            wwd::MidiLearn learn (edit);
            auto* track = wwd::addAudioTrack (edit);
            wwd::insertPlugin (*track, FakePlugin::description());
            {
                auto& knob = control (fakeOn (*track), 0);
                const auto map = juce::ValueTree ("MAP").setProperty ("id", 0x10000 + 74, nullptr).setProperty ("channel", 1, nullptr)
                                     .setProperty ("param", knob.getFullName(), nullptr).setProperty ("pluginID", knob.getOwnerID().toString(), nullptr);
                edit.state.getOrCreateChildWithName ("CONTROLLERMAPPINGS", nullptr).addChild (map, -1, nullptr);
                expect (wwd::MidiLearn::isMapped (knob));
                edit.getUndoManager().beginNewTransaction();
                wwd::removeDevice (fakeOn (*track));
            }
            letGo (edit);
            wwd::undo (edit);
            expect (wwd::MidiLearn::isMapped (control (fakeOn (*track), 0)));
        }

        beginTest ("A preset puts its knobs where they were set, one that something moves included");
        {
            wwd::Song song (t.engine, fileOf ("Preset"));
            auto& edit = song.getEdit();
            auto* track = wwd::addAudioTrack (edit);
            wwd::insertPlugin (*track, FakePlugin::description());
            auto& fake = fakeOn (*track);
            const auto macro = wwd::addSource (*track, wwd::SourceKind::macro);
            wwd::setValue (control (fake, 0), 0.1f);
            wwd::setValue (control (fake, 1), 0.2f);
            wwd::modulate (macro, control (fake, 1), 0.5f);
            wwd::setValue (*macro.macro, 1.0f);
            play (*macro.macro);
            play (control (fake, 1));
            juce::String problem;
            const auto preset = wwd::saveDevicePreset (fake, "Moved", problem);
            expectEquals (problem, juce::String());
            wwd::modulate (macro, control (fake, 0), 0.5f);
            wwd::setValue (control (fake, 0), 0.9f);
            wwd::setValue (control (fake, 1), 0.9f);
            expectEquals (wwd::applyPreset (fake, preset), juce::String());
            expectWithinAbsoluteError (wwd::baseValue (control (fake, 0)), 0.1f, 0.001f);
            expectWithinAbsoluteError (wwd::baseValue (control (fake, 1)), 0.2f, 0.001f);
        }

        beginTest ("All devices from another song brings what moves its knobs, though it isn't loaded there");
        {
            const auto file = fileOf ("Other");
            {
                wwd::Song song (t.engine, file);
                auto* track = wwd::addAudioTrack (song.getEdit());
                wwd::rename (*track, "Two devices");
                wwd::insertPlugin (*track, FakePlugin::description());
                wwd::insertDevice (*track, wwd::createStock (song.getEdit(), wwd::UtilityPlugin::xmlTypeName));
                auto& knob = control (fakeOn (*track), 1);
                const auto macro = wwd::addSource (*track, wwd::SourceKind::macro), lfo = wwd::addSource (*track, wwd::SourceKind::lfo);
                wwd::modulate (macro, knob, 0.5f);
                wwd::modulate (lfo, *macro.macro, 0.3f);   // what moves what moves it comes too
                wwd::setValue (knob, 0.2f);
                expect (song.save());
            }
            juce::String problem;
            wwd::SongPart whole;
            for (const auto& track : wwd::listSong (t.engine, wwd::readSong (t.engine, file), file).tracks)
                if (track.part.name == "Two devices")
                    whole = track.devices[0];
            expect (whole.kind == wwd::SongPart::Kind::chain);
            const auto preset = wwd::presetOf (t.engine, whole, t.folder.getChildFile ("Brought"), problem);
            expectEquals (problem, juce::String());
            wwd::Song song (t.engine, fileOf ("Into"));
            auto* track = wwd::addAudioTrack (song.getEdit());
            expectEquals (wwd::dropPreset (*track, preset, true), juce::String());
            auto& knob = control (fakeOn (*track), 1);
            expectWithinAbsoluteError (wwd::baseValue (knob), 0.2f, 0.001f);
            const auto moving = wwd::modulationsOf (knob);
            expectEquals ((int) moving.size(), 1);
            if (moving.size() == 1)
            {
                expectWithinAbsoluteError (moving[0].amount(), 0.5f, 0.001f);
                expectEquals ((int) wwd::modulationsOf (*moving[0].source.macro).size(), 1);
            }
        }
    }
};

HostedPluginTest hostedPluginTest;
} // namespace
