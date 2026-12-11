#include "Selection.h"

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
    if (ids == clips)
        return;
    clips = ids;
    changed();
}

void Selection::toggleClip (te::Clip& clip)
{
    if (clips.contains (clip.itemID))
        clips.removeFirstMatchingValue (clip.itemID);
    else
        clips.add (clip.itemID);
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
    if (trackGone || editedGone || clips.size() != before)
        changed();
}
} // namespace wwd
