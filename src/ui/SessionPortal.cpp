#include "SessionView.h"
#include "ClipRows.h"
#include "PaletteField.h"
#include "PortalRows.h"
#include "SeveralRows.h"
#include "TrackRows.h"
#include "engine/AppSettings.h"
#include "engine/FollowActions.h"

namespace wwd
{
/** The Session grid's Properties (session.md "Properties"). */

PortalDescription SessionView::describe()
{
    const auto changed = [this] { repaint(); refreshProperties(); };
    PortalDescription d;
    d.key = "session";

    // What was clicked last: a scene's name, or else the cells selected, or else the tracks.
    const auto onScene = [this] { return sceneChosen && chosen.scene >= 0; };
    const auto onCells = [this, onScene] { return ! onScene() && ! selectedCells().isEmpty(); };
    const auto onTracks = [this, onScene, onCells] { return ! onScene() && ! onCells() && ! selection.getTracks().isEmpty(); };

    const ClipRows clip { "session.clip", { edit, [this] { return selectedCells(); }, [] { return 1.0; }, changed } };
    PortalBlock cells { .id = "clips", .heading = [this] { return clipsHeading (selectedCells()); },
                        .rows = { clip.name(), clip.colour(), clip.loopLength(), clip.repeat(), clip.gain(), clip.transpose() }, .shown = onCells };
    for (auto& row : clip.fades())
        cells.rows.push_back (std::move (row));

    const auto action = [this] (const char* id, std::function<bool()> shown, const juce::String& name = {}) { return actionButton (actions, this, id, std::move (shown), name); };
    d.now = { cells, describeLaunch (onCells), describeScene (onScene),
              { .id = "tracks", .heading = [this] { return tracksHeading (selection.getTracks()); },
                .rows = trackRows ("session.track", edit, [this] { return selection.getTracks(); }, changed), .shown = onTracks },
              quickBlock ("session", { { "Launch", "Starts them, each at its next launch point", [this] { for (auto* clip : selectedCells()) launchCell (*clip); }, {}, onCells },
                                       action ("clip.edit", [this, onCells]
                                       {
                                           const auto all = selectedCells();
                                           return onCells() && std::any_of (all.begin(), all.end(), [] (te::Clip* c) { return dynamic_cast<te::MidiClip*> (c) != nullptr; });
                                       }, "Edit"),
                                       action ("edit.duplicate", onCells), action ("edit.delete", onCells),
                                       action ("session.recordCell", [this] { return actions.isEnabled ("session.recordCell", this); }, "Record"),
                                       action ("session.launchScene", onScene, "Launch"), action ("session.duplicateScene", onScene, "Duplicate"),
                                       action ("session.deleteScene", onScene, "Delete"), action ("session.addScene", {}), action ("session.stopAll", {}, "Stop all") }) };

    juce::StringArray waits;
    for (const auto& choice : launchChoices)
        waits.add (choice.name);
    auto wait = choiceRow ("session.song.launch", "Launch", "What a pressed cell waits for, unless it has its own. Saved with this song", waits,
                           [this] { return launchChoiceOf (edit.getLaunchQuantisation().type); }, [this] (int i) { setLaunch (i); });
    // The shipped themes' own sizes: setCell keeps to the theme's limits.
    const auto size = [this] (const char* id, const char* name, const char* tip, juce::Range<double> travel, double neutral, int juce::Point<int>::* which)
    {
        auto row = rowOf (PortalRow::Kind::number, id, name, tip);
        row.min = travel.getStart();
        row.max = travel.getEnd();
        row.neutral = neutral;
        row.get = [this, which] { return (double) (cell.*which); };
        row.set = [this, which] (double v) { auto to = cell; to.*which = juce::roundToInt (v); setCell (to); };
        return row;
    };
    d.settings = { { .id = "song", .heading = [] { return juce::String ("Song"); }, .rows = { wait }, .shown = {}, .tip = "Saved with this song" },
                   { .id = "recording", .heading = [] { return juce::String ("Recording"); }, .rows = { settingRow (&storage, settings::cellTakeBars, "session.recording.length") },
                     .shown = {}, .tip = "Yours, the same in every song" },
                   { .id = "view", .heading = [] { return juce::String ("View"); },
                     .rows = { size ("session.view.columnWidth", "Column width", "Every column's; or drag the right edge of a track's name", { 64.0, 280.0 }, 84.0, &juce::Point<int>::x),
                               size ("session.view.rowHeight", "Row height", "Every scene's; or drag the bottom edge of a scene", { 24.0, 144.0 }, 48.0, &juce::Point<int>::y) },
                     .shown = {}, .tip = "Yours, the same in every song" } };
    return d;
}

PortalBlock SessionView::describeLaunch (std::function<bool()> shown)
{
    using Clip = te::Clip::Ptr;
    const SeveralRows<Clip> each { edit, [this]
    {
        std::vector<Clip> all;
        for (auto* clip : selectedCells())
            all.push_back (clip);
        return all;
    }, [this] { repaint(); refreshProperties(); } };
    juce::StringArray lengths;
    for (const auto& after : followAfters)
        lengths.add (after.name);
    const auto follows = [this] { const auto all = selectedCells(); return std::any_of (all.begin(), all.end(), [] (auto* c) { return followAction (*c) != FollowAction::none; }); };
    auto after = each.choice ("session.launch.after", "After", "How long it plays first: so many times through, or so many bars, whichever way it was launched", lengths,
                              [] (const Clip& c) { return followAfter (*c); }, [] (const Clip& c, int i) { setFollowAfter (*c, i); });
    auto chance = each.number ("session.launch.chance", "Chance %", "How likely it is each time. When it doesn't happen the cell plays on, and may the next time", { 1.0, 100.0 }, 1.0, 100.0,
                               [] (const Clip& c) { return (double) followChance (*c); }, [] (const Clip& c, double v) { setFollowChance (*c, juce::roundToInt (v)); });
    after.enabled = chance.enabled = follows;
    juce::StringArray waits { "As the grid's" };
    for (const auto& choice : launchChoices)
        waits.add (choice.name);
    return { .id = "launch", .heading = [] { return juce::String ("Launch"); },
             .rows = { each.choice ("session.launch.press", "Press", "Trigger: a press starts it. Gate: it plays while held. Toggle: a press starts it, the next stops it", { "Trigger", "Gate", "Toggle" },
                                    [] (const Clip& c) { return (int) launchMode (*c); }, [] (const Clip& c, int mode) { setLaunchMode (*c, (LaunchMode) mode); }),
                       each.choice ("session.launch.startsAt", "Starts at", "What it waits for once pressed: as the whole grid does, or its own", waits,
                                    [] (const Clip& c) { return launchAt (*c) + 1; }, [] (const Clip& c, int i) { setLaunchAt (*c, i - 1); }),
                       each.toggle ("session.launch.legato", "Legato", "It goes on from where the track's playing cell had got to, instead of from its own start",
                                    [] (const Clip& c) { return isLegato (*c); }, [] (const Clip& c, bool on) { setLegato (*c, on); }),
                       each.choice ("session.launch.then", "Then", "What happens once it has played: the track's next or previous cell, another at random, the same again from its start, or a stop. "
                                    "Cells next to each other take turns; an empty one ends the group", juce::StringArray (followNames, (int) std::size (followNames)),
                                    [] (const Clip& c) { return (int) followAction (*c); }, [] (const Clip& c, int i) { setFollowAction (*c, (FollowAction) i); }),
                       after, chance },
             .shown = std::move (shown) };
}

PortalBlock SessionView::describeScene (std::function<bool()> shown)
{
    const auto change = [this] (std::function<void()> edits)
    {
        edit.getUndoManager().beginNewTransaction();
        edits();
        repaint();
        refreshProperties();
    };
    return { .id = "scene", .heading = [this] { return sceneTitle (edit, chosen.scene); },
             .rows = { fieldRow ("session.scene.name", "Name", "The scene's name; none, and it's called by its number", [this] { return sceneName (edit, chosen.scene); },
                                 [this, change] (const juce::String& typed) { change ([&] { setSceneName (edit, chosen.scene, typed); }); }),
                       colourRow ("session.scene.colour", "The strip of colour on the scene's button",
                                  { [this]() -> std::optional<int> { return sceneColour (edit, chosen.scene); },
                                    [this] (const Theme& t) { const auto colour = sceneColour (edit, chosen.scene); return colour >= 0 ? t.trackColour (colour) : juce::Colour(); },
                                    [] (const Theme&) { return juce::String ("None"); },
                                    [this, change] (int index) { change ([&] { setSceneColour (edit, chosen.scene, index); }); } }) },
             .shown = std::move (shown) };
}
} // namespace wwd
