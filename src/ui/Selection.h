#pragma once

#include "engine/AudioEngine.h"

namespace wwd
{
/** What's selected in the open song: one track and any number of clips (docs/systems/arrangement.md, 7.2). Owned by
    the song's session; every view reads and writes it, and none of them owns it. Selected things that go away (deleted,
    or their adding undone) drop out by themselves. Listeners hear about every change straight away. */
class Selection final : public juce::ChangeBroadcaster,
                        private juce::ValueTree::Listener,
                        private juce::AsyncUpdater
{
public:
    explicit Selection (te::Edit&);
    ~Selection() override;

    te::Track* getTrack() const;
    void selectTrack (te::Track*);

    juce::Array<te::Clip*> getClips() const;
    bool isSelected (const te::Clip&) const;
    /** Replaces the selected clips (none: an empty array). */
    void selectClips (const juce::Array<te::Clip*>&);
    /** Adds or removes one clip (Ctrl-click). */
    void toggleClip (te::Clip&);

private:
    te::Edit& edit;
    te::EditItemID track;
    juce::Array<te::EditItemID> clips;

    void changed() { sendSynchronousChangeMessage(); }

    void valueTreeChildRemoved (juce::ValueTree&, juce::ValueTree&, int) override { triggerAsyncUpdate(); }
    void handleAsyncUpdate() override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Selection)
};
} // namespace wwd
