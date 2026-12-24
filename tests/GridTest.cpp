#include "engine/Grid.h"
#include "engine/Song.h"
#include "engine/Timeline.h"
#include "TestEngine.h"

namespace
{
namespace te = tracktion;

class GridTest final : public juce::UnitTest
{
public:
    GridTest() : UnitTest ("Grid: snap values, triplets, auto", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::test::TestEngine t;
        auto edit = te::createEmptyEdit (t.engine, {});
        wwd::applySongDefaults (*edit);   // 120 BPM, 4/4
        const auto& tempo = edit->tempoSequence;
        const auto snap = [&] (double seconds, wwd::Grid grid, double pixelsPerSecond = 60.0)
        {
            return wwd::snapToGrid (te::TimePosition::fromSeconds (seconds), grid, tempo, pixelsPerSecond, 12).inSeconds();
        };

        beginTest ("1/16 and 1/8 triplets at 120 BPM");
        {
            expectWithinAbsoluteError (snap (0.14, { wwd::Grid::Value::sixteenth }), 0.125, 1e-9);
            expectWithinAbsoluteError (snap (0.18, { wwd::Grid::Value::eighth, wwd::Grid::Feel::triplets }), 1.0 / 6.0, 1e-9);
            expectWithinAbsoluteError (snap (1.7, { wwd::Grid::Value::bar }), 2.0, 1e-9);
            expectWithinAbsoluteError (snap (0.14, { .value = wwd::Grid::Value::sixteenth, .snap = false }), 0.14, 1e-9);
        }

        beginTest ("Bars come from the time signature");
        {
            auto waltz = te::createEmptyEdit (t.engine, {});
            wwd::applySongDefaults (*waltz);
            waltz->tempoSequence.getTimeSig (0)->setStringTimeSig ("3/4");
            const auto bar = wwd::snapToGrid (te::TimePosition::fromSeconds (1.3), { wwd::Grid::Value::bar },
                                              waltz->tempoSequence, 60.0, 12);
            expectWithinAbsoluteError (bar.inSeconds(), 1.5, 1e-9);   // a 3/4 bar at 120 BPM is 1.5 s
        }

        beginTest ("After a bar of 3/4, Bar and 1/2 snap to the new bar lines (timeline.md)");
        {
            auto song = te::createEmptyEdit (t.engine, {});
            wwd::applySongDefaults (*song);                      // 120 BPM: a beat is 0.5 s
            auto at = [] (double s) { return te::TimePosition::fromSeconds (s); };
            wwd::addSignatureChange (*song, at (2.0));
            wwd::setSignatureAt (*song, at (2.0), 3);          // bar 2 in 3/4
            wwd::addSignatureChange (*song, at (3.5));         // bar 3 at 3.5 s, a copy (3/4)...
            wwd::setSignatureAt (*song, at (3.5), 4);          // ...made 4/4 again
            const auto snapIn = [&] (double seconds, wwd::Grid::Value value)
            {
                return wwd::snapToGrid (at (seconds), { value }, song->tempoSequence, 60.0, 12).inSeconds();
            };
            expectWithinAbsoluteError (snapIn (3.4, wwd::Grid::Value::bar), 3.5, 1e-9);
            expectWithinAbsoluteError (snapIn (4.4, wwd::Grid::Value::half), 4.5, 1e-9);   // beat 3 of bar 3, not 4.0 s
            expectWithinAbsoluteError (snapIn (3.2, wwd::Grid::Value::half), 3.0, 1e-9);   // bar 2's beat 3, never past its end
            expectWithinAbsoluteError (snapIn (3.4, wwd::Grid::Value::half), 3.5, 1e-9);   // the bar line is nearer than beat 3
        }

        beginTest ("Auto follows the zoom");
        {
            const auto beats = [&] (double pixelsPerSecond)
            {
                return wwd::gridBeats ({}, tempo, {}, pixelsPerSecond, 12);
            };
            expectWithinAbsoluteError (beats (60.0), 0.5, 1e-9);      // a beat is 30 px: 1/8 is 15 px, 1/16 under 12
            expectWithinAbsoluteError (beats (12.0), 2.0, 1e-9);      // a beat is 6 px: 1/2 is 12 px
            expectWithinAbsoluteError (beats (8.0), 4.0, 1e-9);       // a beat is 4 px: 1/2 is under 12, so a bar
            expectWithinAbsoluteError (beats (240.0), 0.125, 1e-9);   // zoomed in: 1/32
            expectWithinAbsoluteError (beats (4.0), 8.0, 1e-9);       // zoomed out: two bars
        }

        beginTest ("The grid saves with the song");
        {
            const auto file = t.folder.getChildFile ("Grid").getChildFile ("Grid.wwdsong");
            {
                wwd::Song song (t.engine, file);
                wwd::setGrid (song.getEdit(), { wwd::Grid::Value::eighth, wwd::Grid::Feel::triplets });
                expect (song.save());
            }
            wwd::Song reopened (t.engine, file);
            expect (wwd::gridOf (reopened.getEdit()) == wwd::Grid { wwd::Grid::Value::eighth, wwd::Grid::Feel::triplets });
            expectEquals (wwd::gridName (wwd::gridOf (reopened.getEdit())), juce::String ("1/8T"));

            wwd::setGrid (reopened.getEdit(), { wwd::Grid::Value::autoZoom, wwd::Grid::Feel::triplets });
            expect (wwd::gridOf (reopened.getEdit()) == wwd::Grid { wwd::Grid::Value::autoZoom, wwd::Grid::Feel::triplets });
            expectEquals (wwd::gridName (wwd::gridOf (reopened.getEdit())), juce::String ("Auto T"));
        }

        beginTest ("Auto in odd metres goes from a line a beat straight to bar lines, triplets and dotted too");
        {
            auto song = te::createEmptyEdit (t.engine, {});
            const auto& map = song->tempoSequence;
            for (const auto numerator : { 3, 5, 7, 4, 6 })
            {
                song->tempoSequence.getTimeSig (0)->setStringTimeSig (juce::String (numerator) + "/4");
                const auto perBar = (double) numerator;
                for (const auto feel : { wwd::Grid::Feel::straight, wwd::Grid::Feel::triplets, wwd::Grid::Feel::dotted })
                    for (double pixelsPerSecond = 2.0; pixelsPerSecond < 400.0; pixelsPerSecond *= 1.1)
                    {
                        const auto step = wwd::gridBeats ({ wwd::Grid::Value::autoZoom, feel }, map, {}, pixelsPerSecond, 12);
                        const auto factor = feel == wwd::Grid::Feel::triplets ? 2.0 / 3.0 : feel == wwd::Grid::Feel::dotted ? 1.5 : 1.0;
                        if (numerator % 2 == 1 && step >= 2.0 * factor)
                            expect (std::abs (std::fmod (step, perBar)) < 1.0e-6, juce::String (numerator) + "/4: " + juce::String (step) + " beats isn't whole bars");
                        else if (numerator % 2 == 0 && feel == wwd::Grid::Feel::straight && step > 1.0 && step < perBar)
                            expectWithinAbsoluteError (step, 2.0, 1.0e-9, "an even bar keeps its 2-beat lines");
                    }
            }
            song->tempoSequence.getTimeSig (0)->setStringTimeSig ("3/4");
            expectWithinAbsoluteError (wwd::gridBeats ({ wwd::Grid::Value::autoZoom }, map, {}, 20.0, 12), 3.0, 1.0e-9, "no room for beats: the bar, never 2 beats");
        }

        beginTest ("Typed grids: the list's, any note value, so many to a beat or a bar; nonsense is none");
        {
            const auto name = [] (const char* typed)
            {
                const auto grid = wwd::parseGrid (typed);
                return grid ? wwd::gridName (*grid) : juce::String ("none");
            };
            const auto step = [&] (const char* typed) { return wwd::gridBeats (*wwd::parseGrid (typed), tempo, {}, 60.0, 12); };
            expectWithinAbsoluteError (step ("1/5"), 0.8, 1e-9, "five to the bar (decisions.md)");
            expectWithinAbsoluteError (step ("5 per beat"), 0.2, 1e-9);
            expectWithinAbsoluteError (step ("7/bar"), 4.0 / 7.0, 1e-9);
            expectWithinAbsoluteError (step ("1/8."), 0.75, 1e-9);
            expectWithinAbsoluteError (step ("1/64"), 0.0625, 1e-9);
            expectEquals (name ("1/24"), juce::String ("1/16T"), "the list's own, as it names it");
            expectEquals (name (" 1/8t "), juce::String ("1/8T"));
            expectEquals (name ("1/5"), juce::String ("1/5"));
            expectEquals (name ("5 per beat"), juce::String ("5 per beat"));
            expectEquals (name ("BAR"), juce::String ("Bar"));
            for (auto* bad : { "", "x", "0", "1/0", "1/500", "-1/4", "0 per beat", "900 per bar", "100/1" })
                expectEquals (name (bad), juce::String ("none"), bad);
            // Every grid its name is read back from is the same grid: that's how the song saves it.
            for (auto* typed : { "auto", "bar", "bar t", "1/4.", "1/64t", "1/5", "1/7", "1/70", "3/16", "0.3 beats", "5 per beat", "7 per bar" })
                if (const auto grid = wwd::parseGrid (typed); grid.has_value())
                    expect (wwd::parseGrid (wwd::gridName (*grid)) == grid, typed);
                else
                    expect (false, typed);
        }

        beginTest ("A custom grid snaps from each bar's start; Snap off keeps the grid's value, saved too");
        {
            const auto fifth = *wwd::parseGrid ("1/5");
            expectWithinAbsoluteError (snap (0.45, fifth), 0.4, 1e-9);
            expectWithinAbsoluteError (snap (2.35, fifth), 2.4, 1e-9);
            auto off = fifth;
            off.snap = false;
            wwd::setGrid (*edit, off);
            expect (wwd::gridOf (*edit) == off);
            expectEquals (wwd::gridName (off), juce::String ("Off"));
            edit->state.setProperty ("grid", "off", nullptr);   // as songs from before 9.12 saved it
            expect (! wwd::gridOf (*edit).snap && wwd::gridOf (*edit).value == wwd::Grid::Value::autoZoom);
            edit->state.setProperty ("grid", "nonsense", nullptr);
            expect (wwd::gridOf (*edit) == wwd::Grid());
        }
    }
};

const GridTest gridTest;
} // namespace
