#include "Selection.h"
#include "engine/Automation.h"
#include "engine/Timeline.h"
#include "engine/Tracks.h"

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

void Selection::dropTimelinePicks()
{
    timelineItem = {};
    moreSections.clear();
    mark.reset();
}

void Selection::selectTrack (te::Track* newTrack)
{
    const auto id = newTrack != nullptr ? newTrack->itemID : te::EditItemID();
    if (id == track && others.isEmpty() && ! range.has_value() && take.isEmpty() && ! timelineItem.isValid() && ! mark)
        return;
    track = id;
    take = {};
    dropTimelinePicks();
    others.clear();
    range.reset();
    if (auto* parameter = getLane(); parameter != nullptr && parameter->getTrack() != newTrack)   // the points go with their track
    {
        lane = {};
        points.clear();
    }
    changed();
}

juce::Array<te::Track*> Selection::getTracks() const
{
    juce::Array<te::Track*> found;
    for (auto* t : te::getAudioTracks (edit))
        if (isSelected (*t))
            found.add (t);
    if (auto* one = getTrack(); one != nullptr && ! found.contains (one))   // Main
        found.add (one);
    return found;
}

void Selection::setHoldingClip (bool holding)
{
    if (std::exchange (holdingClip, holding) && ! holding)
        sendSynchronousChangeMessage();
}

void Selection::pickTracks()
{
    const auto drops = ! clips.isEmpty() || ! points.isEmpty() || range.has_value() || take.isNotEmpty() || timelineItem.isValid() || mark.has_value();
    clips.clear();
    points.clear();
    range.reset();
    take = {};
    dropTimelinePicks();
    if (drops)
        changed();
    tracksPicked = getTrack() != nullptr;
}

bool Selection::isSelected (const te::Track& t) const { return t.itemID == track || others.contains (t.itemID); }

void Selection::toggleTrack (te::Track& t)
{
    dropTimelinePicks();
    range.reset();
    take = {};
    if (t.itemID == track)
    {
        if (others.isEmpty())
            return;
        track = others.getLast();
        others.removeLast();
    }
    else if (others.contains (t.itemID))
    {
        others.removeFirstMatchingValue (t.itemID);
    }
    else
    {
        others.add (track);
        track = t.itemID;
    }
    changed();
}

void Selection::extendTracksTo (te::Track& t)
{
    dropTimelinePicks();
    range.reset();
    take = {};
    const auto all = te::getAudioTracks (edit);
    const auto from = all.indexOf (dynamic_cast<te::AudioTrack*> (getTrack())), to = all.indexOf (dynamic_cast<te::AudioTrack*> (&t));
    if (from < 0 || to < 0)
        return selectTrack (&t);
    others.clear();
    for (int i = std::min (from, to); i <= std::max (from, to); ++i)
        if (all[i]->itemID != track)
            others.add (all[i]->itemID);
    changed();
}

juce::Array<te::Track*> Selection::tracksFor (te::Track& t) const
{
    return isSelected (t) ? getTracks() : juce::Array<te::Track*> { &t };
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
    tracksPicked = false;
    if (ids == clips && lane.isEmpty() && take.isEmpty() && ! timelineItem.isValid() && ! mark && ! range.has_value())
        return;
    range.reset();
    take = {};
    clips = ids;
    dropTimelinePicks();
    lane = {};   // clips are what Delete, Copy and Paste reach now
    points.clear();
    changed();
}

std::optional<Selection::Range> Selection::getRange() const
{
    if (! range.has_value())
        return {};
    Range found { *range, {} };
    for (const auto& id : rangeTracks)
        if (auto* t = te::findTrackForID (edit, id); t != nullptr && ! isHiddenByFold (*t))   // never act on what can't be seen
            found.tracks.add (t);
    return found.tracks.isEmpty() ? std::nullopt : std::make_optional (found);
}

void Selection::selectRange (te::TimeRange time, const juce::Array<te::Track*>& tracks, const juce::Array<te::Clip*>& touched)
{
    clips.clear();
    for (auto* clip : touched)
        clips.addIfNotAlreadyThere (clip->itemID);
    rangeTracks.clear();
    for (auto* t : tracks)
        rangeTracks.add (t->itemID);
    range = time;
    take = {};
    dropTimelinePicks();
    lane = {};
    points.clear();
    changed();
}

void Selection::toggleClip (te::Clip& clip)
{
    range.reset();
    if (clips.contains (clip.itemID))
        clips.removeFirstMatchingValue (clip.itemID);
    else
        clips.add (clip.itemID);
    take = {};
    dropTimelinePicks();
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
    tracksPicked = false;
    if (id == lane && sorted == points && (newLane == nullptr || clips.isEmpty()))
        return;
    lane = id;
    points = sorted;
    pointCount = newLane != nullptr ? newLane->getCurve().getNumPoints() : 0;
    if (newLane != nullptr)
    {
        range.reset();
        clips.clear();
        take = {};
        dropTimelinePicks();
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
    tracksPicked = false;
    if (id == timelineItem && moreSections.isEmpty() && ! mark && (item == nullptr || (clips.isEmpty() && lane.isEmpty())))
        return;
    timelineItem = id;
    moreSections.clear();
    mark.reset();
    if (item != nullptr)
    {
        range.reset();
        clips.clear();
        take = {};
        lane = {};
        points.clear();
    }
    changed();
}

std::vector<te::ArrangerClip*> Selection::getSections() const
{
    std::vector<te::ArrangerClip*> found;
    for (auto* section : sections (edit))
        if (section->itemID == timelineItem || moreSections.contains (section->itemID))
            found.push_back (section);
    return found;
}

bool Selection::isSelected (const te::ArrangerClip& section) const
{
    return section.itemID == timelineItem || moreSections.contains (section.itemID);
}

void Selection::selectSections (const std::vector<te::ArrangerClip*>& wanted)
{
    selectTimelineItem (wanted.empty() ? nullptr : wanted.back());
    for (size_t i = 0; i + 1 < wanted.size(); ++i)
        moreSections.addIfNotAlreadyThere (wanted[i]->itemID);
    if (wanted.size() > 1)
        changed();
}

void Selection::toggleSection (te::ArrangerClip& section)
{
    auto now = getSections();
    if (const auto at = std::find (now.begin(), now.end(), &section); at != now.end())
        now.erase (at);
    else
        now.push_back (&section);
    selectSections (now);
}

void Selection::selectTempoMark (const TempoMark& wanted)
{
    range.reset();
    clips.clear();
    timelineItem = {};
    moreSections.clear();
    take = {};
    lane = {};
    points.clear();
    mark = wanted;
    changed();
}

std::optional<Selection::Take> Selection::getTake() const
{
    auto* owner = getTrack();
    if (take.isEmpty() || owner == nullptr || ! takes::isShown (*owner) || isHiddenByFold (*owner))   // never act on what can't be seen
        return {};
    const auto found = takes::laneWithID (*owner, take);
    return found.isValid() ? std::make_optional (Take { owner, found }) : std::nullopt;
}

bool Selection::isSelected (const takes::Lane& l) const
{
    const auto one = getTake();
    return one.has_value() && one->lane == l;
}

void Selection::selectTake (te::Track& owner, const juce::String& laneID)
{
    if (take == laneID && getTrack() == &owner)
        return;
    track = owner.itemID;
    take = laneID;
    others.clear();
    range.reset();
    clips.clear();
    dropTimelinePicks();
    lane = {};
    points.clear();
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
    const auto othersBefore = others.size();
    others.removeIf ([this] (const auto& id) { return te::findTrackForID (edit, id) == nullptr; });
    if (trackGone)
    {
        track = others.isEmpty() ? te::EditItemID() : others.getLast();
        others.removeAllInstancesOf (track);
    }
    const auto editedGone = edited.isValid() && getEditedClip() == nullptr;
    if (editedGone)
        edited = {};
    const auto takeGone = take.isNotEmpty() && (trackGone || ! takes::laneWithID (*getTrack(), take).isValid());
    if (takeGone)
        take = {};
    const auto sectionsBefore = moreSections.size();
    moreSections.removeIf ([this] (const auto& id) { return te::findClipForID (edit, id) == nullptr; });
    const auto itemGone = timelineItem.isValid() && getTimelineItem() == nullptr;
    if (itemGone)
        timelineItem = moreSections.isEmpty() ? te::EditItemID() : moreSections.removeAndReturn (moreSections.size() - 1);
    bool markGone = false;   // its change was deleted, moved or undone
    if (mark.has_value())
    {
        const auto at = edit.tempoSequence.toTime (te::BeatPosition::fromBeats (mark->beat));
        const auto start = mark->tempo ? tempoChangeAt (edit, at).getStartBeat() : signatureChangeAt (edit, at).getStartBeat();
        markGone = std::abs (start.inBeats() - mark->beat) > 1.0e-6;
    }
    if (markGone)
        mark.reset();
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
    if (trackGone || others.size() != othersBefore || editedGone || takeGone || itemGone || markGone || moreSections.size() != sectionsBefore || laneGone || clips.size() != before || points.size() != pointsBefore)
        changed();
}
} // namespace wwd
