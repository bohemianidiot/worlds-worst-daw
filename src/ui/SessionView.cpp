#include "SessionView.h"
#include "AudioView.h"
#include "ClipPicture.h"
#include "ClipRows.h"
#include "DragFeel.h"
#include "TrackMenus.h"
#include "engine/Beat.h"
#include "engine/Bounce.h"
#include "engine/Clips.h"
#include "engine/SongPiece.h"
#include "engine/AppSettings.h"
#include "engine/FollowActions.h"
#include "engine/MidiFiles.h"
#include "engine/Mixer.h"
#include "engine/Song.h"
#include "engine/Transport.h"
#include "theme/PostEffect.h"
#include "theme/RenderCaches.h"
#include "theme/ThemeText.h"
#include "theme/TrackMark.h"

namespace wwd
{
namespace
{
constexpr int emptyScenes = 8;   // DRAFT: what a song shows before it has any
constexpr int blinksPerSecond = 4;

bool blinksOn() { return (juce::Time::getMillisecondCounter() * blinksPerSecond / 500) % 2 == 0; }

/** A cell's size: as it was set, within the theme's limits, or 0 for the theme's own. */
juce::Point<int> cellWithin (const Theme& t, juce::Point<int> size)
{
    return { size.x > 0 ? juce::jlimit (t.size.stripWidthMin, 2 * t.size.stripWidthMax, size.x) : t.size.stripWidth,
             size.y > 0 ? juce::jlimit (t.size.row, 6 * t.size.row, size.y) : 2 * t.size.row };
}

/** A cell's record button, in the middle of `area`. */
void drawDot (juce::Graphics& g, juce::Rectangle<int> area, juce::Colour colour)
{
    const auto size = (float) std::min (area.getWidth(), area.getHeight()) * 0.4f;
    g.setColour (colour);
    g.fillEllipse (area.toFloat().withSizeKeepingCentre (size, size));
}

/** The launch button's sign, there too: a triangle, or a square for stopping. */
void drawSign (juce::Graphics& g, juce::Rectangle<int> area, bool stop, juce::Colour colour)
{
    const auto size = (float) std::min (area.getWidth(), area.getHeight()) * 0.4f;
    const auto box = area.toFloat().withSizeKeepingCentre (size, size);
    g.setColour (colour);
    if (stop)
        return g.fillRect (box);
    juce::Path triangle;
    triangle.addTriangle (box.getTopLeft(), { box.getRight(), box.getCentreY() }, box.getBottomLeft());
    g.fillPath (triangle);
}
} // namespace

SessionView::SessionView (te::Edit& e, AppPropertyStorage& s, Selection& sel, SongWatcher& w, Actions& a, SongPiece& c)
    : edit (e), storage (s), selection (sel), watcher (w), actions (a), clipboard (c)
{
    setWantsKeyboardFocus (true);
    jamButton.setTooltip ("Rec jam: press Play and what you launch is written to the arrangement. Press it again, or Stop, to end.");
    jamButton.onClick = [this] { actions.run ("session.recordJam", this); };
    backButton.setTooltip ("Every track plays its arrangement again, at once.");
    backButton.onClick = [this] { actions.run ("session.backToArrangement", this); };
    launch.setTooltip ("Launch: what a pressed cell waits for. A clip can have its own (Properties).");
    for (int i = 0; i < (int) std::size (launchChoices); ++i)
        launch.addItem ("Launch: " + juce::String (launchChoices[i].name), i + 1);
    launch.onChange = [this] { setLaunch (launch.getSelectedId() - 1); };
    for (auto* child : std::initializer_list<juce::Component*> { &jamButton, &backButton, &launch })
    {
        child->setWantsKeyboardFocus (false);
        addAndMakeVisible (child);
    }
    for (auto* bar : { &across, &down })
    {
        bar->addListener (this);
        bar->setAutoHide (true);
        addAndMakeVisible (bar);
    }
    addActions();
    makeProperties (*this, describe(), &storage, actions, *this, true);
    selection.addChangeListener (this);
    watcher.add (*this);
    lookAndFeelChanged();
    songChanged();
}

SessionView::~SessionView()
{
    watcher.remove (*this);
    selection.removeChangeListener (this);
}

//==============================================================================
// Recording a jam

void SessionView::toggleJam()
{
    if (jamArmed)
        return finishJam();
    jamArmed = true;
    if (onJam != nullptr)
        onJam (true);
    if (edit.getTransport().isPlaying())
        jam.start (false);
}

void SessionView::runJam()
{
    if (jamArmed && ! jam.isRecording() && edit.getTransport().isPlaying())
        jam.start (true);
    else if (jam.isRecording())
        edit.getTransport().isPlaying() ? jam.look() : finishJam();
    else if (jam.isOwed())
        finishJam();
}

void SessionView::finishJam()
{
    if (const auto made = jam.finish(); ! made.isEmpty())
        selection.selectClips (made);
    if (std::exchange (jamArmed, false) && onJam != nullptr)
        onJam (false);
}

//==============================================================================
// Where things are

juce::Rectangle<int> SessionView::cellsArea() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto area = getLocalBounds();
    area.removeFromTop (t.size.row + 2 * t.space.xs);   // the buttons
    area.removeFromTop (t.size.row);
    area.removeFromBottom (t.size.row + across.getHeight());
    area.removeFromRight (cell.x + down.getWidth());
    return area;
}

juce::Rectangle<int> SessionView::headArea() const   { const auto h = ThemeLookAndFeel::theme (*this).size.row; return cellsArea().withHeight (h).translated (0, -h); }
juce::Rectangle<int> SessionView::footArea() const   { return cellsArea().withTop (cellsArea().getBottom()).withHeight (ThemeLookAndFeel::theme (*this).size.row); }
juce::Rectangle<int> SessionView::scenesArea() const { return cellsArea().withLeft (cellsArea().getRight()).withWidth (cell.x); }

juce::Rectangle<int> SessionView::cellBounds (int column, int scene) const
{
    return juce::Rectangle<int> (cell.x, cell.y) + cellsArea().getPosition() - scroll + juce::Point<int> (column * cell.x, scene * cell.y);
}

juce::Rectangle<int> SessionView::sceneBounds (int scene) const
{
    return cellBounds (0, scene).withX (scenesArea().getX());
}

juce::Rectangle<int> SessionView::sceneButton (int scene) const
{
    const auto bounds = sceneBounds (scene);
    return buttonIn (bounds).withCentre ({ buttonIn (bounds).getCentreX(), bounds.getCentreY() });
}

juce::Rectangle<int> SessionView::buttonIn (juce::Rectangle<int> bounds) const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    return bounds.reduced (t.space.xxs).withWidth (t.size.row - t.space.xs).withHeight (std::min (bounds.getHeight() - 2 * t.space.xxs, t.size.row - t.space.xs));
}

SessionView::Place SessionView::placeAt (juce::Point<int> p) const
{
    const auto grab = ThemeLookAndFeel::theme (*this).size.edgeGrab;
    const auto cells = cellsArea();
    const auto column = p.x >= cells.getX() && p.x < cells.getRight() ? (p.x - cells.getX() + scroll.x) / cell.x : -1;
    const auto scene = p.y >= cells.getY() && p.y < cells.getBottom() ? (p.y - cells.getY() + scroll.y) / cell.y : -1;
    const te::AudioTrack::Ptr track = columns[column];
    const auto isScene = scene >= 0 && scene < rows;
    if (headArea().contains (p) && track != nullptr)
        return { cellBounds (column, 0).getRight() - p.x <= grab ? Place::Kind::columnEdge : Place::Kind::head, track };
    if (footArea().contains (p) && track != nullptr)
        return { Place::Kind::foot, track };
    if (scenesArea().contains (p) && isScene)
        return { sceneBounds (scene).getBottom() - p.y <= grab ? Place::Kind::sceneEdge : Place::Kind::scene, nullptr, scene, sceneButton (scene).contains (p) };
    if (scenesArea().withY (footArea().getY()).withHeight (footArea().getHeight()).contains (p))
        return { Place::Kind::stopAll };
    if (cells.contains (p) && track != nullptr && isScene)
        return { Place::Kind::cell, track, scene, buttonIn (cellBounds (column, scene)).contains (p) };
    return {};
}

const char* SessionView::elementAt (juce::Point<int> p) const
{
    const auto place = placeAt (p);
    switch (place.kind)
    {
        case Place::Kind::cell:
            if (! isGroup (*place.track) && CellRecorder::of (edit)->progress (*place.track, place.scene))
                return "arrangement/session/recording";
            return isGroup (*place.track) || cellClip (*place.track, place.scene) == nullptr ? "arrangement/session/empty" : "arrangement/session/cell";
        case Place::Kind::scene:
        case Place::Kind::sceneEdge:  return "arrangement/session/scene";
        case Place::Kind::head:
        case Place::Kind::columnEdge:
        case Place::Kind::foot:
        case Place::Kind::stopAll:    return "arrangement/session/head";
        case Place::Kind::none:       break;
    }
    return nullptr;
}

te::AudioTrack* SessionView::chosenTrack() const
{
    for (const auto& track : columns)
        if (track->itemID == chosen.track)
            return track.get();
    return nullptr;
}

te::Clip* SessionView::chosenClip() const
{
    auto* track = chosenTrack();
    return track != nullptr && chosen.scene >= 0 && ! sceneChosen ? cellClip (*track, chosen.scene) : nullptr;
}

juce::Array<te::Clip*> SessionView::selectedCells() const
{
    auto clips = selection.getClips();
    clips.removeIf ([] (auto* clip) { return ! isCell (*clip); });
    return clips;
}

void SessionView::choose (te::AudioTrack* track, int scene)
{
    if (track == nullptr)
        return;
    chosen = { track->itemID, scene };
    sceneChosen = false;
    selection.selectTrack (track);
    auto* clip = cellClip (*track, scene);
    selection.selectClips (clip != nullptr ? juce::Array<te::Clip*> { clip } : juce::Array<te::Clip*>());
    // Into view, for the arrow keys.
    const auto cells = cellsArea(), at = cellBounds (columns.indexOf (track), scene);
    setScroll (scroll + juce::Point<int> (std::max (0, at.getRight() - cells.getRight()) - std::max (0, cells.getX() - at.getX()),
                                          std::max (0, at.getBottom() - cells.getBottom()) - std::max (0, cells.getY() - at.getY())));
    repaint();
}

//==============================================================================
// Layout

void SessionView::lookAndFeelChanged()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    jamButton.setColour (juce::TextButton::textColourOnId, t.roles.stateRecord);
    backButton.setColour (juce::TextButton::textColourOffId, t.roles.accent);
    cell = cellWithin (t, storage.getCellSize());
    resized();
    repaint();
}

void SessionView::resized()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto top = getLocalBounds().removeFromTop (t.size.row + 2 * t.space.xs).reduced (t.space.s, t.space.xs);
    jamButton.setBounds (top.removeFromLeft (ThemeText::fitWidth (t, TextStyle::button, jamButton.getButtonText())));
    top.removeFromLeft (t.space.s);
    launch.setBounds (top.removeFromLeft (ThemeText::fitWidth (t, TextStyle::body, "Launch: 8 bars") + 2 * t.space.m));
    top.removeFromLeft (t.space.s);
    backButton.setBounds (top.removeFromLeft (ThemeText::fitWidth (t, TextStyle::button, backButton.getButtonText())));
    layOutGrid();
}

void SessionView::setCell (int juce::Point<int>::* which, int size)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto own = storage.getCellSize();
    own.*which = size;
    cell = cellWithin (t, own);
    if (size > 0)
        own.*which = cell.*which;
    storage.setCellSize (own);
    layOutGrid();
    repaint();
    refreshProperties();
}

void SessionView::setLaunch (int choice)
{
    edit.getUndoManager().beginNewTransaction();
    edit.getLaunchQuantisation().type = launchChoices[choice].type;
}

void SessionView::layOutGrid()
{
    const auto thickness = getLookAndFeel().getDefaultScrollbarWidth();
    auto area = getLocalBounds();
    across.setBounds (area.removeFromBottom (thickness));
    down.setBounds (area.removeFromRight (thickness));
    const auto cells = cellsArea();
    across.setBounds (across.getBounds().withX (cells.getX()).withWidth (cells.getWidth()));
    down.setBounds (down.getBounds().withY (cells.getY()).withHeight (cells.getHeight()));
    setScroll (scroll);
}

void SessionView::setScroll (juce::Point<int> to)
{
    const auto cells = cellsArea();
    const juce::Point<int> whole (columns.size() * cell.x, rows * cell.y);
    to = { juce::jlimit (0, std::max (0, whole.x - cells.getWidth()), to.x), juce::jlimit (0, std::max (0, whole.y - cells.getHeight()), to.y) };
    across.setRangeLimits (0.0, std::max (whole.x, cells.getWidth()), juce::dontSendNotification);
    across.setCurrentRange (to.x, cells.getWidth(), juce::dontSendNotification);
    down.setRangeLimits (0.0, std::max (whole.y, cells.getHeight()), juce::dontSendNotification);
    down.setCurrentRange (to.y, cells.getHeight(), juce::dontSendNotification);
    if (std::exchange (scroll, to) != to)
        repaint();
}

void SessionView::scrollBarMoved (juce::ScrollBar* bar, double start)
{
    setScroll (bar == &across ? scroll.withX ((int) start) : scroll.withY ((int) start));
}

void SessionView::songChanged()
{
    columns.clear();
    for (auto* track : te::getAudioTracks (edit))
        if (! isHiddenByFold (*track) && (hasCells (*track) || isGroup (*track)))
            columns.add (track);
    rows = std::max (emptyScenes, numScenes (edit) + 1);
    for (auto it = thumbnails.begin(); it != thumbnails.end();)
        it = te::findClipForID (edit, it->first) == nullptr ? thumbnails.erase (it) : std::next (it);
    backButton.setVisible (anyPlaysCells (edit));
    launch.setSelectedId (launchChoiceOf (edit.getLaunchQuantisation().type) + 1, juce::dontSendNotification);
    shown.clear();
    layOutGrid();
    repaint();
    refreshProperties();
}

void SessionView::changeListenerCallback (juce::ChangeBroadcaster*)
{
    sceneChosen = false;   // something else was selected since, here or in another panel
    repaint();
    refreshProperties();
}

SessionView::Shown SessionView::showing (te::Clip& clip) const
{
    const auto state = cellState (clip);
    const auto blinks = state == CellState::waiting || state == CellState::stopping;
    const auto sounding = state == CellState::playing || state == CellState::stopping;
    return { state, ! blinks || blinksOn(),
             sounding ? juce::roundToInt (cellProgress (clip) * cell.x) : -1 };
}

void SessionView::frame()
{
    runJam();
    if (! isShowing())
        return;
    jamButton.setToggleState (jamArmed, juce::dontSendNotification);
    const auto cells = cellsArea();
    if (auto* takes = CellRecorder::of (edit); takes->isRecording() || ! recordingShown.empty())
    {
        std::map<std::pair<te::EditItemID, int>, Shown> now;
        for (int column = 0; column < columns.size(); ++column)
            for (int scene = 0; scene < rows; ++scene)
                if (const auto progress = takes->progress (*columns[column], scene))
                {
                    const auto id = std::pair (columns[column]->itemID, scene);
                    now[id] = { progress->beats < 0.0 ? CellState::waiting : CellState::playing, blinksOn(), (int) std::floor (progress->beats * 8.0) };
                    if (const auto it = recordingShown.find (id); it == recordingShown.end() || ! (it->second == now[id]))
                        repaint (cellBounds (column, scene).getIntersection (cells));
                }
        if (now.size() != recordingShown.size())
        {
            repaint();
            refreshProperties();
        }
        recordingShown = std::move (now);
    }
    for (int column = 0; column < columns.size(); ++column)
        for (int scene = scroll.y / cell.y; scene < rows && cellBounds (column, scene).getY() < cells.getBottom(); ++scene)
            if (const auto bounds = cellBounds (column, scene); bounds.intersects (cells))
                if (auto* clip = cellClip (*columns[column], scene))
                {
                    const auto now = showing (*clip);
                    auto& before = shown[clip->itemID];
                    if (now == before)
                        continue;
                    // Only the line along the bottom moves while it plays: its picture isn't drawn again for that.
                    const auto onlyLine = now.state == before.state && now.lit == before.lit;
                    before = now;
                    repaint ((onlyLine ? bounds.withTop (bounds.getBottom() - 2 * ThemeLookAndFeel::theme (*this).space.xs) : bounds).getIntersection (cells));
                }
}

//==============================================================================
// Drawing

void SessionView::paint (juce::Graphics& g)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto cells = cellsArea(), head = headArea(), foot = footArea(), scenes = scenesArea();
    paintHeader (g, *this, t, head.withRight (scenes.getRight()).toFloat(), "arrangement/session/head");
    paintHeader (g, *this, t, foot.withRight (scenes.getRight()).toFloat(), "arrangement/session/head", Side::top);

    if (columns.isEmpty())
    {
        g.setColour (t.roles.textMuted);
        ThemeText::draw (g, t, TextStyle::body, "Add an audio, MIDI or beat track to have cells to fill.", cells.toFloat(), juce::Justification::centred, 2);
    }

    for (int i = 0; i < columns.size(); ++i)
    {
        auto& track = *columns[i];
        const auto x = cellBounds (i, 0);
        if (! x.getHorizontalRange().intersects (cells.getHorizontalRange()))
            continue;
        const auto top = x.withY (head.getY()).withHeight (head.getHeight()), bottom = x.withY (foot.getY()).withHeight (foot.getHeight());
        {
            const juce::Graphics::ScopedSaveState keep (g);
            g.reduceClipRegion (head);
            const auto& mark = t.partsOf ("arrangement/track").track.mark;
            const auto name = top.reduced (t.space.m, 0).withTrimmedLeft (trackMarkRoom (t, mark)).toFloat();
            paintTrackMark (g, *this, t, mark, top.toFloat(), 0.0f, name, t.trackColour (colourIndex (track)));
            g.setColour (t.roles.textPrimary);
            ThemeText::draw (g, t, TextStyle::title, track.getName(), name, juce::Justification::centredLeft);
            if (selection.isSelected (track))
                paintSelection (g, t, top.toFloat(), 0.0f, "arrangement/header");
        }
        {
            const juce::Graphics::ScopedSaveState keep (g);
            g.reduceClipRegion (foot);
            drawSign (g, buttonIn (bottom), true, playsCells (track) ? t.roles.textPrimary : t.roles.textFaint);
        }
        const juce::Graphics::ScopedSaveState keep (g);
        g.reduceClipRegion (cells);
        for (int scene = scroll.y / cell.y; scene < rows && cellBounds (i, scene).getY() < cells.getBottom(); ++scene)
            if (const auto bounds = cellBounds (i, scene); g.clipRegionIntersects (bounds))
                paintCell (g, track, scene, bounds);
    }

    {
        const juce::Graphics::ScopedSaveState keep (g);
        g.reduceClipRegion (scenes);
        for (int scene = scroll.y / cell.y; scene < rows && sceneBounds (scene).getY() < scenes.getBottom(); ++scene)
        {
            const auto bounds = sceneBounds (scene);
            const auto area = bounds.reduced (t.space.xxs);
            const auto& material = t.material (MaterialRole::raised, "arrangement/session/scene");
            paintMaterial (g, area.toFloat(), material, { t, this });
            const auto ink = textColour (t, material, t.roles.textPrimary);
            if (const auto colour = sceneColour (edit, scene); colour >= 0)
            {
                const juce::Graphics::ScopedSaveState shape (g);
                clipToShape (g, area.toFloat(), materialRadius (material, area.toFloat()));
                g.setColour (t.trackColour (colour));
                g.fillRect (area.withLeft (area.getRight() - t.space.xs));
            }
            const auto filled = std::any_of (columns.begin(), columns.end(), [scene] (const auto& track) { return cellClip (*track, scene) != nullptr; });
            drawSign (g, sceneButton (scene), false, filled ? ink : t.roles.textFaint);
            const auto name = sceneName (edit, scene);
            g.setColour (filled || name.isNotEmpty() ? ink : t.roles.textFaint);
            ThemeText::draw (g, t, TextStyle::body, sceneTitle (edit, scene),
                             area.withLeft (sceneButton (scene).getRight() + t.space.xs).withTrimmedRight (t.space.s).toFloat(), juce::Justification::centredLeft);
            if (sceneChosen && scene == chosen.scene)
                paintSelection (g, t, area.toFloat(), materialRadius (material, area.toFloat()), "arrangement/session/scene");
        }
    }
    const auto all = scenes.withY (foot.getY()).withHeight (foot.getHeight());
    drawSign (g, buttonIn (all), true, anyPlaysCells (edit) ? t.roles.textPrimary : t.roles.textFaint);
    g.setColour (t.roles.textMuted);
    ThemeText::draw (g, t, TextStyle::body, "Stop all", all.withLeft (buttonIn (all).getRight() + t.space.xs).toFloat(), juce::Justification::centredLeft);
}

void SessionView::paintCell (juce::Graphics& g, te::AudioTrack& track, int scene, juce::Rectangle<int> bounds)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto area = bounds.reduced (t.space.xxs);
    auto radius = t.partsOf ("arrangement/session/cell").clip.radius;
    if (auto* clip = isGroup (track) ? nullptr : cellClip (track, scene))
    {
        paintClip (g, *clip, bounds);
    }
    else if (const auto progress = CellRecorder::of (edit)->progress (track, scene))
    {
        paintTake (g, bounds, *progress);
    }
    else
    {
        const auto& material = t.material (MaterialRole::inset, "arrangement/session/empty");
        radius = materialRadius (material, area.toFloat());
        paintMaterial (g, area.toFloat(), material, { t, this });
        if (isGroup (track))   // its button launches its tracks' cells here
        {
            const auto inside = everythingIn (track);
            const auto any = std::any_of (inside.begin(), inside.end(), [scene] (auto* one)
            {
                auto* audio = dynamic_cast<te::AudioTrack*> (one);
                return audio != nullptr && cellClip (*audio, scene) != nullptr;
            });
            drawSign (g, buttonIn (bounds), false, any ? t.roles.textPrimary : t.roles.textFaint.withMultipliedAlpha (0.5f));
        }
        else if (isArmed (track))
        {
            drawDot (g, buttonIn (bounds), t.roles.stateRecord.withMultipliedAlpha (0.7f));
        }
        else
        {
            drawSign (g, buttonIn (bounds), true, playsCells (track) ? t.roles.textMuted : t.roles.textFaint.withMultipliedAlpha (0.5f));
        }
        if (chosen.track == track.itemID && chosen.scene == scene)
            paintSelection (g, t, area.toFloat(), radius, "arrangement/session/cell", t.roles.textFaint);
    }
    for (const auto& place : landing)   // where what's dragged over would go
        if (place.track == track.itemID && place.scene == scene)
        {
            g.setColour (t.roles.accent);
            g.drawRoundedRectangle (area.toFloat().reduced ((float) t.line), radius, 2.0f * (float) t.line);
        }
}

void SessionView::paintTake (juce::Graphics& g, juce::Rectangle<int> bounds, const CellRecorder::Progress& progress)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto area = bounds.reduced (t.space.xxs);
    const auto& material = t.material (MaterialRole::inset, "arrangement/session/recording");
    const auto radius = materialRadius (material, area.toFloat());
    const auto waiting = progress.beats < 0.0;
    paintMaterial (g, area.toFloat(), material, { t, this });
    drawDot (g, buttonIn (bounds), t.roles.stateRecord.withMultipliedAlpha (! waiting || blinksOn() ? 1.0f : 0.25f));
    const auto bar = (double) edit.tempoSequence.getTimeSigAt (edit.getTransport().getPosition()).numerator.get();
    const auto barNow = 1 + (int) std::floor (std::max (0.0, progress.beats) / bar);
    const auto text = waiting ? "In " + juce::String ((int) std::ceil (-progress.beats))
                      : progress.length > 0.0 ? "Bar " + juce::String (barNow) + " of " + juce::String ((int) std::ceil (progress.length / bar - 1.0e-6))
                                              : "Bar " + juce::String (barNow);
    g.setColour (textColour (t, material, t.roles.textPrimary));
    ThemeText::draw (g, t, TextStyle::small, text, buttonIn (bounds).withLeft (buttonIn (bounds).getRight()).withRight (area.getRight() - t.space.xs).toFloat(), juce::Justification::centredLeft);
    if (! waiting && progress.length > 0.0)
        paintProgress (g, area, radius, progress.beats / progress.length, t.roles.stateRecord);
}

void SessionView::paintProgress (juce::Graphics& g, juce::Rectangle<int> area, float radius, double part, juce::Colour colour)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const juce::Graphics::ScopedSaveState keep (g);
    clipToShape (g, area.toFloat(), radius);
    const auto height = std::max ((float) t.space.xxs, (float) t.line * t.partsOf ("arrangement/session/progress").playhead.width);
    g.setColour (colour);
    g.fillRect (area.toFloat().withTop ((float) area.getBottom() - height).withWidth ((float) (std::min (1.0, part) * area.getWidth())));
}

void SessionView::paintClip (juce::Graphics& g, te::Clip& clip, juce::Rectangle<int> bounds)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto& part = t.partsOf ("arrangement/session/cell").clip;
    const auto area = bounds.reduced (t.space.xxs);
    const auto now = showing (clip);
    const auto trackColour = t.trackColour (colourIndex (clip));
    const auto fill = usesTrackColour (part, clip) ? trackColour.withAlpha (part.fill) : clipColour (t, part, clip);
    const auto drawn = over (fill, shownOver (panelMaterial (t), Backdrop::behind (*this, area.getCentre().toFloat(), t)));
    const auto lines = lineColour (part.wave, drawn);
    const auto button = buttonIn (bounds);

    auto inner = area.reduced (t.space.xs, t.space.xxs);
    const auto title = button.withLeft (button.getRight()).withRight (inner.getRight());
    inner.setTop (button.getBottom());
    inner.removeFromBottom (t.space.xs);   // the progress line's
    if (clip.isMuted())
        g.beginTransparencyLayer (part.muted);
    paintGlow (g, area.toFloat(), part.radius, trackColour, part.glow);
    paintArt (g, *this, Post::Kind::clips, area.toFloat(), [&] (juce::Graphics& art)
    {
        art.setColour (fill);
        art.fillRoundedRectangle (area.toFloat(), part.radius);
        if (part.outline > 0.0f)
        {
            art.setColour (trackColour);
            art.drawRoundedRectangle (area.toFloat().reduced (part.outline / 2), part.radius, part.outline);
        }
        if (inner.getHeight() > t.space.s && art.clipRegionIntersects (inner))
            paintPicture (art, clip, inner, lines);
    });

    const auto ink = textOn (t.roles.clipName, drawn);
    const auto on = now.state == CellState::playing;
    const auto sign = on ? t.roles.statePlay : now.state == CellState::waiting ? t.roles.accent : ink;
    drawSign (g, button, now.state == CellState::stopping, sign.withMultipliedAlpha (now.lit ? 1.0f : 0.25f));
    g.setColour (ink);
    ThemeText::draw (g, t, TextStyle::small, clip.getName(), title.toFloat(), juce::Justification::centredLeft);
    if (clip.isMuted())
        g.endTransparencyLayer();

    if (now.progress >= 0)
        paintProgress (g, area, part.radius, (double) now.progress / cell.x, t.roles.playhead);
    if (selection.isSelected (clip))
        paintSelection (g, t, area.toFloat(), part.radius, "arrangement/session/cell");
}

void SessionView::paintPicture (juce::Graphics& g, te::Clip& clip, juce::Rectangle<int> area, juce::Colour lines)
{
    // Once through what plays: one round of a loop, else all of it.
    const auto& t = ThemeLookAndFeel::theme (*this);
    g.setColour (lines);
    if (auto* wave = dynamic_cast<te::WaveAudioClip*> (&clip))
    {
        auto& thumb = thumbnails[clip.itemID];
        if (thumb == nullptr)
            thumb = std::make_unique<te::SmartThumbnail> (edit.engine, wave->getAudioFile(), *this, &edit);
        const auto from = te::TimePosition() + (loops (clip) ? toDuration (clip.getLoopStart()) : clip.getPosition().getOffset());
        const auto length = loops (clip) ? clip.getLoopLength() : clip.getPosition().getLength();
        drawSound (g, *thumb, *wave, area, { from, from + length });
        return;
    }
    auto* midi = dynamic_cast<te::MidiClip*> (&clip);
    if (midi == nullptr)
        return;
    const auto start = clip.getStartBeat().inBeats();
    const auto length = (loops (clip) ? std::min (clip.getLoopLengthBeats(), clip.getLengthInBeats()) : clip.getLengthInBeats()).inBeats();
    int low = 127, high = 0;
    std::vector<PlayedNote> notes;
    for (const auto& note : playedNotes (*midi))
        if (note.start < start + length)
        {
            notes.push_back (note);
            low = std::min (low, note.pitch);
            high = std::max (high, note.pitch);
        }
    if (length <= 0.0 || notes.empty())
        return;
    const auto across = (double) area.getWidth() / length;
    const auto height = std::min ((float) area.getHeight() / (float) (high - low + 1), (float) t.space.s);   // a few pitches don't become slabs
    const auto top = (float) area.getCentreY() - height * (float) (high - low + 1) / 2.0f;
    for (const auto& note : notes)
    {
        const auto x1 = (float) area.getX() + (float) ((note.start - start) * across), x2 = (float) area.getX() + (float) ((note.end - start) * across);
        g.fillRect (juce::Rectangle<float> (x1, top + (float) (high - note.pitch) * height, std::max ((float) t.line, x2 - x1 - (float) t.line),
                                            std::max ((float) t.line, height - (float) t.line)).getIntersection (area.toFloat()));
    }
}

//==============================================================================
// The mouse and keys

void SessionView::mouseDown (const juce::MouseEvent& e)
{
    pressed = placeAt (e.getPosition());
    dragging = false;
    dragged.clear();
    sizeFrom = cell;
    selection.dropTrackPick();
    const auto onScene = pressed.kind == Place::Kind::scene;
    if (onScene)
        selection.selectClips ({});   // the scene is what's picked now, not cells
    if (onScene || pressed.kind == Place::Kind::cell || pressed.kind == Place::Kind::head || pressed.kind == Place::Kind::none)
        if (std::exchange (sceneChosen, onScene) != onScene)
        {
            repaint();
            refreshProperties();   // also when what's clicked was selected all along
        }
    if (pressed.kind == Place::Kind::none)
        return selection.selectClips ({});
    if (pressed.kind == Place::Kind::head && pressed.track != nullptr)
    {
        if (! clickTrack (selection, *pressed.track, e.mods))   // nothing drags here, so one of several is just it at once
        {
            selection.selectTrack (pressed.track.get());
            selection.pickTracks();
        }
        chosen = { pressed.track->itemID, -1 };   // the track is what's chosen now, not a cell of it
        if (e.mods.isPopupMenu())
            showTrackMenu (*pressed.track);
        return;
    }
    if (pressed.kind == Place::Kind::scene)
    {
        chosen = { chosen.track, pressed.scene };
        repaint();
        refreshProperties();
        if (e.mods.isPopupMenu())
            return showSceneMenu (pressed.scene);
        if (pressed.button)
            launchScene (edit, pressed.scene);
        return;
    }
    if (e.mods.isPopupMenu() && pressed.kind != Place::Kind::cell)
        return styleMenu::show ({});
    if (pressed.kind == Place::Kind::foot)
    {
        if (isGroup (*pressed.track))
        {
            for (auto* track : everythingIn (*pressed.track))
                if (auto* audio = dynamic_cast<te::AudioTrack*> (track); audio != nullptr && hasCells (*audio))
                    stopCells (*audio);
        }
        else
            stopCells (*pressed.track);
        return;
    }
    if (pressed.kind == Place::Kind::stopAll)
        return stopAllCells (edit);
    if (pressed.kind != Place::Kind::cell)
        return;   // an edge

    auto& track = *pressed.track;
    const auto scene = pressed.scene;
    if (isGroup (track))
    {
        selection.selectClips ({});
        chosen = { track.itemID, scene };   // what Launch cell launches
        repaint();
        refreshProperties();
        if (pressed.button && ! e.mods.isPopupMenu())
            launchScene (edit, scene, &track);
        return;
    }
    auto* clip = cellClip (track, scene);
    selection.setHoldingClip (clip != nullptr && ! pressed.button && ! e.mods.isPopupMenu());
    if (pressed.button && ! e.mods.isPopupMenu())   // it picks the cell too, as a scene's does
    {
        if (clip == nullptr || ! selection.isSelected (*clip))
            choose (&track, scene);
        chosen = { track.itemID, scene };
        if (clip == nullptr)
            return isArmed (track) ? recordCell (track, scene) : stopCells (track);
        if (isFrozen (track) && onNotice != nullptr)
            return onNotice ("This track is frozen: unfreeze it to play its cells.");
        held = clip->itemID;
        return pressCell (*clip);
    }
    if (clip != nullptr && addsToSelection (e.mods) && ! e.mods.isPopupMenu())
    {
        chosen = { track.itemID, scene };
        if (selection.isSelected (*clip))
            takesOut = clip->itemID;
        else
            selection.toggleClip (*clip);
        return;
    }
    if (clip == nullptr || ! selection.isSelected (*clip))
        choose (&track, scene);
    chosen = { track.itemID, scene };
    if (e.mods.isPopupMenu())
        clip != nullptr ? showCellMenu (*clip) : showEmptyMenu (track, scene);
}

void SessionView::mouseDrag (const juce::MouseEvent& e)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    if (pressed.kind == Place::Kind::columnEdge || pressed.kind == Place::Kind::sceneEdge)
    {
        // Every column (and scene) is one size. The edge under the mouse stays under it.
        const auto columnIndex = std::max (0, columns.indexOf (pressed.track.get())) + 1;
        if (pressed.kind == Place::Kind::columnEdge)
            setCell (&juce::Point<int>::x, std::max (1, sizeFrom.x + e.getDistanceFromDragStartX() / columnIndex));
        else
            setCell (&juce::Point<int>::y, std::max (1, sizeFrom.y + e.getDistanceFromDragStartY() / (pressed.scene + 1)));
        return;
    }
    if (pressed.kind != Place::Kind::cell || pressed.button || e.mods.isPopupMenu() || (! dragging && e.getDistanceFromDragStart() < dragSlop))
        return;
    if (! dragging)
    {
        auto* first = cellClip (*pressed.track, pressed.scene);
        if (first == nullptr)
            return;
        dragging = true;
        dragged = { first->itemID };   // the one under the mouse leads
        for (auto* clip : selectedCells())
            dragged.addIfNotAlreadyThere (clip->itemID);
        edit.getUndoManager().beginNewTransaction();
    }
    juce::Array<te::Clip*> clips;
    for (const auto& id : dragged)
        if (auto* clip = te::findClipForID (edit, id))
            clips.add (clip);
    setMouseCursor (copiesDrag (e.mods) ? juce::MouseCursor::CopyingCursor : juce::MouseCursor::DraggingHandCursor);
    setLanding (outside.isOver (e, clips, *this) ? juce::Array<Chosen>() : landingFor (clips, placeAt (e.getPosition())));
}

void SessionView::mouseUp (const juce::MouseEvent& e)
{
    const juce::ScopeGuard letGo { [this] { selection.setHoldingClip (false); } };   // last: what it was dropped on still shows
    if (const auto id = std::exchange (held, {}); id.isValid())
        if (auto* clip = te::findClipForID (edit, id))
            releaseCell (*clip);
    const auto out = std::exchange (takesOut, {});
    if (! std::exchange (dragging, false))
    {
        if (auto* clip = out.isValid() ? te::findClipForID (edit, out) : nullptr)
            return selection.toggleClip (*clip);
        // A plain click on one of several selected: just it.
        if (pressed.kind == Place::Kind::cell && ! pressed.button && ! e.mods.isAnyModifierKeyDown() && ! e.mods.isPopupMenu() && selectedCells().size() > 1)
            choose (pressed.track.get(), pressed.scene);
        return;
    }
    setMouseCursor (juce::MouseCursor::NormalCursor);
    juce::Array<te::Clip*> clips;
    for (const auto& id : dragged)
        if (auto* clip = te::findClipForID (edit, id))
            clips.add (clip);
    const auto to = std::exchange (landing, {});
    repaint();
    if (clips.isEmpty() || outside.drop (clips) || to.size() != clips.size())
        return;

    if (to.getFirst().track == clips.getFirst()->getTrack()->itemID && to.getFirst().scene == sceneOf (*clips.getFirst()))
        return;   // back where they were
    std::vector<CellPlace> places;
    for (const auto& place : to)
        places.push_back ({ dynamic_cast<te::AudioTrack*> (te::findTrackForID (edit, place.track)), place.scene });
    selection.selectClips (moveCells (clips, places, copiesDrag (e.mods)));
    chosen = to.getFirst();
}

void SessionView::mouseDoubleClick (const juce::MouseEvent& e)
{
    const auto place = placeAt (e.getPosition());
    if (place.kind == Place::Kind::scene && ! place.button)
        return actions.run ("session.renameScene", this), void();
    if (place.kind != Place::Kind::cell || place.button || isGroup (*place.track))
        return;
    if (auto* clip = cellClip (*place.track, place.scene))
    {
        if (onOpenClip != nullptr)
            onOpenClip (*place.track, clip);
    }
    else if (takesNewClips (*place.track))
        newClip (*place.track, place.scene);
}

void SessionView::mouseMove (const juce::MouseEvent& e)
{
    const auto place = placeAt (e.getPosition());
    setMouseCursor (place.kind == Place::Kind::columnEdge ? juce::MouseCursor::LeftRightResizeCursor
                    : place.kind == Place::Kind::sceneEdge ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
    const auto tip = [&]() -> juce::String
    {
        switch (place.kind)
        {
            case Place::Kind::cell:
                if (isGroup (*place.track))
                    return "Launches this group's cells in the scene.";
                if (auto* clip = cellClip (*place.track, place.scene))
                    return place.button ? "Launch: it starts at the next launch point, and the track's other cell stops there."
                                        : clip->getName() + ": double-click to edit; drag to another cell (Alt copies) or into the arrangement."
                                              + (followAction (*clip) != FollowAction::none ? "\nThen: " + describeFollow (*clip) : juce::String());
                return place.button ? isArmed (*place.track) ? "Records what you play into this cell, from the next launch point; press again and it plays round. How long: Properties."
                                                             : "Stops this track at the next launch point. Arm the track to record here instead."
                                    : takesNewClips (*place.track) ? "Double-click for a new clip, or drop a MIDI file or a clip here." : "Drop a sound or a clip here.";
            case Place::Kind::scene:   return "The button launches the row; tracks with nothing there stop. Double-click to name it.";
            case Place::Kind::foot:                 return "Stops this track's cells at the next launch point.";
            case Place::Kind::stopAll:              return "Stops every cell at the next launch point.";
            case Place::Kind::columnEdge:           return "Drag to set the columns' width.";
            case Place::Kind::sceneEdge:            return "Drag to set the scenes' height.";
            case Place::Kind::head:
            case Place::Kind::none:    break;
        }
        return {};
    }();
    setTooltip (tip);
}

void SessionView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    constexpr float pixels = 256.0f;
    const auto sideways = scrollDirection.isSideways (e.eventTime.toMilliseconds(), wheel.deltaX, wheel.deltaY) || e.mods.isShiftDown();
    const auto along = std::abs (wheel.deltaX) > std::abs (wheel.deltaY) ? wheel.deltaX : wheel.deltaY;   // Shift turns some wheels sideways
    setScroll (scroll - (sideways ? juce::Point<int> (juce::roundToInt (along * pixels), 0) : juce::Point<int> (0, juce::roundToInt (wheel.deltaY * pixels))));
}

bool SessionView::keyPressed (const juce::KeyPress& key)
{
    const juce::Point<int> step (key == juce::KeyPress::rightKey ? 1 : key == juce::KeyPress::leftKey ? -1 : 0,
                                 key == juce::KeyPress::downKey ? 1 : key == juce::KeyPress::upKey ? -1 : 0);
    if (step.isOrigin() || columns.isEmpty())
        return false;
    auto* now = chosenTrack();
    const auto column = now == nullptr ? 0 : juce::jlimit (0, columns.size() - 1, columns.indexOf (now) + step.x);
    choose (columns[column].get(), now == nullptr ? std::max (0, chosen.scene) : juce::jlimit (0, rows - 1, chosen.scene + step.y));
    return true;
}

//==============================================================================
// Filling cells

void SessionView::fill (std::function<juce::Array<te::Clip*> (juce::String&)> function)
{
    edit.getUndoManager().beginNewTransaction();
    juce::String problem;
    if (const auto made = function (problem); ! made.isEmpty())
    {
        auto* track = dynamic_cast<te::AudioTrack*> (made.getFirst()->getTrack());
        selection.selectTrack (track);
        selection.selectClips (made);
        chosen = { track->itemID, sceneOf (*made.getFirst()) };
    }
    if (problem.isNotEmpty() && onNotice != nullptr)
        onNotice (problem);
}

void SessionView::newClip (te::AudioTrack& track, int scene)
{
    fill ([&] (juce::String&) { auto* clip = addCell (track, scene); return clip != nullptr ? juce::Array<te::Clip*> { clip } : juce::Array<te::Clip*>(); });
    if (auto* clip = cellClip (track, scene); clip != nullptr && onOpenClip != nullptr)
        onOpenClip (track, clip);
}

void SessionView::recordCell (te::AudioTrack& track, int scene)
{
    chosen = { track.itemID, scene };
    selection.selectTrack (&track);
    selection.selectClips ({});
    auto& takes = *CellRecorder::of (edit);
    if (takes.progress (track, scene))
        return takes.press (track);
    if (takes.isRecording (track))   // into another cell: that ends, as when any other is pressed
        return stopCells (track);
    if (const auto problem = takes.start (track, scene, storage.get (settings::cellTakeBars)); problem.isNotEmpty() && onNotice != nullptr)
        onNotice (problem);
}

void SessionView::removeCells()
{
    const auto clips = selectedCells();
    edit.getUndoManager().beginNewTransaction();
    for (auto* clip : clips)
        clip->removeFromParent();
    selection.selectClips ({});
}

void SessionView::setLanding (juce::Array<Chosen> places)
{
    const auto same = std::equal (places.begin(), places.end(), landing.begin(), landing.end(),
                                  [] (auto& a, auto& b) { return a.track == b.track && a.scene == b.scene; });
    landing = std::move (places);
    if (! same)
        repaint();
}

juce::Array<SessionView::Chosen> SessionView::landingFor (const juce::Array<te::Clip*>& clips, const Place& place) const
{
    if (place.kind != Place::Kind::cell || clips.isEmpty())
        return {};
    juce::Array<Chosen> to;
    std::map<int, int> next;   // each column's next scene, for clips from the timeline
    const auto first = columns.indexOf (dynamic_cast<te::AudioTrack*> (clips.getFirst()->getTrack())), here = columns.indexOf (place.track.get());
    for (auto* clip : clips)
    {
        const auto column = here + columns.indexOf (dynamic_cast<te::AudioTrack*> (clip->getTrack())) - first;
        const auto track = columns[column];
        const auto scene = isCell (*clip) ? place.scene + sceneOf (*clip) - sceneOf (*clips.getFirst()) : place.scene + next[column]++;
        if (track == nullptr || isGroup (*track) || scene < 0 || ! fitsTrack (*track, clip->state))
            return {};
        to.add ({ track->itemID, scene });
    }
    return to;
}

bool SessionView::clipsOver (const juce::Array<te::Clip*>& clips, juce::Point<int> position)
{
    setLanding (landingFor (clips, placeAt (position)));
    return ! landing.isEmpty();
}

void SessionView::dropClips (const juce::Array<te::Clip*>& clips, juce::Point<int>)
{
    juce::Array<te::Clip*> made;
    for (int i = 0; i < std::min (clips.size(), landing.size()); ++i)
        if (auto* track = dynamic_cast<te::AudioTrack*> (te::findTrackForID (edit, landing[i].track)))
            if (auto* clip = copyToCell (*clips[i], *track, landing[i].scene))
                made.add (clip);
    if (! landing.isEmpty())
        chosen = landing.getFirst();
    selection.selectClips (made);
}

bool SessionView::takesFile (const juce::File& file) const { return isSampleFile (file) || isMidiFile (file); }

bool SessionView::soundsOver (const juce::Array<juce::File>& files, juce::Point<int> position)
{
    const auto place = placeAt (position);
    juce::Array<Chosen> to;
    if (place.kind == Place::Kind::cell && ! isGroup (*place.track))
    {
        const auto anyMidi = std::any_of (files.begin(), files.end(), isMidiFile), anySound = ! std::all_of (files.begin(), files.end(), isMidiFile);
        if ((! anySound || takesSounds (*place.track)) && (! anyMidi || takesNewClips (*place.track)))
            for (int i = 0; i < files.size(); ++i)
                to.add ({ place.track->itemID, place.scene + i });
    }
    setLanding (to);
    return ! to.isEmpty();
}

void SessionView::dropSounds (const juce::Array<juce::File>& files, juce::Point<int> position)
{
    const auto place = placeAt (position);
    fill ([&] (juce::String& problem) { return filesToCells (*place.track, place.scene, files, problem); });
    if (onSoundsAdded != nullptr && takesSounds (*place.track))
        onSoundsAdded (files);
}

bool SessionView::songPartOver (const SongPart& part, juce::Point<int> position)
{
    const auto place = placeAt (position);
    const auto fits = place.kind == Place::Kind::cell && ! isGroup (*place.track) && (part.isMidi ? takesNewClips (*place.track) : takesSounds (*place.track));
    setLanding (fits ? juce::Array<Chosen> { Chosen { place.track->itemID, place.scene } } : juce::Array<Chosen>());
    return fits;
}

void SessionView::dropSongPart (const SongPart& part, juce::Point<int> position)
{
    const auto place = placeAt (position);
    fill ([&] (juce::String& problem)
    {
        auto* clip = bringClip (edit, part, place.track.get(), spareTime (edit), problem);
        return clip != nullptr ? moveIntoCells ({ clip }, place.scene) : juce::Array<te::Clip*>();
    });
}

//==============================================================================
// Menus and actions

void SessionView::showCellMenu (te::Clip& clip)
{
    juce::PopupMenu menu;
    actions.addTo (menu, "session.launchCell", this);
    if (dynamic_cast<te::MidiClip*> (&clip) != nullptr)
        actions.addTo (menu, "clip.edit", this);
    if (clip.canLoop())
        actions.addTo (menu, "clip.loop", this);
    actions.addTo (menu, "notes.mute", this);
    if (dynamic_cast<te::AudioClipBase*> (&clip) != nullptr)
        addTimeAndPitch (menu, actions, this);
    menu.addSeparator();

    const auto each = [this] (std::function<void (te::Clip&)> change)
    {
        return [this, change = std::move (change)]
        {
            edit.getUndoManager().beginNewTransaction();
            for (auto* c : selectedCells())
                change (*c);
            repaint();
        };
    };
    auto colours = colourMenu (ThemeLookAndFeel::theme (*this), ownColour (clip), [each] (int index) { each ([index] (te::Clip& c) { setOwnColour (c, index); })(); });
    colours.addSeparator();
    colours.addItem ("As its track", true, ownColour (clip) < 0, each ([] (te::Clip& c) { setOwnColour (c, -1); }));
    menu.addSubMenu ("Colour", colours);
    menu.addItem ("Rename...", [this, ref = te::makeSafeRef (clip)] { if (auto* c = ref.get()) renameCell (*c); });
    menu.addSeparator();
    for (auto* id : { "edit.cut", "edit.copy", "edit.paste", "edit.duplicate", "edit.delete" })
        actions.addTo (menu, id, this);
    styleMenu::show (std::move (menu));
}

void SessionView::showEmptyMenu (te::AudioTrack& track, int scene)
{
    juce::PopupMenu menu;
    if (takesNewClips (track))
        menu.addItem ("New clip", [this, ref = te::makeSafeRef (track), scene] { if (auto* t = ref.get()) newClip (*t, scene); });
    actions.addTo (menu, "session.recordCell", this);
    actions.addTo (menu, "edit.paste", this);
    actions.addTo (menu, "session.stopTrack", this);
    styleMenu::show (std::move (menu));
}

void SessionView::showSceneMenu (int scene)
{
    juce::PopupMenu menu;
    actions.addTo (menu, "session.launchScene", this);
    menu.addSeparator();
    actions.addTo (menu, "session.renameScene", this);
    const auto choose = [this, scene] (int index)
    {
        edit.getUndoManager().beginNewTransaction();
        setSceneColour (edit, scene, index);
    };
    auto colours = colourMenu (ThemeLookAndFeel::theme (*this), sceneColour (edit, scene), choose);
    colours.addSeparator();
    colours.addItem ("None", true, sceneColour (edit, scene) < 0, [choose] { choose (-1); });
    menu.addSubMenu ("Colour", colours);
    menu.addSeparator();
    for (auto* id : { "session.addScene", "session.duplicateScene", "session.deleteScene" })
        actions.addTo (menu, id, this);
    styleMenu::show (std::move (menu));
}

void SessionView::showTrackMenu (te::AudioTrack& track)
{
    juce::PopupMenu menu;
    actions.addTo (menu, "session.trackToArrangement", this, "Back to arrangement");
    actions.addTo (menu, "session.stopTrack", this);
    menu.addSeparator();
    addOrganiseItems (menu, actions, this, selection, track, ThemeLookAndFeel::theme (*this));
    styleMenu::show (std::move (menu));
}

void SessionView::editName (juce::Rectangle<int> over, const juce::String& now, std::function<void (const juce::String&)> done)
{
    nameEditor.open (*this, over, now, [this, done = std::move (done)] (const juce::String& name)
    {
        edit.getUndoManager().beginNewTransaction();
        done (name);
    });
}

void SessionView::renameCell (te::Clip& clip)
{
    const auto bounds = cellBounds (columns.indexOf (dynamic_cast<te::AudioTrack*> (clip.getTrack())), sceneOf (clip));
    editName (bounds, clip.getName(), [ref = te::makeSafeRef (clip)] (const juce::String& name) { if (auto* one = ref.get(); one != nullptr && name.isNotEmpty()) one->setName (name); });
}

void SessionView::addActions()
{
    const auto anyCells = [this] { return ! selectedCells().isEmpty(); };
    const auto onScene = [this] { return chosen.scene >= 0; };
    // What was clicked last: a scene's name, cells, or a track's head.
    handle ("edit.delete", [this, anyCells]
    {
        if (sceneChosen)
            actions.run ("session.deleteScene", this);
        else if (anyCells())
            removeCells();
        else
            actions.run ("track.delete", nullptr);
    }, [this, anyCells]
    {
        return sceneChosen ? actions.isEnabled ("session.deleteScene", this) : anyCells() || (selection.areTracksPicked() && actions.isEnabled ("track.delete", nullptr));
    });
    auto& mute = handle ("notes.mute", [this]
    {
        edit.getUndoManager().beginNewTransaction();
        toggleMuted (selectedCells());
        repaint();
    }, anyCells);
    mute.name = [this] { const auto cells = selectedCells(); return clipMuteName (cells); };
    handle ("edit.copy", [this] { clipboard.copy (selectedCells()); }, anyCells);
    handle ("edit.cut", [this] { clipboard.copy (selectedCells()); removeCells(); }, anyCells);
    handle ("edit.paste", [this]
    {
        if (clipboard.hasDevices())   // on the selected track
            return (void) actions.run ("edit.paste", nullptr);
        fill ([this] (juce::String&)
        {
            std::vector<int> scenes;
            const auto pasted = clipboard.paste (edit, *chosenTrack(), spareTime (edit), &scenes);
            return moveIntoCells (pasted, chosen.scene, scenes);
        });
    }, [this]
    {
        auto* track = chosenTrack();
        return clipboard.hasDevices() ? actions.isEnabled ("edit.paste", nullptr) : track != nullptr && ! isGroup (*track) && chosen.scene >= 0 && ! clipboard.isEmpty();
    });
    handle ("edit.duplicate", [this]   // into the next empty cell below
    {
        if (sceneChosen)
            return (void) actions.run ("session.duplicateScene", this);
        fill ([this] (juce::String&)
        {
            juce::Array<te::Clip*> made;
            for (auto* clip : selectedCells())
                if (auto* track = dynamic_cast<te::AudioTrack*> (clip->getTrack()))
                {
                    auto scene = sceneOf (*clip) + 1;
                    while (cellClip (*track, scene) != nullptr)
                        ++scene;
                    if (auto* copy = copyToCell (*clip, *track, scene))
                        made.add (copy);
                }
            return made;
        });
    }, [this, anyCells] { return sceneChosen || anyCells(); });
    handle ("edit.selectAll", [this]
    {
        juce::Array<te::Clip*> clips;
        for (const auto& track : columns)
            for (int scene = 0; scene < numScenes (edit); ++scene)
                if (auto* clip = cellClip (*track, scene))
                    clips.add (clip);
        selection.selectClips (clips);
    });
    handle ("edit.rename", [this]
    {
        if (auto* clip = chosenClip())
            renameCell (*clip);
        else if (! actions.run ("session.renameScene", this))
            actions.run ("edit.rename", nullptr);
    }, [this, onScene] { return chosenClip() != nullptr || onScene() || actions.isEnabled ("edit.rename", nullptr); });
    const auto chosenGroup = [this]
    {
        auto* track = chosen.scene >= 0 && ! sceneChosen ? chosenTrack() : nullptr;
        return track != nullptr && isGroup (*track) ? track : nullptr;
    };
    handle ("session.launchCell", [this, chosenGroup]
    {
        if (auto* group = chosenGroup())
            launchScene (edit, chosen.scene, group);
        else
            pressCell (*chosenClip());
    }, [this, chosenGroup] { return chosenGroup() != nullptr || chosenClip() != nullptr; });
    handle ("session.recordCell", [this] { recordCell (*chosenTrack(), chosen.scene); },
            [this] { auto* track = chosenTrack(); return track != nullptr && hasCells (*track) && chosen.scene >= 0 && ! sceneChosen && chosenClip() == nullptr; });
    static constexpr const char* waits[] { "Grid", "None", "16th", "8th", "Quarter", "Half", "Bar", "2Bars", "4Bars", "8Bars" };
    static_assert (std::size (waits) == std::size (launchChoices) + 1);
    for (int i = 0; i < (int) std::size (waits); ++i)
        handle ("session.launchAt" + juce::String (waits[i]), [this, choice = i - 1]
        {
            edit.getUndoManager().beginNewTransaction();
            for (auto* clip : selectedCells())
                setLaunchAt (*clip, choice);
            repaint();
            refreshProperties();
        }, anyCells, [this, choice = i - 1] { const auto cells = selectedCells(); return ! cells.isEmpty() && launchAt (*cells.getFirst()) == choice; });
    for (const auto& [id, to] : { std::pair ("session.trigger", LaunchMode::trigger), std::pair ("session.gate", LaunchMode::gate), std::pair ("session.toggle", LaunchMode::toggle) })
        handle (id, [this, mode = to]
        {
            edit.getUndoManager().beginNewTransaction();
            for (auto* clip : selectedCells())
                setLaunchMode (*clip, mode);
            repaint();
        }, anyCells, [this, mode = to] { const auto cells = selectedCells(); return ! cells.isEmpty() && launchMode (*cells.getFirst()) == mode; });
    handle ("session.legato", [this]
    {
        edit.getUndoManager().beginNewTransaction();
        const auto cells = selectedCells();
        const auto on = ! isLegato (*cells.getFirst());
        for (auto* clip : cells)
            setLegato (*clip, on);
        refreshProperties();
    }, anyCells, [this] { const auto cells = selectedCells(); return ! cells.isEmpty() && isLegato (*cells.getFirst()); });
    handle ("session.launchScene", [this] { launchScene (edit, chosen.scene); }, onScene);
    handle ("session.trackToArrangement", [this] { backToArrangement (*chosenTrack()); }, [this] { auto* track = chosenTrack(); return track != nullptr && playsCells (*track); });
    handle ("session.stopTrack", [this] { stopCells (*chosenTrack()); }, [this] { auto* track = chosenTrack(); return track != nullptr && hasCells (*track); });
    handle ("session.renameScene", [this]
    {
        const auto scene = chosen.scene;
        editName (sceneBounds (scene), sceneName (edit, scene), [this, scene] (const juce::String& name) { setSceneName (edit, scene, name); });
    }, onScene);
    const auto change = [this] (std::function<void (te::Edit&, int)> function)
    {
        return [this, function = std::move (function)] { edit.getUndoManager().beginNewTransaction(); function (edit, chosen.scene); };
    };
    handle ("session.addScene", change ([] (te::Edit& e, int scene) { insertScene (e, scene >= 0 ? scene + 1 : numScenes (e)); }));   // after the one chosen, or last
    handle ("session.duplicateScene", change (duplicateScene), onScene);
    handle ("session.deleteScene", [this, remove = change (deleteScene)]
    {
        remove();
        chosen.scene = -1;   // the next one, now in its place, isn't taken for picked
        sceneChosen = false;
    }, [this] { return chosen.scene >= 0 && chosen.scene < numScenes (edit) && ! isAnythingRecording (edit); });
}
} // namespace wwd
