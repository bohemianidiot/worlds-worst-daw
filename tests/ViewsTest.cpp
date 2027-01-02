#include "TestEngine.h"
#include "engine/Automation.h"
#include "engine/Clips.h"
#include "engine/Mixer.h"
#include "engine/Devices.h"
#include "engine/SongPiece.h"
#include "engine/Effects.h"
#include "engine/Instruments.h"
#include "engine/MixDevices.h"
#include "engine/Session.h"
#include "engine/Song.h"
#include "engine/Timeline.h"
#include "engine/Tracks.h"
#include "ui/Actions.h"
#include "ui/ArrangementView.h"
#include "ui/AudioView.h"
#include "ui/DeviceFace.h"
#include "ui/MixerView.h"
#include "ui/NotesView.h"
#include "ui/Panel.h"
#include "ui/RackHead.h"
#include "ui/Selection.h"
#include "ui/SessionView.h"
#include "ui/SongWatcher.h"
#include "ui/TrackMenus.h"
#include "ui/Workspace.h"
#include "ui/WorkspaceBar.h"
#include "ui/theme/Elements.h"
#include "ui/theme/ThemeLookAndFeel.h"
#include "ui/theme/ThemeManager.h"

namespace
{
namespace te = tracktion;

/** The parts of a view drawn as an element, in the order they stand in it. */
std::vector<juce::Component*> partsNamed (juce::Component& in, const juce::String& element)
{
    std::vector<juce::Component*> found;
    for (auto* c : in.getChildren())
    {
        if (const auto* e = wwd::elementOf (*c); e != nullptr && element == e->name)
            found.push_back (c);
        for (auto* inside : partsNamed (*c, element))
            found.push_back (inside);
    }
    return found;
}

juce::MouseEvent mouse (juce::Component& c, juce::Point<float> at, juce::Point<float> down, bool moved,
                        juce::ModifierKeys mods = juce::ModifierKeys::leftButtonModifier)
{
    const auto now = juce::Time::getCurrentTime();
    return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), at, mods,
                             0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now, down, now, 1, moved);
}

void drag (juce::Component& c, juce::Point<float> from, juce::Point<float> to)
{
    c.mouseDown (mouse (c, from, from, false));
    c.mouseDrag (mouse (c, to, from, true));
    c.mouseUp (mouse (c, to, from, true));
}

struct NoScope final : wwd::ActionScope {};

class ViewsTest final : public juce::UnitTest
{
public:
    ViewsTest() : UnitTest ("Views: device pictures, the pinned Main row, workspace tabs", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::test::TestEngine t;
        wwd::ThemeLookAndFeel lookAndFeel;
        lookAndFeel.apply (wwd::ThemeManager::graphite());
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        devicePictures (t);
        pinnedMain (t);
        clipClicks (t);
        arrangementTools (t);
        drawTool (t);
        slipAndStretch (t);
        audioTools (t);
        laneColours (t, lookAndFeel);
        tempoTags (t);
        pickedLast (t);
        tabs (t);
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    }

private:
    void devicePictures (wwd::test::TestEngine& t)
    {
        wwd::Song song (t.engine, t.folder.getChildFile ("Faces").getChildFile ("Faces.wwdsong"));
        auto& edit = song.getEdit();
        auto& track = *te::getAudioTracks (edit)[0];
        const auto create = [&] (const char* type)
        {
            auto plugin = edit.getPluginCache().createNewPlugin (type, {});
            track.pluginList.insertPlugin (plugin, 0, nullptr);
            return plugin;
        };
        const auto value = [] (const te::AutomatableParameter::Ptr& p) { return p->getCurrentValue(); };

        beginTest ("Dragging a filter's picture turns cutoff across and resonance up, one undo step; a double-click puts them back");
        {
            auto plugin = create (wwd::FilterPlugin::xmlTypeName);
            auto& filter = dynamic_cast<wwd::FilterPlugin&> (*plugin);
            auto face = wwd::DeviceFace::forPlugin (*plugin);
            face->setSize (240, 120);
            const auto cutoff = value (filter.cutoff), resonance = value (filter.resonance);
            edit.getUndoManager().beginNewTransaction();
            drag (*face, { 100.0f, 80.0f }, { 150.0f, 40.0f });
            expectGreaterThan (value (filter.cutoff), cutoff);
            expectGreaterThan (value (filter.resonance), resonance);
            wwd::undo (edit);
            expectWithinAbsoluteError (value (filter.cutoff), cutoff, 0.5f);
            expectWithinAbsoluteError (value (filter.resonance), resonance, 0.001f);

            drag (*face, { 100.0f, 80.0f }, { 150.0f, 40.0f });
            static_cast<juce::Component&> (*face).mouseDoubleClick (mouse (*face, { 100.0f, 80.0f }, { 100.0f, 80.0f }, false));
            expectWithinAbsoluteError (value (filter.cutoff), *filter.cutoff->getDefaultValue(), 0.5f);
            expectWithinAbsoluteError (value (filter.resonance), *filter.resonance->getDefaultValue(), 0.001f);
        }

        beginTest ("A synth's envelope picture: its start drags the attack alone");
        {
            auto plugin = create (wwd::SynthPlugin::xmlTypeName);
            auto& synth = dynamic_cast<wwd::SynthPlugin&> (*plugin);
            auto face = wwd::DeviceFace::forPlugin (*plugin);
            face->setSize (240, 120);
            const auto attack = value (synth.attack), decay = value (synth.decay), sustain = value (synth.sustain), release = value (synth.release);
            drag (*face, { 14.0f, 60.0f }, { 60.0f, 60.0f });
            expectGreaterThan (value (synth.attack), attack);
            expectEquals (value (synth.decay), decay);
            expectEquals (value (synth.sustain), sustain);
            expectEquals (value (synth.release), release);
        }

        beginTest ("An EQ's handle drags its band's frequency");
        {
            auto plugin = create (wwd::EqPlugin::xmlTypeName);
            auto& eq = dynamic_cast<wwd::EqPlugin&> (*plugin);
            auto face = wwd::DeviceFace::forPlugin (*plugin);
            face->setSize (400, 160);
            // Its handles sit on the 0 dB line at first, halfway down: look along it for the pointer to change.
            const juce::MouseCursor hand (juce::MouseCursor::DraggingHandCursor);   // held, or each look makes it anew
            juce::Point<float> handle;
            bool found = false;
            for (int x = 2; x < 398 && ! found; x += 4)
            {
                static_cast<juce::Component&> (*face).mouseMove (mouse (*face, { (float) x, 80.0f }, { (float) x, 80.0f }, false));
                if (face->getMouseCursor() == hand)
                {
                    handle = { (float) x, 80.0f };
                    found = true;
                }
            }
            expect (found, "a handle");
            std::vector<float> before;
            for (auto& band : eq.bands)
                before.push_back (value (band.frequency));
            drag (*face, handle, handle.translated (30.0f, 0.0f));
            int moved = 0;
            for (size_t i = 0; i < eq.bands.size(); ++i)
                moved += value (eq.bands[i].frequency) > before[i] ? 1 : 0;
            expectEquals (moved, 1);
        }
    }

    void pinnedMain (wwd::test::TestEngine& t)
    {
        beginTest ("With more tracks than fit, a click on Main's pinned row is Main's, in the header and the lanes");
        wwd::Song song (t.engine, t.folder.getChildFile ("Pinned").getChildFile ("Pinned.wwdsong"));
        auto& edit = song.getEdit();
        for (int i = 0; i < 12; ++i)
            wwd::addAudioTrack (edit);
        wwd::SongWatcher watcher (edit);
        wwd::Selection selection (edit, watcher);
        NoScope scope;
        wwd::Actions actions (scope);
        wwd::SongPiece clipboard;
        wwd::ToolOptions toolOptions (nullptr);
        wwd::ArrangementView view (edit, *t.storage, selection, watcher, actions, clipboard, toolOptions);
        view.setVisible (true);   // else nothing is under the mouse
        view.setSize (900, 420);
        watcher.flush();

        const auto click = [&] (juce::Point<int> at)
        {
            selection.selectTrack (nullptr);
            auto* target = view.getComponentAt (at);
            expect (target != nullptr);
            const auto local = target->getLocalPoint (&view, at).toFloat();
            target->mouseDown (mouse (*target, local, local, false));
            target->mouseUp (mouse (*target, local, local, false));
        };
        auto& main = *edit.getMasterTrack();

        wwd::setPinsMain (edit, true);
        watcher.flush();
        view.resized();
        for (const auto at : { juce::Point<int> (60, 405), juce::Point<int> (600, 405) })
        {
            click (at);
            expect (selection.isSelected (main), "pinned: " + at.toString());
        }

        wwd::setPinsMain (edit, false);
        watcher.flush();
        view.resized();
        for (const auto at : { juce::Point<int> (60, 405), juce::Point<int> (600, 405) })
        {
            click (at);
            expect (! selection.isSelected (main), "scrolled: " + at.toString());
            if (at.x > 100)   // in the lanes there's always a track there
                expect (selection.getTrack() != nullptr, "the track under it instead");
        }

        // Its lanes open: in a small panel they scroll with the tracks, and its own row stays; in a tall one they stay too.
        wwd::setPinsMain (edit, true);
        wwd::showLane (*wwd::te::getAudioTracks (edit)[0]->getVolumePlugin()->volParam);
        wwd::showLane (*wwd::faderOf (main)->volParam);
        for (const auto height : { 220, 1200 })
        {
            view.setSize (900, height);
            watcher.flush();
            view.resized();
            const juce::MouseWheelDetails up { 0.0f, 100.0f, false, false, false };
            view.mouseWheelMove (mouse (view, { 600.0f, 100.0f }, { 600.0f, 100.0f }, false), up);
            click ({ 600, height - 15 });
            expect (selection.isSelected (main), juce::String (height));
            click ({ 600, height - 75 });
            expect (selection.isSelected (main) == (height == 1200), "over it: a track in a small panel, " + juce::String (height));
            const auto shot = view.createComponentSnapshot (view.getLocalBounds());
            expect (shot.isValid());
        }
    }

    void clipClicks (wwd::test::TestEngine& t)
    {
        beginTest ("A click on a clip selects it and puts the edit cursor there; a Shift-click adds the clip alone");
        wwd::Song song (t.engine, t.folder.getChildFile ("Clicks").getChildFile ("Clicks.wwdsong"));
        auto& edit = song.getEdit();
        auto* track = wwd::addMidiTrack (edit, nullptr);
        const auto clipAt = [&] (double from) { return wwd::addClip (*track, { te::TimePosition::fromSeconds (from), te::TimePosition::fromSeconds (from + 4.0) }); };
        auto *first = clipAt (0.0), *second = clipAt (4.0);
        wwd::SongWatcher watcher (edit);
        wwd::Selection selection (edit, watcher);
        NoScope scope;
        wwd::Actions actions (scope);
        wwd::SongPiece clipboard;
        wwd::ToolOptions toolOptions (nullptr);
        wwd::ArrangementView view (edit, *t.storage, selection, watcher, actions, clipboard, toolOptions);
        view.setVisible (true);
        view.setSize (900, 420);
        watcher.flush();

        // Where each clip is, found by clicking along the lanes' middles.
        const auto click = [&] (juce::Point<float> at, juce::ModifierKeys mods)
        {
            view.mouseDown (mouse (view, at, at, false, mods));
            view.mouseUp (mouse (view, at, at, false, mods));
        };
        const auto placeOf = [&] (te::Clip& clip)
        {
            for (float y = 40.0f; y < 420.0f; y += 12.0f)
                for (float x = 200.0f; x < 900.0f; x += 12.0f)
                {
                    click ({ x, y }, juce::ModifierKeys::leftButtonModifier);
                    if (selection.getClips() == juce::Array<te::Clip*> { &clip } && selection.getRange().has_value())
                        return juce::Point<float> (x + 24.0f, y);   // clear of its edge
                }
            return juce::Point<float>();
        };
        const auto onSecond = placeOf (*second), onFirst = placeOf (*first);
        expect (! onSecond.isOrigin() && ! onFirst.isOrigin());
        click (onFirst, juce::ModifierKeys::leftButtonModifier);
        const auto cursor = selection.getRange();
        expect (cursor.has_value() && cursor->isCursor() && cursor->tracks == juce::Array<te::Track*> { track });
        expect (cursor.has_value() && first->getEditTimeRange().contains (cursor->time.getStart()));
        expect (selection.getClips() == juce::Array<te::Clip*> { first });
        click (onSecond, juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::shiftModifier);
        expectEquals (selection.getClips().size(), 2);
        expect (! selection.getRange().has_value());
    }

    void arrangementTools (wwd::test::TestEngine& t)
    {
        beginTest ("The arrangement's tools: Range selects over clips, Split cuts one clip or every track, Erase deletes what it crosses");
        wwd::Song song (t.engine, t.folder.getChildFile ("Tools").getChildFile ("Tools.wwdsong"));
        auto& edit = song.getEdit();
        wwd::setGrid (edit, { .snap = false });
        auto *upper = wwd::addMidiTrack (edit, nullptr), *lower = wwd::addMidiTrack (edit, nullptr);
        const auto seconds = [] (double s) { return te::TimePosition::fromSeconds (s); };
        for (auto* track : { upper, lower })
            for (const auto from : { 0.0, 4.0 })
                wwd::addClip (*track, { seconds (from), seconds (from + 4.0) });
        wwd::SongWatcher watcher (edit);
        wwd::Selection selection (edit, watcher);
        NoScope scope;
        wwd::Actions actions (scope);
        actions.onRun = [] {};
        wwd::SongPiece clipboard;
        wwd::ToolOptions toolOptions (nullptr);
        wwd::ArrangementView view (edit, *t.storage, selection, watcher, actions, clipboard, toolOptions);
        view.setVisible (true);
        view.setSize (900, 600);
        watcher.flush();
        const auto press = [&] (juce::Point<float> from, juce::Point<float> to)
        {
            view.mouseDown (mouse (view, from, from, false));
            if (from != to)
                view.mouseDrag (mouse (view, to, from, true));
            view.mouseUp (mouse (view, to, from, from != to));
        };
        const auto counts = [&] { return std::pair (upper->getClips().size(), lower->getClips().size()); };

        // Where the tracks are: the Range tool's click says.
        view.getTools().set (wwd::Tool::range);
        std::map<te::Track*, float> rowOf;
        double at400 = 0.0, at440 = 0.0;
        for (float y = 40.0f; y < 600.0f; y += 6.0f)
        {
            press ({ 400.0f, y }, { 400.0f, y });
            if (const auto range = selection.getRange(); range.has_value() && ! rowOf.contains (range->tracks.getFirst()))
            {
                rowOf[range->tracks.getFirst()] = y + 24.0f;
                at400 = range->time.getStart().inSeconds();
            }
        }
        expect (rowOf.contains (upper) && rowOf.contains (lower) && at400 > 0.5 && at400 < 3.5, juce::String (at400));
        const juce::Point<float> onUpper (400.0f, rowOf[upper]), onLower (400.0f, rowOf[lower]);

        press (onUpper, onLower.translated (40.0f, 0.0f));
        auto range = selection.getRange();
        expect (range.has_value() && ! range->isCursor() && range->tracks == juce::Array<te::Track*> { upper, lower }, "from inside a clip, over both tracks");
        at440 = range->time.getEnd().inSeconds();
        expect (at440 > at400 && counts() == std::pair (2, 2), "and moves nothing");
        view.mouseDoubleClick (mouse (view, onUpper, onUpper, false));
        range = selection.getRange();
        expect (range.has_value() && range->time == upper->getClips()[0]->getEditTimeRange() && range->tracks == juce::Array<te::Track*> { upper });

        view.getTools().set (wwd::Tool::pointer);
        press (onUpper, onUpper);
        view.getTools().set (wwd::Tool::split);
        press (onUpper, onUpper);
        expectEquals (selection.getClips().size(), 2, "a clicked clip's halves are both selected");
        for (auto* clip : selection.getClips())
            expect (clip->getPosition().getStart().inSeconds() < 3.9, "and not the clip after them");
        expect (counts() == std::pair (3, 2));
        expectWithinAbsoluteError (upper->getClips()[0]->getPosition().getEnd().inSeconds(), at400, 0.001);
        wwd::undo (edit);
        expect (counts() == std::pair (2, 2), "one undo puts it back");
        const auto shift = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::shiftModifier);
        view.mouseDown (mouse (view, onUpper, onUpper, false, shift));
        view.mouseUp (mouse (view, onUpper, onUpper, false, shift));
        expect (counts() == std::pair (3, 3), "Shift cuts every track, by the click's own keys");
        wwd::undo (edit);
        t.storage->set (wwd::settings::splitEveryTrack, true);
        press (onUpper, onUpper);
        expect (counts() == std::pair (3, 3), "every track");
        t.storage->set (wwd::settings::splitEveryTrack, false);

        view.getTools().set (wwd::Tool::mute);
        const auto silent = [&] { const auto clips = upper->getClips(); return std::count_if (clips.begin(), clips.end(), [] (auto* clip) { return clip->isMuted(); }); };
        press (onUpper.translated (-20.0f, 0.0f), onUpper.translated (20.0f, 0.0f));
        expect (silent() == 2 && counts() == std::pair (3, 3), "a drag silences both halves, and they stay");
        press (onUpper, onUpper);
        expectEquals ((int) silent(), 1, "the same again brings one back");
        press (onUpper.translated (-20.0f, 0.0f), onUpper.translated (20.0f, 0.0f));
        expectEquals ((int) silent(), 0, "one drag does one thing: what its first clip needed");
        wwd::undo (edit);
        expectEquals ((int) silent(), 1, "each an undo step");
        wwd::undo (edit);
        expectEquals ((int) silent(), 2, "each an undo step");
        wwd::undo (edit);
        expectEquals ((int) silent(), 0, "each an undo step");

        view.getTools().set (wwd::Tool::erase);
        press (onUpper.translated (-20.0f, 0.0f), onUpper.translated (20.0f, 0.0f));
        expect (counts() == std::pair (1, 3), "a drag over the cut takes both halves");
        wwd::undo (edit);
        expect (counts() == std::pair (3, 3), "in one step");
        expect (view.keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)) && view.getTools().get() == wwd::Tool::pointer);
        expect (! view.keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)), "Esc is the window's again");

        beginTest ("A tool two windows have is one action, so one key");
        std::map<wwd::Tool, juce::String> actionOf;
        wwd::NotesView notes (edit, selection, watcher, actions, toolOptions);
        wwd::AudioView sound (edit, *t.storage, selection, watcher, actions);
        for (const wwd::ToolSet* window : { &std::as_const (view.getTools()), &notes.getTools(), &std::as_const (sound.getTools()) })
            for (const auto& item : window->items)
            {
                expect (wwd::findAction (item.action) != nullptr && item.does.isNotEmpty(), item.action);
                expect (actionOf.emplace (item.tool, juce::String (item.action)).first->second == juce::String (item.action), item.action);
            }
        std::set<juce::String> actionsUsed;
        for (const auto& [tool, action] : actionOf)
            expect (actionsUsed.insert (action).second, action + " is two tools");
    }

    void audioTools (wwd::test::TestEngine& t)
    {
        beginTest ("The Audio panel's tools: Marker adds, moves and removes; Split cuts the clip in the song; the Pointer selects a stretch of it");
        wwd::Song song (t.engine, t.folder.getChildFile ("AudioTools").getChildFile ("AudioTools.wwdsong"));
        auto& edit = song.getEdit();
        wwd::setGrid (edit, { .snap = false });
        const auto seconds = [] (double s) { return te::TimePosition::fromSeconds (s); };
        auto& track = *te::getAudioTracks (edit)[0];
        const auto file = t.folder.getChildFile ("sound.wav");
        wwd::test::writeTone (file);
        auto clipHeld = te::insertWaveClip (track, "sound", file, { te::TimeRange (seconds (2.0), seconds (3.0)), {} }, te::DeleteExistingClips::no);
        auto* clip = clipHeld.get();
        wwd::SongWatcher watcher (edit);
        wwd::Selection selection (edit, watcher);
        NoScope scope;
        wwd::Actions actions (scope);
        actions.onRun = [] {};
        wwd::AudioView view (edit, *t.storage, selection, watcher, actions);
        view.setSize (1000, 300);
        selection.selectClips ({ clip });
        selection.dispatchPendingMessages();
        // Zoomed to the clip, with a fiftieth of its length each side.
        const auto xOf = [] (double s) { return (float) ((s + 0.02) * 1000.0 / 1.04); };
        const auto press = [&] (double from, double to)
        {
            const juce::Point<float> a (xOf (from), 200.0f), b (xOf (to), 200.0f);
            view.mouseDown (mouse (view, a, a, false));
            if (from != to)
                view.mouseDrag (mouse (view, b, a, true));
            view.createComponentSnapshot (view.getLocalBounds());
            view.mouseUp (mouse (view, b, a, from != to));
            watcher.flush();
            selection.dispatchPendingMessages();
        };
        const auto marks = [&] { return wwd::warpMarks (*dynamic_cast<te::AudioClipBase*> (clip)); };

        press (0.25, 0.5);
        const auto range = selection.getRange();
        expect (range.has_value() && std::abs (range->time.getStart().inSeconds() - 2.25) < 0.01 && std::abs (range->time.getEnd().inSeconds() - 2.5) < 0.01, "the stretch, in the song");
        press (0.75, 0.75);
        expect (! selection.getRange().has_value() && selection.isSelected (*clip), "a click lets it go");

        auto& sound = *dynamic_cast<te::AudioClipBase*> (clip);
        edit.getUndoManager().beginNewTransaction();
        for (int i = 0; i < 7; ++i)
        {
            juce::Thread::sleep (60);
            edit.getUndoManager().beginNewTransaction();   // as Tracktion does by itself between taps
            actions.run ("clip.tapTempo", &view);
        }
        expect (wwd::isTempoSaid (sound), "tapped");
        wwd::undo (edit);
        expect (! wwd::isTempoSaid (sound), "all the taps are one step");
        watcher.flush();

        wwd::SongPiece clipboard;
        wwd::ToolOptions toolOptions (nullptr);
        wwd::ArrangementView arrangement (edit, *t.storage, selection, watcher, actions, clipboard, toolOptions);
        expect (! actions.isEnabled ("edit.delete", &view), "no marker, no stretch");
        view.arrangement = [&arrangement] { return &arrangement; };
        press (0.25, 0.5);
        expect (actions.run ("edit.copy", &view) && ! clipboard.isEmpty() && actions.run ("edit.delete", &view));
        expectEquals (track.getClips().size(), 2, "the stretch is cut out of the song");
        wwd::undo (edit);
        watcher.flush();
        selection.selectClips ({ clip });
        selection.dispatchPendingMessages();

        view.getTools().set (wwd::Tool::marker);
        const auto before = marks().size();
        press (0.25, 0.25);
        expectEquals ((int) marks().size(), (int) before + 1, "a click pins it");
        press (0.25, 0.25);
        expectEquals ((int) marks().size(), (int) before, "a click on it takes it off");
        press (0.25, 0.32);
        expectEquals ((int) marks().size(), (int) before + 1, "pinned and moved in one drag");
        wwd::undo (edit);
        watcher.flush();
        expectEquals ((int) marks().size(), (int) before, "one step");

        view.getTools().set (wwd::Tool::split);
        const auto start = clip->getPosition().getStart(), end = clip->getPosition().getEnd();
        press (0.4, 0.4);
        expectEquals (track.getClips().size(), 2);
        expect (clip->getPosition().getEnd() > start && clip->getPosition().getEnd() < end && selection.getClips().size() == 2, "cut, both halves selected");
        expect (view.keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)) && view.getTools().get() == wwd::Tool::pointer);
    }

    void slipAndStretch (wwd::test::TestEngine& t)
    {
        beginTest ("Slip and Stretch in the arrangement: by their tools, Ctrl+Alt with the Pointer, one undo each; the Pointer's button holds them; the upper half selects time when set to");
        wwd::Song song (t.engine, t.folder.getChildFile ("Stretch").getChildFile ("Stretch.wwdsong"));
        auto& edit = song.getEdit();
        wwd::setGrid (edit, { .snap = false });
        const auto seconds = [] (double s) { return te::TimePosition::fromSeconds (s); };
        const auto tone = t.folder.getChildFile ("stretched.wav");
        wwd::test::writeTone (tone);
        auto& audio = *te::getAudioTracks (edit)[0];
        auto clip = te::insertWaveClip (audio, "tone", tone, { te::TimeRange (seconds (2.0), seconds (2.5)), te::TimeDuration::fromSeconds (0.25) }, te::DeleteExistingClips::no);
        wwd::SongWatcher watcher (edit);
        wwd::Selection selection (edit, watcher);
        NoScope scope;
        wwd::Actions actions (scope);
        actions.onRun = [] {};
        wwd::SongPiece clipboard;
        wwd::ToolOptions toolOptions (nullptr);
        wwd::ArrangementView view (edit, *t.storage, selection, watcher, actions, clipboard, toolOptions);
        view.setVisible (true);
        view.setSize (1300, 600);
        watcher.flush();
        using Mods = juce::ModifierKeys;
        const auto press = [&] (juce::Point<float> from, juce::Point<float> to, int keys = 0)
        {
            const Mods mods (Mods::leftButtonModifier | keys);
            view.mouseDown (mouse (view, from, from, false, mods));
            if (from != to)
                view.mouseDrag (mouse (view, to, from, true, mods));
            view.createComponentSnapshot (view.getLocalBounds());   // each paints what it's doing
            view.mouseUp (mouse (view, to, from, from != to, mods));
            watcher.flush();
        };

        // Where the clip is: Range's double-clicks and drags say.
        view.getTools().set (wwd::Tool::range);
        press ({ 400.0f, 80.0f }, { 500.0f, 80.0f });
        const auto range = selection.getRange();
        const auto pixels = range.has_value() ? 100.0 / range->time.getLength().inSeconds() : 1.0;
        const auto xOf = [&] (double time) { return (float) (400.0 + (time - range->time.getStart().inSeconds()) * pixels); };
        float top = 0.0f, bottom = 0.0f;
        for (float y = 26.0f; y < 600.0f; y += 2.0f)
        {
            selection.selectClips ({});
            view.getTools().set (wwd::Tool::pointer);
            press ({ xOf (2.25), y }, { xOf (2.25), y });
            if (selection.isSelected (*clip))
            {
                top = top == 0.0f ? y : top;
                bottom = y;
            }
        }
        expect (bottom - top > 30.0f);
        const auto low = bottom - 6.0f;

        const auto at = [&] { return clip->getPosition(); };
        const auto was = at();
        view.getTools().set (wwd::Tool::slip);
        press ({ xOf (2.3), low }, { xOf (2.2), low });
        expectWithinAbsoluteError (at().getOffset().inSeconds(), 0.35, 0.01);
        expect (at().time == was.time && selection.isSelected (*clip), "its edges stay");
        wwd::undo (edit);
        expectWithinAbsoluteError (at().getOffset().inSeconds(), 0.25, 1e-6);
        view.getTools().set (wwd::Tool::pointer);
        press ({ xOf (2.3), low }, { xOf (2.4), low }, Mods::commandModifier | Mods::altModifier);
        expectWithinAbsoluteError (at().getOffset().inSeconds(), 0.15, 0.01, "the same with the Pointer");
        expect (at().time == was.time);
        wwd::undo (edit);

        view.getTools().set (wwd::Tool::stretch);
        press ({ xOf (2.4), low }, { xOf (2.9), low });
        expectWithinAbsoluteError (at().getEnd().inSeconds(), 3.0, 0.01);
        expectWithinAbsoluteError (wwd::playSpeed (*clip), 0.5, 0.01);
        wwd::undo (edit);
        press ({ xOf (2.1), low }, { xOf (1.6), low });
        expectWithinAbsoluteError (at().getStart().inSeconds(), 1.5, 0.01, "the end it's nearer");
        expectWithinAbsoluteError (at().getEnd().inSeconds(), 2.5, 0.001);
        wwd::undo (edit);
        expect (at().time == was.time && ! wwd::followsTempo (*clip), "one step");
        view.mouseDown (mouse (view, { xOf (2.4), low }, { xOf (2.4), low }, false));
        for (const auto to : { 2.9, 2.4 })
            view.mouseDrag (mouse (view, { xOf (to), low }, { xOf (2.4), low }, true));
        view.mouseUp (mouse (view, { xOf (2.4), low }, { xOf (2.4), low }, true));
        expect (at().time == was.time && ! wwd::followsTempo (*clip), "dragged there and back: untouched");

        view.getTools().set (wwd::Tool::pointer);
        const auto high = top + (bottom - top) * 0.42f;
        t.storage->set (wwd::settings::upperHalfSelects, true);
        press ({ xOf (2.15), high }, { xOf (2.35), high });
        expect (at().time == was.time && selection.getRange().has_value() && ! selection.getRange()->isCursor(), "time, and the clip stays");
        press ({ xOf (2.2), high }, { xOf (2.2), high });
        expect (selection.isSelected (*clip), "a click still picks it");
        press ({ xOf (2.2), low }, { xOf (2.3), low });
        expectWithinAbsoluteError (at().getStart().inSeconds(), 2.1, 0.01, "its lower half moves it");
        press ({ xOf (2.3), top + 4.0f }, { xOf (2.2), top + 4.0f });
        expectWithinAbsoluteError (at().getStart().inSeconds(), 2.0, 0.01, "and its name");
        t.storage->reset (wwd::settings::upperHalfSelects);

        expectEquals ((int) view.getTools().row().size(), (int) view.getTools().items.size() - 2, "Slip and Stretch have no button");
        const auto held = view.getTools().variantsOf (view.getTools().items.front());
        juce::StringArray names;
        for (juce::PopupMenu::MenuItemIterator i (held); i.next();)
        {
            names.add (i.getItem().text);
            expect (i.getItem().image != nullptr, i.getItem().text + " has its icon");
        }
        expect (names == juce::StringArray { "Pointer tool", "Slip tool", "Stretch tool" }, names.joinIntoString (", "));
    }

    void drawTool (wwd::test::TestEngine& t)
    {
        beginTest ("Draw in the arrangement: empty clips on MIDI tracks, the pens and Erase on automation lanes, in beats across a tempo change");
        wwd::Song song (t.engine, t.folder.getChildFile ("Draw").getChildFile ("Draw.wwdsong"));
        auto& edit = song.getEdit();
        wwd::setGrid (edit, { .snap = false });
        const auto seconds = [] (double s) { return te::TimePosition::fromSeconds (s); };
        auto& audio = *te::getAudioTracks (edit)[0];
        auto* midi = wwd::addMidiTrack (edit, nullptr);
        auto& level = *wwd::faderOf (audio)->volParam;
        auto& curve = level.getCurve();
        wwd::showLane (level);
        wwd::addTempoChange (edit, edit.tempoSequence.toTime (te::BeatPosition::fromBeats (4.0)));
        wwd::setTempoAt (edit, seconds (2.0), 60.0);   // beats of half a second, then of one
        wwd::SongWatcher watcher (edit);
        wwd::Selection selection (edit, watcher);
        NoScope scope;
        wwd::Actions actions (scope);
        actions.onRun = [] {};
        wwd::SongPiece clipboard;
        wwd::ToolOptions toolOptions (nullptr);
        wwd::ArrangementView view (edit, *t.storage, selection, watcher, actions, clipboard, toolOptions);
        view.setVisible (true);
        view.setSize (1300, 600);
        watcher.flush();
        const auto press = [&] (juce::Point<float> from, juce::Point<float> to)
        {
            view.mouseDown (mouse (view, from, from, false));
            if (from != to)
                view.mouseDrag (mouse (view, to, from, true));
            view.createComponentSnapshot (view.getLocalBounds());   // each paints what it will do
            view.mouseUp (mouse (view, to, from, from != to));
            watcher.flush();
        };

        view.getTools().set (wwd::Tool::draw);
        toolOptions.options.pen = wwd::PenShape::line;
        float laneY = 0.0f, midiY = 0.0f;
        for (float y = 60.0f; y < 560.0f; y += 4.0f)
        {
            const auto clips = midi->getClips().size();
            press ({ 500.0f, y }, { 600.0f, y });
            if (curve.getNumPoints() > 0 && laneY == 0.0f)
                laneY = y + 12.0f;
            if (midi->getClips().size() > clips && midiY == 0.0f)
                midiY = y + 24.0f;
        }
        expect (laneY > 0.0f && midiY > 0.0f && audio.getClips().isEmpty(), "an audio track takes no empty clip");
        while (curve.getNumPoints() > 0)
            curve.removePoint (0);
        for (auto* clip : juce::Array<te::Clip*> (midi->getClips()))
            clip->removeFromParent();

        press ({ 500.0f, midiY }, { 700.0f, midiY });
        expectEquals (midi->getClips().size(), 1);
        const auto drawn = midi->getClips()[0]->getEditTimeRange();
        press ({ 600.0f, midiY }, { 640.0f, midiY });
        expectEquals (midi->getClips().size(), 1, "a press on a clip draws nothing over it");
        const auto pixels = 200.0 / drawn.getLength().inSeconds();
        const auto xOf = [&] (double time) { return (float) (500.0 + (time - drawn.getStart().inSeconds()) * pixels); };
        wwd::undo (edit);
        expect (midi->getClips().isEmpty(), "one step");
        press ({ xOf (1.0), midiY }, { xOf (1.0), midiY });
        expect (midi->getClips().size() == 1 && std::abs (midi->getClips()[0]->getEditTimeRange().getEnd().inSeconds() - 2.0) < 0.001, "a click makes the bar");

        // A square, a step a beat, from beat 2 to beat 6: steps of half a second, then of one.
        // Near a clip that ends off the grid: the new one starts where that ends, though the grid line is inside it.
        wwd::undo (edit);
        press ({ xOf (1.0), midiY }, { xOf (2.6), midiY });
        const auto before = midi->getClips()[0]->getEditTimeRange().getEnd().inSeconds();
        wwd::setGrid (edit, { .value = wwd::Grid::Value::bar, .snap = true });
        press ({ xOf (2.65), midiY }, { xOf (4.0), midiY });
        expectEquals (midi->getClips().size(), 2);
        expectWithinAbsoluteError (midi->getClips()[0]->getEditTimeRange().getEnd().inSeconds(), before, 0.0001, "the clip before keeps its end");
        expect (midi->getClips().getLast()->getEditTimeRange().getStart().inSeconds() >= before - 0.0001);
        wwd::undo (edit);
        wwd::undo (edit);
        wwd::setGrid (edit, { .snap = false });

        toolOptions.options.pen = wwd::PenShape::square;
        toolOptions.options.penStep = { 1.0, wwd::TimeUnit::noteValue };
        press ({ xOf (1.0), laneY }, { xOf (4.02), laneY + 10.0f });
        const wwd::ParameterLane lane (level);
        const auto points = lane.points();
        std::vector<double> jumps;
        for (size_t i = 1; i < points.size(); ++i)
            if (points[i].time - points[i - 1].time < 0.01)
                jumps.push_back (points[i].time);
        expectEquals ((int) jumps.size(), 4);
        if (jumps.size() == 4)
            for (const auto [found, wanted] : { std::pair { jumps[0], 1.5 }, { jumps[1], 2.0 }, { jumps[2], 3.0 }, { jumps[3], 4.0 } })
                expectWithinAbsoluteError (found, wanted, 0.03);
        expect (points.size() >= 2 && std::abs (points[0].value - points[1].value) < 1.0e-4f, "each step holds");

        const auto count = curve.getNumPoints();
        view.getTools().set (wwd::Tool::erase);
        press ({ xOf (2.5), laneY }, { xOf (3.5), laneY });
        expect (curve.getNumPoints() < count && curve.getNumPoints() > 0, "Erase takes the points it crosses");
        press ({ xOf (points[0].time), laneY }, { xOf (points[0].time), laneY });
        expect (lane.points().front().time > points[0].time + 0.1, "and a click the one under it");
        wwd::undo (edit);
        press ({ xOf (points[0].time) + 2.0f, laneY }, { xOf (points[0].time) + 60.0f, laneY });
        expect (lane.points().front().time > points[0].time + 0.1, "a drag from beside it too");
        wwd::undo (edit);
        wwd::undo (edit);
        expectEquals (curve.getNumPoints(), count, "each one step");
        wwd::undo (edit);
        expectEquals (curve.getNumPoints(), 0, "the drawing too");
    }

    void laneColours (wwd::test::TestEngine& t, wwd::ThemeLookAndFeel& lookAndFeel)
    {
        beginTest ("An automation line is drawn in its track's colour, or in the highlight where the theme says so");
        wwd::Song song (t.engine, t.folder.getChildFile ("LaneColours").getChildFile ("LaneColours.wwdsong"));
        auto& edit = song.getEdit();
        auto& track = *te::getAudioTracks (edit)[0];
        wwd::setColours ({ &track }, 0);
        auto& level = *wwd::faderOf (track)->volParam;
        level.getCurve().addPoint (te::TimePosition(), 0.3f, 0.0f);
        level.getCurve().addPoint (te::TimePosition::fromSeconds (4.0), 0.6f, 0.0f);
        wwd::showLane (level);
        wwd::SongWatcher watcher (edit);
        wwd::Selection selection (edit, watcher);
        NoScope scope;
        wwd::Actions actions (scope);
        wwd::SongPiece clipboard;
        wwd::ToolOptions toolOptions (nullptr);
        wwd::ArrangementView view (edit, *t.storage, selection, watcher, actions, clipboard, toolOptions);
        wwd::Panel panel (wwd::Zone::arrangement, "Arrangement", view);
        const auto pixels = [&] (const char* lines)
        {
            const auto theme = wwd::resolveTheme ({ wwd::ThemeManager::graphiteFile(), { "test", juce::JSON::parse (lines), false } });
            lookAndFeel.apply (theme);
            panel.sendLookAndFeelChange();
            panel.setSize (900, 420);
            watcher.flush();
            const auto picture = view.createComponentSnapshot (view.getLocalBounds());
            const auto colour = theme.zone (wwd::Zone::arrangement).trackColour (0);
            int found = 0;
            for (int y = 0; y < picture.getHeight(); ++y)
                for (int x = 400; x < picture.getWidth(); ++x)   // clear of the headers
                {
                    const auto p = picture.getPixelAt (x, y);
                    found += std::abs (p.getRed() - colour.getRed()) + std::abs (p.getGreen() - colour.getGreen()) + std::abs (p.getBlue() - colour.getBlue()) < 40 ? 1 : 0;
                }
            return found;
        };
        const auto own = pixels ("{}"), highlight = pixels (R"({ "parts": { "track": { "laneColour": "highlight" } } })");
        expectGreaterThan (own, 100);
        expectLessThan (highlight, own / 10);
        lookAndFeel.apply (wwd::ThemeManager::graphite());
    }

    void tempoTags (wwd::test::TestEngine& t)
    {
        beginTest ("A tempo change undone while it's being dragged ends the drag");
        wwd::Song song (t.engine, t.folder.getChildFile ("Tags").getChildFile ("Tags.wwdsong"));
        auto& edit = song.getEdit();
        wwd::showRow (edit, wwd::RulerRow::tempo, true);
        edit.getUndoManager().beginNewTransaction();
        wwd::addTempoChange (edit, te::TimePosition::fromSeconds (4.0));
        wwd::SongWatcher watcher (edit);
        wwd::Selection selection (edit, watcher);
        NoScope scope;
        wwd::Actions actions (scope);
        wwd::SongPiece clipboard;
        wwd::ToolOptions toolOptions (nullptr);
        wwd::ArrangementView view (edit, *t.storage, selection, watcher, actions, clipboard, toolOptions);
        view.setSize (900, 420);
        watcher.flush();
        auto& ruler = view.getTimeline();
        std::optional<juce::Point<int>> tag;   // the last one along
        for (int y = 0; y < ruler.getHeight(); y += 4)
            for (int x = 0; x < ruler.getWidth(); x += 4)
                if (juce::String (ruler.elementAt ({ x, y })) == "arrangement/tempo" && (! tag || x > tag->x))
                    tag = juce::Point<int> (x, y);
        expect (tag.has_value());
        if (! tag)
            return;
        const auto from = tag->toFloat();
        ruler.mouseDown (mouse (ruler, from, from, false));
        ruler.mouseDrag (mouse (ruler, from.translated (60.0f, 0.0f), from, true));
        expectEquals (edit.tempoSequence.getNumTempos(), 2);
        wwd::undo (edit);
        wwd::undo (edit);
        expectEquals (edit.tempoSequence.getNumTempos(), 1);
        ruler.mouseDrag (mouse (ruler, from.translated (90.0f, 0.0f), from, true));
        ruler.mouseUp (mouse (ruler, from.translated (90.0f, 0.0f), from, true));
        expectEquals (edit.tempoSequence.getNumTempos(), 1);
    }

    /** A strip's inserts and parts (mixer.md "Inserts and parts"), clicked and dragged as a hand would. */
    void checkMixerStrip (wwd::MixerView& mixer, te::AudioTrack& track, wwd::SongWatcher& watcher)
    {
        const auto& theme = wwd::ThemeLookAndFeel::theme (mixer);
        juce::Array<te::Plugin*> added;
        for (const auto* type : { "wwdFilter", "wwdDelay", "wwdReverb", "wwdCompressor" })
            added.add (wwd::insertDevice (track, wwd::createStock (track.edit, type)));
        mixer.setSize (900, 372);   // a small one: what it has at 1,280 by 720 points with a panel or two beside it
        watcher.flush();
        const auto part = [&mixer, at = (size_t) te::getAudioTracks (track.edit).indexOf (&track)] (const char* name) { return partsNamed (mixer, name)[at]; };
        const auto travel = [&] { return part ("mixer/strip/fader")->getHeight() - theme.size.toggle; };
        const auto rowsShown = [&] { return part ("mixer/strip/insert")->getParentComponent()->getParentComponent()->getHeight() / wwd::InsertList::rowHeight (theme); };
        expect (travel() >= 120, "a fader's travel: " + juce::String (travel()));
        expect (rowsShown() >= 1 && rowsShown() < 4, "the inserts make way for it");
        mixer.setSize (900, 800);
        expectEquals (rowsShown(), 4);

        // The wheel on a fader: all of one visit is one undo step.
        {
            auto& fader = *part ("mixer/strip/fader");
            auto& volume = *track.getVolumePlugin()->volParam;
            const auto before = volume.getCurrentValue();
            const juce::Point<float> at (4.0f, 4.0f);
            juce::MouseWheelDetails wheel {};
            wheel.deltaY = -0.5f;
            for (int i = 0; i < 3; ++i)
                fader.mouseWheelMove (mouse (fader, at, at, false, {}), wheel);   // no button held
            expectLessThan (volume.getCurrentValue(), before);
            wwd::undo (track.edit);
            expectWithinAbsoluteError (volume.getCurrentValue(), before, 0.001f, "one undo goes back to before the turn");
            watcher.flush();
        }

        te::Plugin* opened = nullptr;
        mixer.insertHost.open = [&] (te::Track&, te::Plugin* device, const wwd::Rack&) { opened = device; };
        auto& list = *part ("mixer/strip/insert");
        const auto press = [&] (float x, int row)
        {
            const juce::Point<float> at (x, ((float) row + 0.5f) * (float) wwd::InsertList::rowHeight (theme));
            list.mouseDown (mouse (list, at, at, false));
            list.mouseUp (mouse (list, at, at, false));
            watcher.flush();
        };
        press (40.0f, 1);
        expect (opened == added[1], "a click on a row opens its device");
        press (5.0f, 2);
        expect (! added[2]->isEnabled() && opened == added[1], "on its light, switches it");

        // A row dragged below the last, on its strip.
        auto* strip = dynamic_cast<juce::DragAndDropTarget*> (part ("mixer/strip"));
        const juce::DragAndDropTarget::SourceDetails drag (wwd::DeviceDrag::of (*added[0]), &list, part ("mixer/strip")->getLocalPoint (&list, juce::Point<int> (20, list.getHeight() + 2)));
        expect (strip->isInterestedInDragSource (drag));
        strip->itemDragMove (drag);
        strip->itemDropped (drag);
        expect (wwd::deviceChain (track).getLast() == added[0]);

        // Sized for every strip, kept with the workspace, and given back.
        expect (mixer.innerLayout().isEmpty());
        mixer.setInnerLayout (R"({"parts":{"inserts":{"rows":2,"kept":true},"pan":{"folded":true}}})");
        expectEquals (rowsShown(), 2);
        expect (juce::JSON::parse (mixer.innerLayout())["parts"]["inserts"]["rows"] == juce::var (2) && juce::JSON::parse (mixer.innerLayout())["parts"]["pan"]["folded"]);
        mixer.setInnerLayout ({});
        expectEquals (rowsShown(), 4);
    }

    void pickedLast (wwd::test::TestEngine& t)
    {
        beginTest ("Delete, Duplicate and Launch are for what was picked last, and only for what the panel shows");
        wwd::Song song (t.engine, t.folder.getChildFile ("Picked").getChildFile ("Picked.wwdsong"));
        auto& edit = song.getEdit();
        auto* track = wwd::addMidiTrack (edit, nullptr);
        const auto at = [] (double s) { return te::TimePosition::fromSeconds (s); };
        te::Clip* first = track->insertMIDIClip ("First", { at (0.0), at (2.0) }, nullptr).get();
        te::Clip* second = track->insertMIDIClip ("Second", { at (4.0), at (6.0) }, nullptr).get();
        wwd::ensureScenes (edit, 2);
        te::Clip* cell = wwd::addCell (*track, 0);
        wwd::SongWatcher watcher (edit);
        wwd::Selection selection (edit, watcher);
        NoScope app;
        int tracksDeleted = 0;
        app.handle ("track.delete", [&] { ++tracksDeleted; });
        wwd::Actions actions (app);
        wwd::SongPiece clipboard;
        wwd::ToolOptions toolOptions (nullptr);
        wwd::ArrangementView arrangement (edit, *t.storage, selection, watcher, actions, clipboard, toolOptions);
        wwd::SessionView session (edit, *t.storage, selection, watcher, actions, clipboard);
        wwd::MixerView mixer (edit, *t.storage, selection, watcher, actions);
        arrangement.setVisible (true);
        arrangement.setSize (900, 600);
        session.setSize (900, 600);
        watcher.flush();
        checkMixerStrip (mixer, *track, watcher);
        const auto click = [&] (juce::Component& view, juce::Point<int> p)
        {
            auto* target = &view == &session ? &view : view.getComponentAt (p);
            const auto local = target->getLocalPoint (&view, p).toFloat();
            target->mouseDown (mouse (*target, local, local, false));
            target->mouseUp (mouse (*target, local, local, false));
        };
        const auto isClipThere = [&] (juce::Point<int> p, te::Clip& clip)
        {
            selection.selectClips ({});
            click (arrangement, p);
            return selection.getClips() == juce::Array<te::Clip*> { &clip };
        };

        // The Arrangement: where the first clip and its track's header are.
        std::optional<juce::Point<int>> onFirst;
        for (int y = 40; y < 560 && ! onFirst; y += 8)
            if (const juce::Point<int> p (arrangement.getComponentAt (juce::Point<int> (500, y)) == &arrangement ? 260 : 0, y); p.x > 0 && isClipThere (p, *first))
                onFirst = p;
        expect (onFirst.has_value());
        if (! onFirst)
            return;
        selection.selectClips ({ first, second });
        click (arrangement, *onFirst);
        expect (selection.getClips() == juce::Array<te::Clip*> { first }, "a plain click on one of several: it alone");

        selection.selectClips ({ first, second });
        const juce::Point<int> header (12, onFirst->y);
        click (arrangement, header);
        expect (selection.getTrack() == track && selection.areTracksPicked() && selection.getClips().isEmpty(), "its header: the track, not the clips");
        expect (actions.run ("edit.delete", &arrangement));
        expect (tracksDeleted == 1 && track->getClips().size() == 2);
        expect (actions.isEnabled ("edit.delete", &mixer), "the same in the mixer");
        selection.selectClips ({ second });
        expect (! actions.isEnabled ("edit.delete", &mixer), "which shows no clips");

        selection.selectClips ({ cell });
        for (const auto* id : { "edit.delete", "edit.cut", "edit.copy", "edit.duplicate" })
            expect (! actions.isEnabled (id, &arrangement) && actions.isEnabled (id, &session), juce::String ("a cell isn't the Arrangement's: ") + id);

        // The Session grid: a scene's name, then a track's head.
        const auto spot = [&] (const char* element, bool last)
        {
            juce::Point<int> found;
            for (int y = 0; y < session.getHeight(); y += 4)
                for (int x = 0; x < session.getWidth(); x += 4)
                    if (juce::String (session.elementAt ({ x, y })) == element && (last || found.isOrigin()))
                        found = { x, y };
            return found;
        };
        while (wwd::numScenes (edit) > 1)
            wwd::deleteScene (edit, wwd::numScenes (edit) - 1);
        watcher.flush();
        selection.selectClips ({ cell });
        const auto scene = spot ("arrangement/session/scene", false);
        int right = scene.x;   // the name, right of its launch button
        while (juce::String (session.elementAt ({ right + 4, scene.y + 8 })) == "arrangement/session/scene")
            right += 4;
        click (session, { right - 8, scene.y + 8 });
        expect (selection.getClips().isEmpty(), "a scene picked, its cells aren't");
        expect (! actions.isEnabled ("session.launchCell", &session) && ! actions.isEnabled ("edit.copy", &session));
        expect (actions.run ("edit.duplicate", &session));
        expectEquals (wwd::numScenes (edit), 2);
        expect (track->getClips().size() == 2 && tracksDeleted == 1);
        watcher.flush();
        click (session, { right - 8, scene.y + 8 });
        expect (actions.run ("edit.delete", &session));
        expectEquals (wwd::numScenes (edit), 1);
        expect (! actions.isEnabled ("edit.delete", &session), "pressed again it's for nothing: not the scene now in its place");

        // A scene's name, then on to a cell with the arrow keys.
        wwd::ensureScenes (edit, 3);
        watcher.flush();
        click (session, { right - 8, scene.y + 8 });
        expect (actions.isEnabled ("edit.delete", &session));
        expect (session.keyPressed (juce::KeyPress (juce::KeyPress::downKey)));
        expect (! actions.isEnabled ("edit.delete", &session), "an empty cell, not its scene");
        while (wwd::numScenes (edit) > 1)
            wwd::deleteScene (edit, wwd::numScenes (edit) - 1);

        cell = wwd::addCell (*track, 1);
        watcher.flush();
        selection.selectClips ({ cell });
        click (session, spot ("arrangement/session/head", false).translated (8, 8));
        expect (selection.getClips().isEmpty() && selection.areTracksPicked());
        expect (actions.run ("edit.delete", &session));
        expectEquals (tracksDeleted, 2);

        // A stretch of time: a right-click on its track keeps it, for Bounce in that menu; a click doesn't.
        const auto range = [&] { selection.selectRange ({ at (1.0), at (3.0) }, { track }, { first }); };
        range();
        wwd::clickTrack (selection, *track, juce::ModifierKeys (juce::ModifierKeys::rightButtonModifier));
        expect (selection.getRange().has_value() && ! selection.areTracksPicked());
        wwd::clickTrack (selection, *track, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier));
        expect (! selection.getRange().has_value() && selection.areTracksPicked());

        // A strip's own control in the mixer: the track is selected, not picked.
        mixer.setSize (900, 600);
        watcher.flush();
        auto* strips = te::getAudioTracks (edit).getFirst();
        selection.selectTrack (strips);
        selection.pickTracks();
        expect (actions.isEnabled ("edit.delete", &mixer));
        std::function<juce::Slider* (juce::Component&)> sliderIn = [&] (juce::Component& c) -> juce::Slider*
        {
            for (auto* child : c.getChildren())
                if (auto* slider = dynamic_cast<juce::Slider*> (child); slider != nullptr && slider->findParentComponentOfClass<juce::Viewport>() != nullptr)
                    return slider;   // on a track's strip: Main's and the zoom bar are outside what scrolls
                else if (auto* found = sliderIn (*child))
                    return found;
            return nullptr;
        };
        auto* control = sliderIn (mixer);
        expect (control != nullptr);
        for (auto* c = control != nullptr ? control->getParentComponent() : nullptr; c != nullptr && c != &mixer; c = c->getParentComponent())
            c->mouseDown (mouse (*control, {}, {}, false));   // as the strip hears a press on its control
        expect (selection.getTrack() == strips && ! actions.isEnabled ("edit.delete", &mixer));
    }

    void tabs (wwd::test::TestEngine& t)
    {
        beginTest ("Every tab shows while there's room; squeezed, the current one still does");
        wwd::Workspaces workspaces (t.folder.getChildFile ("layouts"));
        wwd::WorkspaceBar bar (workspaces);
        const auto all = (int) workspaces.getTabs().size();
        bar.setSize (bar.wantedWidth(), 30);
        expectEquals ((int) bar.shownTabs().size(), all);
        workspaces.switchTo (all - 1);
        bar.setSize (bar.wantedWidth() / 2, 30);
        const auto shown = bar.shownTabs();
        expect ((int) shown.size() < all);
        expect (std::find (shown.begin(), shown.end(), all - 1) != shown.end());
    }
};

ViewsTest viewsTest;
} // namespace
