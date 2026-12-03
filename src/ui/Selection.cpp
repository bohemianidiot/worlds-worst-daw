#include "Selection.h"

namespace wwd
{
Selection::Selection (te::Edit& e) : edit (e)
{
    edit.state.addListener (this);
}

Selection::~Selection()
{
    edit.state.removeListener (this);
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

void Selection::handleAsyncUpdate()
{
    const auto before = clips.size();
    clips.removeIf ([this] (const auto& id) { return te::findClipForID (edit, id) == nullptr; });
    const auto trackGone = track.isValid() && getTrack() == nullptr;
    if (trackGone)
        track = {};
    if (trackGone || clips.size() != before)
        changed();
}
} // namespace wwd
