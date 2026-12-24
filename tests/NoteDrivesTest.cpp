#include "engine/Beat.h"
#include "engine/Mixer.h"
#include "engine/Modulation.h"
#include "engine/NoteLayers.h"
#include "engine/Song.h"
#include "engine/SourceReading.h"
#include "TestEngine.h"

namespace
{
namespace te = tracktion;
using Values = wwd::LayerValues;

/** A track with a clip of four quarter notes at velocity 60, looped three times: 12 beats at 120 BPM. */
struct DrivenSong
{
    explicit DrivenSong (te::Engine& engine) : edit (te::createEmptyEdit (engine, {}))
    {
        wwd::applySongDefaults (*edit);
        track = wwd::addMidiTrack (*edit, nullptr);
        clip = track->insertMIDIClip (te::TimeRange (te::TimePosition(), te::TimeDuration::fromSeconds (6.0)), nullptr);
        clip->setLoopRangeBeats ({ te::BeatPosition(), te::BeatDuration::fromBeats (4.0) });
        for (int i = 0; i < 4; ++i)
            wwd::ClipNotes (*clip).add ({ 0, (double) i, 0.5, 60 + i, 60 });
    }

    std::set<wwd::NoteId> all() const
    {
        std::set<wwd::NoteId> ids;
        for (const auto& n : wwd::ClipNotes (*clip).notes())
            ids.insert (n.id);
        return ids;
    }
    /** Puts an adjustment on every note, moved by a source. */
    int put (const char* kind, Values values, std::vector<wwd::NoteDrive> drives)
    {
        wwd::NoteLayer l;
        l.kind = kind;
        l.values = std::move (values);
        l.seed = 5;
        l.drives = std::move (drives);
        return wwd::addLayer (*clip, l, all());
    }

    std::unique_ptr<te::Edit> edit;
    te::AudioTrack* track = nullptr;
    te::MidiClip::Ptr clip;
};

struct Heard { double beat; int pitch, velocity; };

/** What a clip plays: song beats, from the sequence playback gets. */
std::vector<Heard> heard (te::MidiClip& clip)
{
    std::vector<Heard> out;
    for (auto* e : wwd::playbackSequence (clip.getSequenceLooped(), clip, te::MidiList::TimeBase::beats, false))
        if (e->message.isNoteOn())
            out.push_back ({ e->message.getTimeStamp(), e->message.getNoteNumber(), e->message.getVelocity() });
    std::sort (out.begin(), out.end(), [] (auto& a, auto& b) { return a.beat != b.beat ? a.beat < b.beat : a.pitch < b.pitch; });
    return out;
}

juce::String velocities (const std::vector<Heard>& notes)
{
    juce::StringArray s;
    for (const auto& n : notes)
        s.add (juce::String (n.velocity));
    return s.joinIntoString (" ");
}

void set (const wwd::ModSource& source, const char* control, float value)
{
    for (const auto& c : source.controls())
        if (c.name == control)
            wwd::setValue (*c.param, value);
}

class NoteDrivesTest final : public juce::UnitTest
{
public:
    NoteDrivesTest() : UnitTest ("Note amounts moved by sources (modulation.md)", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::test::TestEngine t;

        beginTest ("A source read at a moment is what Tracktion's own gives a knob there: every wave, speed, tempo and metre");
        {
            auto edit = te::createEmptyEdit (t.engine, {});
            wwd::applySongDefaults (*edit);
            edit->tempoSequence.insertTempo (te::BeatPosition::fromBeats (16.0), 90.0, 0.0f);
            edit->tempoSequence.insertTimeSig (te::BeatPosition::fromBeats (16.0))->numerator = 3;
            auto& track = *te::getAudioTracks (*edit)[0];
            const auto lfo = wwd::addSource (track, wwd::SourceKind::lfo), steps = wwd::addSource (track, wwd::SourceKind::steps);
            const auto slow = wwd::addSource (track, wwd::SourceKind::lfo);
            set (slow, "Speed", (float) te::ModifierCommon::fourBars);
            const auto check = [&] (const wwd::ModSource& source, const juce::String& what)
            {
                wwd::SourceReading reading (*edit);
                auto furthest = 0.0f;
                for (int i = 0; i < 60; ++i)
                {
                    const auto at = 0.013 + i * 0.379;   // clear of a step's very edge, where rounding could fall either side
                    for (int twice = 0; twice < 2; ++twice)   // a control moved by another source has its value a round later
                    {
                        edit->updateModifierTimers (te::TimePosition::fromSeconds (at), 0);
                        for (const auto& c : source.controls())   // Tracktion does this itself once its message loop has seen the connection
                            c.param->updateFromAutomationSources (te::TimePosition::fromSeconds (at));
                    }
                    furthest = std::max (furthest, std::abs (source.level() - reading.levelAt (source, { at })));
                }
                expectLessThan (furthest, 2.0e-3f, what);
            };
            for (int wave = 0; wave <= te::LFOModifier::eightStepsDown; ++wave)
                for (const auto speed : { te::ModifierCommon::hertz, te::ModifierCommon::fourBars, te::ModifierCommon::quarterT, te::ModifierCommon::eighthD })
                {
                    set (lfo, "Wave", (float) wave);
                    set (lfo, "Speed", (float) speed);
                    set (lfo, "Rate", 1.5f);
                    set (lfo, "Start at", 0.3f);
                    set (lfo, "Goes", wave % 2 != 0 ? 1.0f : 0.0f);
                    check (lfo, "wave " + juce::String (wave) + ", speed " + juce::String ((int) speed));
                }
            for (const auto speed : { te::ModifierCommon::hertz, te::ModifierCommon::eighth, te::ModifierCommon::bar })
            {
                set (steps, "Speed", (float) speed);
                set (steps, "Step length", (float) speed);
                set (steps, "Steps", 7.0f);
                check (steps, "steps, " + juce::String ((int) speed));
            }
            set (lfo, "Wave", (float) te::LFOModifier::waveSine);
            set (lfo, "Start at", 0.4f);
            wwd::modulate (slow, *dynamic_cast<te::LFOModifier&> (*lfo.modifier).phaseParam, 0.3f);
            check (lfo, "moved by another source");
        }

        beginTest ("Random is the same every time, stays in its range, and is another roll for another source");
        {
            auto edit = te::createEmptyEdit (t.engine, {});
            wwd::applySongDefaults (*edit);
            auto& track = *te::getAudioTracks (*edit)[0];
            const auto a = wwd::addSource (track, wwd::SourceKind::random), b = wwd::addSource (track, wwd::SourceKind::random);
            const auto levels = [&edit] (const wwd::ModSource& source)
            {
                wwd::SourceReading reading (*edit);
                std::vector<float> all;
                for (int i = 0; i < 200; ++i)
                    all.push_back (reading.levelAt (source, { i * 0.25 }));
                return all;
            };
            const auto first = levels (a);
            expect (first == levels (a));
            expect (first != levels (b));
            const auto [low, high] = std::minmax_element (first.begin(), first.end());
            expect (*low >= -1.0f && *high <= 1.0f && *low < -0.5f && *high > 0.5f, juce::String (*low) + " to " + juce::String (*high));
            set (a, "Jump", 0.1f);
            const auto careful = levels (a);
            for (size_t i = 1; i < careful.size(); ++i)
                expect (std::abs (careful[i] - careful[i - 1]) <= 0.1001f);
        }

        beginTest ("An LFO on Velocity: Add: each pass of the loop at its own place, drawn as played; the clip holds the undriven notes");
        {
            DrivenSong s (t.engine);
            const auto lfo = wwd::addSource (*s.track, wwd::SourceKind::lfo);
            set (lfo, "Wave", (float) te::LFOModifier::waveSawUp);
            set (lfo, "Speed", (float) te::ModifierCommon::fourBars);
            set (lfo, "Goes", 0.0f);
            s.put ("velocity", { { "add", 10.0 } }, { { lfo.id(), "add", 0.25f } });
            // 60 + 10 + a quarter of 254, times how far through four bars.
            expectEquals (velocities (heard (*s.clip)), juce::String ("70 74 78 82 86 90 94 98 102 106 110 114"));
            const auto drawn = wwd::playedNotes (*s.clip);
            const auto played = heard (*s.clip);
            expectEquals (drawn.size(), played.size());
            for (size_t i = 0; i < std::min (drawn.size(), played.size()); ++i)
                expect (drawn[i].velocity == played[i].velocity && std::abs (drawn[i].start - played[i].beat) < 1.0e-6 && drawn[i].pitch == played[i].pitch);
            for (const auto& n : wwd::ClipNotes (*s.clip).notes())
                expectEquals (n.velocity, 70);
        }

        beginTest ("Humanize's Timing and Transpose's steps driven: starts and pitches differ pass by pass, and agree everywhere");
        {
            DrivenSong s (t.engine);
            const auto lfo = wwd::addSource (*s.track, wwd::SourceKind::lfo), random = wwd::addSource (*s.track, wwd::SourceKind::random);
            set (lfo, "Speed", (float) te::ModifierCommon::fourBars);
            set (lfo, "Goes", 0.0f);
            s.put ("humanize", { { "timing", 0.0 }, { "velocity", 0.0 }, { "length", 0.0 }, { "length.unit", 3.0 } }, { { lfo.id(), "timing", 0.5f } });
            s.put ("transpose", { { "steps", 0.0 } }, { { random.id(), "steps", 0.25f } });
            const auto played = heard (*s.clip);
            auto drawn = wwd::playedNotes (*s.clip);
            std::sort (drawn.begin(), drawn.end(), [] (auto& a, auto& b) { return a.start != b.start ? a.start < b.start : a.pitch < b.pitch; });
            expectEquals (drawn.size(), played.size());
            auto late = 0, moved = 0;
            for (size_t i = 0; i < std::min (drawn.size(), played.size()); ++i)
            {
                expectWithinAbsoluteError (drawn[i].start, std::max (0.0, played[i].beat), 1.0e-6);
                expectEquals (drawn[i].pitch, played[i].pitch);
                late += std::abs (played[i].beat - std::round (played[i].beat)) > 1.0e-3 ? 1 : 0;
                moved += played[i].pitch != 60 + juce::roundToInt (played[i].beat) % 4 ? 1 : 0;
            }
            expectGreaterThan (late, 6);
            expectGreaterThan (moved, 6);
        }

        beginTest ("The groove's Amount driven: late by as much as the source says at each note");
        {
            DrivenSong s (t.engine);
            wwd::ClipNotes (*s.clip).add ({ 0, 0.5, 0.25, 72, 60 });   // on the off 8th
            wwd::setGroove (*s.clip, { "Swing 8ths", 0.0f });
            const auto macro = wwd::addSource (*s.track, wwd::SourceKind::macro);
            auto& curve = macro.macro->getCurve();
            curve.addPoint (te::TimePosition(), 0.0f, 0.0f);
            curve.addPoint (te::TimePosition::fromSeconds (8.0), 1.0f, 0.0f);
            wwd::setGrooveDrives (*s.clip, { { macro.id(), "amount", 1.0f } });
            std::vector<double> late;
            for (const auto& n : heard (*s.clip))
                if (n.pitch == 72)
                    late.push_back (n.beat - std::floor (n.beat) - 0.5);
            expectEquals ((int) late.size(), 3);
            for (size_t i = 0; i < late.size(); ++i)   // the lane's value where the note starts, of a third of an 8th
                expectWithinAbsoluteError (late[i], (0.25 + (double) i * 2.0) / 8.0 * (0.5 / 3.0), 1.0e-4);
        }

        beginTest ("A chord reads its source once; Keys goes by each note's own key; a Follower gives nothing");
        {
            DrivenSong s (t.engine);
            wwd::ClipNotes (*s.clip).add ({ 0, 1.02, 0.5, 72, 60 });
            const auto lfo = wwd::addSource (*s.track, wwd::SourceKind::lfo);
            set (lfo, "Wave", (float) te::LFOModifier::waveSawUp);
            const auto id = s.put ("velocity", { { "add", 0.0 } }, { { lfo.id(), "add", 0.25f } });
            const auto chord = heard (*s.clip);
            expectEquals (chord[1].velocity, chord[2].velocity);

            const auto keys = wwd::addSource (*s.track, wwd::SourceKind::keys);
            auto layer = wwd::layersOf (*s.clip)[0];
            layer.drives = { { keys.id(), "add", 0.25f } };
            wwd::changeLayer (*s.clip, layer);
            expectEquals (wwd::layersOf (*s.clip)[0].id, id);
            const auto by = heard (*s.clip);
            expect (by[0].velocity < by[1].velocity && by[1].velocity < by[2].velocity && by[0].velocity == by[5].velocity, velocities (by));

            const auto follower = wwd::addSource (*s.track, wwd::SourceKind::follower);
            layer.drives = { { follower.id(), "add", 0.25f } };
            wwd::changeLayer (*s.clip, layer);
            for (const auto& n : heard (*s.clip))
                expectEquals (n.velocity, 60);
        }

        beginTest ("Order: what comes after a driven adjustment works on what it made; off plays as set; undo and a save keep it");
        {
            DrivenSong s (t.engine);
            const auto macro = wwd::addSource (*s.track, wwd::SourceKind::macro);
            wwd::setValue (*macro.macro, 1.0f);
            s.put ("velocity", { { "add", 0.0 } }, { { macro.id(), "add", 0.25f } });   // + 64: 124
            const auto limit = s.put ("velocity", { { "highest", 100.0 }, { "lowest", 1.0 } }, {});
            expectEquals (heard (*s.clip)[0].velocity, 100);
            auto layers = wwd::layersOf (*s.clip);
            layers[0].on = false;
            s.edit->getUndoManager().beginNewTransaction();
            wwd::changeLayer (*s.clip, layers[0]);
            expectEquals (heard (*s.clip)[0].velocity, 60);
            s.edit->undo();
            expectEquals (heard (*s.clip)[0].velocity, 100);
            wwd::removeLayer (*s.clip, limit);
            expectEquals (heard (*s.clip)[0].velocity, 124);

            s.edit->flushState();
            auto again = te::Edit::createEdit ({ t.engine, s.edit->state.createCopy(), te::ProjectItemID::createNewID (0) });
            auto* clip = dynamic_cast<te::MidiClip*> (te::getAudioTracks (*again)[te::getAudioTracks (*s.edit).indexOf (s.track)]->getClips()[0]);
            expect (clip != nullptr && velocities (heard (*clip)) == velocities (heard (*s.clip)), "the song opened again");
        }

        beginTest ("A clip in its own time plays every pass alike, wherever it is, with controls as they're set");
        {
            DrivenSong s (t.engine);
            const auto lfo = wwd::addSource (*s.track, wwd::SourceKind::lfo);
            set (lfo, "Wave", (float) te::LFOModifier::waveSawUp);
            set (lfo, "Speed", (float) te::ModifierCommon::fourBars);
            set (lfo, "Goes", 0.0f);
            s.put ("velocity", { { "add", 0.0 } }, { { lfo.id(), "add", 0.25f } });
            wwd::setKeepsOwnTime (*s.clip, true);
            expectEquals (velocities (heard (*s.clip)), juce::String ("60 64 68 72 60 64 68 72 60 64 68 72"));
            s.clip->setStart (te::TimePosition::fromSeconds (4.0), false, true);
            expectEquals (velocities (heard (*s.clip)), juce::String ("60 64 68 72 60 64 68 72 60 64 68 72"));
        }

        beginTest ("A thousand notes over 32 passes are ready quickly");
        {
            DrivenSong s (t.engine);
            s.clip->setEnd (te::TimePosition::fromSeconds (64.0), false);
                    for (int i = 0; i < 28; ++i)   // 32 in each of 32 passes: 1,024 played
                wwd::ClipNotes (*s.clip).add ({ 0, i * 4.0 / 28.0, 0.1, 40 + i, 60 });
            const auto random = wwd::addSource (*s.track, wwd::SourceKind::random);
            s.put ("velocity", { { "add", 0.0 } }, { { random.id(), "add", 0.25f } });
            const auto from = juce::Time::getMillisecondCounterHiRes();
            const auto count = heard (*s.clip).size();
            const auto took = juce::Time::getMillisecondCounterHiRes() - from;
            expectEquals ((int) count, 32 * 32);
            logMessage ("1,024 driven notes prepared in " + juce::String (took, 1) + " ms");
            expectLessThan (took, 3000.0);   // a Debug build on a busy machine
        }
    }
};

NoteDrivesTest noteDrivesTest;
} // namespace
