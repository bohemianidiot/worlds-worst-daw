#include "engine/Controllers.h"
#include "engine/Clips.h"
#include "engine/Editing.h"
#include "engine/Mixer.h"
#include "engine/MidiFiles.h"
#include "engine/Notes.h"
#include "engine/Song.h"
#include "engine/Timeline.h"
#include "TestEngine.h"

namespace
{
namespace te = tracktion;
using wwd::CurvePoint;

/** A song at 120 BPM with one MIDI track and a 2-bar clip at bar 1 (8 beats, 4 s). */
struct LaneSong
{
    explicit LaneSong (te::Engine& engine) : edit (te::createEmptyEdit (engine, {}))
    {
        wwd::applySongDefaults (*edit);
        track = wwd::addMidiTrack (*edit, nullptr);
        clip = track->insertMIDIClip (te::TimeRange (te::TimePosition(), te::TimeDuration::fromSeconds (4.0)), nullptr);
    }

    std::unique_ptr<te::Edit> edit;
    te::AudioTrack* track = nullptr;
    te::MidiClip::Ptr clip;
};

/** What the clip sends for one controller, in beats from its start: (beat, raw value: 7-bit CC, 14-bit bend). */
std::vector<std::pair<double, int>> sent (te::MidiClip& clip, int kind)
{
    const auto sequence = wwd::playbackSequence (clip.getSequenceLooped(), clip, te::MidiList::TimeBase::beats, false);
    std::vector<std::pair<double, int>> out;
    for (auto* e : sequence)
    {
        const auto& m = e->message;
        if (kind == wwd::lanes::pitchBend && m.isPitchWheel())
            out.emplace_back (m.getTimeStamp(), m.getPitchWheelValue());
        else if (m.isController() && m.getControllerNumber() == kind)
            out.emplace_back (m.getTimeStamp(), m.getControllerValue());
    }
    return out;
}

te::TimePosition at (double seconds) { return te::TimePosition::fromSeconds (seconds); }

class ControllersTest final : public juce::UnitTest
{
public:
    ControllersTest() : UnitTest ("Controller lanes and curves (midi-tools.md 9.4c)", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::test::TestEngine t;

        beginTest ("Our curve maths is Tracktion's: a bent segment plays what AutomationCurve plays");
        {
            auto edit = te::createEmptyEdit (t.engine, {});
            edit->ensureNumberOfAudioTracks (1);
            auto& pan = *wwd::faderOf (*te::getAudioTracks (*edit)[0])->panParam;
            const wwd::ParameterLane lane (pan);
            lane.add ({ 1.0, 0.1f, 0.3f, false });
            lane.add ({ 3.0, 0.9f, 0.0f, false });
            lane.add ({ 4.0, 0.2f, -0.4f, false });
            lane.add ({ 6.0, 0.7f, 0.0f, false });
            const auto points = lane.points();
            for (double s = 0.5; s < 6.5; s += 0.25)
                expectWithinAbsoluteError (wwd::valueAt (points, s), lane.valueAt (s), 1.0e-4f);
        }

        beginTest ("Bends past half way (9.8) still play what AutomationCurve plays, and stop at the most a line bends");
        {
            auto edit = te::createEmptyEdit (t.engine, {});
            edit->ensureNumberOfAudioTracks (1);
            auto& pan = *wwd::faderOf (*te::getAudioTracks (*edit)[0])->panParam;
            const wwd::ParameterLane lane (pan);
            lane.add ({ 1.0, 0.1f, 0.7f, false });
            lane.add ({ 3.0, 0.9f, -0.75f, false });
            lane.add ({ 4.0, 0.2f, 0.6f, false });
            lane.add ({ 6.0, 0.7f, -0.55f, false });
            lane.add ({ 7.0, 0.3f, 0.85f, false });    // falling, bent the other way
            lane.add ({ 8.0, 0.8f, -0.8f, false });    // rising, bent the other way
            lane.add ({ 9.0, 0.4f, 0.0f, false });
            const auto points = lane.points();
            expectWithinAbsoluteError (points[0].curve, 0.7f, 1.0e-6f, "past 0.5 is kept");
            for (double s = 0.5; s < 9.5; s += 0.125)
                expectWithinAbsoluteError (wwd::valueAt (points, s), lane.valueAt (s), 1.0e-4f);
            for (int i = 0; i + 1 < (int) points.size(); ++i)   // the handle where Tracktion's is
            {
                const auto ours = wwd::handleOf (lane, points, i);
                const auto theirs = pan.getCurve().getBezierHandle (i);
                expectWithinAbsoluteError (ours.time, te::toTime (theirs.time, edit->tempoSequence).inSeconds(), 1.0e-6);
                expectWithinAbsoluteError (pan.valueRange.convertFrom0to1 (ours.value), theirs.value, 1.0e-4f);
            }
            expectWithinAbsoluteError (wwd::valueAt (points, 1.2), points[0].value, 1.0e-6f, "a strong bend holds its first value a while");

            wwd::setCurve (lane, 0, 5.0f);
            expectEquals (lane.points()[0].curve, wwd::maxCurve, "a drag stops at the most");
            LaneSong s (t.engine);
            const wwd::ControllerLane mod (*s.clip, wwd::lanes::modWheel);
            mod.add ({ 1.0, 0.0f, -3.0f, false });
            mod.add ({ 2.0, 1.0f, 0.0f, false });
            expectEquals (mod.points()[0].curve, -wwd::maxCurve, "a controller lane keeps the same most");
        }

        beginTest ("A straight CC1 segment from 0 to 127 over a beat plays rising values ending at 127; a step plays one change");
        {
            LaneSong s (t.engine);
            const wwd::ControllerLane mod (*s.clip, wwd::lanes::modWheel);
            mod.add ({ 1.0, 0.0f, 0.0f, false });
            mod.add ({ 2.0, 1.0f, 0.0f, false });
            const auto values = sent (*s.clip, 1);
            expect (values.size() > 8, "a ramp, not a jump");
            for (size_t i = 1; i < values.size(); ++i)
                if (values[i].first <= 2.0 + 1.0e-9)
                    expect (values[i].second > values[i - 1].second, "rising");
            const auto end = std::find_if (values.begin(), values.end(), [] (auto& v) { return std::abs (v.first - 2.0) < 1.0e-9; });
            expect (end != values.end() && end->second == 127, "ending at 127 on the beat");
            expect (values.size() <= 66, "no more than a value every 1/64 beat");

            mod.set (0, { 1.0, 0.0f, 0.0f, true });   // the same two points, stepped
            const auto stepped = sent (*s.clip, 1);
            int changes = 0;
            for (size_t i = 1; i < stepped.size(); ++i)
                if (stepped[i].first <= 7.9 && stepped[i].second != stepped[i - 1].second)
                    ++changes;
            expectEquals (changes, 1, "a step: one value change, at the next point");
        }

        beginTest ("Each lane starts at its value at the clip's start; bend, mod and expression go back to their defaults at its end");
        {
            LaneSong s (t.engine);
            const wwd::ControllerLane bend (*s.clip, wwd::lanes::pitchBend);
            bend.add ({ 2.0, 1.0f, 0.0f, true });
            const wwd::ControllerLane sustain (*s.clip, wwd::lanes::sustain);
            sustain.add ({ 1.0, 1.0f, 0.0f, true });
            const auto bends = sent (*s.clip, wwd::lanes::pitchBend);
            expect (! bends.empty() && bends.front().first == 0.0 && bends.front().second == 16383, "the first value from the clip's start");
            expect (bends.back().first > 7.99 && bends.back().first < 8.0 && bends.back().second == 8192, "back to centre just before the end");
            const auto held = sent (*s.clip, 64);
            expect (held.back().first > 7.99 && held.back().second == 0, "sustain lifts just before the end, so no note rings on");
        }

        beginTest ("A looped clip starts each repeat at the lane's value there; nothing crosses from one repeat into the next");
        {
            LaneSong s (t.engine);
            const wwd::ControllerLane mod (*s.clip, wwd::lanes::modWheel);
            mod.add ({ 0.0, 0.0f, 0.0f, false });
            mod.add ({ 4.0, 1.0f, 0.0f, false });
            wwd::setLooping (*s.clip, true);
            wwd::setLoopBeats (*s.clip, { 0.0, 4.0 });
            const auto values = sent (*s.clip, 1);
            const auto second = std::find_if (values.begin(), values.end(), [] (auto& v) { return v.first >= 4.0 - 1.0e-9; });
            expect (second != values.end() && std::abs (second->first - 4.0) < 1.0e-9 && second->second == 0, "the second repeat starts from 0 again");
        }

        beginTest ("Points follow their bar when the tempo changes");
        {
            LaneSong s (t.engine);
            const wwd::ControllerLane mod (*s.clip, wwd::lanes::modWheel);
            mod.add ({ 0.0, 0.0f, 0.0f, true });
            mod.add ({ 4.0, 1.0f, 0.0f, true });   // bar 2
            wwd::setTempoAt (*s.edit, at (0.0), 60.0);
            const auto sequence = wwd::playbackSequence (s.clip->getSequenceLooped(), *s.clip, te::MidiList::TimeBase::seconds, false);
            const auto& tempo = s.edit->tempoSequence;
            for (auto* e : sequence)
                if (e->message.isController() && e->message.getControllerValue() == 127)
                    expectWithinAbsoluteError (e->message.getTimeStamp(), tempo.toTime (te::BeatPosition::fromBeats (4.0)).inSeconds(), 1.0e-6,
                                               "on bar 2 at the new tempo");
            expectEquals (mod.points()[1].time, 4.0);
        }

        beginTest ("Recorded dense events thin: held values, the last one and returns to centre stay");
        {
            LaneSong s (t.engine);
            auto& list = s.clip->getSequence();
            for (int i = 0; i <= 100; ++i)   // a sweep up, a value every 1/100 beat, as a controller sends it
                list.addControllerEvent (te::BeatPosition::fromBeats (i / 100.0), 1, juce::roundToInt (i * 1.27) << 7, nullptr);
            list.addControllerEvent (te::BeatPosition::fromBeats (3.0), wwd::lanes::pitchBend, 9000, nullptr);
            list.addControllerEvent (te::BeatPosition::fromBeats (3.01), wwd::lanes::pitchBend, 8192, nullptr);
            const auto removed = wwd::thinControllers (*s.clip);
            const auto points = wwd::ControllerLane (*s.clip, 1).points();
            expect (removed > 40 && points.size() < 60, "most of a sweep goes");
            expectEquals (points.front().value, 0.0f);
            expectEquals (points.back().value, 1.0f, "the last value stays");
            expect (points.front().step, "recorded data keeps its steps");
            expectEquals (wwd::ControllerLane (*s.clip, wwd::lanes::pitchBend).points().back().value, wwd::laneDefault (wwd::lanes::pitchBend),
                          "the return to centre stays");
        }

        beginTest ("Shapes: S-curve adds one middle point bent the opposite ways; Step holds the first value (a stored step on a controller lane, a point 1 ms before the next on automation); one undo step each, on both lanes");
        {
            LaneSong s (t.engine);
            const auto pan = std::make_unique<wwd::ParameterLane> (*wwd::faderOf (*s.track)->panParam);
            const auto mod = std::make_unique<wwd::ControllerLane> (*s.clip, wwd::lanes::modWheel);
            for (const wwd::CurveLane* lane : { (const wwd::CurveLane*) pan.get(), (const wwd::CurveLane*) mod.get() })
            {
                auto& undo = lane->undo();
                undo.beginNewTransaction();
                lane->add ({ 1.0, 0.2f, 0.0f, false });
                lane->add ({ 3.0, 0.8f, 0.0f, false });
                undo.beginNewTransaction();
                wwd::setShape (*lane, 0, wwd::Shape::sCurve);
                auto points = lane->points();
                expectEquals ((int) points.size(), 3);
                expectWithinAbsoluteError (points[1].time, 2.0, 1.0e-9);
                expect (points[0].curve != 0.0f && points[1].curve != 0.0f && (points[0].curve > 0.0f) != (points[1].curve > 0.0f), "opposite bends");
                expect (lane->valueAt (1.5) < 0.35f && lane->valueAt (2.5) > 0.65f, "eases out of the first value and into the second");
                undo.undo();
                expectEquals ((int) lane->points().size(), 2, "one undo step");

                undo.beginNewTransaction();
                wwd::setShape (*lane, 0, wwd::Shape::step);
                points = lane->points();
                if (lane->holdsSteps())
                {
                    expectEquals ((int) points.size(), 2, "no added point");
                    expect (points[0].step, "the segment is a stored step");
                    expectWithinAbsoluteError (lane->valueAt (2.9), 0.2f, 0.01f, "holds the first value");
                }
                else
                {
                    expectEquals ((int) points.size(), 3);
                    expectWithinAbsoluteError (points[1].time, 3.0 - 0.001, 1.0e-9);
                    expectWithinAbsoluteError (points[1].value, 0.2f, 0.01f, "holds the first value");
                }
                undo.undo();
                expectEquals ((int) lane->points().size(), 2, "one undo step");

                wwd::setShape (*lane, 0, wwd::Shape::bend);
                expect (lane->valueAt (2.0) > 0.5f + 0.02f, "Bend raises the middle");
                wwd::setShape (*lane, 0, wwd::Shape::straight);
                expectWithinAbsoluteError (lane->valueAt (2.0), 0.5f, 0.01f);
            }
        }

        beginTest ("The bend handle sits on the curve's middle and moves with the bend");
        {
            LaneSong s (t.engine);
            const wwd::ControllerLane mod (*s.clip, wwd::lanes::modWheel);
            mod.add ({ 0.0, 0.0f, 0.0f, false });
            mod.add ({ 2.0, 1.0f, 0.0f, false });
            auto handle = wwd::handleOf (mod, mod.points(), 0);
            expectWithinAbsoluteError (handle.time, 1.0, 1.0e-9);
            expectWithinAbsoluteError (handle.value, 0.5f, 0.01f);
            wwd::bendSegment (mod, 0, 0.0f, 0.3f);
            handle = wwd::handleOf (mod, mod.points(), 0);
            expect (handle.value > 0.55f, "bent up: the handle rises with the curve");
            expectWithinAbsoluteError (handle.value, mod.valueAt (handle.time), 0.01f, "on the curve");
        }

        beginTest ("A lane's points round-trip with their curves, steps, shown lanes and bend range");
        {
            const auto file = t.folder.getChildFile ("Songs/Lanes/Lanes.wwdsong");
            {
                wwd::Song song (t.engine, file);
                auto& edit = song.getEdit();
                auto* track = wwd::addMidiTrack (edit, nullptr);
                auto clip = track->insertMIDIClip ("Lead", te::TimeRange (te::TimePosition(), te::TimeDuration::fromSeconds (2.0)), nullptr);
                const wwd::ControllerLane bend (*clip, wwd::lanes::pitchBend);
                bend.add ({ 0.0, 0.5f, 0.25f, false });
                bend.add ({ 1.0, 1.0f, 0.0f, true });
                wwd::setShownLanes (*clip, { wwd::lanes::pitchBend, wwd::lanes::velocity, wwd::lanes::modWheel });
                wwd::setBendRange (*clip, 12);
                expect (song.save());
            }
            {
                wwd::Song song (t.engine, file);
                auto& clip = dynamic_cast<te::MidiClip&> (*te::getAudioTracks (song.getEdit()).getLast()->getClips()[0]);
                const auto points = wwd::ControllerLane (clip, wwd::lanes::pitchBend).points();
                expectEquals ((int) points.size(), 2);
                expectWithinAbsoluteError (points[0].curve, 0.25f, 1.0e-6f);
                expect (! points[0].step && points[1].step);
                expect (wwd::shownLanes (clip) == juce::Array<int> { wwd::lanes::pitchBend, wwd::lanes::velocity, wwd::lanes::modWheel });
                expectEquals (wwd::bendRange (clip), 12);
                expectEquals (wwd::ControllerLane (clip, wwd::lanes::pitchBend).text (1.0f), juce::String ("+12.00 st"));
            }
        }

        beginTest ("A clip that never chose shows every controller it has; recorded ones are steps, drawn ones straight");
        {
            LaneSong s (t.engine);
            expect (wwd::shownLanes (*s.clip) == juce::Array<int> { wwd::lanes::velocity });
            expect (wwd::shownLanes (*s.clip, { false, true }).isEmpty(), "Notes settings: no velocity lane by itself");
            s.clip->getSequence().addControllerEvent (te::BeatPosition::fromBeats (1.0), 11, 64 << 7, nullptr);
            wwd::ControllerLane (*s.clip, wwd::lanes::pitchBend).add ({ 0.0, 0.7f, 0.0f, false });
            expect (wwd::shownLanes (*s.clip) == juce::Array<int> { wwd::lanes::velocity, wwd::lanes::pitchBend, wwd::lanes::expression }, "in the chooser's order");
            expect (wwd::shownLanes (*s.clip, { true, false }) == juce::Array<int> { wwd::lanes::velocity }, "Notes settings: data lanes not opened by themselves");
            expect (wwd::ControllerLane (*s.clip, 11).points()[0].step);
            expect (! wwd::ControllerLane (*s.clip, wwd::lanes::pitchBend).points()[0].step);
        }

        beginTest ("A range over every row carries the points in its time: delete, copy and paste, stretch");
        {
            LaneSong s (t.engine);
            const wwd::ControllerLane mod (*s.clip, wwd::lanes::modWheel);
            for (auto [beat, value] : { std::pair { 0.5, 0.1f }, { 1.5, 0.5f }, { 4.5, 0.9f } })
                mod.add ({ beat, value, 0.0f, false });
            const auto times = [&]
            {
                juce::Array<double> out;
                for (const auto& p : mod.points())
                    out.add (p.time);
                return out;
            };

            s.edit->getUndoManager().beginNewTransaction();
            wwd::stretchControllers (*s.clip, { 0.0, 4.0 }, { 0.0, 8.0 });
            expect (times() == juce::Array<double> { 1.0, 3.0, 4.5 }, "inside doubles from the range's start; after it stays");
            s.edit->getUndoManager().undo();

            const auto copied = wwd::copyControllers (*s.clip, { 0.0, 4.0 });
            expectEquals ((int) copied.at (wwd::lanes::modWheel).points.size(), 2);
            wwd::pasteControllers (*s.clip, copied, 4.0);   // Duplicate: right after the range
            expect (times() == juce::Array<double> { 0.5, 1.5, 4.5, 5.5 }, "the copy replaces what was in its span (4.5 went)");

            wwd::deleteControllers (*s.clip, { 0.0, 4.0 });
            expect (times() == juce::Array<double> { 4.5, 5.5 });

            // A time selection moved (9.6): its points go with it and replace what was where they land.
            mod.add ({ 1.0, 0.3f, 0.0f, false });
            wwd::moveControllers (*s.clip, { 0.0, 4.0 }, 4.0);
            expect (times() == juce::Array<double> { 5.0 }, "1.0 moved to 5.0; 4.5 and 5.5 were where it landed");
        }

        beginTest ("A range's paste keeps every kind it copied (pitch bend and mod wheel together)");
        {
            LaneSong s (t.engine);
            const wwd::ControllerLane mod (*s.clip, wwd::lanes::modWheel), bend (*s.clip, wwd::lanes::pitchBend);
            mod.add ({ 1.0, 0.5f, 0.0f, false });
            bend.add ({ 2.0, 0.9f, 0.0f, false });
            wwd::pasteControllers (*s.clip, wwd::copyControllers (*s.clip, { 0.0, 4.0 }), 4.0);
            expectEquals ((int) mod.points().size(), 2, "the mod wheel's copy");
            expectEquals ((int) bend.points().size(), 2, "the bend's copy, not cleared by the mod wheel's paste");
        }

        beginTest ("Pen shapes: Line runs straight, Sine swings, Triangle and Square change once per step, Random stays between the ends");
        {
            const wwd::CurvePoints path { { 0.0, 0.2f }, { 0.6, 0.4f }, { 1.0, 0.8f } };
            auto line = wwd::penPoints (wwd::PenShape::line, path, 0.25, 1);
            expectEquals ((int) line.size(), 2);
            expect (line[0].value == 0.2f && line[1].value == 0.8f && ! line[0].step);
            auto triangle = wwd::penPoints (wwd::PenShape::triangle, path, 0.25, 1);
            expectEquals ((int) triangle.size(), 5);
            expect (triangle[1].value == 0.8f && triangle[2].value == 0.2f && ! triangle[0].step);
            auto square = wwd::penPoints (wwd::PenShape::square, path, 0.25, 1);
            expect (square[0].step && square[1].value == 0.8f);
            for (const auto& p : wwd::penPoints (wwd::PenShape::random, path, 0.25, 7))
                expect (p.value >= 0.2f && p.value <= 0.8f && p.step);
            expect (wwd::penPoints (wwd::PenShape::random, path, 0.25, 7) == wwd::penPoints (wwd::PenShape::random, path, 0.25, 7));
            expectEquals ((int) wwd::penPoints (wwd::PenShape::free, path, 0.25, 1).size(), 3);
            // The options bar shows Step width only for the shapes whose points change with it.
            const wwd::CurvePoints longPath { { 0.0, 0.2f }, { 3.0, 0.8f } };
            for (const auto& [shape, name] : wwd::penShapes())
                expect ((wwd::penPoints (shape, longPath, 0.25, 3) != wwd::penPoints (shape, longPath, 0.5, 3)) == wwd::penUsesStep (shape), name);
            auto sine = wwd::penPoints (wwd::PenShape::sine, path, 0.25, 1);
            expect (std::abs (sine[0].value - 0.2f) < 1.0e-5f && std::abs (sine[8].value - 0.8f) < 1.0e-5f && std::abs (sine[16].value - sine[0].value) < 1.0e-5f);

            LaneSong s (t.engine);
            const wwd::ControllerLane mod (*s.clip, wwd::lanes::modWheel);
            mod.add ({ 0.5, 1.0f, 0.0f, false });
            mod.add ({ 3.0, 1.0f, 0.0f, false });
            wwd::replacePoints (mod, triangle);
            expectEquals ((int) mod.points().size(), 6, "the drawing replaces the points in its span");
        }

        beginTest ("A Draw drag's preview is what it writes; a wider pen step draws fewer changes (9.5)");
        {
            const wwd::CurvePoints lane { { 0.0, 0.2f, 0.0f, false }, { 1.0, 0.4f, 0.0f, false }, { 2.0, 0.6f, 0.0f, false }, { 5.0, 0.8f, 0.0f, false } };
            const wwd::CurvePoints placed { { 0.5, 1.0f, 0.0f, false }, { 2.5, 0.0f, 0.0f, false } };
            const auto shown = wwd::replacedPoints (lane, placed);
            expectEquals ((int) shown.size(), 4);
            expect (shown[0].time == 0.0 && shown[1].time == 0.5 && shown[2].time == 2.5 && shown[3].time == 5.0);

            LaneSong s (t.engine);
            const wwd::ControllerLane written (*s.clip, wwd::lanes::modWheel);
            for (const auto& p : lane)
                written.add (p);
            wwd::replacePoints (written, placed);
            const auto after = written.points();
            expectEquals ((int) after.size(), (int) shown.size());
            for (size_t i = 0; i < after.size(); ++i)
                expectWithinAbsoluteError (after[i].time, shown[i].time, 1.0e-6);

            const wwd::CurvePoints drag { { 0.0, 0.0f, 0.0f, false }, { 4.0, 1.0f, 0.0f, false } };
            const auto fine = wwd::penPoints (wwd::PenShape::square, drag, 0.25, 1);
            const auto wide = wwd::penPoints (wwd::PenShape::square, drag, 0.5, 1);
            expect (wide.size() < fine.size() && wide.size() >= 8);
        }

        beginTest ("Pitch bend reads in semitones and snaps to centre within 3%");
        {
            LaneSong s (t.engine);
            const wwd::ControllerLane bend (*s.clip, wwd::lanes::pitchBend);
            expectEquals (bend.text (wwd::laneDefault (wwd::lanes::pitchBend)), juce::String ("0 st"));
            expectEquals (bend.text (0.0f), juce::String ("-2.00 st"));
            expectEquals (wwd::snapToCentre (wwd::lanes::pitchBend, 0.52f, 0.03f), wwd::laneDefault (wwd::lanes::pitchBend));
            expectEquals (wwd::snapToCentre (wwd::lanes::pitchBend, 0.6f, 0.03f), 0.6f);
            expectEquals (wwd::snapToCentre (wwd::lanes::modWheel, 0.01f, 0.03f), 0.01f);
            expectEquals (wwd::snapToCentre (wwd::lanes::pitchBend, 0.501f, 0.0f), 0.501f, "0: off");
            expectEquals (wwd::ControllerLane (*s.clip, wwd::lanes::sustain).text (1.0f), juce::String ("On"));
        }

        beginTest ("A lane's options: how values read and are typed, saved with the clip, undone");
        {
            LaneSong s (t.engine);
            const wwd::ControllerLane bend (*s.clip, wwd::lanes::pitchBend), mod (*s.clip, wwd::lanes::modWheel);
            expectEquals (bend.text (bend.parse ("+1").value_or (0.0f)), juce::String ("+1.00 st"));
            expectEquals (bend.parse ("-9").value_or (1.0f), 0.0f, "past the range: its end");
            expectWithinAbsoluteError (mod.parse ("64").value_or (0.0f), 64.0f / 127.0f, 1.0e-6f);
            expectWithinAbsoluteError (mod.parse ("50%").value_or (0.0f), 0.5f, 1.0e-6f);
            expect (! mod.parse ("loud").has_value());
            auto& undo = s.clip->edit.getUndoManager();
            undo.beginNewTransaction();
            wwd::setLaneOptions (*s.clip, wwd::lanes::modWheel, { false, true, wwd::LaneOptions::Values::percent });
            expect (wwd::laneOptions (*s.clip, wwd::lanes::modWheel) == wwd::LaneOptions { false, true, wwd::LaneOptions::Values::percent });
            expectEquals (mod.text (0.5f), juce::String ("50%"));
            expectWithinAbsoluteError (mod.parse ("50").value_or (0.0f), 0.5f, 1.0e-6f, "read as it's shown");
            undo.undo();
            expect (wwd::laneOptions (*s.clip, wwd::lanes::modWheel) == wwd::usualLaneOptions (wwd::lanes::modWheel));
            expect (wwd::isLaneOptionsProperty ("wwdLane1") && ! wwd::isLaneOptionsProperty ("wwdLaneOrder"), "playback follows the options, not the order");
        }

        beginTest ("A song from before 9.14 opens its controller lanes under Velocity");
        {
            LaneSong s (t.engine);
            s.clip->state.setProperty ("wwdControllerLanes", "11|1", nullptr);
            expect (wwd::shownLanes (*s.clip) == juce::Array<int> { wwd::lanes::velocity, wwd::lanes::expression, wwd::lanes::modWheel });
            wwd::setShownLanes (*s.clip, { wwd::lanes::modWheel });
            expect (wwd::shownLanes (*s.clip) == juce::Array<int> { wwd::lanes::modWheel }, "its own list from then on");
        }

        beginTest ("A MIDI file has the controllers as they play");
        {
            LaneSong s (t.engine);
            wwd::ClipNotes (*s.clip).add ({ 0, 0.0, 4.0, 60, 100 });
            const wwd::ControllerLane bend (*s.clip, wwd::lanes::pitchBend);
            bend.add ({ 0.0, wwd::laneDefault (wwd::lanes::pitchBend), 0.0f, false });
            bend.add ({ 1.0, 1.0f, 0.0f, false });
            const auto file = t.folder.getChildFile ("bend.mid");
            expect (wwd::exportMidiFile (*s.clip, file).isEmpty());
            juce::MidiFile midi;
            juce::FileInputStream in (file);
            expect (midi.readFrom (in));
            int bends = 0, top = 0;
            for (int i = 0; i < midi.getNumTracks(); ++i)
                for (auto* e : *midi.getTrack (i))
                    if (e->message.isPitchWheel())
                    {
                        ++bends;
                        top = std::max (top, e->message.getPitchWheelValue());
                    }
            expect (bends > 8, "the ramp, not just its points");
            expectEquals (top, 16383);
        }
    }
};

static ControllersTest controllersTest;
} // namespace
