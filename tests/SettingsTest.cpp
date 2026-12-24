#include "TestEngine.h"
#include "engine/AppSettings.h"
#include <regex>
#include <set>

namespace
{
namespace te = tracktion;
namespace settings = wwd::settings;

class SettingsTest final : public juce::UnitTest
{
public:
    SettingsTest() : UnitTest ("Settings: declared once, kept, changed and reset (settings.md)", "WorldsWorstDAW") {}

    void runTest() override
    {
        olderFile();
        declarations();
        values();
        watcher();
        oneReader();
    }

private:
    void olderFile()
    {
        const auto folder = wwd::test::scratchFolder ("settings-older");
        folder.createDirectory();
        const auto copied = juce::File (WWD_TEST_DATA).getChildFile ("settings-before-2026-12-23.xml").copyFileTo (folder.getChildFile ("Settings.xml"));

        for (const auto* launch : { "first", "second" })
        {
            beginTest (juce::String ("A settings file from before opens with every value kept: ") + launch + " launch");
            expect (copied);
            wwd::AppPropertyStorage s (folder);
            expect (s.get (settings::stopBehaviour) == wwd::StopBehaviour::returnToStart);
            expect (s.get (settings::playFrom) == wwd::PlayFrom::bar);
            expect (s.get (settings::notesBoxToNotes) && s.get (settings::computerKeyboard));
            for (const auto* off : { &settings::playheadSnaps, &settings::keepWorkspaces, &settings::offerSampleRate, &settings::beatFirstRowAtTop, &settings::beatShowNotes,
                                     &settings::previewOn, &settings::previewSync, &settings::knobsWait, &settings::notesVelocityStrength, &settings::notesHearKeys,
                                     &settings::notesVelocityLane, &settings::notesDataLanes })
                expect (! s.get (*off), off->id);
            expectEquals (s.get (settings::notesTallestLane), 6);
            expectWithinAbsoluteError (s.get (settings::previewGain), -12.3f, 0.001f);
            expectWithinAbsoluteError (s.get (settings::uiScale), 1.1f, 0.001f);
            expectEquals (settings::uiScale.text (s.value (settings::uiScale)), juce::String ("110%"));

            // The Notes panel's, which were one block.
            expect (s.get (settings::notesOtherClips));
            expectEquals (s.get (settings::notesOtherStrength), 35);
            expect (s.get (settings::notesOtherFrom) == wwd::OtherClips::picked);
            expect (s.get (settings::notesFollow) == wwd::FollowPlayhead::page);
            expectEquals (s.get (settings::notesBendSnap), 9);
            expect (s.getPortalState ("notes.viewOptions").isEmpty());

            expectEquals (s.getThemeName(), juce::String ("Lava"));
            expectEquals (s.getPortalState ("notes.order"), juce::String ("quantize humanize"));
            s.flushSettingsToDisk();
        }

        beginTest ("Reset all puts every setting back, and leaves the device, theme, shortcuts, folders and layout");
        {
            wwd::AppPropertyStorage s (folder);
            s.resetAllSettings();
            for (const auto* setting : wwd::declaredSettings())
                expect (! s.isChanged (*setting), setting->id);
            expect (s.getWantedDevice() == wwd::DeviceId { "ASIO", "Focusrite USB ASIO" });
            expectEquals (s.getThemeName(), juce::String ("Lava"));
            expectEquals (s.getShortcuts(), juce::String ("edit.split=ctrl + K"));
            expectEquals (s.getPropertiesFile().getValue ("browserPlaces"), juce::String ("C:\\Samples"));
            expectEquals (s.getStripWidth (0), 96);
            expectEquals (s.getPortalState ("notes.order"), juce::String ("quantize humanize"));
        }
        folder.deleteRecursively();
    }

    void declarations()
    {
        beginTest ("Every declaration is sound");
        std::set<juce::String> ids, names;
        for (const auto* s : wwd::declaredSettings())
        {
            const juce::String id (s->id);
            expect (ids.insert (id).second, id + " is declared twice");
            expect (names.insert (s->name).second, id + ": another setting has its name");
            expect (juce::String (s->name).isNotEmpty() && juce::String (s->help).endsWithChar ('.'), id);
            expect (std::any_of (std::begin (settings::groups), std::end (settings::groups), [&] (const settings::Group& g) { return juce::String (g.name) == s->group; }), id + " has no group");
            expect (s->under == nullptr || (s->under->kind == wwd::SettingInfo::Kind::toggle && juce::String (s->under->group) == s->group), id);
            if (s->kind == wwd::SettingInfo::Kind::list)
                expect (s->choices.size() > 1 && juce::isPositiveAndBelow ((int) s->usual, (int) s->choices.size()), id);
            if (s->kind == wwd::SettingInfo::Kind::number)
                expect (s->min < s->max && s->usual >= s->min && s->usual <= s->max, id);
        }
        expect (ids.size() > 20);
    }

    void values()
    {
        beginTest ("Set, changed and reset; what's out of range or unknown reads as something allowed");
        const auto folder = wwd::test::scratchFolder ("settings-values");
        {
            wwd::AppPropertyStorage s (folder);
            for (const auto* setting : wwd::declaredSettings())
            {
                const auto last = setting->kind == wwd::SettingInfo::Kind::list ? (double) setting->choices.size() - 1.0 : setting->max;
                const auto other = juce::exactlyEqual (setting->usual, last) ? 0.0 : last;
                s.setValue (*setting, other);
                expectWithinAbsoluteError (s.value (*setting), std::max (other, setting->kind == wwd::SettingInfo::Kind::number ? setting->min : 0.0), 0.0001, setting->id);
                expect (s.isChanged (*setting), setting->id);
                s.reset (*setting);
                expect (! s.isChanged (*setting) && ! s.getPropertiesFile().containsKey (setting->id), setting->id);
            }
            auto& file = s.getPropertiesFile();
            file.setValue ("laneTallest", 40);
            file.setValue ("uiScale", "huge");
            file.setValue ("stopBehaviour", "somethingNewer");
            file.setValue ("playFrom", 7);
            expectEquals (s.get (settings::notesTallestLane), 8);
            expectEquals (s.get (settings::uiScale), 1.0f);
            expect (s.get (settings::stopBehaviour) == wwd::StopBehaviour::returnToPlayStart);
            expect (s.get (settings::playFrom) == wwd::PlayFrom::playhead);
        }
        folder.deleteRecursively();
    }

    void watcher()
    {
        beginTest ("A watcher hears its own settings, once a change, and no others");
        const auto folder = wwd::test::scratchFolder ("settings-watcher");
        {
            wwd::AppPropertyStorage s (folder);
            int heard = 0;
            wwd::SettingsWatcher watching (s, { &settings::playheadSnaps, &settings::playFrom }, [&] { ++heard; });
            const auto tell = [&] { s.getPropertiesFile().dispatchPendingMessages(); };
            s.set (settings::beatShowNotes, false);
            tell();
            expectEquals (heard, 0);
            s.set (settings::playheadSnaps, false);
            tell();
            expectEquals (heard, 1);
            s.set (settings::playheadSnaps, false);
            tell();
            expectEquals (heard, 1);
            s.reset (settings::playheadSnaps);
            tell();
            expectEquals (heard, 2);
        }
        folder.deleteRecursively();
    }

    /** A setting is read and written through its declaration only. */
    void oneReader()
    {
        beginTest ("No code names a setting's key outside its declaration");
        const std::regex byHand (R"re((get|set|remove|contains)(Bool|Int|Double|Xml)?(Value|Key)\s*\(\s*"([^"]+)")re");
        std::set<juce::String> ids;
        for (const auto* s : wwd::declaredSettings())
            ids.insert (s->id);
        juce::StringArray found;
        for (const auto& file : juce::File (WWD_SOURCE_DIR).findChildFiles (juce::File::findFiles, true, "*.cpp;*.h"))
        {
            const auto code = file.loadFileAsString().toStdString();
            for (std::sregex_iterator it (code.begin(), code.end(), byHand), end; it != end; ++it)
                if (ids.contains (juce::String ((*it)[4].str())))
                    found.add (file.getFileName() + ": " + juce::String ((*it)[4].str()));
        }
        expectEquals (found.joinIntoString (", "), juce::String());
    }
};

const SettingsTest settingsTest;
} // namespace
