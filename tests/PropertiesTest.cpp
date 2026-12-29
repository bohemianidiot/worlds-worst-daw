#include "TestEngine.h"
#include "engine/Clips.h"
#include "engine/ClipTime.h"
#include "engine/Mixer.h"
#include "engine/Song.h"
#include "engine/Timeline.h"
#include "engine/Tracks.h"
#include "engine/AppSettings.h"
#include "engine/Beat.h"
#include "engine/SongPiece.h"
#include "engine/Sampler.h"
#include "engine/Session.h"
#include "ui/ArrangementView.h"
#include "ui/BeatView.h"
#include "ui/SessionView.h"
#include "ui/ClipRows.h"
#include "ui/TrackRows.h"
#include "ui/theme/ThemeLookAndFeel.h"
#include "ui/theme/ThemeManager.h"

namespace
{
namespace te = tracktion;

/** The windows' Properties (properties-portal.md "Other windows"): the rows clips and tracks have everywhere, on one thing
    and on several, and a panel laying them out beside its content. */
class PropertiesTest final : public juce::UnitTest
{
public:
    PropertiesTest() : UnitTest ("Properties: clips, tracks, beside a panel", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::ThemeLookAndFeel lookAndFeel;
        lookAndFeel.apply (wwd::ThemeManager::graphite());
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        wwd::test::TestEngine t;
        clips (t);
        tracks (t);
        arrangement (t);
        beat (t);
        session (t);
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    }

private:
    struct NoScope final : wwd::ActionScope {};

    static te::ClipPosition at (double start, double length)
    {
        return { te::TimeRange (te::TimePosition::fromSeconds (start), te::TimeDuration::fromSeconds (length)) };
    }

    /** As a hand does: a drag by `amount` (a number) or that many grid steps (a field), and a typed number. */
    static void drag (const wwd::PortalRow& row, double amount)
    {
        row.dragStarted();
        row.shift != nullptr ? row.shift (amount) : row.nudge (juce::roundToInt (amount));
        if (row.dragEnded != nullptr)
            row.dragEnded();
    }
    static void type (const wwd::PortalRow& row, double value)
    {
        row.dragStarted();
        row.set (value);
        if (row.dragEnded != nullptr)
            row.dragEnded();
    }

    void clips (wwd::test::TestEngine& t)
    {
        const auto tone = t.folder.getChildFile ("tone.wav");
        wwd::test::writeTone (tone);
        auto edit = te::createEmptyEdit (t.engine, {});   // 120 BPM: a beat is half a second
        auto* sounds = wwd::addAudioTrack (*edit);
        auto* notes = wwd::addMidiTrack (*edit, nullptr);
        te::WaveAudioClip::Ptr a = te::insertWaveClip (*sounds, "a", tone, at (1.0, 0.5), te::DeleteExistingClips::no);
        te::WaveAudioClip::Ptr b = te::insertWaveClip (*sounds, "b", tone, at (3.0, 0.5), te::DeleteExistingClips::no);
        te::MidiClip::Ptr m = notes->insertMIDIClip ("m", at (2.0, 2.0).time, nullptr);
        juce::Array<te::Clip*> chosen { a.get(), b.get(), m.get() };
        const wwd::ClipRows rows { "test", { *edit, [&] { return chosen; }, [] { return 1.0; } } };
        auto& undo = edit->getUndoManager();
        const auto startOf = [] (te::Clip& c) { return c.getPosition().getStart().inSeconds(); };
        const auto lengthOf = [] (te::Clip& c) { return c.getPosition().getLength().inSeconds(); };

        beginTest ("Several clips' Gain reads mixed, moves together, takes a typed value, and leaves MIDI clips alone; each is one undo step");
        a->setGainDB (-6.0f);
        const auto gain = rows.gain();
        expect (gain.mixed());
        drag (gain, 3.0);
        expectWithinAbsoluteError (a->getGainDB(), -3.0f, 0.01f);
        expectWithinAbsoluteError (b->getGainDB(), 3.0f, 0.01f);
        undo.undo();
        expectWithinAbsoluteError (a->getGainDB(), -6.0f, 0.01f);
        expectWithinAbsoluteError (b->getGainDB(), 0.0f, 0.01f);
        type (gain, -12.0);
        expect (! gain.mixed());
        expectWithinAbsoluteError (b->getGainDB(), -12.0f, 0.01f);
        undo.undo();
        chosen = { m.get() };
        expect (! gain.shown());
        chosen = { a.get(), b.get(), m.get() };

        beginTest ("Start is the earliest one's; typed or dragged the rest keep their distance, and it stops at the song's start");
        const auto start = rows.start();
        expectEquals (start.fieldText(), wwd::positionText (*edit, 2.0));
        start.setFieldText ("1.4");   // the 4th beat: 1.5 s
        expectWithinAbsoluteError (startOf (*a), 1.5, 1e-6);
        expectWithinAbsoluteError (startOf (*b), 3.5, 1e-6);
        expectWithinAbsoluteError (startOf (*m), 2.5, 1e-6);
        undo.undo();
        expectWithinAbsoluteError (startOf (*b), 3.0, 1e-6);
        start.setFieldText ("+0.1");
        expectWithinAbsoluteError (startOf (*a), 1.5, 1e-6);
        undo.undo();
        drag (start, -5.0);
        expectWithinAbsoluteError (startOf (*a), 0.0, 1e-6);
        expectWithinAbsoluteError (startOf (*m), 1.0, 1e-6);
        undo.undo();
        expectWithinAbsoluteError (startOf (*a), 1.0, 1e-6);

        beginTest ("A clip moved by its Start replaces what it lands on, once the drag is over");
        chosen = { a.get() };
        start.setFieldText ("2.3");   // beat 6: on top of b
        expectEquals (sounds->getClips().size(), 1);
        undo.undo();
        expectEquals (sounds->getClips().size(), 2);

        beginTest ("Length moves the end: a sound stops at its own, notes don't; +0.1 changes each by a beat");
        chosen = { a.get(), m.get() };
        const auto length = rows.length();
        expectEquals (length.fieldText(), juce::String ("mixed"));
        const auto whole = wwd::wholeLength (*a).inSeconds();
        length.setFieldText ("+4");
        expectWithinAbsoluteError (lengthOf (*a), whole, 1e-3);
        expectWithinAbsoluteError (lengthOf (*m), 10.0, 1e-6);
        undo.undo();
        expectWithinAbsoluteError (lengthOf (*m), 2.0, 1e-6);
        chosen = { m.get() };
        length.setFieldText ("0.1");
        expectWithinAbsoluteError (lengthOf (*m), 0.5, 1e-6);
        undo.undo();
        drag (length, -30.0);
        expect (lengthOf (*m) > 0.0, "never gone");
        undo.undo();

        beginTest ("Fades: a time or a note value, no longer than the clip, with a shape while there's one");
        chosen = { a.get(), b.get() };
        const auto fades = rows.fades();
        const auto& in = fades[0];
        expect (! fades[1].shown());
        type (in, *in.parse ("100 ms"));
        expectWithinAbsoluteError (a->getFadeIn().inSeconds(), 0.1, 1e-4);
        expect (fades[1].shown());
        in.setUnit (1);   // read as a note value: the same length
        expectWithinAbsoluteError (a->getFadeIn().inSeconds(), 0.1, 1e-4);
        type (in, *in.parse ("1/8"));
        expectWithinAbsoluteError (b->getFadeIn().inSeconds(), 0.25, 1e-4);
        type (in, *in.parse ("1/1"));
        expectWithinAbsoluteError (b->getFadeIn().inSeconds(), 0.5, 1e-4);
        type (fades[1], 2.0);
        expect (a->getFadeInType() == te::AudioFadeCurve::sCurve);
        type (in, *in.parse ("0"));
        expect (! fades[1].shown());

        beginTest ("Names, colours and Repeat go to every clip");
        chosen = { a.get(), b.get() };
        const auto name = rows.name();
        expectEquals (name.fieldText(), juce::String ("mixed"));
        name.setFieldText ("Loop");
        expect (a->getName() == "Loop" && b->getName() == "Loop");
        const auto repeat = rows.repeat();
        type (repeat, 1.0);
        expect (wwd::loops (*a) && wwd::loops (*b));
        wwd::setLooping (*b, false);
        expect (repeat.get() < 0.0, "mixed");
        chosen = {};   // nothing there: nothing happens
        name.setFieldText ("Gone");
        start.setFieldText ("5");
        length.setFieldText ("5");
        type (gain, 0.0);
        expectEquals (a->getName(), juce::String ("Loop"));
    }

    void tracks (wwd::test::TestEngine& t)
    {
        beginTest ("Tracks: one name for several, an output every one of them can take, and no input on a bus");
        auto edit = te::createEmptyEdit (t.engine, {});
        auto* a = wwd::addAudioTrack (*edit);
        auto* b = wwd::addAudioTrack (*edit);
        auto* bus = wwd::addBus (*edit);
        juce::Array<te::Track*> chosen { a, b };
        const auto rows = wwd::trackRows ("test", *edit, [&] { return chosen; }, [] {});
        const auto row = [&] (const juce::String& id) -> const wwd::PortalRow& { return *std::find_if (rows.begin(), rows.end(), [&] (const wwd::PortalRow& r) { return r.id == "test." + id; }); };
        row ("name").setFieldText ("Guitar");
        expect (a->getName() == "Guitar" && b->getName() == "Guitar");
        expect (row ("output").options() == juce::StringArray { "Main", bus->getName() });
        type (row ("output"), 1.0);
        expect (wwd::outputOf (*a) == bus && wwd::outputOf (*b) == bus);
        edit->getUndoManager().undo();
        expect (wwd::outputOf (*a) == nullptr && wwd::outputOf (*b) == nullptr);
        wwd::routeTo (*a, bus);
        expect (row ("output").get() < 0.0, "mixed");
        expect (row ("input").shown());
        chosen = { bus };
        expect (! row ("input").shown() && ! row ("monitor").shown() && row ("output").shown());
        chosen = { a, bus, edit->getMasterTrack() };   // each row takes the ones that have it
        expect (row ("input").shown() && row ("monitor").shown() && row ("output").shown() && row ("colour").shown());
        row ("name").setFieldText ("Both");
        expect (a->getName() == "Both" && bus->getName() == "Both" && edit->getMasterTrack()->getName() != "Both");
        chosen = { edit->getMasterTrack() };
        expect (! row ("name").enabled() && ! row ("output").shown() && ! row ("colour").shown());
    }

    void arrangement (wwd::test::TestEngine& t)
    {
        beginTest ("A panel makes room for its content's Properties: folded at first, open, on the other side, closed; its place is kept");
        wwd::Song song (t.engine, t.folder.getChildFile ("Beside").getChildFile ("Beside.wwdsong"));
        auto& edit = song.getEdit();
        wwd::addAudioTrack (edit);
        wwd::SongWatcher watcher (edit);
        wwd::Selection selection (edit, watcher);
        NoScope scope;
        wwd::Actions actions (scope);
        wwd::SongPiece clipboard;
        wwd::ToolOptions toolOptions (nullptr);
        wwd::ArrangementView view (edit, *t.storage, selection, watcher, actions, clipboard, toolOptions);
        wwd::Panel panel (wwd::Zone::arrangement, "Arrangement", view);
        panel.setSize (1000, 500);
        auto& portal = view.propertiesPanel();
        const auto all = view.getWidth() + portal.getWidth();
        expect (portal.isVisible() && portal.getWidth() < 60 && view.getWidth() > 900, "a strip");
        expect (! view.propertiesShown() && view.innerLayout().isEmpty());
        actions.run ("view.properties", &view);
        expect (view.propertiesShown() && portal.getX() == view.getRight() && portal.getWidth() > 100);
        expectEquals (view.getWidth() + portal.getWidth(), all);
        const auto open = view.innerLayout();
        expect (open.isNotEmpty(), "open isn't how it starts, so it's kept");
        actions.run ("view.properties", &view);
        expect (! portal.isVisible() && view.getWidth() == all);
        view.setInnerLayout (open);
        expect (view.propertiesShown());
        view.setInnerLayout (R"({"properties": "left", "propertiesFolded": false})");
        expect (view.getX() == portal.getRight());

        beginTest ("Automation goes with a clip moved by its Start field");
        {
            auto* track = wwd::addMidiTrack (edit, nullptr);
            auto* clip = wwd::addClip (*track, { wwd::te::TimePosition(), wwd::te::TimePosition::fromSeconds (2.0) });
            expect (clip != nullptr);
            auto& gain = track->getVolumePlugin()->volParam->getCurve();
            gain.addPoint (wwd::te::TimePosition::fromSeconds (0.5), 0.2f, 0.0f);
            gain.addPoint (wwd::te::TimePosition::fromSeconds (1.5), 0.7f, 0.0f);
            const auto was = gain.getValueAt (wwd::te::TimePosition::fromSeconds (1.0));
            edit.getUndoManager().beginNewTransaction();
            selection.selectClips ({ clip });
            portal.typeInRow ("arrangement.clip.start", "3");   // 4 s, at 120
            expectWithinAbsoluteError (clip->getPosition().getStart().inSeconds(), 4.0, 1e-6);
            expectWithinAbsoluteError (gain.getValueAt (wwd::te::TimePosition::fromSeconds (5.0)), was, 1.0e-3f);
            edit.getUndoManager().undo();
            expectEquals (gain.getNumPoints(), 2);
            selection.selectClips ({});
        }

        beginTest ("The tempo at the playhead: the mark in force there changes, in one undo step");
        wwd::setTempoAt (edit, {}, 100.0);
        portal.typeInRow ("arrangement.song.tempo", "90");
        expectWithinAbsoluteError (wwd::tempoAt (edit, {}), 90.0, 1e-6);
        edit.getUndoManager().undo();
        expectWithinAbsoluteError (wwd::tempoAt (edit, {}), 100.0, 1e-6);
    }

    void beat (wwd::test::TestEngine& t)
    {
        beginTest ("Beat: the selected row's Sampler, typed in its own units, one undo step each; its note swaps with a row already on it");
        wwd::Song song (t.engine, t.folder.getChildFile ("BeatRows").getChildFile ("BeatRows.wwdsong"));
        auto& edit = song.getEdit();
        auto* track = wwd::addBeatTrack (edit);
        wwd::SongWatcher watcher (edit);
        wwd::Selection selection (edit, watcher);
        NoScope scope;
        wwd::Actions actions (scope);
        wwd::BeatView view (song, *t.storage, selection, watcher, actions);
        wwd::Panel panel (wwd::Zone::beat, "Beat", view);
        panel.setSize (1000, 500);
        auto& portal = view.propertiesPanel();
        expect (! portal.isVisible(), "nothing to be about");

        te::MidiClip::Ptr clip = track->insertMIDIClip ("beat", { te::TimePosition(), te::TimePosition::fromSeconds (2.0) }, nullptr);
        wwd::setLooping (*clip, true);
        selection.selectTrack (track);
        selection.editClip (clip.get());
        view.showProperties (true);
        expect (portal.isVisible());
        const auto rows = wwd::rowsOf (*track);
        auto &first = *rows[0], &second = *rows[1];
        wwd::setSelectedRow (*track, first.getRowNote());
        portal.typeInRow ("beat.row.volume", "-6");
        expectWithinAbsoluteError (first.volume->getCurrentValue(), -6.0f, 0.05f);
        portal.typeInRow ("beat.row.tune", "-5");
        expectWithinAbsoluteError (first.tune->getCurrentValue(), -5.0f, 0.01f);
        expectWithinAbsoluteError (second.tune->getCurrentValue(), 0.0f, 0.01f);
        wwd::undo (edit);
        expectWithinAbsoluteError (first.tune->getCurrentValue(), 0.0f, 0.01f);
        expectWithinAbsoluteError (first.volume->getCurrentValue(), -6.0f, 0.05f);
        wwd::undo (edit);
        expectWithinAbsoluteError (first.volume->getCurrentValue(), 0.0f, 0.05f);

        const auto a = first.getRowNote(), b = second.getRowNote();
        portal.typeInRow ("beat.row.note", juce::String (b));
        expect (first.getRowNote() == b && second.getRowNote() == a);
        expectEquals (wwd::selectedRow (*track), b, "still the same sound's row");

        beginTest ("Beat: Length takes steps or bars, and Step size agrees with the header; a row height of your own is kept until it's automatic again");
        portal.setSide (wwd::Portal::Pane::settings);
        portal.typeInRow ("beat.clip.length", "14");
        expectEquals (wwd::stepsOf (*clip), 14);
        portal.typeInRow ("beat.clip.length", "2 bars");
        expectEquals (wwd::stepsOf (*clip), 32);
        wwd::undo (edit);
        expectEquals (wwd::stepsOf (*clip), 14);
        portal.typeInRow ("beat.view.rowHeight", "80");
        expectEquals (t.storage->get (wwd::settings::beatRowHeight), 80);
        t.storage->reset (wwd::settings::beatRowHeight);
        expectEquals (t.storage->get (wwd::settings::beatRowHeight), 0);
    }

    static void click (juce::Component& on, const char* element)
    {
        for (int y = 0; y < on.getHeight(); y += 6)
            for (int x = 0; x < on.getWidth(); x += 6)
                if (const auto* found = dynamic_cast<wwd::DrawsElements&> (on).elementAt ({ x, y }); found != nullptr && juce::String (found) == element)
                {
                    const auto now = juce::Time::getCurrentTime();
                    const juce::Point<float> at ((float) x + 3.0f, (float) y + 3.0f);
                    const juce::MouseEvent e (juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys::leftButtonModifier,
                                              juce::MouseInputSource::defaultPressure, 0.0f, 0.0f, 0.0f, 0.0f, &on, &on, now, at, now, 1, false);
                    on.mouseDown (e);
                    return on.mouseUp (e);
                }
    }

    void session (wwd::test::TestEngine& t)
    {
        beginTest ("Session: how several cells launch differs until one change sets them all");
        wwd::Song song (t.engine, t.folder.getChildFile ("Cells").getChildFile ("Cells.wwdsong"));
        auto& edit = song.getEdit();
        auto* track = wwd::addMidiTrack (edit, nullptr);
        wwd::ensureScenes (edit, 4);
        te::Clip::Ptr one = wwd::addCell (*track, 0), two = wwd::addCell (*track, 1);
        wwd::SongWatcher watcher (edit);
        wwd::Selection selection (edit, watcher);
        NoScope scope;
        wwd::Actions actions (scope);
        wwd::SongPiece clipboard;
        wwd::SessionView view (edit, *t.storage, selection, watcher, actions, clipboard);
        wwd::Panel panel (wwd::Zone::arrangement, "Session", view);
        panel.setSize (1100, 500);
        view.showProperties (true);
        auto& portal = view.propertiesPanel();
        selection.selectClips ({ one.get(), two.get() });
        view.showProperties (true);
        wwd::setLaunchMode (*two, wwd::LaunchMode::gate);
        expect (wwd::launchMode (*one) != wwd::launchMode (*two));
        portal.setRowValue ("session.launch.press", (double) (int) wwd::LaunchMode::toggle);
        expect (wwd::launchMode (*one) == wwd::LaunchMode::toggle && wwd::launchMode (*two) == wwd::LaunchMode::toggle);

        portal.setRowValue ("session.launch.startsAt", 1.0 + wwd::launchChoiceOf (te::LaunchQType::quarter));
        for (const auto& c : { one, two })
            expect (! c->usesGlobalLaunchQuatisation() && c->getLaunchQuantisation()->type.get() == te::LaunchQType::quarter);
        portal.setRowValue ("session.launch.startsAt", 0.0);
        expect (one->usesGlobalLaunchQuatisation() && two->usesGlobalLaunchQuatisation());

        beginTest ("Properties hidden with their panel (another tab, another workspace) catch up when it's back");
        {
            juce::Component window;
            window.setSize (1100, 500);
            window.addToDesktop (0);
            window.setVisible (true);
            window.addAndMakeVisible (panel);
            view.showProperties (true);
            expect (portal.isShowing());
            const auto countRows = [&] { return portal.rowBounds ("session.launch.press").isEmpty() ? 0 : 1; };
            expectEquals (countRows(), 1);
            panel.setVisible (false);
            selection.selectClips ({});
            selection.dispatchPendingMessages();
            expectEquals (countRows(), 1, "not kept up while nobody can see it");
            panel.setVisible (true);
            expectEquals (countRows(), 0);
            selection.selectClips ({ one.get(), two.get() });
            selection.dispatchPendingMessages();
            click (view, "arrangement/session/scene");
            expectEquals (countRows(), 0, "a scene's rows");
            selection.selectClips ({ one.get() });
            selection.dispatchPendingMessages();
            click (view, "arrangement/session/scene");
            click (view, "arrangement/session/cell");
            expectEquals (countRows(), 1, "the cell's again, though it was selected all along");
            window.removeChildComponent (&panel);
        }

        beginTest ("Session: a cell's Length is how long it goes before it comes round");
        portal.typeInRow ("session.clip.loopLength", "2.0.000");
        expectWithinAbsoluteError (one->getLoopLengthBeats().inBeats(), 8.0, 1.0e-3);
        wwd::undo (edit);
        expectWithinAbsoluteError (one->getLoopLengthBeats().inBeats(), 4.0, 1.0e-3);

        beginTest ("Session: a click on a scene's name shows its name and colour; the grid's Launch and the sizes are its settings");
        click (view, "arrangement/session/scene");
        view.showProperties (true);
        portal.typeInRow ("session.scene.name", "Drop");
        expectEquals (wwd::sceneName (edit, 0), juce::String ("Drop"));
        wwd::undo (edit);
        expectEquals (wwd::sceneName (edit, 0), juce::String());
        portal.setSide (wwd::Portal::Pane::settings);
        portal.setRowValue ("session.song.launch", wwd::launchChoiceOf (te::LaunchQType::twoBars));
        expect (edit.getLaunchQuantisation().type.get() == te::LaunchQType::twoBars);
        portal.typeInRow ("session.view.rowHeight", "90");
        expectEquals (t.storage->getCellSize().y, 90);
        expectEquals (t.storage->getCellSize().x, 0, "the other stays the theme's");
        portal.typeInRow ("session.view.rowHeight", "0");
        expectEquals (t.storage->getCellSize().y, 0);
    }
};

PropertiesTest propertiesTest;
} // namespace
