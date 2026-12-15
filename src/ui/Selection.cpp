#include "Selection.h"
#include "engine/Automation.h"

namespace wwd
{
Selection::Selection (te::Edit& e, SongWatcher& w) : edit (e), watcher (w)
{
    watcher.add (*this);
}

Selection::~Selection()
{
    watcher.remove (*this);
}

te::Track* Selection::getTrack() const
{
    return te::findTrackForID (edit, track);
}

void Selection::selectTrack (te::Track* newTrack)
{
    const auto id = newTrack != nullptr ? newTrack->itemID : te::EditItemID();
    if (id == track)
        return;
    track = id;
    if (auto* parameter = getLane(); parameter != nullptr && parameter->getTrack() != newTrack)   // the points go with their track
    {
        lane = {};
        points.clear();
    }
    changed();
}

juce::Array<te::Clip*> Selection::getClips() const
{
    juce::Array<te::Clip*> found;
    for (const auto& id : clips)
        if (auto* clip = te::findClipForID (edit, id))
            found.add (clip);
    return found;
}

bool Selection::isSelected (const te::Clip& clip) const
{
    return clips.contains (clip.itemID);
}

void Selection::selectClips (const juce::Array<te::Clip*>& newClips)
{
    juce::Array<te::EditItemID> ids;
    for (auto* clip : newClips)
        ids.addIfNotAlreadyThere (clip->itemID);
    if (ids == clips && lane.isEmpty() && ! timelineItem.isValid())
        return;
    clips = ids;
    timelineItem = {};
    lane = {};   // clips are what Delete, Copy and Paste reach now
    points.clear();
    changed();
}

void Selection::toggleClip (te::Clip& clip)
{
    if (clips.contains (clip.itemID))
        clips.removeFirstMatchingValue (clip.itemID);
    else
        clips.add (clip.itemID);
    timelineItem = {};
    lane = {};
    points.clear();
    changed();
}

te::AutomatableParameter* Selection::getLane() const
{
    return lane.isEmpty() ? nullptr : findLane (edit, lane);
}

void Selection::selectPoints (te::AutomatableParameter* newLane, const juce::Array<int>& indices)
{
    auto sorted = indices;
    sorted.sort();
    const auto id = newLane != nullptr ? laneIdOf (*newLane) : juce::String();
    if (id == lane && sorted == points && (newLane == nullptr || clips.isEmpty()))
        return;
    lane = id;
    points = sorted;
    pointCount = newLane != nullptr ? newLane->getCurve().getNumPoints() : 0;
    if (newLane != nullptr)
    {
        clips.clear();
        timelineItem = {};
    }
    changed();
}

te::Clip* Selection::getTimelineItem() const
{
    return te::findClipForID (edit, timelineItem);
}

void Selection::selectTimelineItem (te::Clip* item)
{
    const auto id = item != nullptr ? item->itemID : te::EditItemID();
    if (id == timelineItem && (item == nullptr || (clips.isEmpty() && lane.isEmpty())))
        return;
    timelineItem = id;
    if (item != nullptr)
    {
        clips.clear();
        lane = {};
        points.clear();
    }
    changed();
}

te::Clip* Selection::getEditedClip() const
{
    return te::findClipForID (edit, edited);
}

void Selection::editClip (te::Clip* clip)
{
    const auto id = clip != nullptr ? clip->itemID : te::EditItemID();
    if (id == edited)
        return;
    edited = id;
    changed();
}

void Selection::songChanged()
{
    const auto before = clips.size();
    clips.removeIf ([this] (const auto& id) { return te::findClipForID (edit, id) == nullptr; });
    const auto trackGone = track.isValid() && getTrack() == nullptr;
    if (trackGone)
        track = {};
    const auto editedGone = edited.isValid() && getEditedClip() == nullptr;
    if (editedGone)
        edited = {};
    const auto itemGone = timelineItem.isValid() && getTimelineItem() == nullptr;
    if (itemGone)
        timelineItem = {};
    // Points are kept by index, so a change in the lane's point count from outside (an undo, a redo, a recording)
    // drops them rather than leave other points selected; a lane that's gone drops too.
    const auto pointsBefore = points.size();
    auto* parameter = getLane();
    const auto laneGone = lane.isNotEmpty() && parameter == nullptr;
    if (laneGone)
        lane = {};
    const auto count = parameter != nullptr ? parameter->getCurve().getNumPoints() : 0;
    if (count != pointCount)
        points.clear();
    pointCount = count;
    if (trackGone || editedGone || itemGone || laneGone || clips.size() != before || points.size() != pointsBefore)
        changed();
}
} // namespace wwd
