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
            expectWithinAbsoluteError (snap (0.14, { wwd::Grid::Value::sixteenth, false }), 0.125, 1e-9);
            expectWithinAbsoluteError (snap (0.18, { wwd::Grid::Value::eighth, true }), 1.0 / 6.0, 1e-9);
            expectWithinAbsoluteError (snap (1.7, { wwd::Grid::Value::bar, false }), 2.0, 1e-9);
            expectWithinAbsoluteError (snap (0.14, { wwd::Grid::Value::off, false }), 0.14, 1e-9);
        }

        beginTest ("Bars come from the time signature");
        {
            auto waltz = te::createEmptyEdit (t.engine, {});
            wwd::applySongDefaults (*waltz);
            waltz->tempoSequence.getTimeSig (0)->setStringTimeSig ("3/4");
            const auto bar = wwd::snapToGrid (te::TimePosition::fromSeconds (1.3), { wwd::Grid::Value::bar, false },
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
                return wwd::snapToGrid (at (seconds), { value, false }, song->tempoSequence, 60.0, 12).inSeconds();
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
                wwd::setGrid (song.getEdit(), { wwd::Grid::Value::eighth, true });
                expect (song.save());
            }
            wwd::Song reopened (t.engine, file);
            expect (wwd::gridOf (reopened.getEdit()) == wwd::Grid { wwd::Grid::Value::eighth, true });
            expectEquals (wwd::gridName (wwd::gridOf (reopened.getEdit())), juce::String ("1/8T"));

            wwd::setGrid (reopened.getEdit(), { wwd::Grid::Value::autoZoom, true });
            expect (wwd::gridOf (reopened.getEdit()) == wwd::Grid { wwd::Grid::Value::autoZoom, true });
            expectEquals (wwd::gridName (wwd::gridOf (reopened.getEdit())), juce::String ("Auto T"));
        }
    }
};

const GridTest gridTest;
} // namespace
