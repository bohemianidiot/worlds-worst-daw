#include "TestEngine.h"
#include "engine/Beat.h"
#include "engine/Clips.h"
#include "engine/Song.h"
#include "engine/Tracks.h"
#include "ui/ArrangementView.h"
#include "ui/BeatView.h"
#include "ui/MixerView.h"
#include "ui/NotesView.h"
#include "ui/Panel.h"
#include "ui/theme/Elements.h"
#include "ui/Workspace.h"
#include "ui/theme/ThemeLookAndFeel.h"
#include "ui/theme/ThemeManager.h"

namespace
{
namespace te = tracktion;

struct FitScope final : wwd::ActionScope {};

/** What a shipped workspace shows at 1,280 by 720 points (docs/systems/workspaces.md "Tests"), measured from the laid-out
    panels: the window's chrome as MainComponent::resized has it, the docked tree as DockHost arranges it, and the real
    views in their panels. */
class WorkspaceFitTest final : public juce::UnitTest
{
public:
    WorkspaceFitTest() : UnitTest ("Workspaces: what each layout has room for", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::test::TestEngine t;
        wwd::ThemeManager themes (*t.storage);
        wwd::ThemeLookAndFeel lookAndFeel;
        for (const auto* theme : { "Graphite", "Porcelain" })
        {
            themes.selectTheme (theme);
            lookAndFeel.apply (themes.getResolved());
            juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
            measure (t, theme);
            juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        }
    }

    void measure (wwd::test::TestEngine& t, const juce::String& theme)
    {
        beginTest ("At 1,280 by 720 points in " + theme + ": three tracks, an octave, sixteen steps by eight rows, long faders");

        wwd::Song song (t.engine, t.folder.getChildFile (theme).getChildFile ("Fit.wwdsong"));
        auto& edit = song.getEdit();
        for (int i = 0; i < 4; ++i)
            wwd::addAudioTrack (edit);
        auto* beatTrack = wwd::addBeatTrack (edit);
        const te::TimeRange bars { te::TimePosition(), te::TimePosition::fromSeconds (4.0) };
        auto* beatClip = wwd::addClip (*beatTrack, bars);
        auto* noteClip = wwd::addClip (*wwd::addMidiTrack (edit, nullptr), bars);
        wwd::SongWatcher watcher (edit);
        wwd::Selection selection (edit, watcher);
        FitScope scope;
        wwd::Actions actions (scope);
        wwd::SongPiece clipboard;
        wwd::ToolOptions toolOptions (nullptr);

        wwd::ArrangementView arrangement (edit, *t.storage, selection, watcher, actions, clipboard, toolOptions);
        wwd::MixerView mixer (edit, *t.storage, selection, watcher, actions);
        wwd::NotesView notes (edit, selection, watcher, actions, toolOptions);
        wwd::BeatView beat (song, *t.storage, selection, watcher, actions);
        juce::Component nothing;
        wwd::Panel arrangementPanel { wwd::Zone::arrangement, "Arrangement", arrangement },
            mixerPanel { wwd::Zone::mixer, "Mixer", mixer }, notesPanel { wwd::Zone::notes, "Notes", notes },
            beatPanel { wwd::Zone::beat, "Beat", beat }, blank { wwd::Zone::devices, "Devices", nothing },
            transport { wwd::Zone::transport, {}, nothing }, menu { wwd::Zone::window, {}, nothing };

        // The window, less its menu and status rows (MainComponent::resized).
        const auto& th = wwd::ThemeLookAndFeel::theme (blank);
        const auto textLine = juce::roundToInt (th.font (wwd::TextStyle::body).getHeight()) + 2 * th.space.xxs;
        auto area = juce::Rectangle<int> (1280, 720).reduced (th.gap);
        area.removeFromTop (menu.heightFor (textLine));
        area.removeFromBottom (menu.heightFor (textLine));
        area = area.reduced (0, th.gap);

        const auto panelOf = [&] (const juce::String& id) -> wwd::Panel&
        {
            if (id == "arrangement") return arrangementPanel;
            if (id == "mixer")       return mixerPanel;
            if (id == "notes")       return notesPanel;
            if (id == "beat")        return beatPanel;
            if (id == "transport")   return transport;
            return blank;
        };

        // A preset's small layout laid out, `id` brought to the front of its group, its panel and view given their sizes.
        const auto lay = [&] (const char* preset, const juce::String& id)
        {
            wwd::Layout layout;
            for (const auto& p : wwd::shippedPresets())
                if (p.name == preset)
                    layout = p.layout;
            layout = layout.select (id);
            const auto a = wwd::arrange (*layout.docked, area, th.gap, layout.collapsed, [&] (const juce::String& shown)
            {
                wwd::PanelInfo info;
                info.known = true;
                info.minimum = panelOf (shown).minimumSize();
                info.collapsedDepth = panelOf (shown).collapsedDepth();
                if (shown == "transport")
                    info.measuredHeight = transport.heightFor (th.size.row);
                return info;
            });
            for (const auto& g : a.groups)
                if (g.shown == id)
                {
                    auto& panel = panelOf (id);
                    if (auto* parts = dynamic_cast<wwd::InnerLayoutOwner*> (&panel.getContent()))
                        parts->setInnerLayout (layout.inner.count (id) > 0 ? layout.inner.at (id) : juce::String());
                    panel.setVisible (true);
                    panel.setBounds (g.bounds);
                    watcher.flush();
                    logMessage (juce::String (preset) + " " + id + " " + g.bounds.toString());
                    return true;
                }
            return false;
        };

        selection.editClip (noteClip);
        expect (lay ("Arrange", "arrangement"));
        const auto tracks = arrangement.wholeTracksShown();
        // Short in Porcelain, whose transport and rounded tiles take the height (workspaces.md "Tests" says by how much).
        expectGreaterOrEqual (tracks, theme == "Porcelain" ? 2 : 3, "whole tracks in Arrange");
        expect (lay ("Arrange", "notes"));
        expectGreaterOrEqual (notes.wholeRowsShown(), 12, "pitches in Notes");

        selection.editClip (beatClip);
        expect (lay ("Beatmaking", "beat"));
        expectGreaterOrEqual (beat.wholeRowsShown(), 8, "rows in Beat");
        expect (beat.stepsFit(), "sixteen steps without scrolling");
        logMessage ("beat row " + juce::String (beat.rowHeight()) + " of " + juce::String (beat.getHeight()) + " note rows " + juce::String (notes.getHeight()));

        expect (lay ("Mixing", "mixer"));
        // A fader's travel: its height less half a cap at each end (MixerView's wantedFader).
        auto travel = 1000000;
        const std::function<void (juce::Component&)> find = [&] (juce::Component& in)
        {
            for (auto* c : in.getChildren())
            {
                if (const auto* e = wwd::elementOf (*c); e != nullptr && juce::String (e->name) == "mixer/strip/fader" && c->getHeight() > 0)
                    travel = std::min (travel, c->getHeight() - th.size.toggle);
                find (*c);
            }
        };
        find (mixer);
        expect (travel < 1000000, "faders found");
        expectGreaterOrEqual (travel, 120, "a fader's travel");
        logMessage (theme + ": tracks " + juce::String (tracks) + ", pitches " + juce::String (notes.wholeRowsShown())
                    + ", beat rows " + juce::String (beat.wholeRowsShown()) + ", fader " + juce::String (travel));
    }
};

WorkspaceFitTest workspaceFitTest;
} // namespace
