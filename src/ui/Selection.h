#pragma once

#include "SongWatcher.h"
#include "engine/Takes.h"

namespace wwd
{
/** What's selected in the open song: one track and any number of clips, or points in one automation lane (clips and
    points are never selected together: automation.md) (docs/systems/arrangement.md, 7.2), and the
    clip being edited, which the Notes panel and Beat view show (clips.md "What the Notes panel and Beat view edit"). Owned by
    the song's session; every view reads and writes it, and none of them owns it. Selected things that go away (deleted,
    or their adding undone) drop out by themselves. Listeners hear about every change straight away. */
class Selection final : public juce::ChangeBroadcaster,
                        private SongWatcher::Listener
{
public:
    Selection (te::Edit&, SongWatcher&);
    ~Selection() override;

    te::Track* getTrack() const;
    /** This track alone. */
    void selectTrack (te::Track*);
    /** Every selected track, in the song's order: getTrack() is one of them, the last clicked. */
    juce::Array<te::Track*> getTracks() const;
    bool isSelected (const te::Track&) const;
    /** Ctrl-click: adds or removes one (never the last one). Shift-click: every track from the last clicked to this. */
    void toggleTrack (te::Track&);
    void extendTracksTo (te::Track&);
    /** The selected tracks themselves are what was just picked, by a press on a header, a strip or a column's head: clips,
        points and the rest let go, and Delete is for them until anything else is picked. */
    void pickTracks();
    void dropTrackPick()             { tracksPicked = false; }   // a click on something that isn't selected at all
    bool areTracksPicked() const     { return tracksPicked && getTrack() != nullptr; }
    /** While a clip is held by the mouse, panels a clip can be dropped on keep showing the track they had, though the press
        selected another: it may be on its way there (beat.md "Clips on rows"). Letting go tells everyone. */
    void setHoldingClip (bool);
    bool isHoldingClip() const       { return holdingClip; }

    /** What a button on a track acts on: every selected track if it's one of several, else it alone. */
    juce::Array<te::Track*> tracksFor (te::Track&) const;

    juce::Array<te::Clip*> getClips() const;
    bool isSelected (const te::Clip&) const;
    /** Replaces the selected clips (none: an empty array), and leaves no automation lane selected. */
    void selectClips (const juce::Array<te::Clip*>&);
    /** Adds or removes one clip (Ctrl-click). */
    void toggleClip (te::Clip&);

    /** The automation lane last clicked (its points are the ones selected), or null; and the selected points'
        indices in its curve. Picking a lane (with or without points) clears the selected clips; picking another track
        drops the lane. */
    te::AutomatableParameter* getLane() const;
    juce::Array<int> getPoints() const { return points; }
    void selectPoints (te::AutomatableParameter* lane, const juce::Array<int>& indices);

    /** A stretch of time on some tracks (arrangement: dragged over empty space, or the Notes panel's rule for notes), or
        with no length the edit cursor, where Paste goes. The clips it touches are selected with it, but Delete, Cut,
        Copy, Duplicate, Split and Loop act on the stretch itself. Selecting anything else drops it. */
    struct Range { te::TimeRange time; juce::Array<te::Track*> tracks; bool isCursor() const { return time.isEmpty(); } };
    std::optional<Range> getRange() const;
    void selectRange (te::TimeRange, const juce::Array<te::Track*>&, const juce::Array<te::Clip*>& touched);

    /** The marker or section last clicked (timeline.md "Focus and selection"), or null. Picking one clears the clips
        and points, and picking clips or points clears it. Sections can be several (Ctrl- and Shift-click); a marker is
        one at a time. */
    te::Clip* getTimelineItem() const;
    void selectTimelineItem (te::Clip*);
    /** The selected sections, in time order (none when a marker is selected). */
    std::vector<te::ArrangerClip*> getSections() const;
    bool isSelected (const te::ArrangerClip&) const;
    /** Replaces the selected sections; the last one is getTimelineItem(). */
    void selectSections (const std::vector<te::ArrangerClip*>&);
    void toggleSection (te::ArrangerClip&);       // Ctrl-click: adds or removes one

    /** A tempo or time-signature change tag clicked in the ruler (timeline.md), at its beat, or nullopt: one at a
        time, like a marker. */
    struct TempoMark { bool tempo; double beat; };
    std::optional<TempoMark> getTempoMark() const { return mark; }
    void selectTempoMark (const TempoMark&);

    /** The take last clicked in the arrangement (takes.md), or nullopt: one at a time, and only while its lane shows.
        Picking one picks its track and clears everything else; picking anything else drops it. */
    struct Take { te::Track* track; takes::Lane lane; };
    std::optional<Take> getTake() const;
    bool isSelected (const takes::Lane&) const;
    void selectTake (te::Track&, const juce::String& laneID);

    /** The clip being edited: set by double-clicking a clip, making one, or Edit in piano roll, never by selecting one.
        Not saved; gone when the clip goes. */
    te::Clip* getEditedClip() const;
    te::Edit& getEdit() const        { return edit; }
    void editClip (te::Clip*);

private:
    void dropTimelinePicks();   // the marker, sections or tempo change: something else was picked
    te::Edit& edit;
    SongWatcher& watcher;
    te::EditItemID track;
    juce::Array<te::EditItemID> others;   // selected besides it
    juce::Array<te::EditItemID> clips;
    te::EditItemID edited;
    std::optional<te::TimeRange> range;
    juce::Array<te::EditItemID> rangeTracks;
    te::EditItemID timelineItem;
    juce::Array<te::EditItemID> moreSections;   // selected besides it
    std::optional<TempoMark> mark;
    juce::String take;          // its lane's id, on `track`
    juce::String lane;          // laneIdOf
    juce::Array<int> points;
    int pointCount = 0;         // the lane's point count when its points were picked

    bool tracksPicked = false;
    bool holdingClip = false;

    void changed()
    {
        tracksPicked = false;
        sendSynchronousChangeMessage();
    }

    void songChanged() override;   // drops what went away

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Selection)
};
} // namespace wwd
