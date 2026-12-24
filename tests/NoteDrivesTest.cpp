#include "engine/Beat.h"
#include "engine/Bounce.h"
#include "engine/Editing.h"
#include "engine/Devices.h"
#include "engine/FollowActions.h"
#include "engine/Instruments.h"
#include "engine/Mixer.h"
#include "engine/Modulation.h"
#include "engine/NoteLayers.h"
#include "engine/Session.h"
#include "engine/Song.h"
#include "engine/SourceReading.h"
#include "engine/SongParts.h"
#include "engine/Takes.h"
#include "engine/Tracks.h"
#include "PluginCheck.h"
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
            const auto lfo = wwd::addSource (*s.track, wwd::SourceKind::lfo);   // not Random: it rolls anew for each song, so how many move would too
            set (lfo, "Wave", (float) te::LFOModifier::waveSawUp);
            set (lfo, "Speed", (float) te::ModifierCommon::fourBars);
            set (lfo, "Goes", 0.0f);
            s.put ("humanize", { { "timing", 0.0 }, { "velocity", 0.0 }, { "length", 0.0 }, { "length.unit", 3.0 } }, { { lfo.id(), "timing", 0.5f } });
            s.put ("transpose", { { "steps", 0.0 } }, { { lfo.id(), "steps", 0.25f } });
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
            expectGreaterThan (late, 2);   // each note's roll is chance, and one can be next to nothing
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

        beginTest ("A driven note at the loop's end: as long as it's driven to, and never past the end");
        {
            DrivenSong s (t.engine);
            wwd::ClipNotes (*s.clip).add ({ 0, 3.75, 1.0, 72, 60 });
            const auto macro = wwd::addSource (*s.track, wwd::SourceKind::macro);
            wwd::setValue (*macro.macro, 1.0f);
            const auto lengthNow = [&s]
            {
                for (const auto& n : wwd::playedNotes (*s.clip))
                    if (n.pitch == 72)
                        return n.end - n.start;
                return 0.0;
            };
            const auto id = s.put ("length", { { "scale", 100.0 } }, { { macro.id(), "scale", -80.0f / 390.0f } });   // to 20%
            expectWithinAbsoluteError (lengthNow(), 0.2, 1.0e-3);
            auto layer = wwd::layersOf (*s.clip)[0];
            for (const auto by : { -50.0f / 390.0f, 100.0f / 390.0f })   // half as long, and twice
            {
                layer.drives[0].by = by;
                wwd::changeLayer (*s.clip, layer);
                expectWithinAbsoluteError (lengthNow(), 0.25, 1.0e-3);
            }
            expectEquals (layer.id, id);
        }

        beginTest ("A source removed lets its note amounts go; sent to Main and back it takes them; undo brings them back");
        {
            DrivenSong s (t.engine);
            const auto macro = wwd::addSource (*s.track, wwd::SourceKind::macro);
            wwd::setValue (*macro.macro, 1.0f);
            s.put ("velocity", { { "add", 0.0 } }, { { macro.id(), "add", 0.25f } });
            wwd::setGroove (*s.clip, { "Swing 8ths", 10.0f });
            wwd::setGrooveDrives (*s.clip, { { macro.id(), "amount", 0.5f } });
            expectEquals ((int) wwd::notesDrivenBy (*s.edit, macro.id()).size(), 2);
            const auto before = velocities (heard (*s.clip));

            const auto onMain = wwd::moveSource (macro, *s.edit->getMasterTrack());
            expectEquals ((int) wwd::notesDrivenBy (*s.edit, onMain.id()).size(), 2);
            expectEquals (velocities (heard (*s.clip)), before);
            auto& other = *wwd::addMidiTrack (*s.edit, nullptr);
            expect (wwd::canMoveSource (onMain, *s.track) && ! wwd::canMoveSource (onMain, other), "back only to the track whose notes it moves");
            const auto back = wwd::moveSource (onMain, *s.track);
            expectEquals (velocities (heard (*s.clip)), before);

            s.edit->getUndoManager().beginNewTransaction();
            wwd::removeSource (back);
            expect (! wwd::hasDrives (*s.clip));
            expectEquals (heard (*s.clip)[0].velocity, 60);
            s.edit->undo();
            expect (wwd::hasDrives (*s.clip));
            expectEquals (velocities (heard (*s.clip)), before);
        }

        for (const juce::String put : { "under a freeze", "in a take", "in another variation" })
        {
            beginTest ("Notes put away " + put + " follow their source too: to Main and back, removed, undone, copied with the track");
            const auto file = t.folder.getChildFile ("frozen.wav");
            wwd::test::writeTone (file);
            DrivenSong s (t.engine);
            const auto macro = wwd::addSource (*s.track, wwd::SourceKind::macro);
            wwd::setValue (*macro.macro, 1.0f);
            s.put ("velocity", { { "add", 0.0 } }, { { macro.id(), "add", 0.25f } });
            const auto clipOn = [] (te::AudioTrack& track) -> te::MidiClip& { return *dynamic_cast<te::MidiClip*> (track.getClips()[0]); };
            const auto playing = [&] (te::AudioTrack& track) { return velocities (heard (clipOn (track))); };
            const auto before = playing (*s.track);
            const auto free = [&]   // the one that plays meanwhile is driven by nothing
            {
                auto layer = wwd::layersOf (clipOn (*s.track))[0];
                layer.drives.clear();
                wwd::changeLayer (clipOn (*s.track), layer);
            };
            if (put == "under a freeze")
                wwd::freeze (*s.track, file, te::TimePosition());
            else if (put == "in a take")
            {
                wwd::takes::keep (*s.track, clipOn (*s.track).state);
                free();
            }
            else
            {
                wwd::showVariation (clipOn (*s.track), 1);
                free();
            }
            const auto bringBack = [&] (te::AudioTrack& track)
            {
                if (put == "under a freeze")
                    wwd::unfreeze (track);
                else if (put == "in a take")
                    wwd::takes::useAll (track, wwd::takes::lanesOf (track)[0]);
                else
                    wwd::showVariation (clipOn (track), 0);
            };
            s.clip = nullptr;
            auto& undo = s.edit->getUndoManager();
            const auto looked = [&] (te::AudioTrack& track)   // brought back, and put away again
            {
                undo.beginNewTransaction();
                bringBack (track);
                const auto got = playing (track);
                s.edit->undo();
                return got;
            };
            expectEquals (looked (*s.track), before);
            undo.beginNewTransaction();
            const auto onMain = wwd::moveSource (macro, *s.edit->getMasterTrack());
            expectEquals (looked (*s.track), before, "on Main");
            expect (! wwd::canMoveSource (onMain, *wwd::addMidiTrack (*s.edit, nullptr)), "not to a track whose notes it doesn't move");
            undo.beginNewTransaction();
            const auto back = wwd::moveSource (onMain, *s.track);
            expect ((bool) back);
            expectEquals (looked (*s.track), before, "back on its track");

            auto* copy = dynamic_cast<te::AudioTrack*> (s.edit->copyTrack (s.track, te::TrackInsertPoint (*s.track, false)).get());
            const auto its = wwd::sourcesOf (*copy);
            expectEquals ((int) its.size(), 1);
            wwd::setValue (*its[0].macro, 0.0f);   // the copy goes by its own
            expectEquals (looked (*copy), juce::String ("60 60 60 60 60 60 60 60 60 60 60 60"));

            undo.beginNewTransaction();
            wwd::removeSource (back);
            expect (wwd::drivingSources (s.track->state).empty(), "let go");
            s.edit->undo();
            expectEquals (looked (*s.track), before, "undone");
        }

        beginTest ("Permanent: the notes stay as that pass has them, and nothing moves them any more; the groove the same");
        {
            for (const auto groove : { false, true })
            {
                DrivenSong s (t.engine);
                const auto lfo = wwd::addSource (*s.track, wwd::SourceKind::lfo);
                set (lfo, "Wave", (float) te::LFOModifier::waveSawUp);
                set (lfo, "Speed", (float) te::ModifierCommon::fourBars);
                set (lfo, "Goes", 0.0f);
                s.put ("velocity", { { "add", 10.0 } }, { { lfo.id(), "add", 0.25f } });
                if (groove)
                {
                    wwd::setGroove (*s.clip, { "Swing 8ths", 0.0f });
                    wwd::setGrooveDrives (*s.clip, { { lfo.id(), "amount", 1.0f } });
                    wwd::commitGroove (*s.clip, 1);
                }
                else
                    wwd::makePermanent (*s.clip, wwd::layersOf (*s.clip)[0].id, 1);
                expect (! wwd::hasDrives (*s.clip) && wwd::layersOf (*s.clip).empty());
                expectEquals (velocities (heard (*s.clip)), juce::String ("86 90 94 98 86 90 94 98 86 90 94 98"));
            }
        }

        beginTest ("A note a source moves over the loop's end sounds at the top of the next round, and still does once it's permanent");
        for (const bool one : { true, false })
        {
            DrivenSong s (t.engine);
            const auto late = wwd::ClipNotes (*s.clip).add ({ 0, 3.6, 0.25, 72, 60 });
            const auto macro = wwd::addSource (*s.track, wwd::SourceKind::macro);
            wwd::setValue (*macro.macro, 1.0f);
            wwd::NoteLayer l;
            l.kind = "quantize";
            l.values = { { "starts", 0.0 } };
            l.gridStep = 1.0;
            l.drives = { { macro.id(), "starts", 1.0f } };
            wwd::addLayer (*s.clip, l, { late });
            const auto starts = [&s]
            {
                juce::StringArray at;
                for (const auto& n : heard (*s.clip))
                    if (n.pitch == 72)
                        at.add (juce::String (n.beat, 2));
                return at.joinIntoString (" ");
            };
            expectEquals (starts(), juce::String ("4.00 8.00"));
            one ? wwd::makePermanent (*s.clip, wwd::layersOf (*s.clip)[0].id, 0) : wwd::makeAllPermanent (*s.clip, 0);
            expectEquals (starts(), juce::String ("0.00 4.00 8.00"));
        }

        beginTest ("Copying, deleting and bringing tracks and clips: what drives the notes comes, stays or goes with them");
        {
            DrivenSong s (t.engine);
            const auto macro = wwd::addSource (*s.track, wwd::SourceKind::macro), onMain = wwd::addSource (*s.edit->getMasterTrack(), wwd::SourceKind::lfo);
            wwd::setValue (*macro.macro, 1.0f);
            s.put ("velocity", { { "add", 0.0 } }, { { macro.id(), "add", 0.25f }, { onMain.id(), "add", 0.1f } });

            const auto copy = s.edit->copyTrack (s.track, te::TrackInsertPoint (*s.track, false));
            auto* copied = dynamic_cast<te::MidiClip*> (dynamic_cast<te::AudioTrack*> (copy.get())->getClips()[0]);
            const auto its = wwd::layersOf (*copied)[0].drives;
            const auto theirs = wwd::sourcesOf (*copied->getTrack());
            expect (its.size() == 2 && theirs.size() == 1 && its[0].source == theirs[0].id() && its[0].source != macro.id(), "the copy follows its own source");
            expect (its.size() == 2 && its[1].source == onMain.id(), "and Main's");

            // A clip on another track keeps its source, until that source's track is deleted.
            wwd::ClipClipboard clipboard;
            clipboard.copy (juce::Array<te::Clip*> { s.clip.get() });
            auto& other = *wwd::addMidiTrack (*s.edit, nullptr);
            auto* pasted = dynamic_cast<te::MidiClip*> (clipboard.paste (*s.edit, other, te::TimePosition())[0]);
            expectEquals (velocities (heard (*pasted)), velocities (heard (*s.clip)));

            // In another song it lets go of them.
            DrivenSong elsewhere (t.engine);
            auto* there = dynamic_cast<te::MidiClip*> (clipboard.paste (*elsewhere.edit, *wwd::addMidiTrack (*elsewhere.edit, nullptr), te::TimePosition())[0]);
            expect (there != nullptr && ! wwd::hasDrives (*there) && wwd::layersOf (*there).size() == 1);

            wwd::deleteTrack (*s.track);
            const auto left = wwd::layersOf (*pasted)[0].drives;
            expect (left.size() == 1 && left[0].source == onMain.id(), "deleting the track let go of what its source moved elsewhere");
            s.edit->undo();
            expectEquals ((int) wwd::layersOf (*pasted)[0].drives.size(), 2);

            // A whole track from another song brings Main's sources that drive its notes, and only those.
            const auto file = t.folder.getChildFile ("From").getChildFile ("From.wwdsong");
            {
                wwd::Song from (t.engine, file);
                auto& e = from.getEdit();
                auto clip = te::getAudioTracks (e).getFirst()->insertMIDIClip (te::TimeRange (te::TimePosition(), te::TimeDuration::fromSeconds (2.0)), nullptr);
                const auto id = wwd::ClipNotes (*clip).add ({ 0, 0.0, 0.5, 60, 60 });
                const auto lfo = wwd::addSource (*e.getMasterTrack(), wwd::SourceKind::lfo);
                wwd::addSource (*e.getMasterTrack(), wwd::SourceKind::random);
                wwd::NoteLayer l;
                l.kind = "velocity";
                l.values = { { "add", 10.0 } };
                l.drives = { { lfo.id(), "add", 0.25f } };
                wwd::addLayer (*clip, l, { id });
                expect (from.save());
            }
            const auto part = wwd::listSong (t.engine, wwd::readSong (t.engine, file), file).tracks[0].part;
            juce::String problem;
            const auto brought = wwd::bringTracks (*elsewhere.edit, part, problem);
            expectEquals (problem, juce::String());
            const auto came = wwd::sourcesOf (*elsewhere.edit->getMasterTrack());
            expectEquals ((int) came.size(), 1);
            const auto drives = brought.isEmpty() ? std::vector<wwd::NoteDrive>() : wwd::layersOf (*dynamic_cast<te::MidiClip*> (brought[0]->getClips()[0]))[0].drives;
            expect (drives.size() == 1 && came.size() == 1 && drives[0].source == came[0].id());

            // One driven by another track's source, brought without it, lets go.
            {
                wwd::Song from (t.engine, file);
                auto& e = from.getEdit();
                const auto theirMacro = wwd::addSource (*wwd::addMidiTrack (e, nullptr), wwd::SourceKind::macro);
                auto* clip = dynamic_cast<te::MidiClip*> (te::getAudioTracks (e).getFirst()->getClips()[0]);
                auto l = wwd::layersOf (*clip)[0];
                l.drives = { { theirMacro.id(), "add", 0.25f } };
                wwd::changeLayer (*clip, l);
                expect (from.save());
            }
            const auto alone = wwd::bringTracks (*elsewhere.edit, wwd::listSong (t.engine, wwd::readSong (t.engine, file), file).tracks[0].part, problem);
            expect (! alone.isEmpty() && ! wwd::hasDrives (*dynamic_cast<te::MidiClip*> (alone[0]->getClips()[0])));
        }

        beginTest ("A driven clip pasted from another saved song lets go of its sources; in its own song, closed and opened again, it keeps those still there");
        {
            const auto fileOf = [&] (const char* name) { return t.folder.getChildFile (name).getChildFile (juce::String (name) + ".wwdsong"); };
            wwd::ClipClipboard clipboard;
            const auto make = [&] (const juce::File& file, bool copy)
            {
                wwd::Song song (t.engine, file);
                auto& track = *wwd::addMidiTrack (song.getEdit(), nullptr);
                const auto macro = wwd::addSource (track, wwd::SourceKind::macro);
                auto clip = track.insertMIDIClip (te::TimeRange (te::TimePosition(), te::TimeDuration::fromSeconds (2.0)), nullptr);
                wwd::setGroove (*clip, { "Swing 8ths", 50.0f });
                wwd::setGrooveDrives (*clip, { { macro.id(), "amount", 0.5f } });
                expect (song.save());
                if (copy)
                    clipboard.copy (juce::Array<te::Clip*> { clip.get() });
                return macro.id();
            };
            const auto id = make (fileOf ("One"), true);
            expectEquals (make (fileOf ("Two"), false), id, "the same number in both, or this shows nothing");
            const auto pasteIn = [&] (const char* name, bool without)
            {
                wwd::Song song (t.engine, fileOf (name));
                auto& track = *te::getAudioTracks (song.getEdit()).getLast();
                if (without)
                    wwd::removeSource (wwd::findSource (song.getEdit(), id));
                const auto made = clipboard.paste (song.getEdit(), track, te::TimePosition::fromSeconds (8.0));
                expectEquals (made.size(), 1);
                return ! made.isEmpty() && wwd::hasDrives (*dynamic_cast<te::MidiClip*> (made[0]));
            };
            expect (! pasteIn ("Two", false), "another song");
            expect (pasteIn ("One", false), "its own");
            expect (! pasteIn ("One", true), "its own, the source gone");
            {
                wwd::Song song (t.engine, fileOf ("One"));
                wwd::removeSource (wwd::findSource (song.getEdit(), id));
                for (auto* clip : te::getAudioTracks (song.getEdit()).getLast()->getClips())   // so the source had the highest number
                    te::Clip::Ptr (clip)->removeFromParent();
                expect (song.save());
            }
            {
                wwd::Song song (t.engine, fileOf ("One"));
                expectEquals (wwd::addSource (*te::getAudioTracks (song.getEdit()).getLast(), wwd::SourceKind::macro).id(), id, "the number comes round again, or this shows nothing");
                expect (song.save());
            }
            expect (! pasteIn ("One", false), "its own, and another source with the old one's number");
        }

        beginTest ("Turning what drives the notes is noticed, once; a lane or a source moving it isn't, nor anything else");
        {
            DrivenSong s (t.engine);
            const auto macro = wwd::addSource (*s.track, wwd::SourceKind::macro), other = wwd::addSource (*s.track, wwd::SourceKind::macro),
                       lfo = wwd::addSource (*s.track, wwd::SourceKind::lfo), steps = wwd::addSource (*s.track, wwd::SourceKind::steps);
            wwd::DriveWatcher watcher (*s.edit);
            const auto turned = [&] { const auto once = watcher.changed(); expect (! watcher.changed(), "once"); return once; };
            wwd::setValue (*macro.macro, 0.3f);
            expect (! turned(), "nothing is driven");
            s.put ("velocity", { { "add", 0.0 } }, { { macro.id(), "add", 0.5f }, { steps.id(), "add", 0.1f } });
            expect (! turned(), "a new drive is heard by itself");
            wwd::setValue (*macro.macro, 0.6f);
            expect (turned(), "the macro");
            wwd::setValue (*other.macro, 0.6f);
            expect (! turned(), "another macro");
            wwd::modulate (lfo, *macro.macro, 0.2f);
            expect (turned(), "a source on it");
            set (lfo, "Speed", (float) te::ModifierCommon::fourBars);
            expect (turned(), "that source's speed");
            wwd::setAmount (wwd::modulationsOf (*macro.macro).front(), 0.4f);
            expect (turned(), "how far it goes");
            dynamic_cast<te::StepModifier&> (*steps.modifier).setStep (2, 0.7f);
            expect (turned(), "a step");
            macro.macro->getCurve().addPoint (te::TimePosition::fromSeconds (1.0), 0.2f, 0.0f);
            macro.macro->getCurve().addPoint (te::TimePosition::fromSeconds (2.0), 0.9f, 0.0f);
            expect (turned(), "its lane");
            macro.macro->updateToFollowCurve (te::TimePosition::fromSeconds (1.5));
            expect (! turned(), "the lane playing");
            macro.macro->setParameter (0.15f, juce::dontSendNotification);
            expect (! turned(), "the macro by hand: the notes go by its lane");
            wwd::setKeepsOwnTime (*s.clip, true);
            expect (! turned(), "heard by itself");
            macro.macro->setParameter (0.45f, juce::dontSendNotification);
            expect (turned(), "in its own time the clip goes by where it's set");
            wwd::setKeepsOwnTime (*s.clip, false);
            expect (! turned());
            s.edit->tempoSequence.getTempos()[0]->setBpm (90.0);
            expect (turned(), "the tempo");
            s.track->setName ("Hats");
            expect (! turned(), "a name");
            wwd::setValue (*macro.macro, 0.1f);
            wwd::removeSource (macro);
            wwd::removeSource (steps);
            expect (! turned(), "nothing drives them any more");
        }

        beginTest ("Turned while it plays: the held note sounds on, with no gap and no click");
        {
            const auto played = [&] (bool turns)
            {
                DrivenSong s (t.engine);
                auto synth = s.edit->getPluginCache().createNewPlugin (wwd::SynthPlugin::xmlTypeName, {});
                wwd::insertDevice (*s.track, synth);
                auto& device = dynamic_cast<wwd::SynthPlugin&> (*synth);
                device.wave1->setParameter (0.0f, juce::sendNotificationSync);   // one plain sine, so any jump shows
                device.level2->setParameter (0.0f, juce::sendNotificationSync);
                for (const auto& n : wwd::ClipNotes (*s.clip).notes())
                    wwd::ClipNotes (*s.clip).remove ({ n.id });
                wwd::ClipNotes (*s.clip).add ({ 0, 0.0, 4.0, 60, 100 });
                const auto macro = wwd::addSource (*s.track, wwd::SourceKind::macro);
                s.put ("velocity", { { "add", 0.0 } }, { { macro.id(), "add", 0.25f } });
                wwd::DriveWatcher watcher (*s.edit);
                watcher.changed();   // the new drive itself
                te::HostedAudioDeviceInterface::Parameters params;
                params.sampleRate = 48000.0;
                params.blockSize = 256;
                auto player = te::test_utilities::createEnginePlayer (*s.edit, params);
                pumpMessages (500);   // the song hears of its new output, which stops playback, before it plays
                s.edit->getTransport().setPosition (te::TimePosition());
                s.edit->getTransport().play (false);
                for (int i = 0; i < 16; ++i)   // 1.6 s of the note's 2
                {
                    if (turns && i > 3)
                    {
                        wwd::setValue (*macro.macro, (float) (i % 8 + 1) / 9.0f);
                        expect (watcher.changed());
                        s.edit->restartPlayback();   // as SongWatcher does
                    }
                    pumpMessages (30);
                    player->process (4800);
                }
                const auto out = player->getOutput();
                const auto* left = out.getChannel (0).data.data;
                const std::vector<float> sound (left, left + out.getNumFrames());
                s.edit->getTransport().stop (false, false);
                auto step = 0.0f, quietest = 1.0f;
                for (size_t from = 9600; from + 480 <= sound.size(); from += 480)   // each 10 ms, past the attack
                {
                    auto peak = 0.0f;
                    for (auto i = from; i < from + 480; ++i)
                    {
                        peak = std::max (peak, std::abs (sound[i]));
                        step = std::max (step, std::abs (sound[i] - sound[i - 1]));
                    }
                    quietest = std::min (quietest, peak);
                }
                return std::pair (step, quietest);
            };
            const auto still = played (false), turned = played (true);
            const auto said = juce::String (still.first, 4) + " " + juce::String (still.second, 4) + ", turned " + juce::String (turned.first, 4) + " " + juce::String (turned.second, 4);
            logMessage ("  largest step and quietest 10 ms: " + said);
            expect (still.second > 0.01f, said);
            expect (turned.first < still.first * 1.3f, "a click: " + said);
            expect (turned.second > still.second * 0.7f, "a gap: " + said);
        }

        beginTest ("A jam of driven cells plays what the cells played: one from part-way, and one that Then launched");
        {
            wwd::Song song (t.engine, t.folder.getChildFile ("Driven jam").getChildFile ("Driven jam.wwdsong"));
            auto& edit = song.getEdit();
            auto& transport = edit.getTransport();
            edit.getLaunchQuantisation().type = te::LaunchQType::quarter;
            auto* track = wwd::addMidiTrack (edit, nullptr);
            const auto lfo = wwd::addSource (*track, wwd::SourceKind::lfo);
            set (lfo, "Wave", (float) te::LFOModifier::waveSawUp);
            set (lfo, "Speed", (float) te::ModifierCommon::fourBars);
            set (lfo, "Goes", 0.0f);
            std::map<int, int> played;   // pitch to velocity, as the cells have them
            const auto cell = [&] (int scene, int lowest)
            {
                auto* clip = wwd::addCell (*track, scene);
                std::set<wwd::NoteId> ids;
                for (int i = 0; i < 4; ++i)
                    ids.insert (wwd::ClipNotes (*clip).add ({ 0, (double) i, 0.5, lowest + i, lowest }));
                wwd::NoteLayer l;
                l.kind = "velocity";
                l.values = { { "add", 0.0 } };
                l.drives = { { lfo.id(), "add", 0.25f } };
                wwd::addLayer (*clip, l, ids);
                for (auto* e : wwd::playbackSequence (clip->getSequence(), *clip, te::MidiList::TimeBase::beats, false))
                    if (e->message.isNoteOn())
                        played[e->message.getNoteNumber()] = e->message.getVelocity();
                return clip;
            };
            auto& a = *cell (0, 40);
            auto& b = *cell (1, 60);
            expect (played[41] == 44 && played[63] == 72, "the cells' own time: " + juce::String (played[41]) + " " + juce::String (played[63]));
            wwd::setLegato (b, true);
            wwd::setFollowAction (b, wwd::FollowAction::previous);

            te::HostedAudioDeviceInterface::Parameters params;
            params.sampleRate = 48000.0;
            params.blockSize = 256;
            auto player = te::test_utilities::createEnginePlayer (edit, params);
            transport.setPosition (te::TimePosition());
            wwd::CellFollower follower (edit);
            wwd::JamRecorder jam (edit);
            wwd::launchCell (a);
            jam.start (true);
            for (int i = 0; i < 48; ++i)   // 12 beats, a quarter of one at a time
            {
                if (i == 6)
                    wwd::launchCell (b);   // from the third beat of its four
                follower.look();
                player->process (6000);
                jam.look();
            }
            transport.stop (false, false);
            const auto made = jam.finish();
            expect (made.size() >= 3, juce::String (made.size()) + " clips");
            auto notes = 0, legato = 0;
            for (auto* c : made)
            {
                auto& clip = dynamic_cast<te::MidiClip&> (*c);
                expect (wwd::keepsOwnTime (clip) && ! wwd::isCell (clip));
                const auto from = clip.getStartBeat().inBeats();
                for (const auto& n : heard (clip))
                {
                    ++notes;
                    expectEquals (n.velocity, played[n.pitch], "pitch " + juce::String (n.pitch));
                    if (n.pitch < 60)
                        continue;
                    ++legato;
                    expectEquals (n.pitch - 60, juce::roundToInt (from + n.beat) % 4, "in the place the first cell had got to");
                }
            }
            expectGreaterThan (notes, 9);
            expectGreaterThan (legato, 1);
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
