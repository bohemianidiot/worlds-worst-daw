#include "TestEngine.h"
#include "engine/Clips.h"
#include "engine/Groove.h"
#include "engine/Modulation.h"
#include "engine/NoteLayers.h"
#include "engine/Notes.h"
#include "engine/Song.h"
#include "ui/Actions.h"
#include "ui/NotesView.h"
#include "ui/Selection.h"
#include "ui/SongWatcher.h"
#include "ui/theme/ThemeLookAndFeel.h"
#include "ui/theme/ThemeManager.h"

namespace
{
namespace te = tracktion;
using wwd::Note;
using wwd::NoteId;
using wwd::NoteStages;
using Values = wwd::LayerValues;

struct NoScope final : wwd::ActionScope {};

/** The Notes panel on a clip of quarter notes, 60 up, and a mouse for it. */
struct Panel
{
    explicit Panel (wwd::test::TestEngine& t, int notes = 4) : edit (te::createEmptyEdit (t.engine, {}))
    {
        wwd::applySongDefaults (*edit);
        auto grid = wwd::gridOf (*edit);
        grid.snap = false;
        wwd::setGrid (*edit, grid);
        track = wwd::addMidiTrack (*edit, nullptr);
        clip = track->insertMIDIClip (te::TimeRange (te::TimePosition(), te::TimeDuration::fromSeconds (std::max (4, notes) * 0.5)), nullptr);
        for (int i = 0; i < notes; ++i)
            wwd::ClipNotes (*clip).add ({ 0, (double) i, 0.5, 60 + i % 12, 60 });
        watcher = std::make_unique<wwd::SongWatcher> (*edit);
        selection = std::make_unique<wwd::Selection> (*edit, *watcher);
        actions = std::make_unique<wwd::Actions> (scope);
        actions->onRun = [] {};
        selection->editClip (clip.get());
        view = std::make_unique<wwd::NotesView> (*edit, *selection, *watcher, *actions, toolOptions);
        view->setVisible (true);
        view->setSize (1400, 700);
        shown();
    }

    /** The panel up to date with the song. */
    void shown() { watcher->flush(); }
    void step() { edit->getUndoManager().beginNewTransaction(); }

    std::vector<Note> notes() const { return wwd::ClipNotes (*clip).notes(); }
    int put (const char* kind, Values values, std::vector<wwd::NoteDrive> drives = {})
    {
        wwd::NoteLayer l;
        l.kind = kind;
        l.values = std::move (values);
        l.seed = 5;
        l.drives = std::move (drives);
        std::set<NoteId> all;
        for (const auto& n : notes())
            all.insert (n.id);
        step();
        const auto id = wwd::addLayer (*clip, l, all);
        shown();
        return id;
    }

    /** The `i`th note, as the panel shows it. */
    NoteStages at (size_t i) const { return view->shownStages()[i]; }
    juce::Point<float> middle (size_t i) const { return view->noteBounds (at (i).playing).getCentre(); }

    juce::MouseEvent mouse (juce::Point<float> to, juce::Point<float> from, bool moved, int mods = 0) const
    {
        const auto now = juce::Time::getCurrentTime();
        return { juce::Desktop::getInstance().getMainMouseSource(), to, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | mods),
                 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, view.get(), view.get(), now, from, now, 1, moved };
    }
    void press (juce::Point<float> p, int mods = 0) { view->mouseDown (mouse (p, p, false, mods)); }
    void move (juce::Point<float> to, juce::Point<float> from) { view->mouseDrag (mouse (to, from, true)); }
    void release (juce::Point<float> to, juce::Point<float> from) { view->mouseUp (mouse (to, from, to != from)); shown(); }
    void click (juce::Point<float> p, int mods = 0) { press (p, mods); view->mouseUp (mouse (p, p, false, mods)); shown(); }
    void drag (juce::Point<float> from, juce::Point<float> to) { press (from); move (to, from); release (to, from); }

    NoScope scope;
    std::unique_ptr<te::Edit> edit;
    te::AudioTrack* track = nullptr;
    te::MidiClip::Ptr clip;
    std::unique_ptr<wwd::SongWatcher> watcher;
    std::unique_ptr<wwd::Selection> selection;
    std::unique_ptr<wwd::Actions> actions;
    wwd::ToolOptions toolOptions { nullptr };
    std::unique_ptr<wwd::NotesView> view;
};

bool alike (const std::vector<NoteStages>& a, const std::vector<NoteStages>& b)
{
    const auto same = [] (const Note& x, const Note& y)
    {
        return x.id == y.id && x.pitch == y.pitch && x.velocity == y.velocity && std::abs (x.start - y.start) < 1.0e-6 && std::abs (x.length - y.length) < 1.0e-6;
    };
    return std::equal (a.begin(), a.end(), b.begin(), b.end(), [&] (auto& x, auto& y) { return same (x.written, y.written) && same (x.adjusted, y.adjusted) && same (x.playing, y.playing); });
}

/** What the clip plays, (beat, pitch, velocity), in order. */
using Heard = std::tuple<juce::int64, int, int>;
Heard heardOf (double beat, int pitch, int velocity) { return { std::llround (beat * 1000.0), pitch, velocity }; }
std::vector<Heard> heard (te::MidiClip& clip)
{
    std::vector<Heard> out;
    for (auto* e : wwd::playbackSequence (clip.getSequenceLooped(), clip, te::MidiList::TimeBase::beats, false))
        if (e->message.isNoteOn())
            out.push_back (heardOf (e->message.getTimeStamp(), e->message.getNoteNumber(), e->message.getVelocity()));
    std::sort (out.begin(), out.end());
    return out;
}

class WrittenNotesTest final : public juce::UnitTest
{
public:
    WrittenNotesTest() : UnitTest ("Notes panel: written and playing (properties-portal.md)", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::test::TestEngine t;
        wwd::ThemeLookAndFeel lookAndFeel;
        lookAndFeel.apply (wwd::ThemeManager::graphite());
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        playing (t);
        marks (t);
        dragging (t);
        editing (t);
        passes (t);
        following (t);
        busy (t);
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    }

private:
    void playing (wwd::test::TestEngine& t)
    {
        beginTest ("The solid notes are what plays, pass by pass, whatever is on them");
        for (const auto groove : { false, true })
            for (const auto driven : { false, true })
                for (const auto loopStart : { 0.0, 0.75 })   // no note runs across either: those start part-way in
                {
                    Panel p (t);
                    p.clip->setEnd (te::TimePosition::fromSeconds (8.0), false);
                    p.clip->setLoopRangeBeats ({ te::BeatPosition::fromBeats (loopStart), te::BeatDuration::fromBeats (3.0) });
                    const auto lfo = wwd::addSource (*p.track, wwd::SourceKind::random);
                    p.put ("humanize", { { "timing", 0.1 }, { "velocity", 10.0 } }, driven ? std::vector<wwd::NoteDrive> { { lfo.id(), "timing", 0.5f } } : std::vector<wwd::NoteDrive>());
                    p.put ("transpose", { { "steps", 2.0 } }, driven ? std::vector<wwd::NoteDrive> { { lfo.id(), "steps", 0.3f } } : std::vector<wwd::NoteDrive>());
                    if (groove)
                        wwd::setGroove (*p.clip, { "Swing 16ths", 80.0f, 60.0f });
                    if (groove && driven)
                        wwd::setGrooveDrives (*p.clip, { { lfo.id(), "amount", 0.4f } });
                    std::vector<Heard> drawn;
                    const auto range = wwd::extentBeats (*p.clip), loop = wwd::loopBeats (*p.clip);
                    for (int pass = 0; pass < wwd::passesOf (*p.clip); ++pass)
                        for (const auto& s : wwd::stagesOf (*p.clip, pass))
                            if (const auto start = s.playing.start + pass * loop.getLength(); loop.contains (s.adjusted.start) && start < range.getEnd() - 1.0e-6)
                                drawn.push_back (heardOf (start - range.getStart(), s.playing.pitch, s.playing.velocity));
                    std::sort (drawn.begin(), drawn.end());
                    const auto played = heard (*p.clip);
                    const auto what = juce::String (groove ? "groove " : "") + (driven ? "driven " : "") + "loop from " + juce::String (loopStart);
                    expectEquals (drawn.size(), played.size(), what);
                    for (size_t i = 0; i < std::min (drawn.size(), played.size()); ++i)
                        expect (std::abs (std::get<0> (drawn[i]) - std::get<0> (played[i])) <= 1 && std::get<1> (drawn[i]) == std::get<1> (played[i]) && std::get<2> (drawn[i]) == std::get<2> (played[i]),
                                what + ", " + juce::String (i) + ": " + juce::String (std::get<0> (drawn[i])) + " " + juce::String (std::get<1> (drawn[i])) + " " + juce::String (std::get<2> (drawn[i]))
                                    + " plays " + juce::String (std::get<0> (played[i])) + " " + juce::String (std::get<1> (played[i])) + " " + juce::String (std::get<2> (played[i])));
                }
    }

    void marks (wwd::test::TestEngine& t)
    {
        beginTest ("A mark only where something moved, as far as it shows at this zoom");
        {
            Panel p (t);
            expectEquals ((int) p.view->marks (false).size(), 0);
            const auto id = p.put ("velocity", { { "add", 30.0 } });
            expectEquals ((int) p.view->marks (false).size(), 0, "a velocity alone doesn't mark the grid");
            expectEquals ((int) p.view->marks (true).size(), 4, "but the lane");
            wwd::removeLayer (*p.clip, id);
            p.shown();
            expectEquals ((int) p.view->marks (true).size(), 0);

            // The middle note moved by a pixel and a half at this zoom, then by two and a half.
            for (const auto pixels : { 1.5f, 2.5f })
            {
                const auto up = p.put ("humanize", { { "timing", p.view->beatsIn (pixels) }, { "chords", 0.0 } });
                int moved = 0;
                for (const auto& s : p.view->shownStages())
                    moved += std::abs (s.playing.start - s.written.start) >= p.view->beatsIn (2.0f) ? 1 : 0;
                expectEquals ((int) p.view->marks (false).size(), moved, juce::String (pixels));
                if (pixels < 2.0f)
                    expectEquals (moved, 0);
                wwd::removeLayer (*p.clip, up);
                p.shown();
            }
            p.put ("transpose", { { "steps", 1.0 } });
            expectEquals ((int) p.view->marks (false).size(), 4, "a pitch always");

            t.storage->set (wwd::settings::notesWritten, wwd::WrittenNotes::selected);
            expectEquals ((int) p.view->marks (false).size(), 0);
            p.click (p.middle (1));
            expectEquals ((int) p.view->marks (false).size(), 1, "Selected only");
            t.storage->set (wwd::settings::notesWritten, wwd::WrittenNotes::off);
            expectEquals ((int) p.view->marks (false).size(), 0, "Off");
            t.storage->set (wwd::settings::notesWritten, wwd::WrittenNotes::shown);
        }
        beginTest ("Too many marks: only the selected notes'");
        {
            Panel p (t, 320);
            p.put ("transpose", { { "steps", 1.0 } });
            expect (p.view->shownStages().size() == 320);
            const auto inView = p.view->marks (false).size();
            expect (inView == 0, "320 of them: " + juce::String (inView));
            p.click (p.middle (100));
            expectEquals ((int) p.view->marks (false).size(), 1);
        }
    }

    void dragging (wwd::test::TestEngine& t)
    {
        beginTest ("A drag moves the mark by exactly the mouse's move, and letting go changes nothing drawn, under every adjustment");
        const std::vector<std::pair<const char*, Values>> kinds {
            { "none", {} }, { "quantize", { { "starts", 100.0 }, { "grid", 3.0 } } }, { "quantize", { { "starts", 50.0 }, { "grid", 3.0 } } },
            { "humanize", { { "timing", 0.1 }, { "velocity", 10.0 } } }, { "velocity", { { "add", 20.0 } } }, { "velocity", { { "all", 100.0 }, { "setAll", 100.0 } } },
            { "length", { { "add", 0.25 } } }, { "transpose", { { "steps", 5.0 } } }, { "reverse", { { "amount", 100.0 } } }, { "mirror", { { "amount", 100.0 } } }, { "groove", {} } };
        for (const auto& [kind, values] : kinds)
        {
            Panel p (t);
            const juce::String name (kind);
            if (name == "groove")
                wwd::setGroove (*p.clip, { "Swing 16ths", 100.0f, 100.0f });
            else if (name != "none")
                p.put (kind, values);
            p.shown();
            const auto row = p.view->noteBounds (p.at (1).playing).getHeight();
            const auto from = p.middle (1);
            const auto to = from + juce::Point<float> (37.0f, -2.0f * row);
            const auto before = p.at (1);
            p.step();
            p.press (from);
            for (const auto part : { 0.3f, 0.7f, 1.0f })
                p.move (from + (to - from) * part, from);
            const auto held = p.view->shownStages();
            expectWithinAbsoluteError (held[1].written.start - before.written.start, p.view->beatsIn (37.0f), 1.0e-6, name + ": the mark goes with the mouse");
            expectEquals (held[1].written.pitch - before.written.pitch, 2, name);
            p.release (to, from);
            expect (alike (held, p.view->shownStages()), name + ": letting go changes nothing");
            if (name == "humanize" || name == "transpose" || name == "none")
            {
                expectWithinAbsoluteError (held[1].playing.start - before.playing.start, p.view->beatsIn (37.0f), 1.0e-6, name + ": the solid one as far away as before");
                expectEquals (held[1].playing.pitch - before.playing.pitch, 2, name);
            }
            p.edit->getUndoManager().undo();
            p.shown();
            expectWithinAbsoluteError (p.at (1).written.start, before.written.start, 1.0e-6, name + ": one undo");
            expect (p.at (1).playing.pitch == before.playing.pitch && std::abs (p.at (1).playing.start - before.playing.start) < 1.0e-6, name + ": as it played");
        }

        beginTest ("Under a full Quantize the solid note stays on its line, then steps to the next");
        {
            Panel p (t);
            p.put ("quantize", { { "starts", 100.0 }, { "grid", 3.0 } });   // 1/4
            const auto from = p.middle (1);
            const auto beat = 1.0 / p.view->beatsIn (1.0f);
            p.press (from);
            p.move (from.translated ((float) (0.4 * beat), 0.0f), from);
            expectWithinAbsoluteError (p.at (1).playing.start, 1.0, 1.0e-6);
            expectWithinAbsoluteError (p.at (1).written.start, 1.4, 0.01);
            p.move (from.translated ((float) (0.6 * beat), 0.0f), from);
            expectWithinAbsoluteError (p.at (1).playing.start, 2.0, 1.0e-6);
            p.release (from.translated ((float) (0.6 * beat), 0.0f), from);
            expectWithinAbsoluteError (p.at (1).written.start, 1.6, 0.01);
        }

        beginTest ("A grooved note dragged by a 1/16 stays on the grid as written");
        {
            Panel p (t);
            wwd::Grid grid;
            grid.value = wwd::Grid::Value::sixteenth;
            wwd::setGrid (*p.edit, grid);
            wwd::setGroove (*p.clip, { "Swing 16ths", 100.0f, 100.0f });
            p.shown();
            const auto from = p.middle (1);
            const auto to = from.translated ((float) (0.27 / p.view->beatsIn (1.0f)), 0.0f);
            p.drag (from, to);
            expectWithinAbsoluteError (p.at (1).written.start, 1.25, 1.0e-6);
            expect (p.at (1).playing.start > 1.27, "swung late: " + juce::String (p.at (1).playing.start));
            const auto again = p.middle (1);
            p.drag (again, again.translated ((float) (0.25 / p.view->beatsIn (1.0f)), 0.0f));
            expectWithinAbsoluteError (p.at (1).written.start, 1.5, 1.0e-6, "from where it plays, and still on the grid");
        }
    }

    void editing (wwd::test::TestEngine& t)
    {
        beginTest ("Clicks and boxes go by the solid note, never by its mark");
        {
            Panel p (t);
            p.put ("transpose", { { "steps", 12.0 } });
            const auto mark = p.view->noteBounds (p.at (1).written).getCentre();
            p.click (mark);
            p.view->copy();
            p.step();
            p.view->deleteSelection();
            p.shown();
            expectEquals ((int) p.notes().size(), 4, "a click on the mark selects nothing");
            const auto solid = p.view->noteBounds (p.at (1).playing);
            p.drag (solid.getTopLeft().translated (-6.0f, -3.0f), solid.getBottomRight().translated (6.0f, 3.0f));
            p.step();
            p.view->deleteSelection();
            p.shown();
            expectEquals ((int) p.notes().size(), 3, "the box took the solid one");
            expect (p.notes()[1].pitch == 74, "and only it");
        }

        beginTest ("A shifted note copied and pasted plays what it played; undo takes the paste away");
        {
            Panel p (t);
            p.put ("transpose", { { "steps", 12.0 } });
            p.click (p.middle (1));
            p.view->copy();
            p.edit->getTransport().setPosition (te::TimePosition::fromSeconds (1.75));   // beat 3.5
            p.view->paste();
            p.shown();
            expectEquals ((int) p.notes().size(), 5);
            const auto pasted = std::find_if (p.view->shownStages().begin(), p.view->shownStages().end(), [] (auto& s) { return ! s.layered; });
            expect (pasted != p.view->shownStages().end() && pasted->playing.pitch == 73 && pasted->written.pitch == 73);
            p.edit->getUndoManager().undo();
            p.shown();
            expectEquals ((int) p.notes().size(), 4);
        }

        beginTest ("A split cuts the written note at the same place along it");
        {
            Panel p (t);
            p.put ("transpose", { { "steps", 12.0 } });
            wwd::setGroove (*p.clip, { "Swing 8ths", 100.0f });
            wwd::ClipNotes (*p.clip).add ({ 0, 1.5, 0.4, 80, 60 });   // plays late
            p.shown();
            const auto late = std::find_if (p.view->shownStages().begin(), p.view->shownStages().end(), [] (auto& s) { return s.written.pitch == 80; });
            const auto r = p.view->noteBounds (late->playing);
            p.view->setTool (wwd::NotesView::Tool::split);
            p.click ({ (float) juce::roundToInt (r.getX() + r.getWidth() / 4), r.getCentreY() });
            std::vector<Note> halves;
            for (const auto& s : p.view->shownStages())
                if (s.written.pitch == 80)
                    halves.push_back (s.written);
            expectEquals ((int) halves.size(), 2);
            std::sort (halves.begin(), halves.end(), [] (auto& a, auto& b) { return a.start < b.start; });
            expectWithinAbsoluteError (halves.front().start, 1.5, 1.0e-6);
            expectWithinAbsoluteError (halves.front().length, 0.1, 0.01);
            expectWithinAbsoluteError (halves.back().start, 1.6, 0.01);
            p.click (p.middle (1));
            const auto up = p.at (1);
            expect (up.layered && up.written.pitch == 61 && up.playing.pitch == 73, "the first half keeps its adjustment");
            expect (up.written.length < 0.3);
            p.edit->getUndoManager().undo();
            p.shown();
            expectWithinAbsoluteError (p.at (1).written.length, 0.5, 1.0e-6);
        }

        beginTest ("A velocity drag moves the written velocity by as much; under Set all to, the stalk stays");
        {
            Panel p (t);
            p.put ("velocity", { { "add", 20.0 } });
            const auto lane = p.view->getLanes().areaOf (wwd::lanes::velocity).toFloat();
            const juce::Point<float> stalk (p.view->noteBounds (p.at (1).playing).getX(), lane.getCentreY());
            p.press (stalk);
            p.move (stalk.translated (0.0f, -10.0f), stalk);
            const auto held = p.view->shownStages();
            expect (held[1].written.velocity > 60);
            expectEquals (held[1].playing.velocity, std::min (127, held[1].written.velocity + 20));
            p.release (stalk.translated (0.0f, -10.0f), stalk);
            expect (alike (held, p.view->shownStages()));
        }

        beginTest ("Typed and nudged values are the written note's");
        {
            Panel p (t);
            p.put ("quantize", { { "starts", 100.0 }, { "grid", 3.0 } });
            Note to = p.at (2).written;
            to.start = 2.2;
            p.step();
            wwd::rewrite (*p.clip, { to });
            to.start = 2.3;
            wwd::rewrite (*p.clip, { to });
            p.shown();
            expectWithinAbsoluteError (p.at (2).written.start, 2.3, 1.0e-9, "written twice, not added up");
            expectWithinAbsoluteError (p.at (2).playing.start, 2.0, 1.0e-9);
        }
    }

    void passes (wwd::test::TestEngine& t)
    {
        beginTest ("The passes differ only when something can tell them apart; stopped, the first shows");
        {
            Panel p (t);
            expect (! wwd::passesDiffer (*p.clip));
            p.clip->setEnd (te::TimePosition::fromSeconds (8.0), false);
            p.clip->setLoopRangeBeats ({ te::BeatPosition(), te::BeatDuration::fromBeats (4.0) });
            expectEquals (wwd::passesOf (*p.clip), 4);
            p.put ("velocity", { { "add", 5.0 } });
            expect (! wwd::passesDiffer (*p.clip), "an adjustment alone");
            wwd::setGroove (*p.clip, { "Swing 16ths", 100.0f });
            expect (! wwd::passesDiffer (*p.clip), "a groove that fits the loop");
            const auto random = wwd::addSource (*p.track, wwd::SourceKind::random);
            p.put ("velocity", { { "add", 0.0 } }, { { random.id(), "add", 0.5f } });
            expect (wwd::passesDiffer (*p.clip));
            expect (alike (p.view->shownStages(), wwd::stagesOf (*p.clip, 0)));
            wwd::setKeepsOwnTime (*p.clip, true);
            expect (! wwd::passesDiffer (*p.clip), "in its own time every pass is alike");
        }
    }

    void following (wwd::test::TestEngine& t)
    {
        beginTest ("The pass shown follows the playhead, holds while a note is selected or dragged, then catches up; stopped, it's the first");
        Panel p (t);
        p.clip->setEnd (te::TimePosition::fromSeconds (8.0), false);
        p.clip->setLoopRangeBeats ({ te::BeatPosition(), te::BeatDuration::fromBeats (4.0) });
        const auto random = wwd::addSource (*p.track, wwd::SourceKind::random);
        p.put ("velocity", { { "add", 0.0 } }, { { random.id(), "add", 0.5f } });
        te::HostedAudioDeviceInterface::Parameters params;
        params.sampleRate = 48000.0;
        params.blockSize = 256;
        auto player = te::test_utilities::createEnginePlayer (*p.edit, params);
        auto& transport = p.edit->getTransport();
        const auto at = [&] (double seconds)
        {
            transport.setPosition (te::TimePosition::fromSeconds (seconds));
            player->process (4800);
            p.view->followPass();
            return p.view->shownPass();
        };
        transport.stop (false, false);   // the player starts it
        expectEquals (at (4.5), 0, "stopped");
        transport.play (false);
        player->process (4800);
        expectEquals (at (4.5), 2);
        expect (alike (p.view->shownStages(), wwd::stagesOf (*p.clip, 2)));
        const auto note = p.middle (1);
        p.press (note);
        expectEquals (at (6.5), 2, "pressed");
        p.release (note, note);
        expectEquals (at (6.5), 2, "selected");
        p.click ({ note.x, note.y + 40.0f });   // empty grid
        expectEquals (at (6.5), 3, "let go");
        transport.stop (false, false);
        p.view->followPass();
        expectEquals (p.view->shownPass(), 0, "stopped again");
    }

    void busy (wwd::test::TestEngine& t)
    {
        beginTest ("A busy clip stays quick to drag and draw");
        Panel p (t, 1000);
        const auto lfo = wwd::addSource (*p.track, wwd::SourceKind::lfo);
        p.put ("humanize", { { "timing", 0.1 }, { "velocity", 10.0 } }, { { lfo.id(), "timing", 0.4f } });
        wwd::setGroove (*p.clip, { "Swing 16ths", 100.0f, 50.0f });
        p.shown();
        const auto time = [] (auto&& work)
        {
            const auto from = juce::Time::getMillisecondCounterHiRes();
            work();
            return juce::Time::getMillisecondCounterHiRes() - from;
        };
        const auto from = p.middle (1);
        p.press (from);
        const auto drag = time ([&] { for (int i = 1; i <= 10; ++i) p.move (from.translated ((float) i * 3.0f, 0.0f), from); }) / 10.0;
        const auto draw = time ([&] { p.view->createComponentSnapshot (p.view->getLocalBounds()); });
        p.release (from.translated (30.0f, 0.0f), from);
        logMessage ("1,000 driven, grooved notes: " + juce::String (drag, 1) + " ms a drag move, " + juce::String (draw, 1) + " ms a picture (Debug)");
        expectLessThan (drag, 400.0);   // a Debug build on a busy machine
        expectLessThan (draw, 3000.0);
    }
};

WrittenNotesTest writtenNotesTest;
} // namespace
