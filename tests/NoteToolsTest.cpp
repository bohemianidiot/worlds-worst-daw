#include "engine/Notes.h"
#include "engine/TimeValue.h"
#include "ui/NoteToolOptions.h"

namespace
{
using wwd::TimeUnit;
using wwd::TimeValue;

class NoteToolsTest final : public juce::UnitTest
{
public:
    NoteToolsTest() : UnitTest ("Notes: lengths with units, and the tools' options (properties-portal.md)", "WorldsWorstDAW") {}

    void runTest() override
    {
        beginTest ("Note values read and write as musicians write them");
        for (const auto& [beats, text] : std::vector<std::pair<double, const char*>> {
                 { 0.25, "1/16" }, { 1.0, "1/4" }, { 4.0, "1/1" }, { 0.75, "3/16" }, { 1.0 / 3.0, "1/8T" }, { 1.0 / 6.0, "1/16T" } })
        {
            expectEquals (wwd::noteValueText (beats), juce::String (text));
            expectWithinAbsoluteError (wwd::parseNoteValue (text).value_or (0.0), beats, 1.0e-9, text);
        }
        expectWithinAbsoluteError (wwd::parseNoteValue ("1/8.").value_or (0.0), 0.75, 1.0e-9, "dotted");
        expect (! wwd::parseNoteValue ("1/0") && ! wwd::parseNoteValue ("eighth"));

        beginTest ("Milliseconds keep their time, note values follow the tempo, grid steps the grid");
        {
            const wwd::TimeScale slow { 0.5, 1.0 }, fast { 0.25, 2.0 };   // 60 and 120 bpm
            const TimeValue ms { 20.0, TimeUnit::milliseconds }, note { 0.5, TimeUnit::noteValue }, steps { 2.0, TimeUnit::gridSteps };
            expectWithinAbsoluteError (ms.toBeats (slow), 0.02, 1.0e-9);
            expectWithinAbsoluteError (ms.toBeats (fast), 0.04, 1.0e-9);
            expectEquals (note.toBeats (slow), note.toBeats (fast));
            expectEquals (steps.toBeats (slow), 1.0);
            expectEquals (steps.toBeats (fast), 0.5);
            for (const auto unit : { TimeUnit::noteValue, TimeUnit::milliseconds, TimeUnit::gridSteps })
                for (const auto& v : { ms, note, steps })
                    expectWithinAbsoluteError (v.in (unit, fast).toBeats (fast), v.toBeats (fast), 1.0e-9, "switching the unit keeps the length");
        }

        beginTest ("Typed lengths: any unit, whatever the row shows");
        const auto typed = [this] (const char* text, TimeUnit shown, double amount, TimeUnit unit)
        {
            const auto v = TimeValue::parse (text, shown);
            expect (v.has_value(), text);
            if (v)
            {
                expectWithinAbsoluteError (v->amount, amount, 1.0e-9, text);
                expect (v->unit == unit, text);
            }
        };
        typed ("20 ms", TimeUnit::noteValue, 20.0, TimeUnit::milliseconds);
        typed ("20", TimeUnit::milliseconds, 20.0, TimeUnit::milliseconds);
        typed ("1/16", TimeUnit::milliseconds, 0.25, TimeUnit::noteValue);
        typed ("3", TimeUnit::gridSteps, 3.0, TimeUnit::gridSteps);
        typed ("1/4 grid step", TimeUnit::gridSteps, 0.25, TimeUnit::gridSteps);
        typed ("2 grid steps", TimeUnit::noteValue, 2.0, TimeUnit::gridSteps);
        expect (! TimeValue::parse ("long", TimeUnit::noteValue));
        for (const auto unit : { TimeUnit::noteValue, TimeUnit::milliseconds, TimeUnit::gridSteps })
            expect (TimeValue::fromString (TimeValue { 0.5, unit }.toString()) == TimeValue { 0.5, unit }, "saved and read back");

        beginTest ("Split into pieces: equal, the last what's left, pitch and velocity kept");
        {
            const wwd::Note n { 7, 1.0, 1.0, 64, 90 };
            const auto cut = wwd::chop ({ n }, 0.3);
            expectEquals ((int) cut.changed.size(), 1);
            expectEquals ((int) cut.added.size(), 3);
            expectWithinAbsoluteError (cut.changed[0].length, 0.3, 1.0e-9);
            expectWithinAbsoluteError (cut.added[2].start, 1.9, 1.0e-9);
            expectWithinAbsoluteError (cut.added[2].length, 0.1, 1.0e-9);
            expectEquals (cut.added[2].pitch, 64);
            expectEquals (cut.added[2].velocity, 90);
            expectEquals ((int) wwd::chop ({ n }, 0.25).added.size(), 3, "no empty piece at the end");
            expect (wwd::chop ({ n }, 1.0).empty() && wwd::chop ({ n }, 2.0).empty(), "nothing to cut");
            expectLessOrEqual ((int) wwd::chop ({ n }, 1.0e-6).added.size(), wwd::maxPieces, "never a flood of notes");
        }

        beginTest ("The tools' options are saved, and text from elsewhere opens as defaults");
        {
            wwd::NoteToolOptions o;
            o.pen = wwd::PenShape::square;
            o.penStep = { 0.5, TimeUnit::noteValue };
            o.newLength = wwd::NoteToolOptions::Length::fixed;
            o.fixedLength = { 120.0, TimeUnit::milliseconds };
            o.newVelocity = wwd::NoteToolOptions::Velocity::random;
            o.velocityLow = 33;
            o.cuts = wwd::NoteToolOptions::Cuts::selected;
            o.pieces = true;
            o.keepVelocity = false;
            o.erases = wwd::NoteToolOptions::Erases::notes;
            o.onePitch = true;
            expect (wwd::NoteToolOptions::fromString (o.toString()) == o);
            expect (wwd::NoteToolOptions::fromString ({}) == wwd::NoteToolOptions());
            expect (wwd::NoteToolOptions::fromString ("{\"pen\": 99, \"velocity\": 500, \"penStep\": \"0 steps\"}").pen == wwd::PenShape::free);
            expectEquals (wwd::NoteToolOptions::fromString ("{\"velocity\": 500}").velocity, 127);
        }

        beginTest ("Notes settings' View rows are saved, and text from elsewhere opens as defaults");
        {
            wwd::NoteViewOptions o;
            o.otherClips = true;
            o.otherClipsStrength = 35;
            o.from = wwd::NoteViewOptions::From::picked;
            o.follow = wwd::NoteViewOptions::Follow::smooth;
            o.velocityAsStrength = o.hearKeys = o.velocityLane = o.dataLanes = false;
            expect (wwd::NoteViewOptions::fromString (o.toString()) == o);
            expect (wwd::NoteViewOptions::fromString ("nonsense") == wwd::NoteViewOptions());
            expectEquals (wwd::NoteViewOptions::fromString ("{\"otherClipsStrength\": 900}").otherClipsStrength, wwd::NoteViewOptions::strongest);
        }

        beginTest ("The wheel halves and doubles the pen's step, within its limits");
        {
            wwd::NoteToolOptions o;
            o.wheelPenStep (1.0, false);
            expectEquals (o.penStep.amount, 2.0);
            o.penStep.amount = 3.0;
            o.wheelPenStep (-1.0, false);
            expectEquals (o.penStep.amount, 2.0, "to the next whole one");
            for (int i = 0; i < 20; ++i)
                o.wheelPenStep (1.0, false);
            expectEquals (o.penStep.amount, wwd::NoteToolOptions::penStepsMax);
            expectEquals (o.penStepBeats (0.0), 0.25 * wwd::NoteToolOptions::penStepsMax, "the grid off: from a 1/16");
            o.penStep = { 0.0001, TimeUnit::noteValue };
            expectEquals (o.penStepBeats (0.25), wwd::NoteToolOptions::shortest, "a tiny typed step never floods");
        }
    }
};

static NoteToolsTest noteToolsTest;
} // namespace
