#include "ArrangementView.h"
#include "ArrangementViewHeaders.h"
#include "DragFeel.h"
#include "TrackMenus.h"
#include "LevelMeter.h"
#include "ColourMenu.h"
#include "AudioView.h"
#include "ClipPicture.h"
#include "ClipRows.h"
#include "engine/CellRecorder.h"
#include "engine/AppSettings.h"
#include "engine/Bounce.h"
#include "engine/Clips.h"
#include "engine/MidiFiles.h"
#include "theme/Icons.h"
#include "theme/ThemeText.h"
#include "theme/TrackMark.h"
#include "StyleMenu.h"
#include "StatusBar.h"
#include "engine/Beat.h"
#include "engine/Devices.h"
#include "engine/Presets.h"
#include "engine/Session.h"
#include "engine/Mixer.h"
#include "engine/Transport.h"
#include "engine/Automation.h"
#include "theme/PostEffect.h"
#include "theme/RenderCaches.h"

namespace wwd
{
ArrangementView::ArrangementView (te::Edit& e, AppPropertyStorage& store, Selection& s, SongWatcher& w, Actions& a, SongPiece& c, ToolOptions& options)
    : curves (*this, a, *this), edit (e), storage (store), selection (s), watcher (w), actions (a), clipboard (c),
      timeline (e, s, w, a, *this, { [this] (double seconds) { return timeToX (seconds); },
                                     [this] (float x) { return xToTime (x); },
                                     [this] (te::TimePosition time) { return snapped (time); },
                                     [this] { return storage.get (settings::sectionsMoveMusic); },
                                     [this] { return std::pair (storage.get (settings::newSectionBars), storage.get (settings::newSectionsNumbered)); } }),
      toolOptions (options)
{
    // Automation lanes: the shared curve-lane gestures, on the selection's lane and points (automation.md).
    const auto parameterOf = [] (const CurveLane& lane) { return &dynamic_cast<const ParameterLane&> (lane).parameter(); };
    curves.selectedIn = [this, parameterOf] (const CurveLane& lane)
    {
        return selection.getLane() == parameterOf (lane) ? selection.getPoints() : juce::Array<int>();
    };
    curves.select = [this, parameterOf] (const CurveLane& lane, const juce::Array<int>& points) { selection.selectPoints (parameterOf (lane), points); };
    curves.colourOf = [this, parameterOf] (const CurveLane& lane) -> std::optional<juce::Colour>
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto* parameter = parameterOf (lane);
        const auto row = std::find_if (rows.begin(), rows.end(), [&] (const Row& r) { return r.lane.get() == parameter; });
        if (row == rows.end() || row->track->isMasterTrack() || ! t.partsOf ("arrangement/track").track.laneColour)
            return {};
        // A track colour too near the lane's to follow gives way to the usual line.
        const auto colour = t.trackColour (colourIndex (*row->track));
        const auto under = over (t.roles.trackLane, shownOver (panelMaterial (t), Backdrop::behind (*this, lanesArea().getCentre().toFloat(), t)));
        return contrastRatio (colour, under) >= 2.0 ? std::optional (colour) : std::nullopt;
    };
    curves.snap = [this] (double seconds, const juce::ModifierKeys&) { return snapped (te::TimePosition::fromSeconds (seconds)).inSeconds(); };
    curves.movePlayhead = [this] (double seconds, bool)   // snapped() sees Alt itself
    {
        if (! isAnythingRecording (edit))
            placePlayhead (seconds);
    };
    curves.toolOptions = &toolOptions;
    curves.gridStep = [this] { return gridStep(); };
    curves.toBeats = [this] (double seconds) { return edit.tempoSequence.toBeats (te::TimePosition::fromSeconds (seconds)).inBeats(); };
    curves.fromBeats = [this] (double beats) { return edit.tempoSequence.toTime (te::BeatPosition::fromBeats (beats)).inSeconds(); };
    curves.shared = &clipboard;
    curves.geometryOf = [this] (const CurveLane& lane)
    {
        const auto* row = rowFor (lane);
        return row != nullptr ? geometryOf (*row) : LaneGeometry();   // gone: the drag ends
    };
    curves.timeText = [this] (double seconds)
    {
        const auto bb = edit.tempoSequence.toBarsAndBeats (te::TimePosition::fromSeconds (seconds));
        return juce::String (bb.bars + 1) + "." + juce::String (bb.getWholeBeats() + 1);
    };
    curves.laneMenuItems = [this] (juce::PopupMenu& menu, std::shared_ptr<const CurveLane>)
    {
        menu.addSeparator();
        menu.addSubMenu ("Grid", gridMenu (edit));
    };

    addAndMakeVisible (timeline);
    addActions();
    makeProperties (*this, describe(), &storage, actions, *this, true);
    addAndMakeVisible (headerColumn);
    addAndMakeVisible (mainColumn);
    cutsItsContent (headerColumn);
    cutsItsContent (mainColumn);
    headerColumn.addAndMakeVisible (addTrack);
    addTrack.setWantsKeyboardFocus (false);
    addTrack.onClick = [this]
    {
        juce::PopupMenu menu;
        // Which instrument a MIDI track gets is a value, not an action (actions.md).
        const auto add = [this] (auto addFn)
        {
            edit.getUndoManager().beginNewTransaction();
            selection.selectTrack (addFn (edit));
        };
        actions.addTo (menu, "track.newAudio", this, "Audio track");
        juce::PopupMenu instruments;
        actions.addTo (instruments, "track.newMidi", this, "Empty");
        instruments.addSeparator();
        for (const auto& d : stockDevices())
            if (d.kind == DeviceKind::instrument)
                instruments.addItem (d.name, [add, type = juce::String (d.type)] { add ([type] (te::Edit& e) { return addMidiTrack (e, createStock (e, type)); }); });
        instruments.addSeparator();
        for (const auto& d : availableInstruments (edit.engine))
            instruments.addItem (d.name, [add, d] { add ([d] (te::Edit& e) { return addMidiTrack (e, createHosted (e, d)); }); });
        menu.addSubMenu ("MIDI track", instruments);
        actions.addTo (menu, "track.newBeat", this, "Beat track");
        actions.addTo (menu, "track.newBus", this, "Bus");
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (addTrack));
    };

    addAndMakeVisible (gridButton);
    gridButton.setWantsKeyboardFocus (false);
    gridButton.setTooltip ("Grid: what moves, trims, the loop and drops snap to. Hold Alt for free.");
    gridButton.onClick = [this] { showGridMenu(); };
    addAndMakeVisible (toolRow);
    tools.onChange = [this]
    {
        toolRow.refresh();
        refreshProperties();   // Tool shows this one's options
    };
    setWantsKeyboardFocus (true);   // a tool's key let go comes here

    watcher.add (*this);
    selection.addChangeListener (this);
    toolOptions.addChangeListener (this);
    songChanged();
}

void ArrangementView::showGridMenu()
{
    gridMenu (edit).showMenuAsync (juce::PopupMenu::Options().withTargetComponent (gridButton));
}

te::TimePosition ArrangementView::snapped (te::TimePosition time) const
{
    if (juce::ModifierKeys::getCurrentModifiersRealtime().isAltDown())
        return time;
    return snapToGrid (time, gridOf (edit), edit.tempoSequence, pixelsPerSecond, ThemeLookAndFeel::theme (*this).size.gridStep);
}

void ArrangementView::placePlayhead (double seconds)
{
    const auto time = te::TimePosition::fromSeconds (std::max (0.0, seconds));
    movePlayhead (edit, clicksSnap == nullptr || clicksSnap() ? snapped (time) : time);
}

ArrangementView::~ArrangementView()
{
    selection.removeChangeListener (this);
    toolOptions.removeChangeListener (this);
    watcher.remove (*this);
}

void ArrangementView::changeListenerCallback (juce::ChangeBroadcaster*)
{
    for (auto& header : headers)
        header->repaint();
    for (auto& header : takeHeaders)
        header->repaint();
    refreshProperties();
    repaint();
}

juce::Rectangle<int> ArrangementView::rulerArea() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    return getLocalBounds().withTrimmedLeft (t.size.trackHeader).withTrimmedTop (timeline.getHeight()).withHeight (t.size.ruler);
}

int ArrangementView::wholeTracksShown() const
{
    auto count = 0;
    for (size_t i = 0; i < trackTops.size(); ++i)
        if (trackHeights[i] > 0 && trackTops[i] + trackHeights[i] <= std::min (tracksArea().getHeight(), pinnedTop))
            ++count;
    return count;
}

juce::Rectangle<int> ArrangementView::lanesArea() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    return getLocalBounds().withTrimmedLeft (t.size.trackHeader).withTrimmedTop (timeline.getHeight() + t.size.ruler);
}

float ArrangementView::timeToX (double seconds) const
{
    return (float) lanesArea().getX() + (float) ((seconds - viewStart) * pixelsPerSecond);
}

double ArrangementView::xToTime (float x) const
{
    return viewStart + (x - (float) lanesArea().getX()) / pixelsPerSecond;
}

int ArrangementView::trackTop (int index) const
{
    const auto y = index >= 0 && index < (int) trackTops.size() ? trackTops[(size_t) index] : tracksBottom;
    return lanesArea().getY() - scrollY + y;
}

te::AudioTrack* ArrangementView::trackAt (int y) const
{
    for (const auto& r : rows)
        if (r.isTrack() && isInRow (r, y))
            return dynamic_cast<te::AudioTrack*> (r.track.get());   // Main's row: none
    return nullptr;
}

void ArrangementView::layoutRows()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    rows.clear();
    trackTops.clear();
    trackHeights.clear();
    int y = 0;
    const auto addRows = [&] (te::Track& track, int height)
    {
        rows.push_back ({ &track, {}, y, height });
        y += height;
        if (takes::isShown (track))
            for (const auto& take : takes::lanesOf (track))
            {
                rows.push_back ({ &track, {}, y, laneHeightOf (track), take });
                y += laneHeightOf (track);
            }
        if (lanesOpen (track))
            for (auto* lane : shownLanes (track))
            {
                rows.push_back ({ &track, lane, y, laneHeightOf (track) });
                y += laneHeightOf (track);
            }
    };
    for (auto* track : te::getAudioTracks (edit))
    {
        trackTops.push_back (y);
        trackHeights.push_back (isHiddenByFold (*track) ? 0 : heightOf (*track));
        if (trackHeights.back() > 0)
            addRows (*track, trackHeights.back());
    }
    tracksBottom = pinnedTop = y;
    if (auto* main = edit.getMasterTrack())
    {
        const auto first = rows.size();
        const auto own = t.size.row + 2 * t.space.s, room = lanesArea().getHeight();
        addRows (*main, own);
        const auto lanes = y - tracksBottom - own;
        if (! pinsMain (edit) || 2 * own > room)
            pinnedTop = y;
        else if (own + lanes > (1.0 - NotesLayout::mainShare) * room)   // the room rule: its row stays, its lanes scroll just over it
        {
            std::rotate (rows.begin() + (std::ptrdiff_t) first, rows.begin() + (std::ptrdiff_t) first + 1, rows.end());
            for (auto i = first; i + 1 < rows.size(); ++i)
                rows[i].y -= own;
            pinnedTop = rows.back().y = tracksBottom + lanes;
        }
    }
    rowsBottom = y;
}

const ArrangementView::Row* ArrangementView::laneAt (int y) const
{
    for (const auto& r : rows)
        if (r.lane != nullptr && isInRow (r, y))
            return &r;
    return nullptr;
}

const ArrangementView::Row* ArrangementView::takeAt (int y) const
{
    for (const auto& r : rows)
        if (r.take.isValid() && isInRow (r, y))
            return &r;
    return nullptr;
}

juce::Rectangle<int> ArrangementView::laneArea (const Row& r) const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    return juce::Rectangle<int> (lanesArea().getX(), rowTop (r), lanesArea().getWidth(), r.height).reduced (0, t.space.s);
}

LaneGeometry ArrangementView::geometryOf (const Row& r) const
{
    return { laneArea (r).toFloat(), (float) lanesArea().getX(), (float) getWidth(),
             [this] (double seconds) { return timeToX (seconds); }, [this] (float x) { return xToTime (x); } };
}

const ArrangementView::Row* ArrangementView::rowFor (const CurveLane& lane) const
{
    for (const auto& r : rows)
        if (r.lane != nullptr && laneIdOf (*r.lane) == lane.id())
            return &r;
    return nullptr;
}

std::unique_ptr<ParameterLane> ArrangementView::selectedLane() const
{
    return selection.getLane() != nullptr ? std::make_unique<ParameterLane> (*selection.getLane()) : nullptr;
}

juce::Rectangle<int> ArrangementView::clipBounds (te::Clip& clip, int trackIndex) const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto pos = clip.getPosition();
    const auto x1 = juce::roundToInt (timeToX (pos.getStart().inSeconds()));
    const auto x2 = juce::roundToInt (timeToX (pos.getEnd().inSeconds()));
    if (trackPixels (trackIndex) == 0)
        return {};   // in a folded group
    return { x1, trackTop (trackIndex) + t.space.xxs, std::max (1, x2 - x1), trackPixels (trackIndex) - 2 * t.space.xxs };   // the track's own row
}

te::Clip* ArrangementView::clipAt (juce::Point<int> p, Drag& mode) const
{
    if (! tracksArea().contains (p))
        return nullptr;
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto tracks = te::getAudioTracks (edit);

    const auto near = [&] (float x) { return std::abs ((float) p.x - x) <= (float) t.size.fadeHandle; };
    const auto onTop = [&] (juce::Rectangle<int> r) { return r.contains (p) && p.y < r.getY() + t.size.fadeHandle * 2; };

    // Join handles first: a crossfade's join sits over both clips' fade handles, and it should win.
    for (int i = 0; i < tracks.size(); ++i)
        for (auto* clip : tracks[i]->getClips())
            if (auto* audio = dynamic_cast<te::AudioClipBase*> (clip))
                if (const auto h = handlesOf (*audio); h.left != nullptr && near (h.join)
                    && (onTop (clipBounds (*clip, i)) || onTop (clipBounds (*h.left, i))))
                {
                    mode = Drag::crossfade;
                    return clip;
                }

    for (int i = 0; i < tracks.size(); ++i)
    {
        for (auto* clip : tracks[i]->getClips())
        {
            const auto r = clipBounds (*clip, i);
            if (! r.contains (p))
                continue;

            if (auto* audio = dynamic_cast<te::AudioClipBase*> (clip); audio != nullptr && onTop (r))
            {
                const auto h = handlesOf (*audio);
                if (near (h.fadeIn))
                {
                    mode = Drag::fadeIn;
                    return clip;
                }
                if (near (h.fadeOut))
                {
                    mode = Drag::fadeOut;
                    return clip;
                }
            }

            const auto grab = std::min (t.size.edgeGrab, r.getWidth() / 3);
            mode = p.x < r.getX() + grab ? Drag::trimStart : p.x >= r.getRight() - grab ? Drag::trimEnd : Drag::move;
            if (auto* audio = dynamic_cast<te::AudioClipBase*> (clip); audio != nullptr && mode == Drag::move
                && std::abs ((float) p.y - gainY (r, audio->getGainDB())) <= (float) t.size.edgeGrab / 2)
                mode = Drag::gain;
            if (const juce::Range<int> upper (r.getY() + t.space.xxs + t.size.row - t.space.s, r.getCentreY());   // under its name
                mode == Drag::move && upper.contains (p.y) && upper.getLength() >= t.size.row / 2 && storage.get (settings::upperHalfSelects))
                mode = Drag::range;
            return clip;
        }
    }
    return nullptr;
}

juce::Rectangle<int> ArrangementView::backArea (int trackIndex) const
{
    auto* track = te::getAudioTracks (edit)[trackIndex];
    if (track == nullptr || trackPixels (trackIndex) == 0 || ! playsCells (*track))
        return {};
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto height = std::min (t.size.row, trackPixels (trackIndex) - 2 * t.space.xxs);
    return { lanesArea().getX() + t.space.m, trackTop (trackIndex) + (trackPixels (trackIndex) - height) / 2, ThemeText::fitWidth (t, TextStyle::button, backText), height };
}

te::AudioTrack* ArrangementView::backAt (juce::Point<int> p) const
{
    if (! tracksArea().contains (p))
        return nullptr;
    const auto tracks = te::getAudioTracks (edit);
    for (int i = 0; i < tracks.size(); ++i)
        if (backArea (i).contains (p))
            return tracks[i];
    return nullptr;
}

te::SmartThumbnail* ArrangementView::thumbnailFor (te::WaveAudioClip& clip)
{
    return &thumbnailOf (thumbnails[clip.itemID], clip, *this);
}

void ArrangementView::clampScroll()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto content = underTracks() + t.size.row + 2 * t.space.m;
    scrollY = juce::jlimit (0, std::max (0, content - tracksArea().getHeight()), scrollY);
    viewStart = std::max (0.0, viewStart);
}

void ArrangementView::resized()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    if (pixelsPerSecond <= 0.0)
        pixelsPerSecond = t.size.pixelsPerSecond;

    timeline.setBounds (0, 0, getWidth(), timeline.preferredHeight());
    layoutRows();
    clampScroll();
    const auto top = timeline.getHeight() + t.size.ruler;   // the rows, then the bar numbers
    // The corner: the tools, then the grid, as wide as its name needs.
    auto corner = juce::Rectangle<int> (0, timeline.getHeight(), t.size.trackHeader, t.size.ruler).reduced (t.space.xs, t.space.xxs);
    gridButton.setBounds (corner.removeFromRight (std::min (ThemeText::fitWidth (t, TextStyle::button, gridButton.getButtonText()), corner.getWidth() / 2)));
    toolRow.setBounds (corner.withTrimmedRight (t.space.xs));
    headerColumn.setBounds (0, top, t.size.trackHeader, tracksArea().getHeight());
    mainColumn.setBounds (0, tracksArea().getBottom(), t.size.trackHeader, lanesArea().getBottom() - tracksArea().getBottom());

    // Headers follow their rows: a track's, a lane's, Main's.
    size_t track = 0, lane = 0, take = 0;
    for (const auto& r : rows)
    {
        auto& column = isPinned (r) ? mainColumn : headerColumn;
        const juce::Rectangle<int> bounds (0, rowTop (r) - column.getY(), t.size.trackHeader, r.height);
        if (r.lane != nullptr && lane < laneHeaders.size())
        {
            column.addAndMakeVisible (*laneHeaders[lane]);
            laneHeaders[lane]->showName();
            laneHeaders[lane++]->setBounds (bounds);
        }
        else if (r.take.isValid() && take < takeHeaders.size())
            takeHeaders[take++]->setBounds (bounds);
        else if (r.isTrack() && r.track->isMasterTrack() && mainHeader != nullptr)
        {
            column.addAndMakeVisible (*mainHeader);
            mainHeader->setBounds (bounds);
        }
        else if (r.isTrack() && track < headers.size())
            headers[track++]->setBounds (bounds);
    }

    addTrack.setBounds (t.space.m, underTracks() - scrollY + t.space.m, t.size.trackHeader - 2 * t.space.m, t.size.row);
    repaint();
}

void ArrangementView::lookAndFeelChanged()
{
    resized();
}

void ArrangementView::songChanged()
{
    gridButton.setButtonText (gridName (gridOf (edit)));
    rebuildHeaders();
    refreshProperties();

    // A lane that has just appeared (lanes opened, Show automation, Automate a control, +) on a track that was already
    // here scrolls into view; a song or track arriving doesn't.
    juce::Array<te::EditItemID> known;
    juce::StringArray lanes;
    te::Track* opened = nullptr;
    for (const auto& r : rows)
    {
        if (r.isTrack())
        {
            known.add (r.track->itemID);
            continue;
        }
        lanes.add (r.take.isValid() ? takes::idOf (r.take) : laneIdOf (*r.lane));
        if (knownTracks.contains (r.track->itemID) && ! laneRows.contains (lanes[lanes.size() - 1]))
            opened = r.track.get();
    }
    laneRows = lanes;
    knownTracks = known;
    if (opened != nullptr)
        scrollToShow (*opened);
    repaint();
}

te::Clip* ArrangementView::chosenClip() const
{
    auto* pressed = te::findClipForID (edit, dragClip);
    return pressed != nullptr && selection.isSelected (*pressed) ? pressed : timelineClips().getFirst();
}

void ArrangementView::scrollToShow (te::Track& track)
{
    int top = -1, bottom = 0;
    for (const auto& r : rows)
        if (r.track.get() == &track)
        {
            top = top < 0 ? r.y : top;
            bottom = r.y + r.height;
        }
    if (top < 0 || (track.isMasterTrack() && pinnedTop == tracksBottom && isMainPinned()))   // Main's in sight already
        return;
    if (track.isMasterTrack() && isMainPinned())   // its lanes, over it
        bottom = pinnedTop;
    const auto height = tracksArea().getHeight();
    if (bottom - scrollY > height)
        scrollY = bottom - height;   // its last row at the bottom...
    if (top < scrollY)
        scrollY = top;               // ...but never past its own top
    resized();
}

//==============================================================================
void ArrangementView::updatePlayhead()
{
    for (auto& header : headers)
        header->refreshMeter();
    if (mainHeader != nullptr)
        mainHeader->refreshMeter();

    auto& transport = edit.getTransport();
    const auto now = transport.getPosition().inSeconds();
    const auto lanes = lanesArea();

    // Properties' tempo and metre are the playhead's: it's come to another mark.
    const auto time = transport.getPosition();
    const void* tempo = &tempoChangeAt (edit, time);
    const void* metre = &signatureChangeAt (edit, time);
    if (tempo != tempoShown || metre != metreShown || isAnythingRecording (edit) != recordingShown)   // some can't change in a take
    {
        recordingShown = isAnythingRecording (edit);
        tempoShown = tempo;
        metreShown = metre;
        refreshProperties();
    }

    // While playing, page the view along when the playhead runs off the right edge.
    if (transport.isPlaying() && timeToX (now) > (float) lanes.getRight() && storage.get (settings::arrangementFollow))
    {
        viewStart = now;
        playheadX = timeToX (now);
        repaint();
        return;
    }

    const auto x = timeToX (now);
    if (x != playheadX)
    {
        // The playhead, a line either side, and its bloom if lit things glow.
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto reach = t.line * (1 + juce::roundToInt (t.partsOf ("arrangement/playhead").playhead.width))
                         + (int) std::ceil (Post::bloomReach (t.post, Post::Kind::lit));
        repaint (juce::roundToInt (playheadX) - reach, 0, 2 * reach, getHeight());
        repaint (juce::roundToInt (x) - reach, 0, 2 * reach, getHeight());
        playheadX = x;
    }
}

ArrangementView::Handles ArrangementView::handlesOf (te::AudioClipBase& clip) const
{
    const auto half = (float) ThemeLookAndFeel::theme (*this).size.fadeHandle / 2;
    Handles h;
    h.fadeIn = timeToX ((clip.getPosition().getStart() + clip.getFadeIn()).inSeconds()) + half;
    h.fadeOut = timeToX ((clip.getPosition().getEnd() - clip.getFadeOut()).inSeconds()) - half;
    h.left = clipBefore (clip);
    if (h.left != nullptr)
        h.join = timeToX (joinOf (*h.left, clip).inSeconds());
    return h;
}

float ArrangementView::gainY (juce::Rectangle<int> r, float db)
{
    const auto norm = juce::jlimit (0.0f, 1.0f, (db + 48.0f) / 60.0f);
    return (float) r.getBottom() - 1.0f - norm * (float) (r.getHeight() - 2);
}

float ArrangementView::gainAt (juce::Rectangle<int> r, float y)
{
    const auto norm = ((float) r.getBottom() - 1.0f - y) / (float) (r.getHeight() - 2);
    return norm <= 0.0f ? silenceDb : std::min (12.0f, norm * 60.0f - 48.0f);
}
} // namespace wwd
