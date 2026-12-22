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

        beginTest ("Typed values for a selection: set, move by, mixed (properties-portal.md \"What's selected\")");
        {
            using wwd::Note;
            using wwd::NoteValue;
            const auto change = wwd::typedChange ("+5");
            expect (change.relative && change.text == "5");
            expect (wwd::typedChange ("-5").relative && wwd::typedChange ("-5").text == "-5");
            expect (! wwd::typedChange ("90").relative && ! wwd::typedChange ("F#3").relative);

            std::vector<Note> twelve;
            for (int i = 0; i < 12; ++i)
                twelve.push_back ({ i + 1, i * 0.5, 0.5, 60 + i, 60 + i * 5, 64, false, 100 });
            expect (! wwd::shared (twelve, NoteValue::velocity).has_value(), "different velocities read as mixed");
            const auto set = wwd::withValue (twelve, NoteValue::velocity, 90, false);
            expectEquals (wwd::shared (set, NoteValue::velocity).value_or (-1), 90);
            expect (set[3].pitch == twelve[3].pitch && set[3].start == twelve[3].start, "only the value changes");
            const auto up = wwd::withValue (twelve, NoteValue::velocity, 5, true);
            for (size_t i = 0; i < twelve.size(); ++i)
                expectEquals (up[i].velocity, std::min (127, twelve[i].velocity + 5));
            expectEquals (wwd::withValue (twelve, NoteValue::velocity, -500, true).front().velocity, 1, "never below 1");
            expectEquals (wwd::withValue (twelve, NoteValue::pitch, 100, false, { 36, 52 }).front().pitch, 51, "a pitch stays on the rows there are");
            const auto higher = wwd::withValue (twelve, NoteValue::pitch, 100, true, { 36, 82 });
            expect (higher.back().pitch == 81 && higher.front().pitch == 70, "a chord moved to the top keeps its shape");
            expectEquals (wwd::withValue (twelve, NoteValue::chance, 150, false).front().chance, 100);
            expectEquals (wwd::withValue (twelve, NoteValue::chance, -30, true).front().chance, 70);
            expectEquals (wwd::parsePitch ("F#3").value_or (-1), 54);

            expectEquals (wwd::withStart (twelve, 2.0)[7].start, 2.0);
            expectEquals (wwd::withStart (twelve, -1.0)[0].start, 0.0, "never before the clip's start");
            expectEquals (wwd::withLength (twelve, 0.25, true, 0.0625)[0].length, 0.75);
            expectEquals (wwd::withLength (twelve, 0.0, false, 0.0625)[0].length, 0.0625, "a length is never nothing");

            const auto same = wwd::samePitch ({ twelve[0], twelve[1], { 99, 9.0, 1.0, 60, 100, 64, false, 100 } }, { 1 });
            expect (same == std::set<wwd::NoteId> { 1, 99 }, "the other note on that pitch joins");
            expect (wwd::inverted (twelve, { 1, 2 }).size() == 10 && ! wwd::inverted (twelve, { 1, 2 }).contains (1));
        }
    }
};

static NoteToolsTest noteToolsTest;
} // namespace
