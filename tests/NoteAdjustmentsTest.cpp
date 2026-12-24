#include "engine/Notes.h"
#include "engine/Beat.h"
#include "engine/Clips.h"
#include "engine/Groove.h"
#include "engine/MidiFiles.h"
#include "engine/NoteLayers.h"
#include "engine/Song.h"
#include "engine/Modulation.h"
#include "ui/MapSpot.h"
#include "ui/NoteAdjustments.h"
#include "ui/theme/ThemeLookAndFeel.h"
#include "ui/theme/ThemeManager.h"
#include "TestEngine.h"

namespace
{
namespace te = tracktion;

/** A song at 120 BPM with one MIDI track and an empty 4-bar clip at bar 1. */
struct OpsSong
{
    explicit OpsSong (te::Engine& engine) : edit (te::createEmptyEdit (engine, {}))
    {
        wwd::applySongDefaults (*edit);
        track = wwd::addMidiTrack (*edit, nullptr);
        clip = track->insertMIDIClip (te::TimeRange (te::TimePosition(), te::TimeDuration::fromSeconds (8.0)), nullptr);
    }

    std::unique_ptr<te::Edit> edit;
    te::AudioTrack* track = nullptr;
    te::MidiClip::Ptr clip;
};

/** What a clip plays, in beats from its start: (note-on beat, pitch, velocity, note-off velocity). */
struct Played { double beat; int pitch, velocity, release; };
std::vector<Played> playedBeats (te::MidiClip& clip)
{
    auto sequence = wwd::playbackSequence (clip.getSequenceLooped(), clip, te::MidiList::TimeBase::beats, false);
    sequence.updateMatchedPairs();
    std::vector<Played> out;
    for (auto* e : sequence)
        if (e->message.isNoteOn() && e->noteOffObject != nullptr)
            out.push_back ({ e->message.getTimeStamp(), e->message.getNoteNumber(), e->message.getVelocity(), e->noteOffObject->message.getVelocity() });
    std::sort (out.begin(), out.end(), [] (auto& a, auto& b) { return a.beat < b.beat; });
    return out;
}

const wwd::Note* at (const std::vector<wwd::Note>& notes, double start, int pitch)
{
    for (const auto& n : notes)
        if (std::abs (n.start - start) < 1e-9 && n.pitch == pitch)
            return &n;
    return nullptr;
}

class NoteAdjustmentsTest final : public juce::UnitTest
{
public:
    NoteAdjustmentsTest() : UnitTest ("Notes: operations, groove and release velocity (midi-tools.md 9.4b)", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::test::TestEngine t;

        beginTest ("Adjustment tabs: the first tweak puts one on the notes; it stays tweakable, and reset gives the notes back");
        {
            OpsSong song (t.engine);
            wwd::ClipNotes source (*song.clip);
            const auto fill = [&] (const std::vector<wwd::Note>& some)
            {
                wwd::makeAllPermanent (*song.clip);
                std::vector<wwd::NoteId> old;
                for (const auto& n : source.notes())
                    old.push_back (n.id);
                source.remove (old);
                for (const auto& n : some)
                    source.add (n);
            };
            fill ({ { 0, 0.0, 0.5, 60, 60 }, { 0, 1.0, 0.5, 62, 80 } });
            const auto notes = [&] { return source.notes(); };
            std::set<wwd::NoteId> selected, lit;
            wwd::NoteAdjustments* made = nullptr;
            wwd::NoteAdjustments::Host host;
            host.targets = [&]
            {
                auto some = source.notes();
                std::erase_if (some, [&] (auto& n) { return ! selected.empty() && ! selected.contains (n.id); });
                return some;
            };
            host.selection = [&] { return selected; };
            host.notesChanged = [&] { made->refresh(); };
            host.light = [&] (const std::set<wwd::NoteId>& some) { lit = some; };
            host.place = [&] { return wwd::NotePlace { song.edit->tempoSequence, 0.0, 0.25 }; };
            host.clip = [&] { return song.clip.get(); };
            host.actsOn = [] { return juce::String ("whole clip"); };
            const auto undo = [&] { song.edit->getUndoManager().undo(); made->refresh(); };
            const auto redo = [&] { song.edit->getUndoManager().redo(); made->refresh(); };
            const auto layers = [&] { return (int) wwd::layersOf (*song.clip).size(); };
            const auto listed = [&] (wwd::NoteAdjustments& tabs)
            {
                juce::StringArray out;
                for (const auto& tab : tabs.tabs())
                    if (tab.placed)
                        out.add (tab.kind + ": " + tab.actsOn());
                return out.joinIntoString (", ");
            };
            const auto tabCalled = [&] (wwd::NoteAdjustments& tabs, const juce::String& id)
            {
                for (auto& tab : tabs.tabs())
                    if (tab.id == id || tab.kind == id)
                        return tab;
                return wwd::PortalTab();
            };
            wwd::ActionScope app;
            wwd::Actions actions (app);
            wwd::ThemeLookAndFeel lookAndFeel;   // as the app sets before any window exists
            lookAndFeel.apply (wwd::ThemeManager::graphite());
            juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
            const auto settings = t.folder.getChildFile ("adjustSettings");
            {
                wwd::AppPropertyStorage storage (settings);
                wwd::NoteAdjustments tabs (*song.edit, actions, app, host, &storage);
                made = &tabs;
                tabs.refresh();

                const auto resting = tabs.tabs()[1].id;
                tabs.setValue ("velocity", "add", 10.0);
                tabs.setValue ("velocity", "add", 20.0);   // the same one tweaked: +20, not +30
                expectEquals (notes()[0].velocity, 80, "the notes change as the control does");
                expectEquals (layers(), 1);
                expectEquals (listed (tabs), juce::String ("velocity: whole clip"));
                expectEquals (tabs.placedTab ("velocity"), resting, "the tab goes on as the one on the notes");
                undo();
                expectEquals (notes()[0].velocity, 70, "each change is one undo step");
                undo();
                expectEquals (notes()[0].velocity, 60);
                expectEquals (layers(), 0, "undoing the first tweak takes it off again");
                expectEquals (tabs.value ("velocity", "add"), 0.0);
                redo();
                expectEquals (tabs.value ("velocity", "add"), 10.0);
                tabs.reset ("velocity");
                expectEquals (notes()[0].velocity, 60, "reset puts the notes back");
                expectEquals (layers(), 0);
                expectEquals (tabs.value ("velocity", "add"), 0.0);
                undo();
                expectEquals (notes()[0].velocity, 70, "and undo brings it back");
                tabs.reset ("velocity");

                beginTest ("Adjustment tabs: a drag is one undo step, its controls stay the same ones, and the list changes when it ends");
                {
                    auto told = 0;
                    tabs.onTabsChanged = [&] { ++told; };
                    const auto add = tabCalled (tabs, "velocity").rows.front();
                    add.dragStarted();
                    for (const auto v : { 5.0, 9.0, 0.0, 12.0 })
                        add.set (v);
                    expectEquals (told, 0);
                    expectEquals (add.get(), 12.0);
                    expectEquals (notes()[0].velocity, 72);
                    add.dragEnded();
                    expectEquals (told, 1);
                    undo();
                    expectEquals (notes()[0].velocity, 60);
                    tabs.onTabsChanged = nullptr;
                }

                beginTest ("Adjustment tabs: the ones on the selected notes show, a second one goes on some of them, and each acts on its own");
                {
                    const auto first = notes()[0].id, second = notes()[1].id;
                    selected = { first };
                    tabs.refresh();
                    tabs.setValue ("velocity", "add", 10.0);
                    expectEquals (listed (tabs), juce::String ("velocity: 1 note"));
                    selected = { second };
                    tabs.refresh();
                    expectEquals (listed (tabs), juce::String(), "none on the other note");
                    tabs.setValue ("velocity", "add", -10.0);
                    expect (notes()[0].velocity == 70 && notes()[1].velocity == 70);
                    selected.clear();
                    tabs.refresh();
                    expectEquals (listed (tabs), juce::String ("velocity: 1 note, velocity: 1 note"), "nothing selected: every one on the clip");
                    for (const auto& tab : tabs.tabs())
                        if (! tab.placed && tab.kind == "velocity")
                        {
                            expect (tab.covered, "the resting one waits behind them");
                            tab.another();
                        }
                    auto other = juce::String();
                    for (const auto& tab : tabs.tabs())
                        if (! tab.placed && tab.kind == "velocity" && ! tab.covered)
                            other = tab.id;
                    expect (other.isNotEmpty(), "added again: listed beside them");
                    tabs.setValue (other, "add", 1.0);
                    expect (notes()[0].velocity == 71 && notes()[1].velocity == 71);

                    auto all = tabs.tabs();
                    all[0].pointedAt (true);
                    expect (lit == std::set<wwd::NoteId> { first }, "pointing at a title lights its notes");
                    all[0].pointedAt (false);
                    expect (lit.empty());
                    all[0].setOn (false);
                    expectEquals (notes()[0].velocity, 61);
                    expect (! all[0].isOn());
                    all[0].setOn (true);
                    all[0].menu[0].click();   // Act on the selected notes: all of them with none selected
                    expect (notes()[0].velocity == 71 && notes()[1].velocity == 81);
                    if (all.size() < 3 || all[2].menu.size() < 3)
                        return expect (false, "three at work");
                    expect (all[2].menu[2].shown() && ! all[2].menu[1].shown(), "it stands on the two before it");
                    expect (all[0].menu[1].shown() && ! all[0].menu[2].shown());
                    all[1].remove();
                    expect (notes()[0].velocity == 71 && notes()[1].velocity == 91);
                    tabs.tabs()[1].menu[2].click();   // make permanent, with the one above
                    expect (notes()[0].velocity == 71 && notes()[1].velocity == 91);
                    expectEquals (layers(), 0);
                }

                beginTest ("Adjustment tabs: with no notes a control goes back; a tab handed back by reset never shares its id");
                fill ({});
                tabs.refresh();
                tabs.setValue ("transpose", "steps", 5.0);
                expectEquals (tabs.value ("transpose", "steps"), 0.0);
                fill ({ { 0, 0.0, 0.5, 60, 60 } });
                tabs.refresh();
                tabs.setValue ("transpose", "steps", 5.0);
                tabs.reset ("transpose");
                undo();
                {
                    std::set<juce::String> tabIds;
                    const auto all = tabs.tabs();
                    for (const auto& tab : all)
                        tabIds.insert (tab.id);
                    expectEquals ((int) tabIds.size(), (int) all.size());
                }
                tabs.reset ("transpose");

                beginTest ("Adjustment tabs: dragged to another place, they work in the new order");
                fill ({ { 0, 0.0, 0.5, 60, 60 } });
                tabs.refresh();
                tabs.setValue ("velocity", "setAll", 1.0);   // 100
                tabs.setValue ("velocity", "add", 0.0);
                for (const auto& tab : tabs.tabs())
                    if (tab.covered && tab.kind == "velocity")
                        tab.another();
                {
                    const auto all = tabs.tabs();
                    const auto next = std::find_if (all.begin(), all.end(), [] (auto& tab) { return ! tab.placed && tab.kind == "velocity"; })->id;
                    tabs.setValue (next, "add", 10.0);
                    expectEquals (notes()[0].velocity, 110);
                    tabs.move (next, tabs.placedTab ("velocity"));
                    expectEquals (notes()[0].velocity, 100, "Set all to, last, wins");
                    undo();
                    expectEquals (notes()[0].velocity, 110);
                }

                beginTest ("Adjustment tabs: options start the next one, reach Q, and are saved; a length keeps its unit");
                fill ({ { 0, 0.0, 0.5, 60, 60 }, { 0, 1.3, 0.5, 62, 80 } });
                tabs.refresh();
                tabs.setValue ("quantize", "swing", 50.0);
                expectEquals (layers(), 0, "an option alone changes nothing");
                tabs.setValue ("quantize", "starts", 100.0);
                expectWithinAbsoluteError (notes()[1].start, 1.25 + 0.5 * 0.25 / 3.0, 1.0e-9, "the swung line");
                tabs.setValue ("quantize", "swing", 0.0);
                expectWithinAbsoluteError (notes()[1].start, 1.25, 1.0e-9);
                tabs.setValue ("quantize", "swing", 50.0);
                expectEquals (tabs.quantizeOptions().swing, 0.5);
                expectEquals (tabs.quantizeOptions().starts, 0.0, "Q has its own strength");
                expectEquals (wwd::NoteAdjustments::quantizeOptions (&storage).swing, 0.5, "the arrangement's Q reads the same");
                tabCalled (tabs, "quantize").remove();
                expectWithinAbsoluteError (notes()[1].start, 1.3, 1.0e-9);
                expectEquals (tabs.value ("quantize", "swing"), 50.0, "the next one starts from it");

                wwd::PortalDescription described;
                described.key = "adjustTest";
                described.tabs = tabs.tabs();
                described.required = { "quantize" };
                wwd::Portal portal (std::move (described), nullptr);
                tabs.onTabsChanged = [&] { portal.setTabs (tabs.tabs()); };
                portal.typeInRow ("notes.adjust.humanize.timing", "20 ms");
                expectEquals (layers(), 1);
                expectEquals (tabs.value ("humanize", "timing"), 20.0, "typed in ms over a note value: the row switches");
                expectEquals (tabs.value ("humanize", "timing.unit"), (double) wwd::TimeUnit::milliseconds);
                tabCalled (tabs, tabs.placedTab ("humanize")).remove();
                expectEquals (tabs.value ("humanize", "timing"), 0.0);
                expectEquals (tabs.value ("humanize", "timing.unit"), (double) wwd::TimeUnit::milliseconds, "the unit stays");
                portal.typeInRow ("notes.adjust.quantize.catch", "1/32");
                expectEquals (tabs.value ("quantize", "catch"), 0.125);
                portal.typeInRow ("notes.adjust.quantize.grid.division", "5 per beat");
                expectEquals (tabs.value ("quantize", "grid.division"), 5.0);
                tabs.setValue ("quantize", "grid", 12.0);   // Custom
                expect (tabs.quantizeOptions().grid == wwd::parseGrid ("5 per beat"));
                portal.typeInRow ("notes.adjust.quantize.grid.division", "1/8T");
                expectWithinAbsoluteError (tabs.quantizeOptions().grid->custom.amount, 1.0 / 3.0, 1.0e-9, "one from the list is a division too");

                beginTest ("Adjustment tabs: a preset keeps amounts, options and units; reset puts back the first values");
                tabs.setValue ("quantize", "starts", 80.0);
                portal.savePreset (tabs.placedTab ("quantize"), "Tight");
                tabs.reset ("quantize");
                expectEquals (layers(), 0);
                expect (tabs.quantizeOptions() == wwd::QuantizeOptions(), "reset: as at first");
                portal.applyPreset (tabCalled (tabs, "quantize").id, "Tight");
                expectEquals (layers(), 1);
                expectEquals (tabs.value ("quantize", "starts"), 80.0);
                expectEquals (tabs.quantizeOptions().swing, 0.5);
                expectEquals (tabs.quantizeOptions().catchRange.amount, 0.125);
                undo();
                expectEquals (layers(), 0, "one undo step");

                beginTest ("Adjustment tabs: a source connected to an amount: on the notes by one click, a row for how far, and gone with x, reset or undo");
                {
                    fill ({ { 0, 0.0, 0.5, 60, 60 }, { 0, 1.0, 0.5, 62, 80 } });
                    tabs.refresh();
                    const auto macro = wwd::addSource (*song.track, wwd::SourceKind::macro);
                    const auto follower = wwd::addSource (*song.track, wwd::SourceKind::follower);
                    expect (! wwd::canDrive (follower, *song.clip) && wwd::canDrive (macro, *song.clip));
                    wwd::ControlLearn learn (*song.edit);
                    const auto rowOf = [&] (const juce::String& id) -> std::optional<wwd::PortalRow>
                    {
                        for (const auto& tab : tabs.tabs())
                            for (const auto& row : tab.rows)
                                if (row.id == id && (tab.placed || ! tab.covered))
                                    return row;
                        return {};
                    };
                    const juce::String add ("notes.adjust.velocity.add");
                    const auto by = add + ".by." + macro.id();
                    const auto connect = [&] (const wwd::ModSource& source, const juce::String& id)
                    {
                        auto spot = rowOf (id)->mapSpot();
                        wwd::startMapping (source, {});
                        spot->refresh();
                        const auto connected = spot->choose (false);
                        learn.stop();
                        return connected;
                    };
                    expect (! connect (follower, add), "a Follower lights nothing");
                    expect (rowOf ("notes.adjust.velocity.ramp")->mapSpot == nullptr, "a list can't be moved");
                    expect (! connect (macro, "notes.adjust.groove.amount"), "nor a groove that isn't there");
                    expect (connect (macro, add));
                    expectEquals (layers(), 1, "it's on the notes with every number at its start");
                    expect (rowOf (by).has_value(), "a row for the source");
                    expect (rowOf (add)->moved().has_value());
                    expectEquals (rowOf (add)->moved()->to, 64.0);   // a quarter of -127 to 127
                    portal.typeInRow (by, "-50%");
                    expectEquals (wwd::layersOf (*song.clip)[0].drives[0].by, -0.5f);
                    tabs.setValue ("velocity", "add", 5.0);
                    expectEquals ((int) wwd::layersOf (*song.clip)[0].drives.size(), 1, "a tweak keeps it");
                    expect (connect (macro, "notes.adjust.velocity.lowest"));
                    const auto rows = tabCalled (tabs, tabs.placedTab ("velocity")).rows;
                    const auto lowest = std::find_if (rows.begin(), rows.end(), [] (auto& r) { return r.id == "notes.adjust.velocity.lowest"; });
                    expect (lowest[1].id == "notes.adjust.velocity.highest" && lowest[2].id == "notes.adjust.velocity.lowest.by." + macro.id(), "after the two that share a line");
                    undo();
                    expect (! rowOf ("notes.adjust.velocity.lowest.by." + macro.id()));
                    expectEquals ((int) wwd::notesDrivenBy (*song.edit, macro.id()).size(), 1);
                    expectEquals (wwd::nameOf (wwd::notesDrivenBy (*song.edit, macro.id())[0]), juce::String ("Velocity: Add"));

                    rowOf (by)->marks[0].set (true);
                    expect (! rowOf (by) && ! rowOf (add)->moved().has_value());
                    expectEquals (layers(), 1);
                    undo();
                    undo();
                    expect (connect (macro, add));
                    tabs.reset ("velocity");
                    expectEquals (layers(), 0);
                    expect (! rowOf (by) && wwd::notesDrivenBy (*song.edit, macro.id()).empty(), "reset lets it go");

                    wwd::setGroove (*song.clip, { "Swing 16ths", 50.0f });
                    tabs.refresh();
                    expect (connect (macro, "notes.adjust.groove.amount"));
                    expectEquals ((int) wwd::grooveDrivesOf (*song.clip).size(), 1);
                    tabs.reset ("groove");
                    expect (wwd::grooveDrivesOf (*song.clip).empty());
                    wwd::setGroove (*song.clip, {});
                    tabs.refresh();
                }

                beginTest ("Adjustment tabs: Humanize's ways, a preset from when it had Lean, and New roll");
                fill ({ { 0, 1.0, 0.5, 60, 60 }, { 0, 2.0, 0.5, 62, 80 }, { 0, 3.0, 0.5, 62, 80 } });
                tabs.refresh();
                tabs.reset ("humanize");
                {
                    const auto timing = tabCalled (tabs, "humanize").rows.front();
                    expectEquals ((int) timing.marks.size(), 2);
                    timing.marks[0].set (false);
                    expect (! timing.marks[0].get() && timing.marks[1].get());
                    timing.marks[1].set (false);
                    expect (timing.marks[0].get() && ! timing.marks[1].get(), "turning the last one off turns the other on");
                    tabs.setValue ("humanize", "timing", 0.5);
                    const auto was = notes();
                    expect (was[0].start <= 1.0 && was[1].start <= 2.0 && was[2].start <= 3.0, "only earlier");
                    expect (was[0].start < 1.0);
                    const auto rows = tabCalled (tabs, tabs.placedTab ("humanize")).rows;
                    expect (rows.back().buttons[0].enabled());
                    rows.back().buttons[0].click();
                    expect (! juce::exactlyEqual (notes()[0].start, was[0].start), "New roll");
                    undo();
                    expect (notes() == was);
                    tabs.reset ("humanize");
                    tabCalled (tabs, "humanize").applyPreset ({ { "notes.adjust.humanize.lean", 40.0 }, { "notes.adjust.humanize.velocity", 10.0 } });
                    expect (tabs.value ("humanize", "timing.less") < 0.5 && tabs.value ("humanize", "timing.more") > 0.5, "it leaned late");
                    tabCalled (tabs, "humanize").applyPreset ({ { "notes.adjust.humanize.lean", 0.0 } });
                    expect (tabs.value ("humanize", "timing.less") > 0.5 && tabs.value ("humanize", "timing.more") > 0.5, "it leaned neither way: both");
                    tabs.reset ("humanize");
                }

                beginTest ("Adjustment tabs: Length has its own Ends to the grid; Groove on top off takes the groove with it");
                fill ({ { 0, 0.0, 0.6, 60, 60 } });
                tabs.refresh();
                tabs.setValue ("length", "ends", 100.0);
                expectWithinAbsoluteError (notes()[0].length, 0.5, 1.0e-9);
                expectEquals (tabs.value ("quantize", "ends"), 0.0);
                tabs.reset ("length");
                wwd::setGroove (*song.clip, { "Swing 16ths", 50.0f });
                tabs.setValue ("quantize", "grooveOnTop", 0.0);
                expect (! wwd::grooveOf (*song.clip).isOff());
                tabs.setValue ("quantize", "starts", 100.0);
                expect (wwd::grooveOf (*song.clip).isOff());
                tabs.reset ("quantize");
                expectEquals (wwd::grooveOf (*song.clip).amount, 50.0f, "back on");

                beginTest ("Adjustment tabs: Transpose, Reverse and Mirror work from their amounts");
                fill ({ { 0, 0.0, 0.5, 60, 60 }, { 0, 1.0, 0.5, 64, 80 } });
                tabs.refresh();
                auto scale = wwd::notesSettingsOf (*song.edit);
                scale.scale = 0;   // C major
                wwd::setNotesSettings (*song.edit, scale);
                tabs.setValue ("transpose", "countIn", 1.0);
                expectEquals (layers(), 0);
                tabs.setValue ("transpose", "steps", 2.0);
                expect (at (notes(), 1.0, 67) != nullptr, "two of the song's scale up from E: G");
                tabs.reset ("transpose");
                tabs.setValue ("reverse", "on", 1.0);
                expect (at (notes(), 1.0, 60) != nullptr);
                tabs.setValue ("reverse", "on", 0.0);
                expect (at (notes(), 0.0, 60) != nullptr, "switched off again: as they were");
                tabs.reset ("reverse");
                tabs.setValue ("mirror", "on", 1.0);
                expect (at (notes(), 0.0, 64) != nullptr);
                tabs.reset ("mirror");

                // The tabs as the Properties panel lists them: eight, Quantize first (Groove with Commit and From this clip).
                const auto listing = tabs.tabs();
                expectEquals ((int) listing.size(), 8);
                expectEquals (listing[2].kind, juce::String ("groove"));
                expectEquals (listing[2].rows.back().buttons[1].name, juce::String ("Commit"));
                expect (listing[0].rows.back().buttons.empty());
                tabs.onTabsChanged = nullptr;
                tabs.setValue ("quantize", "swing", 50.0);
                tabs.setValue ("humanize", "timing.unit", (double) wwd::TimeUnit::milliseconds);
                storage.flushSettingsToDisk();
            }
            {
                wwd::AppPropertyStorage storage (settings);
                wwd::NoteAdjustments again (*song.edit, actions, app, host, &storage);
                expectEquals (again.value ("quantize", "swing"), 50.0, "options come back with the app");
                expectEquals (again.value ("humanize", "timing.unit"), (double) wwd::TimeUnit::milliseconds);
                expectEquals (again.value ("quantize", "starts"), 0.0, "amounts don't");
            }
            juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        }

        beginTest ("Fixed length at 1/8; Remove overlaps cuts per pitch and leaves a chord");
        {
            const std::vector<wwd::Note> notes { { 1, 0.0, 2.0, 60, 100 }, { 2, 1.0, 1.0, 60, 100 }, { 3, 0.0, 2.0, 64, 100 }, { 4, 0.0, 2.0, 67, 100 } };
            for (const auto& n : wwd::fixedLength (notes, 0.5))
                expectEquals (n.length, 0.5);
            const auto out = wwd::removeOverlaps (notes);
            expectEquals (out[0].length, 1.0, "the C running into the next C is cut there");
            expectEquals (out[1].length, 1.0);
            expectEquals (out[2].length, 2.0, "the chord's other notes are untouched");
            expectEquals (out[3].length, 2.0);
        }

        beginTest ("Mute: a muted note stays, isn't played, and isn't exported; toggling plays it again");
        {
            OpsSong s (t.engine);
            wwd::ClipNotes source (*s.clip);
            source.add ({ 0, 0.0, 1.0, 60, 100 });
            source.add ({ 0, 1.0, 1.0, 62, 100 });
            source.change (wwd::muteToggled ({ *at (source.notes(), 0.0, 60) }));
            expect (at (source.notes(), 0.0, 60)->muted);
            expectEquals ((int) source.notes().size(), 2);
            const auto played = playedBeats (*s.clip);
            expectEquals ((int) played.size(), 1);
            expectEquals (played[0].pitch, 62);

            const auto file = t.folder.getChildFile ("muted.mid");
            expect (wwd::exportMidiFile (*s.clip, file).isEmpty());
            OpsSong other (t.engine);
            const auto back = wwd::importMidiFile (*other.edit, other.track, file, {});
            expectEquals ((int) wwd::ClipNotes (*back.clips.getFirst()).notes().size(), 1);

            source.change (wwd::muteToggled (source.notes()));   // one muted, one not: all muted
            expectEquals ((int) playedBeats (*s.clip).size(), 0);
            source.change (wwd::muteToggled (source.notes()));   // all muted: all play
            expectEquals ((int) playedBeats (*s.clip).size(), 2);
        }

        beginTest ("Release velocity: 100 goes out as the note-off's velocity, an old note reads 64, a MIDI file keeps it");
        {
            OpsSong s (t.engine);
            wwd::ClipNotes source (*s.clip);
            s.clip->getSequence().addNote (60, te::BeatPosition(), te::BeatDuration::fromBeats (1.0), 100, 0, nullptr);   // as an old song has it
            expectEquals (source.notes()[0].release, 64);
            wwd::Note n { 0, 1.0, 1.0, 62, 90 };
            n.release = 100;
            source.add (n);
            const auto played = playedBeats (*s.clip);
            expectEquals ((int) played.size(), 2);
            expectEquals (played[0].release, 64);
            expectEquals (played[1].release, 100);

            const auto file = t.folder.getChildFile ("release.mid");
            expect (wwd::exportMidiFile (*s.clip, file).isEmpty());
            OpsSong other (t.engine);
            const auto back = wwd::importMidiFile (*other.edit, other.track, file, {});
            const auto notes = wwd::ClipNotes (*back.clips.getFirst()).notes();
            expectEquals (at (notes, 1.0, 62)->release, 100);
            expectEquals (at (notes, 0.0, 60)->release, 64);
        }

        beginTest ("Groove: a groove extracted from off-16ths 20 ticks late plays a straight clip 20 ticks late there at 100%");
        {
            OpsSong played (t.engine);
            constexpr double late = 20.0 / 960.0;
            {
                wwd::ClipNotes source (*played.clip);
                for (int i = 0; i < 16; ++i)
                    source.add ({ 0, i * 0.25 + (i % 2 != 0 ? late : 0.0), 0.2, 42, i % 2 != 0 ? 70 : 110 });
            }
            const auto groove = wwd::extractGroove (wwd::ClipNotes (*played.clip).notes(), "Played");
            expectWithinAbsoluteError (groove.late[1], late, 1e-6);
            expectWithinAbsoluteError (groove.late[0], 0.0, 1e-6);
            expectWithinAbsoluteError (groove.velocity[1], -20.0, 1e-4, "off steps 20 under the average");

            const wwd::GroovePlay play (groove, { "Played", 100.0f, 100.0f }, 0);
            expectWithinAbsoluteError (play.start (0.25, 60), 0.25 + late, 1e-9);
            expectWithinAbsoluteError (play.start (0.5, 60), 0.5, 1e-9);
            expectEquals (play.velocity (0.25, 60, 100), 80);
            expectEquals (play.velocity (0.5, 60, 100), 120);
            const wwd::GroovePlay half (groove, { "Played", 50.0f }, 0);
            expectWithinAbsoluteError (half.start (0.25, 60), 0.25 + late / 2, 1e-9);
            expectEquals (half.velocity (0.25, 60, 100), 100, "velocity amount 0: unchanged");
        }

        beginTest ("Groove: Swing 16ths at 100% is the triplet (as 9.0b's swing); between steps a note moves in proportion");
        {
            const wwd::GroovePlay swing (*std::find_if (wwd::builtInGrooves().begin(), wwd::builtInGrooves().end(), [] (auto& g) { return g.name == "Swing 16ths"; }),
                                         { "Swing 16ths", 100.0f }, 0);
            expectWithinAbsoluteError (swing.start (0.25, 60), 0.25 + 1.0 / 12.0, 1e-9);
            expectWithinAbsoluteError (swing.start (1.0, 60), 1.0, 1e-9);
            expectWithinAbsoluteError (swing.start (0.375, 60), 0.375 + 0.5 / 12.0, 1e-9);
            const wwd::GroovePlay eighths (*std::find_if (wwd::builtInGrooves().begin(), wwd::builtInGrooves().end(), [] (auto& g) { return g.name == "Swing 8ths"; }),
                                           { "Swing 8ths", 100.0f }, 0);
            expectWithinAbsoluteError (eighths.start (0.5, 60), 0.5 + 1.0 / 6.0, 1e-9);
        }

        beginTest ("Groove: Random is seeded (the same every play) and within +-10% of a 1/16");
        {
            const wwd::GroovePlay loose ({ "Straight", 4, std::vector<double> (16, 0.0), std::vector<double> (16, 0.0) }, { "Straight", 0.0f, 0.0f, { 0.025 } }, 7);
            auto differs = 0;
            for (int i = 0; i < 32; ++i)
            {
                const auto b = loose.start (i * 0.25, 60);
                expect (std::abs (b - i * 0.25) <= 0.025 + 1e-9);
                expectEquals (b, loose.start (i * 0.25, 60));
                differs += b != i * 0.25 ? 1 : 0;
            }
            expect (differs > 16);
        }

        beginTest ("Commit writes what the groove plays into the notes and sets None; the clip plays the same");
        {
            OpsSong s (t.engine);
            wwd::ClipNotes source (*s.clip);
            for (int i = 0; i < 8; ++i)
                source.add ({ 0, i * 0.25, 0.2, 60, 100 });
            wwd::setGroove (*s.clip, { "Swing 16ths", 60.0f });
            const auto before = playedBeats (*s.clip);
            expectWithinAbsoluteError (before[1].beat, 0.25 + 0.6 / 12.0, 1e-6);
            s.edit->getUndoManager().beginNewTransaction();
            wwd::commitGroove (*s.clip);
            expect (wwd::grooveOf (*s.clip).isOff());
            expect (at (source.notes(), 0.25 + 0.6 / 12.0, 60) != nullptr);
            const auto after = playedBeats (*s.clip);
            expectEquals ((int) after.size(), (int) before.size());
            for (size_t i = 0; i < after.size(); ++i)
                expectWithinAbsoluteError (after[i].beat, before[i].beat, 1e-6);
            wwd::undo (*s.edit);
            expect (wwd::grooveOf (*s.clip) == wwd::GrooveSettings { "Swing 16ths", 60.0f }, "one undo step brings the groove back");
            expect (at (source.notes(), 0.25, 60) != nullptr);

            wwd::setGroove (*s.clip, { "From another song", 80.0f });   // a clip pasted from a song with that groove
            expect (wwd::grooveOf (*s.clip).isOff(), "a groove this song lacks reads as None");
            expect (! wwd::GroovePlay (*s.clip).isActive(), "and plays straight");
        }

        beginTest ("Shape groove: a built-in is copied and sounds the same; swing as a ratio; one undo step; kept for other songs");
        {
            auto edit = te::createEmptyEdit (t.engine, {});
            auto* track = wwd::addMidiTrack (*edit, nullptr);
            auto clip = track->insertMIDIClip ("Hats", te::TimeRange (te::TimePosition(), te::TimeDuration::fromSeconds (2.0)), nullptr);
            wwd::setGroove (*clip, { "Swing 16ths", 60.0f });
            const auto before = wwd::GroovePlay (*clip).start (0.25, 42);
            edit->getUndoManager().beginNewTransaction();
            wwd::shapeGroove (*clip, [] (wwd::Groove&) {});
            const auto mine = wwd::grooveOf (*clip);
            expectEquals (mine.name, juce::String ("My groove"));
            expectWithinAbsoluteError (wwd::GroovePlay (*clip).start (0.25, 42), before, 1.0e-6);
            wwd::shapeGroove (*clip, [] (wwd::Groove& g) { wwd::setSwing (g, 0.6); g.velocity[4] = -20.0; });
            expectWithinAbsoluteError (wwd::GroovePlay (*clip).start (0.25, 42), 0.3, 1.0e-6);   // 60% of a 1/8
            expectEquals (wwd::GroovePlay (*clip).velocity (1.0, 42, 100), 80);
            const auto shaped = *wwd::findGroove (*edit, mine.name);
            expectWithinAbsoluteError (wwd::swingOf (shaped).value_or (0.0), 0.6, 1.0e-6);
            expect (wwd::saveGroove (t.engine, shaped) && wwd::saveGroove (t.engine, shaped), "and again, in its place");

            edit->getUndoManager().undo();
            expect (wwd::grooveOf (*clip) == wwd::GrooveSettings { "Swing 16ths", 60.0f }, "one undo step, copy and all");
            expect (wwd::songGrooves (*edit).empty());

            auto other = te::createEmptyEdit (t.engine, {});
            auto theirs = wwd::addMidiTrack (*other, nullptr)->insertMIDIClip ("Hats", te::TimeRange (te::TimePosition(), te::TimeDuration::fromSeconds (2.0)), nullptr);
            const auto saved = wwd::savedGrooves (t.engine);
            expectEquals ((int) saved.size(), 1);
            wwd::useSavedGroove (*theirs, saved[0], { {}, 100.0f, 100.0f });
            wwd::useSavedGroove (*theirs, saved[0], { {}, 100.0f, 100.0f });
            expectEquals ((int) wwd::songGrooves (*other).size(), 1, "the same one isn't added twice");
            expectWithinAbsoluteError (wwd::GroovePlay (*theirs).start (0.25, 42), 0.3, 1.0e-6);
        }

        beginTest ("The song's grooves: extracted, renamed, used by a clip, deleted; they and the clip's groove survive save and open");
        {
            const auto file = t.folder.getChildFile ("Songs/Grooves/Grooves.wwdsong");
            {
                wwd::Song song (t.engine, file);
                auto& edit = song.getEdit();
                auto* track = wwd::addMidiTrack (edit, nullptr);
                auto clip = track->insertMIDIClip ("Drums", te::TimeRange (te::TimePosition(), te::TimeDuration::fromSeconds (2.0)), nullptr);
                wwd::ClipNotes source (*clip);
                for (int i = 0; i < 16; ++i)
                    source.add ({ 0, i * 0.25 + (i % 2 != 0 ? 0.02 : 0.0), 0.2, 42, 100 });
                expectEquals (wwd::extractGroove (*clip), juce::String ("Drums"));
                expectEquals (wwd::extractGroove (*clip), juce::String ("Drums 2"), "a second gets its own name");
                expect (wwd::renameGroove (edit, "Drums 2", "Loose"));
                expect (! wwd::renameGroove (edit, "Loose", "Swing 16ths"), "a built-in's name is taken");
                wwd::setGroove (*clip, { "Loose", 80.0f, -20.0f, { 0.05 } });
                wwd::setGroove (*track->insertMIDIClip ("Other", te::TimeRange (te::TimePosition::fromSeconds (2.0), te::TimeDuration::fromSeconds (2.0)), nullptr),
                                { "Drums", 50.0f });
                wwd::deleteGroove (edit, "Drums");
                expect (wwd::grooveOf (*track->getClips()[1]).isOff(), "a clip on a deleted groove goes to none");
                expect (song.save());
            }
            {
                wwd::Song song (t.engine, file);
                auto& edit = song.getEdit();
                const auto own = wwd::songGrooves (edit);
                expectEquals ((int) own.size(), 1);
                expectEquals (own[0].name, juce::String ("Loose"));
                expectWithinAbsoluteError (own[0].late[1], 0.02, 1e-5);
                auto* track = te::getAudioTracks (edit).getLast();
                expect (wwd::grooveOf (*track->getClips()[0]) == wwd::GrooveSettings { "Loose", 80.0f, -20.0f, { 0.05 } });
            }
        }

        beginTest ("Migration: a clip saved with swing opens on Swing 16ths at the same amount, playing the same note-on times");
        {
            OpsSong s (t.engine);
            wwd::ClipNotes source (*s.clip);
            for (int i = 0; i < 8; ++i)
                source.add ({ 0, i * 0.25, 0.2, 60, 100 });
            s.clip->state.setProperty ("swing", 40.0f, nullptr);   // as 9.0b-9.4a saved it
            wwd::migrateSwing (*s.edit);
            expect (wwd::grooveOf (*s.clip) == wwd::GrooveSettings { "Swing 16ths", 40.0f });
            expect (! s.clip->state.hasProperty ("swing"));
            const auto played = playedBeats (*s.clip);
            for (int i = 0; i < 8; ++i)   // 9.0b's swing: an off 16th late by amount x a third of a 16th
                expectWithinAbsoluteError (played[(size_t) i].beat, i * 0.25 + (i % 2 != 0 ? 0.4 * 0.25 / 3.0 : 0.0), 1e-6);
        }
    }
};

static NoteAdjustmentsTest noteAdjustmentsTest;
} // namespace
