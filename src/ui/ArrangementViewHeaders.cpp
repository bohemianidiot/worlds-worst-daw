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
int ArrangementView::heightOf (te::Track& track) const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto own = trackHeight (track);
    return own > 0 ? juce::jlimit (t.size.row + 2 * t.space.xs, 5 * t.size.track, own) : t.size.track;
}

int ArrangementView::laneHeightOf (te::Track& track) const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto own = laneHeight (track);
    return own > 0 ? juce::jlimit (t.size.row + 2 * t.space.xs, 5 * t.size.track, own) : t.size.automationLane;
}

bool ArrangementView::onRowEdge (te::Track& track, te::AutomatableParameter* lane, juce::Point<int> p) const
{
    for (const auto& r : rows)
        if (r.track.get() == &track && r.lane.get() == lane && ! r.take.isValid())
            return std::abs (p.y - (isPinned (r) ? rowTop (r) : rowTop (r) + r.height)) <= ThemeLookAndFeel::theme (*this).size.edgeGrab;
    return false;
}

void ArrangementView::headerDown (te::Track& track, te::AutomatableParameter* lane, const juce::MouseEvent& e)
{
    headerDrag = {};
    headerDrag.kind = onRowEdge (track, lane, e.getPosition()) ? HeaderDrag::Kind::height : HeaderDrag::Kind::pressed;
    headerDrag.track = &track;
    headerDrag.upward = track.isMasterTrack() && pinnedTop == tracksBottom && isMainPinned();
    headerDrag.lane = lane;
    headerDrag.fromY = e.y;
    headerDrag.heightFrom = lane != nullptr ? laneHeightOf (track) : heightOf (track);
}

void ArrangementView::headerDragged (const juce::MouseEvent& e)
{
    auto& d = headerDrag;
    if (d.kind == HeaderDrag::Kind::height)
    {
        const auto height = std::max (1, d.heightFrom + (d.upward ? d.fromY - e.y : e.y - d.fromY));
        if (d.upward)   // Main's, held at the bottom: only as far as keeps it there
        {
            const auto lanes = (int) std::count_if (rows.begin(), rows.end(), [&] (const Row& r) { return r.track == d.track && r.lane != nullptr; });
            const auto room = (int) ((1.0 - NotesLayout::mainShare) * lanesArea().getHeight()) - (rowsBottom - tracksBottom);
            return setLaneHeight (*d.track, std::min (height, laneHeightOf (*d.track) + room / std::max (1, lanes)));
        }
        if (d.lane != nullptr)
            return setLaneHeight (*d.track, height);
        for (auto* track : selection.tracksFor (*d.track))
            setTrackHeight (*track, height);
        return;
    }
    if (d.kind == HeaderDrag::Kind::pressed && std::abs (e.y - d.fromY) > ThemeLookAndFeel::theme (*this).size.edgeGrab)
        d.kind = HeaderDrag::Kind::move;
    if (d.kind != HeaderDrag::Kind::move)
        return;
    d.lane != nullptr ? findLaneDrop (e.y) : findTrackDrop (e.y);
    repaint();
}

void ArrangementView::findTrackDrop (int y)
{
    auto& d = headerDrag;
    d.before = d.group = nullptr;
    y = std::min (y, tracksArea().getBottom() - 1);   // Main's strip hides what's under it
    d.lineY = trackTop ((int) trackTops.size());   // under every track, in no group
    d.indent = 0;
    const auto all = te::getAudioTracks (edit);
    for (int i = 0; i < all.size(); ++i)
    {
        const auto top = trackTop (i), height = trackPixels (i);
        if (height == 0)
            continue;
        int bottom = top;   // with its lanes
        for (const auto& r : rows)
            if (r.track.get() == all[i])
                bottom = rowTop (r) + r.height;
        if (y >= bottom)
            continue;
        auto* track = all[i];
        if (y < top + height / 3 || (! isGroup (*track) && y < (top + bottom) / 2))   // before it
        {
            d.before = track;
            d.group = groupOf (*track);
            d.lineY = top;
        }
        else
        {
            // After it: on a group, that's into it.
            d.group = isGroup (*track) ? track : groupOf (*track);
            d.lineY = bottom;
            auto next = i + 1;
            if (isGroup (*track) && isFolded (*track))
                next += everythingIn (*track).size();
            d.before = next < all.size() ? all[next] : nullptr;
        }
        d.indent = groupDepth (*track) + (d.group.get() == track ? 1 : 0);
        return;
    }
}

void ArrangementView::findLaneDrop (int y)
{
    auto& d = headerDrag;
    int index = 0;
    for (const auto& r : rows)
        if (r.track == d.track && r.lane != nullptr)
        {
            d.laneIndex = index;
            d.lineY = rowTop (r);
            if (y < rowTop (r) + r.height / 2)
                return;
            d.laneIndex = ++index;
            d.lineY = rowTop (r) + r.height;
        }
}

void ArrangementView::headerUp()
{
    const auto d = std::exchange (headerDrag, {});
    repaint();
    if (d.kind != HeaderDrag::Kind::move || d.track == nullptr)
        return;
    // Later: moving rebuilds the header this came from.
    juce::MessageManager::callAsync ([view = juce::Component::SafePointer<ArrangementView> (this), d]
    {
        if (view == nullptr)
            return;
        if (d.lane != nullptr)
        {
            auto lanes = shownLanes (*d.track);
            const auto from = lanes.indexOf (d.lane.get());
            if (from >= 0 && d.laneIndex >= 0)
            {
                lanes.move (from, juce::jlimit (0, lanes.size() - 1, d.laneIndex > from ? d.laneIndex - 1 : d.laneIndex));
                setShownLanes (*d.track, lanes);
            }
            return;
        }
        view->edit.getUndoManager().beginNewTransaction();
        moveTracks (view->edit, view->selection.tracksFor (*d.track), d.before.get(), d.group.get());
    });
}

void ArrangementView::paintOverChildren (juce::Graphics& g)
{
    // The playhead carries on up through the ruler's rows, which are a child over this view.
    if (const auto& t = ThemeLookAndFeel::theme (*this); playheadX >= (float) lanesArea().getX() && timeline.getHeight() > 0)
    {
        const auto line = juce::Rectangle<float> (playheadX, 0.0f, (float) t.line * t.partsOf ("arrangement/playhead").playhead.width, (float) timeline.getHeight());
        paintArt (g, *this, Post::Kind::lit, line.expanded (Post::bloomReach (t.post, Post::Kind::lit), 0), [&] (juce::Graphics& art)
        {
            art.setColour (t.roles.playhead);
            art.fillRect (line);
        });
    }
    if (headerDrag.kind != HeaderDrag::Kind::move || headerDrag.lineY < 0)
        return;
    const auto& t = ThemeLookAndFeel::theme (*this);
    g.setColour (t.roles.accent);
    g.fillRect (getLocalBounds().withTrimmedLeft (headerDrag.indent * t.space.m).withY (std::min (headerDrag.lineY, headerDrag.lane != nullptr ? getHeight() : tracksArea().getBottom()) - t.line).withHeight (2 * t.line));
}

void ArrangementView::rebuildHeaders()
{
    auto tracks = te::getAudioTracks (edit);
    tracks.removeIf ([] (te::AudioTrack* track) { return isHiddenByFold (*track); });
    const bool same = (int) headers.size() == tracks.size()
                      && std::equal (headers.begin(), headers.end(), tracks.begin(),
                                     [] (auto& h, auto* track) { return &h->getTrack() == track; });

    if (same)
    {
        for (auto& header : headers)
            header->refresh();
    }
    else
    {
        headers.clear();
        for (auto* track : tracks)
            headerColumn.addAndMakeVisible (*headers.emplace_back (std::make_unique<TrackHeader> (*this, *track)));
    }

    // Main's header, and a header per open lane (rebuilt only when the lanes change, so an open menu survives).
    if (auto* main = edit.getMasterTrack(); main != nullptr && (mainHeader == nullptr || &mainHeader->getTrack() != main))
        headerColumn.addAndMakeVisible (*(mainHeader = std::make_unique<MainHeader> (*main, selection)));
    if (mainHeader != nullptr)
        mainHeader->refresh();

    layoutRows();
    std::vector<std::pair<te::Track*, te::AutomatableParameter*>> lanes;
    for (const auto& r : rows)
        if (r.lane != nullptr)
            lanes.emplace_back (r.track, r.lane);
    const bool sameLanes = lanes.size() == laneHeaders.size()
                           && std::equal (lanes.begin(), lanes.end(), laneHeaders.begin(),
                                          [] (auto& l, auto& h) { return l.first == &h->getTrack() && l.second == &h->getParameter(); });
    if (! sameLanes)
    {
        laneHeaders.clear();
        for (auto& [track, lane] : lanes)
            headerColumn.addAndMakeVisible (*laneHeaders.emplace_back (std::make_unique<LaneHeader> (*this, *track, *lane)));
    }
    for (auto& header : laneHeaders)
        header->refresh();

    std::vector<std::pair<te::Track*, takes::Lane>> takeRows;
    for (const auto& r : rows)
        if (r.take.isValid())
            takeRows.emplace_back (r.track.get(), r.take);
    if (takeRows.size() != takeHeaders.size()
        || ! std::equal (takeRows.begin(), takeRows.end(), takeHeaders.begin(), [] (auto& a, auto& h) { return a.first == &h->getTrack() && a.second == h->getTake(); }))
    {
        takeHeaders.clear();
        for (auto& [track, take] : takeRows)
            headerColumn.addAndMakeVisible (*takeHeaders.emplace_back (std::make_unique<TakeHeader> (*this, *track, take)));
    }
    for (auto& header : takeHeaders)
        header->refresh();
    if (takeRows.empty())
        takeThumbnails.clear();

    // Drop thumbnails of clips that are gone.
    std::erase_if (thumbnails, [this] (auto& entry) { return te::findClipForID (edit, entry.first) == nullptr; });
    resized();
}

void ArrangementView::refreshHeaders()
{
    for (auto& header : headers)
        header->refresh();
}
} // namespace wwd
