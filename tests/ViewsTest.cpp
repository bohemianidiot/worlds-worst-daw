#include "TestEngine.h"
#include "engine/Clips.h"
#include "engine/Devices.h"
#include "engine/Editing.h"
#include "engine/Effects.h"
#include "engine/Instruments.h"
#include "engine/MixDevices.h"
#include "engine/Song.h"
#include "engine/Timeline.h"
#include "engine/Tracks.h"
#include "ui/Actions.h"
#include "ui/ArrangementView.h"
#include "ui/DeviceFace.h"
#include "ui/Selection.h"
#include "ui/SongWatcher.h"
#include "ui/Workspace.h"
#include "ui/WorkspaceBar.h"
#include "ui/theme/ThemeLookAndFeel.h"
#include "ui/theme/ThemeManager.h"

namespace
{
namespace te = tracktion;

juce::MouseEvent mouse (juce::Component& c, juce::Point<float> at, juce::Point<float> down, bool moved)
{
    const auto now = juce::Time::getCurrentTime();
    return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys::leftButtonModifier,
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
        tempoTags (t);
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
        wwd::ClipClipboard clipboard;
        wwd::ArrangementView view (edit, *t.storage, selection, watcher, actions, clipboard);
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
        wwd::ClipClipboard clipboard;
        wwd::ArrangementView view (edit, *t.storage, selection, watcher, actions, clipboard);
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
