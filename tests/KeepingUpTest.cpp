#include "ui/theme/KeepingUp.h"
#include "ui/theme/ThemeManager.h"
#include "engine/AppSettings.h"
#include "PluginCheck.h"

// Drawing less where a computer can't keep up (graphics.md "Keeping up"), with made-up times.
namespace
{
using wwd::EffectsStep;
using Why = wwd::KeepingUp::Why;

class KeepingUpTest final : public juce::UnitTest
{
public:
    KeepingUpTest() : UnitTest ("Keeping up", "WorldsWorstDAW") {}

    /** A computer: how long a frame takes at each step, and how many are drawn a second. */
    struct Computer
    {
        std::array<double, 4> frame { 1.0, 1.0, 1.0, 1.0 };
        double perSecond = 15.0;
        bool playing = false;
        float load = 0.1f;
        int dropouts = 0;
        std::function<bool (EffectsStep)> useful = [] (EffectsStep) { return true; };

        wwd::KeepingUp keeping;
        double now = 1000.0;
        int changes = 0;

        /** Runs for `seconds`, looked at twice in each. */
        void run (double seconds)
        {
            for (const auto until = now + seconds * 1000.0; now < until;)
            {
                now += 500.0;
                const auto frames = juce::roundToInt (perSecond / 2.0);
                if (keeping.look ({ now, frames * frame[(size_t) keeping.step()], frames, playing, load, dropouts }, useful))
                    ++changes;
            }
        }
    };

    void expectStep (const Computer& c, EffectsStep step, const juce::String& what) { expectEquals ((int) c.keeping.step(), (int) step, what); }

    void runTest() override
    {
        beginTest ("a computer that keeps up is left alone, and so is one slow moment");
        {
            Computer c;
            c.run (300);
            expectStep (c, EffectsStep::full, "fast");
            c.frame.fill (40.0);
            c.run (1.0);
            c.frame.fill (1.0);
            c.run (10);
            expectStep (c, EffectsStep::full, "a second of slow frames");
            c.frame.fill (60.0);
            c.perSecond = 2;   // a window opening now and then
            c.run (30);
            expectStep (c, EffectsStep::full, "a few slow frames");
        }

        beginTest ("half a second's drag in a still window isn't slowness, but a computer too slow for ten frames is");
        {
            Computer c;
            c.perSecond = 0;
            c.run (10);
            c.perSecond = 60;
            c.frame.fill (12.0);
            c.run (0.5);
            c.perSecond = 0;
            c.run (10);
            expectStep (c, EffectsStep::full, "a drag");
            Computer crawling;
            crawling.playing = true;
            crawling.perSecond = 2;
            crawling.frame.fill (450.0);
            crawling.run (7);
            expect (crawling.keeping.step() > EffectsStep::full, "two frames a second");
        }

        beginTest ("three seconds of slow frames go down a step, and each step is judged by its own");
        {
            Computer c;
            c.playing = true;
            c.run (10);
            c.frame = { 14.0, 12.0, 4.0, 1.0 };
            c.run (2.0);
            expectStep (c, EffectsStep::full, "not yet");
            c.run (2.0);
            expectStep (c, EffectsStep::still, "after three seconds");
            expect (c.keeping.why() == Why::slowFrames);
            c.run (4.0);
            expectStep (c, EffectsStep::plainGlass, "still slow");
            c.run (30);
            expectStep (c, EffectsStep::plainGlass, "and then it keeps up");
        }

        beginTest ("over a quarter of a core with nothing playing goes down; the same while playing doesn't");
        {
            Computer c;
            c.frame = { 9.0, 1.0, 1.0, 1.0 };
            c.perSecond = 40;
            c.playing = true;
            c.run (20);
            expectStep (c, EffectsStep::full, "playing");
            c.playing = false;
            c.run (2.5);
            expectStep (c, EffectsStep::full, "just stopped: what was drawn while playing doesn't count");
            c.run (5);
            expectStep (c, EffectsStep::still, "idle");
            expect (c.keeping.why() == Why::busyDrawing);
        }

        beginTest ("the sound comes first: a dropout or a load over 80% stops the background at once");
        {
            Computer c;
            c.playing = true;
            c.run (10);
            c.dropouts = 1;
            c.run (0.5);
            expectStep (c, EffectsStep::still, "a dropout");
            c.dropouts = 5;
            c.run (5);
            expectStep (c, EffectsStep::still, "more of them take no more away");

            Computer busy;
            busy.playing = true;
            busy.run (10);
            busy.load = 0.85f;
            busy.run (0.5);
            expectStep (busy, EffectsStep::still, "the audio load");
            expect (busy.keeping.why() == Why::audioLoad);

            Computer stopped;   // a device opening counts dropouts too
            stopped.run (10);
            stopped.dropouts = 3;
            stopped.run (5);
            expectStep (stopped, EffectsStep::full, "nothing playing");
        }

        beginTest ("it comes back after a minute of calm, at most twice, so it can't flicker");
        {
            Computer c;
            c.frame = { 14.0, 1.0, 1.0, 1.0 };
            c.playing = true;
            c.run (7);
            expectStep (c, EffectsStep::still, "down");
            c.run (50);
            expectStep (c, EffectsStep::still, "not within a minute");
            c.run (14);
            expect (c.changes >= 2, "tried again");
            c.run (1200);
            expectStep (c, EffectsStep::still, "and then left there");
            expectEquals (c.changes, 3, "down, up, down");
            c.keeping.startAgain();
            expectStep (c, EffectsStep::full, "another theme is tried at full");

            Computer half;
            half.frame = { 14.0, 7.0, 1.0, 1.0 };   // under the limit, over half of it
            half.playing = true;
            half.run (300);
            expectStep (half, EffectsStep::still, "over half the limit");
        }

        beginTest ("steps that would change nothing are passed over");
        {
            Computer c;
            c.frame = { 14.0, 14.0, 14.0, 1.0 };
            c.useful = [] (EffectsStep s) { return s == EffectsStep::flat; };
            c.run (7);
            expectStep (c, EffectsStep::flat, "a theme with shadows only");
            Computer plain;
            plain.frame.fill (30.0);
            plain.useful = [] (EffectsStep) { return false; };
            plain.run (60);
            expectStep (plain, EffectsStep::full, "a theme with nothing to leave out");
        }

        beginTest ("what each step leaves out of every theme");
        for (const auto& file : wwd::ThemeManager::presets())
        {
            const auto full = wwd::resolveTheme ({ wwd::ThemeManager::graphiteFile(), file });
            auto drawn = full;
            wwd::leaveOut (drawn, EffectsStep::still);
            expect (drawn.theme.background.still, file.name);
            expectEquals (drawn.theme.background.motion, full.theme.background.motion);
            wwd::leaveOut (drawn, EffectsStep::flat);
            for (const auto step : { EffectsStep::plainGlass, EffectsStep::flat })
                expect (! wwd::leavesOutAny (drawn, step), file.name + ": something's left at Flat");
            expectEquals (drawn.theme.gap, full.theme.gap);
            for (size_t i = 0; i < full.theme.materials.size(); ++i)   // nothing moves or changes size
                expectEquals (drawn.theme.materials[i].radius, full.theme.materials[i].radius);
            if (file.name == "Lava")
                expect (wwd::leavesOutAny (full, EffectsStep::still) && wwd::leavesOutAny (full, EffectsStep::plainGlass) && wwd::leavesOutAny (full, EffectsStep::flat));
        }

        beginTest ("a theme can close the app once, never every time");
        {
            const auto folder = juce::File::createTempFile ("wwd-trial");
            const auto marker = folder.getChildFile ("theme-on-trial.txt");
            wwd::AppPropertyStorage storage (folder);
            {
                wwd::ThemeManager themes (storage);
                themes.selectTheme ("Lava");
                expectEquals (marker.loadFileAsString(), juce::String ("Lava"), "marked before it's put on");
            }
            expect (! marker.existsAsFile(), "closing the app as usual clears it");
            {
                wwd::ThemeManager themes (storage);
                expectEquals (themes.getSelectedTheme(), juce::String ("Lava"));
                expect (themes.closedIn().isEmpty());
            }
            marker.replaceWithText ("Lava");   // as a crash leaves it
            {
                wwd::ThemeManager themes (storage);
                expectEquals (themes.getSelectedTheme(), juce::String ("Graphite"));
                expectEquals (themes.closedIn(), juce::String ("Lava"));
                expect (themes.takeNotice().contains ("Lava"));
                expect (! marker.existsAsFile());
                themes.answerClosedIn (true);
                expectEquals (themes.getSelectedTheme(), juce::String ("Lava"));
                expect (marker.existsAsFile(), "on trial again");
                expect (themes.closedIn().isEmpty());
                themes.selectTheme ("Lava");
                expect (marker.existsAsFile(), "picking it again doesn't end its trial");
            }
            marker.replaceWithText ("Lava");
            {
                wwd::ThemeManager themes (storage);
                themes.selectTheme ("Porcelain");
                expect (themes.closedIn().isEmpty(), "picking another answers it");
                themes.selectTheme ("Lava");
            }
            {
                storage.set (wwd::settings::effects, wwd::EffectsChoice::flat);
                wwd::ThemeManager themes (storage);
                pumpMessages (700);
                expect (! themes.getTheme().material (wwd::MaterialRole::panel).shadow.has_value(), "the setting is worn");
                expect (themes.getResolved().theme.material (wwd::MaterialRole::panel).shadow.has_value(), "the theme keeps its own");
                expect (themes.fewerEffects().isEmpty(), "chosen, so nothing to say");
            }
            folder.deleteRecursively();
        }
    }
};

KeepingUpTest keepingUpTest;
} // namespace
