#pragma once

#include "SongWatcher.h"

namespace wwd
{
/** What's selected in the open song: one track and any number of clips (docs/systems/arrangement.md, 7.2), and the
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
    void selectTrack (te::Track*);

    juce::Array<te::Clip*> getClips() const;
    bool isSelected (const te::Clip&) const;
    /** Replaces the selected clips (none: an empty array). */
    void selectClips (const juce::Array<te::Clip*>&);
    /** Adds or removes one clip (Ctrl-click). */
    void toggleClip (te::Clip&);

    /** The clip being edited: set by double-clicking a clip, making one, or Edit in piano roll, never by selecting one.
        Not saved; gone when the clip goes. */
    te::Clip* getEditedClip() const;
    void editClip (te::Clip*);

private:
    te::Edit& edit;
    SongWatcher& watcher;
    te::EditItemID track;
    juce::Array<te::EditItemID> clips;
    te::EditItemID edited;

    void changed() { sendSynchronousChangeMessage(); }

    void songChanged() override;   // drops what went away

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Selection)
};
} // namespace wwd
