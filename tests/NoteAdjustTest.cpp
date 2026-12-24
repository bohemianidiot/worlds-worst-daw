#include "engine/NoteAdjust.h"
#include "engine/Groove.h"
#include "engine/Song.h"
#include "TestEngine.h"

namespace
{
namespace te = tracktion;
using wwd::Note;
using wwd::TimeUnit;
using wwd::TimeValue;

constexpr int major = 0;

/** A 1/16 run from beat 0 on the given pitches, a step long each. */
std::vector<Note> run (std::initializer_list<int> pitches, double step = 0.25)
{
    std::vector<Note> out;
    for (const auto p : pitches)
        out.push_back ({ (wwd::NoteId) out.size() + 1, (double) out.size() * step, step, p, 100 });
    return out;
}

/** The adjustment tabs' transforms (properties-portal.md "Tests"): a fixed input and its exact output each. */
class NoteAdjustTest final : public juce::UnitTest
{
public:
    NoteAdjustTest() : UnitTest ("Notes: the adjustment tabs' transforms (properties-portal.md 9.13)", "WorldsWorstDAW") {}

    void expectStarts (const std::vector<Note>& notes, std::initializer_list<double> starts, const juce::String& what = {})
    {
        size_t i = 0;
        for (const auto s : starts)
            expectWithinAbsoluteError (notes[i++].start, s, 1.0e-6, what);
    }
    void expectLengths (const std::vector<Note>& notes, std::initializer_list<double> lengths, const juce::String& what = {})
    {
        size_t i = 0;
        for (const auto l : lengths)
            expectWithinAbsoluteError (notes[i++].length, l, 1.0e-6, what);
    }
    void expectPitches (const std::vector<Note>& notes, std::initializer_list<int> pitches, const juce::String& what = {})
    {
        size_t i = 0;
        for (const auto p : pitches)
            expectEquals (notes[i++].pitch, p, what);
    }
    void expectVelocities (const std::vector<Note>& notes, std::initializer_list<int> velocities, const juce::String& what = {})
    {
        size_t i = 0;
        for (const auto v : velocities)
            expectEquals (notes[i++].velocity, v, what);
    }

    void runTest() override
    {
        wwd::test::TestEngine t;
        auto edit = te::createEmptyEdit (t.engine, {});
        wwd::applySongDefaults (*edit);   // 120 BPM, 4/4
        const wwd::NotePlace place { edit->tempoSequence, 0.0, 0.25 };

        beginTest ("Every transform at its defaults changes nothing");
        {
            auto notes = run ({ 60, 61, 64, 67 });
            notes[1].start += 0.03;
            notes[2].length = 0.001;
            expect (wwd::quantized (notes, place, wwd::QuantizeOptions()) == notes);
            expect (wwd::humanized (notes, place, wwd::HumanizeOptions(), 7) == notes);
            expect (wwd::withVelocities (notes, place, wwd::VelocityOptions()) == notes);
            expect (wwd::withLengths (notes, place, wwd::LengthOptions()) == notes);
            expect (wwd::transposed (notes, wwd::TransposeOptions()) == notes);
        }

        beginTest ("Quantize: its own grid, typed divisions, a tuplet and swing");
        {
            const std::vector<Note> loose { { 1, 0.1, 0.5, 60, 100 }, { 2, 0.9, 0.5, 60, 100 }, { 3, 1.6, 0.5, 60, 100 } };
            wwd::QuantizeOptions o;
            o.starts = 1.0;
            expectStarts (wwd::quantized (loose, place, o), { 0.0, 1.0, 1.5 }, "the grid in use");
            o.starts = 0.5;
            expectStarts (wwd::quantized (loose, place, o), { 0.05, 0.95, 1.55 }, "half way");
            o.starts = 1.0;
            o.grid = wwd::parseGrid ("1/5");
            expectStarts (wwd::quantized (loose, place, o), { 0.0, 0.8, 1.6 }, "1/5: five to a 4/4 bar");
            o.grid = wwd::parseGrid ("5 per beat");
            expectStarts (wwd::quantized (loose, place, o), { 0.2, 1.0, 1.6 }, "fifths of a beat (half way goes later)");
            o.grid = wwd::parseGrid ("1/4");
            o.tuplet = 3;
            expectStarts (wwd::quantized (loose, place, o), { 0.0, 1.0, 5.0 / 3.0 }, "a beat in three");
            o.tuplet = 1;
            o.grid = wwd::parseGrid ("1/8");
            o.swing = 1.0;
            expectStarts (wwd::quantized (loose, place, o), { 0.0, 1.0, 1.0 + 2.0 / 3.0 }, "swing 100%: the off 8th on the triplet");
            o.swing = 0.5;
            expectStarts (wwd::quantized (loose, place, o), { 0.0, 1.0, 1.5 + 1.0 / 12.0 });
        }

        beginTest ("Quantize: catch range, leave alone, and ends staying put");
        {
            const std::vector<Note> off { { 1, 1.0 + 0.125, 0.5, 60, 100 }, { 2, 2.0 + 0.0625, 0.5, 60, 100 }, { 3, 3.02, 0.5, 60, 100 } };   // a 1/32, a 1/64 and a hair late
            wwd::QuantizeOptions o;
            o.starts = 1.0;
            o.grid = wwd::parseGrid ("1/4");
            o.catchRange = { 0.0625 };
            expectStarts (wwd::quantized (off, place, o), { 1.125, 2.0, 3.0 }, "1/64: the one a 1/32 off stays");
            o.catchRange = { 40.0, TimeUnit::milliseconds };   // 0.08 beats at 120
            expectStarts (wwd::quantized (off, place, o), { 1.125, 2.0, 3.0 });
            o.catchRange = { 0.0 };
            o.leaveAlone = { 0.03 };
            expectStarts (wwd::quantized (off, place, o), { 1.0, 2.0, 3.02 }, "already close: left");

            o.leaveAlone = { 0.0 };
            expectLengths (wwd::quantized (off, place, o), { 0.5, 0.5, 0.5 }, "lengths kept");
            o.keepLengths = false;
            expectLengths (wwd::quantized (off, place, o), { 0.625, 0.5625, 0.52 }, "ends stay: the notes stretch");
        }

        beginTest ("Quantize ends: to the nearest line by the amount, never shorter than a step");
        {
            const std::vector<Note> notes { { 1, 0.0, 0.3, 60, 100 }, { 2, 1.0, 0.05, 60, 100 } };
            wwd::QuantizeOptions o;
            o.ends = 1.0;
            const auto full = wwd::quantized (notes, place, o);
            expectLengths (full, { 0.25, 0.25 }, "a note shorter than a step becomes one step");
            expectStarts (full, { 0.0, 1.0 }, "starts stay");
            o.ends = 0.5;
            expectWithinAbsoluteError (wwd::quantized (notes, place, o)[0].length, 0.275, 1.0e-9);
        }

        beginTest ("Humanize: within its range, steady rolls, chords together, one way only, and milliseconds at two tempos");
        {
            std::vector<Note> notes;
            for (int i = 0; i < 64; ++i)
                notes.push_back ({ i + 1, 1.0 + (i / 2) * 0.25, 0.25, 60 + (i % 2) * 4, 100 });   // two-note chords
            wwd::HumanizeOptions o;
            o.timing = { 0.1 };
            o.velocity = 8;
            const auto a = wwd::humanized (notes, place, o, 42);
            expect (a == wwd::humanized (notes, place, o, 42));
            auto moved = 0;
            for (size_t i = 0; i < notes.size(); ++i)
            {
                expect (std::abs (a[i].start - notes[i].start) <= 0.1 + 1.0e-9);
                expect (std::abs (a[i].velocity - 100) <= 8);
                moved += a[i].start != notes[i].start ? 1 : 0;
                if (i % 2 == 1)
                    expectWithinAbsoluteError (a[i].start, a[i - 1].start, 1.0e-9, "a chord moves together");
            }
            expect (moved > 32);
            auto softer = o;
            softer.velocity = 0;
            expect (wwd::humanized (notes, place, softer, 42)[5].start == a[5].start, "one amount doesn't reroll another");

            auto oneWay = o;
            oneWay.length = { 50.0, TimeUnit::percentOfNote };
            oneWay.timingWays = oneWay.lengthWays = wwd::Ways::less;
            oneWay.velocityWays = wwd::Ways::more;
            for (const auto natural : { false, true })
            {
                oneWay.natural = natural;
                const auto to = wwd::humanized (notes, place, oneWay, 42);
                auto went = 0;
                for (size_t i = 0; i < notes.size(); ++i)
                {
                    expect (to[i].start <= notes[i].start && to[i].start >= notes[i].start - 0.1 - 1.0e-9, "only earlier");
                    expect (to[i].velocity >= 100 && to[i].velocity <= 108, "only louder");
                    expect (to[i].length <= 0.25 && to[i].length >= 0.125 - 1.0e-9, "only shorter");
                    went += to[i].start < notes[i].start && to[i].length < 0.25 ? 1 : 0;
                }
                expect (went > 32);
            }
            // Each note rolls from its own key, whatever the others do.
            std::vector<int> keys;
            for (int i = 0; i < 64; ++i)
                keys.push_back (1000 + i);
            auto loose = o;
            loose.keepChords = false;
            const auto all = wwd::humanized (notes, place, loose, 42, keys);
            const auto without = wwd::humanized ({ notes.begin() + 7, notes.end() }, place, loose, 42, { keys.begin() + 7, keys.end() });
            expect (std::equal (without.begin(), without.end(), all.begin() + 7), "the first seven gone: the rest roll as before");
            o.leaveOnBeat = true;
            expectEquals (wwd::humanized (notes, place, o, 42)[0].start, 1.0, "on a beat: left");
            o.leaveOnBeat = false;
            o.length = { 50.0, TimeUnit::percentOfNote };
            for (const auto& n : wwd::humanized (notes, place, o, 42))
                expect (n.length >= 0.125 - 1.0e-9 && n.length <= 0.375 + 1.0e-9);

            auto other = te::createEmptyEdit (t.engine, {});
            wwd::applySongDefaults (*other);
            other->tempoSequence.getTempo (0)->setBpm (60.0);
            wwd::HumanizeOptions ms;
            ms.timing = { 20.0, TimeUnit::milliseconds };
            const auto fast = wwd::humanized (notes, place, ms, 3), slow = wwd::humanized (notes, { other->tempoSequence }, ms, 3);
            for (size_t i = 0; i < notes.size(); ++i)   // the same time off at both tempos: half the beats at half the tempo
                expectWithinAbsoluteError (fast[i].start - notes[i].start, 2.0 * (slow[i].start - notes[i].start), 1.0e-9);
        }

        beginTest ("Velocity: add, uniformity, set all, ramps, accents and limits");
        {
            const std::vector<Note> two { { 1, 0.0, 1.0, 60, 60 }, { 2, 1.0, 1.0, 60, 100 } };   // average 80
            wwd::VelocityOptions o;
            o.uniformity = 50;
            expectVelocities (wwd::withVelocities (two, place, o), { 70, 90 });
            o.uniformity = -50;
            o.add = 10;
            expectVelocities (wwd::withVelocities (two, place, o), { 60, 120 });
            o = {};
            o.add = 64;
            expectVelocities (wwd::withVelocities (two, place, o), { 124, 127 });
            o = {};
            o.setAll = 90;
            expectVelocities (wwd::withVelocities (two, place, o), { 90, 90 });

            const auto four = run ({ 60, 62, 64, 65 }, 1.0);
            o = {};
            o.ramp = wwd::VelocityOptions::Ramp::values;
            o.from = 40;
            o.to = 100;
            expectVelocities (wwd::withVelocities (four, place, o), { 40, 60, 80, 100 }, "a crescendo in time order");
            auto backwards = four;
            std::reverse (backwards.begin(), backwards.end());
            expectVelocities (wwd::withVelocities (backwards, place, o), { 100, 80, 60, 40 }, "time order, not list order");
            o.ramp = wwd::VelocityOptions::Ramp::amounts;
            o.from = 0;
            o.to = -30;
            expectVelocities (wwd::withVelocities (four, place, o), { 100, 90, 80, 70 });

            o = {};
            o.accentEvery = wwd::parseGrid ("1 per beat");
            o.accentBy = 20;
            expectVelocities (wwd::withVelocities (run ({ 60, 60, 60, 60, 60 }), place, o), { 120, 100, 100, 100, 120 }, "on the beats");
            o.highest = 110;
            o.lowest = 105;
            expectVelocities (wwd::withVelocities (run ({ 60, 60 }), place, o), { 110, 105 }, "limits come last");
        }

        beginTest ("Length: legato with a gap, scale, set all, limits, overlaps");
        {
            const std::vector<Note> notes { { 1, 0.0, 0.25, 60, 100 }, { 2, 0.0, 0.5, 64, 100 }, { 3, 1.0, 0.25, 62, 100 }, { 4, 3.0, 0.5, 65, 100 } };
            wwd::LengthOptions o;
            o.legato = 1.0;
            expectLengths (wwd::withLengths (notes, place, o), { 1.0, 1.0, 2.0, 0.5 }, "a chord stays a chord, the last keeps its length");
            o.legato = 0.5;
            expectWithinAbsoluteError (wwd::withLengths (notes, place, o)[0].length, 0.625, 1.0e-9);
            o.legato = 0.0;
            o.gap = { -0.125 };
            expectLengths (wwd::withLengths (notes, place, o), { 0.875, 0.875, 1.875, 0.5 }, "the gap alone: legato, a 1/32 short");
            o.gap = { 50.0, TimeUnit::milliseconds };   // 0.1 beats at 120
            expectWithinAbsoluteError (wwd::withLengths (notes, place, o)[2].length, 2.1, 1.0e-9, "an overlap in ms");

            o = {};
            o.scale = 0.5;
            expectLengths (wwd::withLengths (notes, place, o), { 0.125, 0.25, 0.125, 0.25 });
            o.shortest = { 0.2 };
            o.longest = { 0.22 };
            expectLengths (wwd::withLengths (notes, place, o), { 0.2, 0.22, 0.2, 0.22 });
            o = {};
            o.setAll = TimeValue { 1.0, TimeUnit::gridSteps };
            expectLengths (wwd::withLengths (notes, place, o), { 0.25, 0.25, 0.25, 0.25 });

            const std::vector<Note> held { { 1, 0.0, 2.0, 60, 100 }, { 2, 0.5, 2.0, 64, 100 }, { 3, 1.0, 2.0, 60, 100 } };
            o = {};
            o.overlaps = wwd::LengthOptions::Overlaps::samePitch;
            expectLengths (wwd::withLengths (held, place, o), { 1.0, 2.0, 2.0 });
            o.overlaps = wwd::LengthOptions::Overlaps::anyPitch;
            expectLengths (wwd::withLengths (held, place, o), { 0.5, 0.5, 2.0 }, "one note at a time");
        }

        beginTest ("Transpose: semitones, octaves, scale steps, fit to a scale, kept within by octaves");
        {
            wwd::TransposeOptions o;
            o.steps = 3;
            o.octaves = -1;
            expectPitches (wwd::transposed (run ({ 60, 64 }), o), { 51, 55 });
            o = {};
            o.scaleSteps = true;
            o.scale = { 0, major };
            o.steps = 2;
            expectPitches (wwd::transposed (run ({ 64, 60, 71 }), o), { 67, 64, 74 }, "E and two of C major's notes is G");
            o.steps = -1;
            expectPitches (wwd::transposed (run ({ 60, 61 }), o), { 59, 60 }, "from outside the scale, its next note down");
            o.scale = {};
            expectPitches (wwd::transposed (run ({ 60 }), o), { 59 }, "no scale: semitones");

            o = {};
            o.scale = { 0, major };
            o.outside = wwd::TransposeOptions::Outside::nearest;
            expectPitches (wwd::transposed (run ({ 61, 64, 66 }), o), { 60, 64, 65 }, "C# to the nearest (the lower of two)");
            o.outside = wwd::TransposeOptions::Outside::up;
            expectPitches (wwd::transposed (run ({ 61, 66 }), o), { 62, 67 });

            o = {};
            o.within = juce::Range<int> (60, 72);
            expectPitches (wwd::transposed (run ({ 59, 72, 74, 100 }), o), { 71, 72, 62, 64 }, "wrapped by octaves");
            o = {};
            o.octaves = 4;
            expectPitches (wwd::transposed (run ({ 100 }), o), { 124 }, "never past MIDI's range");
        }

        beginTest ("Reverse: backwards in time, pitches only, beat by beat, and as a mirror image");
        {
            using What = wwd::ReverseOptions::What;
            using Within = wwd::ReverseOptions::Within;
            // A long note, then two short ones: 0, 2, 3 in a bar.
            const std::vector<Note> bar { { 1, 0.0, 2.0, 60, 50 }, { 2, 2.0, 1.0, 64, 80 }, { 3, 3.0, 0.5, 67, 110 } };
            wwd::ReverseOptions o;
            o.within = Within::bar;
            auto out = wwd::reversed (bar, place, o);
            expectStarts (out, { 3.0, 2.0, 0.0 }, "each lands where a note started");
            expectPitches (out, { 60, 64, 67 });
            o.keepStarts = false;
            expectStarts (wwd::reversed (bar, place, o), { 2.0, 1.0, 0.5 }, "a mirror image: ends become starts");
            o.keepStarts = true;

            o.what = What::pitches;
            out = wwd::reversed (bar, place, o);
            expectStarts (out, { 0.0, 2.0, 3.0 }, "the rhythm stays");
            expectLengths (out, { 2.0, 1.0, 0.5 });
            expectPitches (out, { 67, 64, 60 });
            o.what = What::velocities;
            expectVelocities (wwd::reversed (bar, place, o), { 110, 80, 50 });
            o.what = What::lengths;
            expectLengths (wwd::reversed (bar, place, o), { 0.5, 1.0, 2.0 });

            o = {};
            o.within = Within::beat;
            const auto eight = run ({ 60, 61, 62, 63, 70, 71, 72, 73 });
            expectStarts (wwd::reversed (eight, place, o), { 0.75, 0.5, 0.25, 0.0, 1.75, 1.5, 1.25, 1.0 }, "each beat in place");
            o.within = Within::each;
            o.each = { 0.5 };
            expectStarts (wwd::reversed (eight, place, o), { 0.25, 0.0, 0.75, 0.5, 1.25, 1.0, 1.75, 1.5 }, "every 1/8");
            o.within = Within::selection;
            expectStarts (wwd::reversed (eight, place, o), { 1.75, 1.5, 1.25, 1.0, 0.75, 0.5, 0.25, 0.0 });

            const std::vector<Note> chord { { 1, 0.0, 1.0, 60, 100 }, { 2, 0.0, 1.0, 64, 100 }, { 3, 1.0, 1.0, 72, 100 } };
            expectStarts (wwd::reversed (chord, place, o), { 1.0, 1.0, 0.0 }, "a chord stays a chord");
        }

        beginTest ("Mirror: round the middle, a note, in scale steps, and velocity");
        {
            using Around = wwd::MirrorOptions::Around;
            wwd::MirrorOptions o;
            expectPitches (wwd::mirrored (run ({ 60, 64, 67 }), o), { 67, 63, 60 }, "semitones: exact");
            o.around = Around::note;
            o.note = 60;
            expectPitches (wwd::mirrored (run ({ 60, 64, 67 }), o), { 60, 56, 53 });
            o.around = Around::highest;
            expectPitches (wwd::mirrored (run ({ 60, 64, 67 }), o), { 74, 70, 67 });
            o.around = Around::lowest;
            expectPitches (wwd::mirrored (run ({ 60, 64, 67 }), o), { 60, 56, 53 });

            o = {};
            o.scaleSteps = true;
            o.scale = { 0, major };
            const auto out = wwd::mirrored (run ({ 60, 62, 64, 65, 67 }), o);
            expectPitches (out, { 67, 65, 64, 62, 60 });
            for (const auto& n : wwd::mirrored (run ({ 60, 61, 63, 66, 71, 127, 0 }), o))
                expect (wwd::inScale (n.pitch, 0, major) && n.pitch >= 0 && n.pitch < 128, "stays in the scale");
            o.around = Around::root;
            expectPitches (wwd::mirrored (run ({ 60, 64, 67 }), o), { 60, 57, 53 }, "round the C nearest their middle");

            o = {};
            o.velocity = true;
            auto two = run ({ 60, 60 });
            two[0].velocity = 60;
            expectVelocities (wwd::mirrored (two, o), { 100, 60 });
        }

        beginTest ("A typed pitch reads as a name or a number");
        {
            expectEquals (wwd::parsePitch ("C4").value_or (-1), 60);
            expectEquals (wwd::parsePitch (" f#3 ").value_or (-1), 54);
            expectEquals (wwd::parsePitch ("Bb2").value_or (-1), 46);
            expectEquals (wwd::parsePitch ("b2").value_or (-1), 47);
            expectEquals (wwd::parsePitch ("C-1").value_or (-1), 0);
            expectEquals (wwd::parsePitch ("61").value_or (-1), 61);
            for (int p = 0; p < 128; ++p)
                expectEquals (wwd::parsePitch (wwd::pitchName (p)).value_or (-1), p);
            expect (! wwd::parsePitch ("H4") && ! wwd::parsePitch ("C") && ! wwd::parsePitch ("200") && ! wwd::parsePitch (""));
        }

        beginTest ("Groove: a base moves the template to another grid, Random in milliseconds, and what's taken from a clip");
        {
            const auto swing = *wwd::findGroove (*edit, "Swing 16ths");
            wwd::GrooveSettings on8 { "Swing 16ths", 100.0f };
            on8.base = 2;
            const wwd::GroovePlay play (swing, on8, 0);
            expectWithinAbsoluteError (play.start (0.5, 60), 0.5 + 1.0 / 6.0, 1.0e-9, "as Swing 8ths");
            expectWithinAbsoluteError (play.start (1.0, 60), 1.0, 1.0e-9);

            wwd::GrooveSettings loose { "Swing 16ths", 0.0f };
            loose.random = { 10.0, TimeUnit::milliseconds };
            const wwd::GroovePlay at60 (swing, loose, 7, [] (double) { return 1.0; }), at120 (swing, loose, 7, [] (double) { return 2.0; });
            for (int i = 1; i < 16; ++i)
            {
                expect (std::abs (at60.start (i, 60) - i) <= 0.01 + 1.0e-9);
                expectWithinAbsoluteError (at120.start (i, 60) - i, 2.0 * (at60.start (i, 60) - i), 1.0e-9);
            }

            auto* track = wwd::addMidiTrack (*edit, nullptr);
            auto clip = track->insertMIDIClip (te::TimeRange (te::TimePosition(), te::TimeDuration::fromSeconds (2.0)), nullptr);
            auto set = on8;
            set.random = { 12.5, TimeUnit::milliseconds };
            wwd::setGroove (*clip, set);
            expect (wwd::grooveOf (*clip) == set, "saved with the clip");
            clip->state.removeProperty ("grooveRandomTime", nullptr);
            clip->state.setProperty ("grooveRandom", 10.0f, nullptr);   // as an older song has it: 10% of a 1/16
            expectWithinAbsoluteError (wwd::grooveOf (*clip).random.amount, 0.025, 1.0e-9);

            const std::vector<Note> played { { 1, 0.0, 0.2, 60, 110 }, { 2, 0.27, 0.2, 60, 70 } };
            const auto timing = wwd::extractGroove (played, "T", wwd::GrooveTake::timing), velocity = wwd::extractGroove (played, "V", wwd::GrooveTake::velocity);
            expectWithinAbsoluteError (timing.late[1], 0.02, 1.0e-9);
            expectEquals (timing.velocity[1], 0.0);
            expectEquals (velocity.late[1], 0.0);
            expectWithinAbsoluteError (velocity.velocity[1], -20.0, 1.0e-9);
        }

        beginTest ("The arrangement's Q: the song's strength with the Quantize tab's options");
        {
            auto* track = wwd::addMidiTrack (*edit, nullptr);
            auto clip = track->insertMIDIClip (te::TimeRange (te::TimePosition(), te::TimeDuration::fromSeconds (2.0)), nullptr);
            wwd::ClipNotes source (*clip);
            source.add ({ 0, 0.4, 0.25, 60, 100 });
            source.add ({ 0, 1.01, 0.25, 62, 100 });
            auto settings = wwd::notesSettingsOf (*edit);
            settings.quantizeAmount = 0.5;
            wwd::setNotesSettings (*edit, settings);
            wwd::setGroove (*clip, { "Swing 16ths", 50.0f });
            wwd::QuantizeOptions o;
            o.grid = wwd::parseGrid ("1/8");
            o.leaveAlone = { 0.05 };
            wwd::quantizeClips (*edit, { clip.get() }, o);
            expectStarts (source.notes(), { 0.45, 1.01 });
            expect (! wwd::grooveOf (*clip).isOff(), "the groove stays on top");
            o.grooveOnTop = false;
            const auto strength = std::exchange (settings.quantizeAmount, 0.0);
            wwd::setNotesSettings (*edit, settings);
            wwd::quantizeClips (*edit, { clip.get() }, o);
            expect (! wwd::grooveOf (*clip).isOff(), "nothing went to the grid, so the feel stays");
            settings.quantizeAmount = strength;
            wwd::setNotesSettings (*edit, settings);
            wwd::quantizeClips (*edit, { clip.get() }, o);
            expect (wwd::grooveOf (*clip).isOff());
        }
    }
};

static NoteAdjustTest noteAdjustTest;
} // namespace
