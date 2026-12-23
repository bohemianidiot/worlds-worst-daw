#include "Tracks.h"
#include "Song.h"

namespace wwd
{
namespace
{
const juce::Identifier groupID ("group"), folderID ("isGroup"), foldedID ("folded"), heightID ("rowHeight"), laneHeightID ("laneHeight");

void setGroup (te::Track& track, te::AudioTrack* group)
{
    auto* um = &track.edit.getUndoManager();
    if (group != nullptr)
        group->itemID.setProperty (track.state, groupID, um);
    else
        track.state.removeProperty (groupID, um);
}

/** Into another group, or none: its sound follows, if it went where its old group (or Main) is. */
void changeGroup (te::AudioTrack& track, te::AudioTrack* group)
{
    auto* old = groupOf (track);
    if (old == group)
        return;
    setGroup (track, group);
    if (outputOf (track) == old && (group == nullptr || ! feeds (*group, track)))
        routeTo (track, group);
}

/** Without the ones inside another of them (a group brings those along), in the song's order. */
juce::Array<te::AudioTrack*> topOnes (te::Edit& edit, const juce::Array<te::Track*>& tracks)
{
    juce::Array<te::AudioTrack*> top;
    for (auto* track : te::getAudioTracks (edit))
    {
        if (! tracks.contains (track))
            continue;
        bool inside = false;
        for (auto* g = groupOf (*track); g != nullptr && ! inside; g = groupOf (*g))
            inside = tracks.contains (g);
        if (! inside)
            top.add (track);
    }
    return top;
}
} // namespace

te::AudioTrack* groupOf (te::Track& track)
{
    if (! track.state.hasProperty (groupID))
        return nullptr;
    auto* group = te::findAudioTrackForID (track.edit, te::EditItemID::fromProperty (track.state, groupID));
    return group != nullptr && group != &track && isGroup (*group) ? group : nullptr;   // its group deleted: in none
}

bool isGroup (te::Track& track) { return track.state[folderID]; }

juce::Array<te::AudioTrack*> membersOf (te::Track& group)
{
    juce::Array<te::AudioTrack*> members;
    if (isGroup (group))
        for (auto* track : te::getAudioTracks (group.edit))
            if (groupOf (*track) == &group)
                members.add (track);
    return members;
}

juce::Array<te::AudioTrack*> everythingIn (te::Track& group)
{
    juce::Array<te::AudioTrack*> all;
    for (auto* member : membersOf (group))
    {
        all.add (member);
        all.addArray (everythingIn (*member));
    }
    return all;
}

int groupDepth (te::Track& track)
{
    int depth = 0;
    for (auto* g = groupOf (track); g != nullptr && depth < 32; g = groupOf (*g))
        ++depth;
    return depth;
}

bool isFolded (te::Track& group)               { return isGroup (group) && (bool) group.state[foldedID]; }
void setFolded (te::Track& group, bool folded) { group.state.setProperty (foldedID, folded, nullptr); }

bool isHiddenByFold (te::Track& track)
{
    for (auto* g = groupOf (track); g != nullptr; g = groupOf (*g))
        if (isFolded (*g))
            return true;
    return false;
}

te::AudioTrack* groupTracks (te::Edit& edit, const juce::Array<te::Track*>& tracks)
{
    const auto top = topOnes (edit, tracks);
    if (top.isEmpty())
        return nullptr;
    juce::StringArray names;
    for (auto* track : te::getAudioTracks (edit))
        names.add (track->getName());
    int n = 1;
    while (names.contains ("Group " + juce::String (n)))
        ++n;

    auto* parent = groupOf (*top.getFirst());
    auto* group = addBus (edit);
    auto* um = &edit.getUndoManager();
    group->setName ("Group " + juce::String (n));
    group->state.setProperty (folderID, true, um);
    copyColour (*group, *top.getFirst());
    moveTracks (edit, { group }, top.getFirst(), parent);

    juce::Array<te::Track*> members;
    for (auto* track : top)
        members.add (track);
    // Straight after the group: before whatever follows it that isn't moving.
    moveTracks (edit, members, top.getFirst(), group);
    return group;
}

void ungroup (te::Track& group)
{
    deleteTracks (group.edit, { &group });   // what was in it takes its place (removeTrack, Mixer.cpp)
}

void moveTracks (te::Edit& edit, const juce::Array<te::Track*>& tracks, te::AudioTrack* before, te::AudioTrack* group)
{
    juce::Array<te::AudioTrack*> moving;
    const auto top = topOnes (edit, tracks);
    for (auto* track : top)
        if (track == group || (group != nullptr && everythingIn (*track).contains (group)))
            return;   // into itself
    for (auto* track : top)
    {
        changeGroup (*track, group);
        moving.add (track);
        moving.addArray (everythingIn (*track));
    }

    // `before` may be moving itself: then before the next that isn't.
    const auto all = te::getAudioTracks (edit);
    for (auto i = all.indexOf (before); before != nullptr && moving.contains (before);)
        before = ++i < all.size() ? all[i] : nullptr;

    te::Track* previous = nullptr;
    for (auto* track : all)
        if (before == nullptr && ! moving.contains (track))
            previous = track;
    for (auto* track : moving)
    {
        if (before != nullptr)
            edit.moveTrack (track, te::TrackInsertPoint (*before, true));
        else if (previous != nullptr)
            edit.moveTrack (track, te::TrackInsertPoint (*previous, false));
        previous = track;
    }
}

void nudgeTracks (te::Edit& edit, const juce::Array<te::Track*>& tracks, int direction)
{
    const auto top = topOnes (edit, tracks);
    if (top.isEmpty())
        return;
    auto* group = groupOf (*top.getFirst());
    juce::Array<te::AudioTrack*> beside;   // the tracks at that level, in order
    for (auto* track : te::getAudioTracks (edit))
        if (groupOf (*track) == group)
            beside.add (track);

    te::AudioTrack* before = nullptr;
    if (direction < 0)
    {
        const auto index = beside.indexOf (top.getFirst());
        if (index <= 0)
            return;
        before = beside[index - 1];
    }
    else
    {
        const auto index = beside.indexOf (top.getLast());
        if (index + 1 >= beside.size())
            return;
        // Past the next one and all that's in it.
        auto* next = beside[index + 1];
        const auto all = te::getAudioTracks (edit);
        const auto after = all.indexOf (next) + everythingIn (*next).size() + 1;
        before = after < all.size() ? all[after] : nullptr;
    }
    moveTracks (edit, tracks, before, group);
}

void setColours (const juce::Array<te::Track*>& tracks, int index)
{
    for (auto* track : tracks)
    {
        auto* um = &track->edit.getUndoManager();
        juce::Array<te::Track*> all { track };
        for (auto* member : everythingIn (*track))
            all.add (member);
        for (auto* each : all)
        {
            if (index >= 0)
                each->state.setProperty ("paletteColour", index, um);
            each->state.setProperty ("colourPicked", index >= 0, um);
        }
    }
}

int trackHeight (te::Track& track)                  { return track.state[heightID]; }
void setTrackHeight (te::Track& track, int height)  { track.state.setProperty (heightID, height, nullptr); }
int laneHeight (te::Track& track)                   { return track.state[laneHeightID]; }
void setLaneHeight (te::Track& track, int height)   { track.state.setProperty (laneHeightID, height, nullptr); }
} // namespace wwd
