#include "engine/Beat.h"
#include "engine/Clips.h"
#include "engine/Editing.h"
#include "engine/NoteLayers.h"
#include "engine/Song.h"
#include "TestEngine.h"

namespace
{
namespace te = tracktion;
using wwd::Note;
using wwd::NoteLayer;

/** A song at 120 BPM with one MIDI track and a 4-bar clip at bar 1 holding `notes`. */
struct LayerSong
{
    LayerSong (te::Engine& engine, const std::vector<Note>& notes) : edit (te::createEmptyEdit (engine, {}))
    {
        wwd::applySongDefaults (*edit);
        track = wwd::addMidiTrack (*edit, nullptr);
        clip = track->insertMIDIClip (te::TimeRange (te::TimePosition(), te::TimeDuration::fromSeconds (8.0)), nullptr);
        source = std::make_unique<wwd::ClipNotes> (*clip);
        for (const auto& n : notes)
            source->add (n);
        step();
    }

    /** A note by its id: a move in time changes its place in the list. */
    Note the (wwd::NoteId id) const
    {
        for (const auto& n : notes())
            if (n.id == id)
                return n;
        return {};
    }

    void step() { edit->getUndoManager().beginNewTransaction(); }
    std::vector<Note> notes() const { return source->notes(); }
    std::set<wwd::NoteId> ids (std::initializer_list<size_t> which) const
    {
        std::set<wwd::NoteId> out;
        for (const auto i : which)
            out.insert (notes()[i].id);
        return out;
    }
    std::set<wwd::NoteId> all() const
    {
        std::set<wwd::NoteId> out;
        for (const auto& n : notes())
            out.insert (n.id);
        return out;
    }
    /** A step of its own that puts a layer on some notes. */
    int add (const juce::String& kind, wwd::LayerValues values, const std::set<wwd::NoteId>& on)
    {
        step();
        NoteLayer l;
        l.kind = kind;
        l.values = std::move (values);
        l.seed = 7;
        return wwd::addLayer (*clip, l, on);
    }
    void tweak (int id, const juce::String& name, double v)
    {
        step();
        auto l = layer (id);
        l.values[name] = v;
        wwd::changeLayer (*clip, l);
    }
    NoteLayer layer (int id) const
    {
        for (const auto& l : wwd::layersOf (*clip))
            if (l.id == id)
                return l;
        return {};
    }
    /** A note changed by hand, as the Notes panel does. */
    void edited (size_t i, const std::function<void (Note&)>& change)
    {
        step();
        auto n = notes()[i];
        change (n);
        source->change ({ n });
    }
    void undo() { edit->getUndoManager().undo(); }
    void redo() { edit->getUndoManager().redo(); }
    bool isClean() const   // no layers, and nothing left of them on the notes
    {
        auto clean = wwd::layersOf (*clip).empty() && ! clip->state.getChildWithName ("WWDLAYERS").isValid();
        for (auto* n : clip->getSequence().getNotes())
            for (const auto* id : { "wwdLayerIds", "wwdWas", "wwdNow", "wwdKey" })
                clean = clean && ! n->state.hasProperty (id);
        return clean;
    }

    std::unique_ptr<te::Edit> edit;
    te::AudioTrack* track = nullptr;
    te::MidiClip::Ptr clip;
    std::unique_ptr<wwd::ClipNotes> source;
};

class NoteLayersTest final : public juce::UnitTest
{
public:
    NoteLayersTest() : UnitTest ("Notes: adjustments as layers (properties-portal.md 9.17)", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::test::TestEngine t;
        // Off the grid, with a third that isn't exact in binary, so "exactly" means it.
        const std::vector<Note> some { { 0, 0.03, 0.4, 60, 60 }, { 0, 1.0 + 1.0 / 3.0, 0.5, 64, 80 }, { 0, 2.11, 0.7, 67, 100 }, { 0, 3.02, 0.002, 72, 120 } };

        beginTest ("Tweak after tweak works from the notes as they were; reset gives every note back exactly");
        {
            LayerSong s (t.engine, some);
            const auto before = s.notes();
            const std::vector<std::pair<const char*, wwd::LayerValues>> kinds {
                { "quantize", { { "starts", 100.0 }, { "ends", 70.0 } } }, { "humanize", { { "timing", 0.2 }, { "velocity", 30.0 }, { "length", 50.0 }, { "length.unit", 3.0 } } },
                { "velocity", { { "add", 50.0 } } }, { "length", { { "scale", 33.0 }, { "legato", 40.0 } } }, { "transpose", { { "steps", 70.0 } } },
                { "reverse", { { "on", 1.0 } } }, { "mirror", { { "on", 1.0 }, { "velocity", 1.0 } } } };
            for (const auto& [kind, values] : kinds)
            {
                const auto id = s.add (kind, values, s.all());
                expect (s.notes() != before, juce::String (kind) + " does something");
                expectEquals ((int) wwd::notesIn (*s.clip, id).size(), 4);
                s.step();
                wwd::removeLayer (*s.clip, id);
                expect (s.notes() == before, juce::String (kind) + ": every note back, exactly");
                expect (s.isClean());
            }
            const auto id = s.add ("velocity", { { "add", 10.0 } }, s.all());
            s.tweak (id, "add", 20.0);
            expectEquals (s.notes()[0].velocity, 80, "+20, not +30");
            s.tweak (id, "add", 100.0);   // past the loudest
            s.tweak (id, "add", 0.0);
            expect (s.notes() == before, "limits take nothing with them");
        }

        beginTest ("A layer acts on its own notes; the first of two removed leaves the second working on the originals");
        {
            LayerSong s (t.engine, some);
            const auto add = s.add ("velocity", { { "add", 20.0 } }, s.all());
            const auto all = s.add ("velocity", { { "setAll", 1.0 }, { "all", 50.0 }, { "add", 5.0 } }, s.ids ({ 0, 1 }));
            expectEquals (s.notes()[0].velocity, 55);
            expectEquals (s.notes()[2].velocity, 120);
            s.step();
            wwd::removeLayer (*s.clip, all);
            expectEquals (s.notes()[1].velocity, 100);
            const auto up = s.add ("transpose", { { "steps", 2.0 } }, s.ids ({ 1, 2 }));
            s.step();
            wwd::removeLayer (*s.clip, add);
            expectEquals (s.notes()[1].velocity, 80, "back");
            expectEquals (s.notes()[1].pitch, 66, "and still transposed");
            expect (wwd::notesIn (*s.clip, up) == s.ids ({ 1, 2 }));
            s.step();
            wwd::setLayerNotes (*s.clip, up, s.ids ({ 0 }));   // Act on the selected notes
            expectEquals (s.notes()[1].pitch, 64);
            expectEquals (s.notes()[0].pitch, 62);
        }

        beginTest ("Order matters, and a layer moves; off takes its effect away and keeps it");
        {
            LayerSong s (t.engine, some);
            const auto set = s.add ("velocity", { { "setAll", 1.0 }, { "all", 40.0 } }, s.all());
            const auto add = s.add ("velocity", { { "add", 10.0 } }, s.all());
            expectEquals (s.notes()[2].velocity, 50);
            s.step();
            wwd::moveLayer (*s.clip, add, set);
            expectEquals (s.notes()[2].velocity, 40, "added, then all set");
            expectEquals (wwd::layersOf (*s.clip)[0].id, add);
            s.undo();
            expectEquals (s.notes()[2].velocity, 50, "one step");
            s.step();
            auto off = s.layer (set);
            off.on = false;
            wwd::changeLayer (*s.clip, off);
            expectEquals (s.notes()[2].velocity, 110);
            off.on = true;
            wwd::changeLayer (*s.clip, off);
            expectEquals (s.notes()[2].velocity, 50);
        }

        beginTest ("A hand edit moves the note under its layers: it keeps a Transpose and a Humanize, and a full Quantize takes it back");
        {
            LayerSong s (t.engine, some);
            const auto up = s.add ("transpose", { { "steps", 12.0 } }, s.all());
            const auto loose = s.add ("humanize", { { "timing", 0.1 }, { "chords", 0.0 } }, s.all());
            const auto was = s.notes();
            s.edited (1, [] (Note& n) { n.start += 1.0; n.pitch += 2; n.velocity -= 7; n.length += 0.25; n.muted = true; });
            const auto now = s.the (was[1].id);
            expectWithinAbsoluteError (now.start, was[1].start + 1.0, 1.0e-9, "with its own roll");
            expectEquals (now.pitch, 78);
            expect (now.muted);
            s.step();
            wwd::removeLayer (*s.clip, up);
            wwd::removeLayer (*s.clip, loose);
            const auto after = s.the (was[1].id);
            expectWithinAbsoluteError (after.start, some[1].start + 1.0, 1.0e-9);
            expectWithinAbsoluteError (after.length, 0.75, 1.0e-9);
            expectEquals (after.pitch, 66);
            expectEquals (after.velocity, 73);
            expect (after.muted);

            LayerSong q (t.engine, some);
            q.add ("quantize", { { "starts", 100.0 }, { "grid", 3.0 } }, q.all());   // 1/4
            expectWithinAbsoluteError (q.notes()[2].start, 2.0, 1.0e-9);
            q.edited (2, [] (Note& n) { n.start += 0.2; });
            expectWithinAbsoluteError (q.notes()[2].start, 2.0, 1.0e-9, "snapped again");
            q.edited (2, [] (Note& n) { n.start += 0.6; });   // under it: 2.11 + 0.2 + 0.6
            expectWithinAbsoluteError (q.notes()[2].start, 3.0, 1.0e-9);
        }

        beginTest ("A drag that writes the notes again and again from where they began doesn't add up");
        {
            LayerSong s (t.engine, some);
            const auto id = s.add ("quantize", { { "starts", 100.0 }, { "grid", 3.0 } }, s.all());
            s.step();
            const auto from = s.notes()[1];   // on 1, from 1.333
            const auto records = wwd::layerRecords (*s.clip);
            for (const auto by : { 0.1, 0.2, 0.3, 0.4 })
            {
                auto to = from;
                to.start += by;
                wwd::restoreRecords (*s.clip, records, { to });
                s.source->change ({ to });
            }
            s.step();
            wwd::removeLayer (*s.clip, id);
            expectWithinAbsoluteError (s.notes()[1].start, 1.0 + 1.0 / 3.0 + 0.4, 1.0e-9);
        }

        beginTest ("An edit from another panel between two tweaks counts as a hand edit");
        {
            LayerSong s (t.engine, some);
            const auto id = s.add ("velocity", { { "add", 10.0 } }, s.all());
            s.clip->getSequence().getNote (0)->setVelocity (90, &s.edit->getUndoManager());   // 70 was shown: the Beat view's lane, with no layers in mind
            s.tweak (id, "add", 30.0);
            expectEquals (s.notes()[0].velocity, 110, "60 + 20 by hand + 30");
            s.step();
            wwd::removeLayer (*s.clip, id);
            expectEquals (s.notes()[0].velocity, 80);
        }

        beginTest ("The Beat view's own edits run the layers: one with no steps left goes");
        {
            LayerSong s (t.engine, { { 0, 0.0, 0.25, 36, 100 }, { 0, 1.0, 0.25, 38, 100 } });
            const auto id = s.add ("velocity", { { "add", 10.0 } }, s.ids ({ 0 }));
            s.step();
            wwd::setStepOn (*s.clip, 36, 0, false);
            expect (s.isClean());
            s.undo();
            expectEquals ((int) wwd::notesIn (*s.clip, id).size(), 1);
            s.step();
            wwd::clearRow (*s.clip, 36);
            expect (s.isClean());
        }

        beginTest ("Under a layer: drawn, pasted and split-off notes stay out, a deleted one goes, and a layer left with none goes too");
        {
            LayerSong s (t.engine, some);
            const auto id = s.add ("transpose", { { "steps", 12.0 } }, s.all());
            s.step();
            s.source->add ({ 0, 5.0, 1.0, 60, 100 });
            s.tweak (id, "steps", 5.0);
            expectEquals (s.notes()[4].pitch, 60, "drawn at C, still C");
            expectEquals ((int) wwd::notesIn (*s.clip, id).size(), 4);
            s.step();
            wwd::apply (*s.source, wwd::split ({ s.notes()[2] }, 2.5));
            expectEquals ((int) s.notes().size(), 6);
            expectEquals ((int) wwd::notesIn (*s.clip, id).size(), 4, "the piece cut off isn't in it");
            expectEquals (s.notes()[3].pitch, 72, "and stays where it sounded");
            s.tweak (id, "steps", 0.0);
            expectEquals (s.notes()[2].pitch, 67);
            expectWithinAbsoluteError (s.notes()[2].length, 0.39, 1.0e-9);
            expectEquals (s.notes()[3].pitch, 72);
            s.step();
            s.source->remove ({ s.notes()[0].id });
            expectEquals ((int) wwd::notesIn (*s.clip, id).size(), 3);
            s.step();
            const auto left = wwd::notesIn (*s.clip, id);
            s.source->remove ({ left.begin(), left.end() });
            expect (s.isClean(), "nothing left to work on");
            s.undo();
            expectEquals ((int) wwd::layersOf (*s.clip).size(), 1);
            expectEquals ((int) wwd::notesIn (*s.clip, id).size(), 3);
        }

        beginTest ("Undo and redo across the first tweak bring notes and layer back together");
        {
            LayerSong s (t.engine, some);
            const auto before = s.notes();
            const auto id = s.add ("quantize", { { "starts", 50.0 } }, s.all());
            const auto half = s.notes();
            s.tweak (id, "starts", 100.0);
            const auto full = s.notes();
            s.undo();
            expect (s.notes() == half);
            expectEquals (s.layer (id).values["starts"], 50.0);
            s.undo();
            expect (s.notes() == before && s.isClean(), "as if it had never been");
            s.redo();
            expect (s.notes() == half);
            s.redo();
            expect (s.notes() == full);
            s.step();
            wwd::removeLayer (*s.clip, id);
            expect (s.notes() == before, "and it still knows the way back");
        }

        beginTest ("Make permanent changes no note, alone, and with layers above and below; what it stands on goes with it");
        {
            LayerSong s (t.engine, some);
            const auto one = s.add ("humanize", { { "timing", 0.2 }, { "velocity", 20.0 } }, s.all());
            const auto shown = s.notes();
            s.step();
            wwd::makePermanent (*s.clip, one);
            expect (s.notes() == shown && s.isClean());

            const auto apart = s.add ("transpose", { { "steps", 1.0 } }, s.ids ({ 3 }));
            const auto above = s.add ("velocity", { { "add", 9.0 } }, s.ids ({ 0, 1 }));
            const auto it = s.add ("humanize", { { "timing", 0.1 } }, s.ids ({ 1, 2 }));
            const auto below = s.add ("length", { { "scale", 150.0 } }, s.all());
            const auto four = s.notes();
            expect (wwd::standsOn (*s.clip, it) == std::set<int> { above, it });
            s.step();
            wwd::makePermanent (*s.clip, it);
            expect (s.notes() == four, "not a note moves");
            expect (wwd::layersOf (*s.clip).size() == 2 && wwd::layersOf (*s.clip)[0].id == apart && wwd::layersOf (*s.clip)[1].id == below);
            s.step();
            wwd::updateNotes (*s.clip);
            expect (s.notes() == four, "nor when those left work again");
            s.step();
            wwd::makeAllPermanent (*s.clip);
            expect (s.notes() == four && s.isClean());
        }

        beginTest ("A note's roll stays put when another note moves past it or goes; New roll is another seed");
        {
            LayerSong s (t.engine, some);
            const auto id = s.add ("humanize", { { "timing", 0.1 }, { "velocity", 20.0 }, { "chords", 0.0 } }, s.all());
            const auto was = s.notes();
            s.edited (0, [] (Note& n) { n.start += 6.0; });
            expect (s.the (was[1].id) == was[1] && s.the (was[2].id) == was[2] && s.the (was[3].id) == was[3], "moved past the others");
            s.step();
            s.source->remove ({ was[1].id });
            expect (s.the (was[2].id) == was[2] && s.the (was[3].id) == was[3], "one gone");
            auto l = s.layer (id);
            l.seed = 8;
            s.step();
            wwd::changeLayer (*s.clip, l);
            expect (! juce::exactlyEqual (s.the (was[2].id).start, was[2].start));
        }

        beginTest ("The grid step is the layer's own; the song's scale is read afresh when the layers work");
        {
            LayerSong s (t.engine, some);
            const auto fit = s.add ("transpose", { { "steps", 1.0 }, { "outside", 1.0 } }, s.ids ({ 0 }));
            expectEquals (s.notes()[0].pitch, 61, "no scale: nothing to fit");
            auto settings = wwd::notesSettingsOf (*s.edit);
            settings.scale = 0;   // C major
            wwd::setNotesSettings (*s.edit, settings);
            expectEquals (s.notes()[0].pitch, 61, "nothing moves until they work again");
            s.tweak (fit, "octaves", 1.0);
            expect (wwd::inScale (s.notes()[0].pitch, 0, 0));
        }

        beginTest ("Quantize with Groove on top off takes the clip's groove off and gives it back; one picked since stays");
        {
            LayerSong s (t.engine, some);
            const wwd::GrooveSettings swing { "Swing 16ths", 50.0f, 10.0f, { 0.025 }, 2 };
            wwd::setGroove (*s.clip, swing);
            const auto id = s.add ("quantize", { { "starts", 100.0 }, { "grooveOnTop", 0.0 } }, s.all());
            expect (wwd::grooveOf (*s.clip).isOff());
            expect (s.layer (id).groove == swing);
            s.edited (0, [] (Note& n) { n.velocity = 1; });
            s.tweak (id, "starts", 0.0);
            expect (wwd::grooveOf (*s.clip) == swing, "nothing goes to the grid: the feel is back");
            s.tweak (id, "starts", 100.0);
            s.step();
            wwd::removeLayer (*s.clip, id);
            expect (wwd::grooveOf (*s.clip) == swing);

            const auto again = s.add ("quantize", { { "starts", 100.0 }, { "grooveOnTop", 0.0 } }, s.all());
            wwd::setGroove (*s.clip, { "Swing 8ths", 80.0f });
            s.edited (0, [] (Note& n) { n.velocity = 5; });
            expectEquals (wwd::grooveOf (*s.clip).name, juce::String ("Swing 8ths"));
            s.step();
            wwd::removeLayer (*s.clip, again);
            expectEquals (wwd::grooveOf (*s.clip).name, juce::String ("Swing 8ths"));

            const auto first = s.add ("quantize", { { "starts", 100.0 }, { "grooveOnTop", 0.0 } }, s.ids ({ 0 }));
            const auto second = s.add ("quantize", { { "starts", 100.0 }, { "grooveOnTop", 0.0 } }, s.ids ({ 1 }));
            s.step();
            wwd::removeLayer (*s.clip, first);
            expect (wwd::grooveOf (*s.clip).isOff(), "the second still takes it off");
            s.step();
            wwd::removeLayer (*s.clip, second);
            expectEquals (wwd::grooveOf (*s.clip).name, juce::String ("Swing 8ths"));
        }

        beginTest ("Commit groove, and Q in the arrangement: the first makes the layers permanent, the second works under them");
        {
            LayerSong s (t.engine, some);
            const auto id = s.add ("transpose", { { "steps", 12.0 } }, s.all());
            wwd::QuantizeOptions o;
            o.grid = wwd::parseGrid ("1/4");
            wwd::quantizeClips (*s.edit, { s.clip.get() }, o);
            expectWithinAbsoluteError (s.notes()[2].start, 2.0, 1.0e-9);
            expect (s.notes()[2].pitch == 79 && s.layer (id).id == id);
            s.step();
            wwd::setGroove (*s.clip, { "Swing 16ths", 50.0f });
            wwd::commitGroove (*s.clip);
            expect (s.isClean() && s.notes()[2].pitch == 79);
        }

        beginTest ("Playback, copies and split clips: what's shown is what plays, and a copy is its own");
        {
            LayerSong s (t.engine, some);
            const auto id = s.add ("transpose", { { "steps", 12.0 } }, s.all());
            const auto played = wwd::playedNotes (*s.clip);
            const auto shown = s.notes();
            expectEquals ((int) played.size(), 4);
            for (size_t i = 0; i < played.size(); ++i)
            {
                expectEquals (played[i].pitch, shown[i].pitch);
                expectWithinAbsoluteError (played[i].start, shown[i].start, 1.0e-9);
            }
            s.step();
            const auto copies = wwd::duplicateClips ({ s.clip.get() });
            auto* copy = dynamic_cast<te::MidiClip*> (copies.getFirst());
            expect (copy != nullptr && wwd::layersOf (*copy) == wwd::layersOf (*s.clip));
            wwd::removeLayer (*copy, id);
            expectEquals (wwd::ClipNotes (*copy).notes()[0].pitch, 60);
            expectEquals (s.notes()[0].pitch, 72, "the first keeps its own");
            const auto halves = wwd::splitClips ({ s.clip.get() }, te::TimePosition::fromSeconds (4.0));
            auto* half = dynamic_cast<te::MidiClip*> (halves.getFirst());
            expect (half != nullptr && ! wwd::layersOf (*half).empty());
            wwd::removeLayer (*half, id);
            for (const auto& n : wwd::ClipNotes (*half).notes())
                expect (std::any_of (some.begin(), some.end(), [&n] (auto& o) { return o.pitch == n.pitch; }));
        }

        beginTest ("Saved with the song: layers come back tweakable and give the notes back; an older song has none");
        {
            const auto file = t.folder.getChildFile ("Songs/Layers/Layers.wwdsong");
            std::vector<Note> before, shown;
            std::vector<NoteLayer> layers;
            {
                wwd::Song song (t.engine, file);
                auto* track = wwd::addMidiTrack (song.getEdit(), nullptr);
                auto clip = track->insertMIDIClip ("Keys", te::TimeRange (te::TimePosition(), te::TimeDuration::fromSeconds (8.0)), nullptr);
                wwd::ClipNotes source (*clip);
                for (const auto& n : some)
                    source.add (n);
                expect (wwd::layersOf (*clip).empty());
                before = source.notes();
                wwd::setGroove (*clip, { "Swing 16ths", 50.0f });
                std::set<wwd::NoteId> ids;
                for (const auto& n : before)
                    ids.insert (n.id);
                NoteLayer h, q;
                h.kind = "humanize";
                h.values = { { "timing", 1.0 / 3.0 }, { "timing.unit", 0.0 }, { "velocity", 20.0 } };
                h.seed = -1234567890123456789ll;
                h.gridStep = 1.0 / 3.0;
                q.kind = "quantize";
                q.values = { { "starts", 60.0 }, { "grooveOnTop", 0.0 } };
                q.gridStep = 0.5;
                wwd::addLayer (*clip, h, ids);
                wwd::addLayer (*clip, q, ids);
                q.kind = "velocity";
                q.values = { { "add", 5.0 } };
                q.on = false;
                wwd::addLayer (*clip, q, ids);
                shown = source.notes();
                layers = wwd::layersOf (*clip);
                expect (song.save());
            }
            {
                wwd::Song song (t.engine, file);
                auto* clip = dynamic_cast<te::MidiClip*> (te::getAudioTracks (song.getEdit()).getLast()->getClips()[0]);
                wwd::ClipNotes source (*clip);
                const auto near = [this] (const std::vector<Note>& a, const std::vector<Note>& b, const juce::String& what)
                {
                    expectEquals ((int) a.size(), (int) b.size());
                    for (size_t i = 0; i < std::min (a.size(), b.size()); ++i)
                    {
                        expectWithinAbsoluteError (a[i].start, b[i].start, 1.0e-9, what);
                        expectWithinAbsoluteError (a[i].length, b[i].length, 1.0e-9, what);
                        expect (a[i].pitch == b[i].pitch && a[i].velocity == b[i].velocity, what);
                    }
                };
                near (source.notes(), shown, "as heard");
                const auto back = wwd::layersOf (*clip);
                expectEquals ((int) back.size(), 3);
                for (size_t i = 0; i < back.size(); ++i)
                {
                    expect (back[i].kind == layers[i].kind && back[i].values == layers[i].values && back[i].seed == layers[i].seed && back[i].on == layers[i].on && back[i].groove == layers[i].groove);
                    expectWithinAbsoluteError (back[i].gridStep, layers[i].gridStep, 1.0e-12);
                }
                wwd::updateNotes (*clip);
                near (source.notes(), shown, "the same rolls");
                for (const auto& l : back)
                    wwd::removeLayer (*clip, l.id);
                near (source.notes(), before, "and the notes as played");
                expectEquals (wwd::grooveOf (*clip).amount, 50.0f);
            }
        }
    }
};

static NoteLayersTest noteLayersTest;
} // namespace
