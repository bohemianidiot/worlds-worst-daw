#pragma once

#include "engine/NoteDrives.h"

namespace wwd
{
/** How every view hears about the open song (docs/systems/windows.md, 7.6). One per session, beside Selection.
    - songChanged(): anything in the song changed (one call per message-loop pass, however many changes). Rebuild what's
      structural and read values here. Also when a control that drives notes was turned, which the song's state may not say.
    - frame(): the display tick, for what moves while playing (meters, playheads, step lights) and values that change
      without the song's state changing (a parameter under MIDI learn). A view that isn't showing returns at once.
    Views don't run their own timers or listen to the song's state themselves. */
class SongWatcher final : private juce::ValueTree::Listener,
                          private juce::AsyncUpdater,
                          private juce::Timer
{
public:
    struct Listener
    {
        virtual ~Listener() = default;
        virtual void songChanged() {}
        virtual void frame() {}
    };

    explicit SongWatcher (te::Edit&);
    ~SongWatcher() override;

    void add (Listener&);
    void remove (Listener&);

    /** Delivers a pending songChanged() now rather than on the next message-loop pass. */
    void flush() { handleUpdateNowIfNeeded(); }
    /** Has playback prepared again, and the notes drawn again, when what drives them was turned. True if it was. */
    bool lookAtDrives();

private:
    te::Edit& edit;
    juce::ListenerList<Listener> listeners;
    DriveWatcher drives { edit };
    bool drivesTurned = false;   // during a take: playback catches up once it has ended
    int ticks = 0;

    // The transport writes its position into the song continuously while playing: of the transport, only the loop is
    // a change worth hearing about.
    void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override;
    void valueTreeChildAdded (juce::ValueTree&, juce::ValueTree&) override          { triggerAsyncUpdate(); }
    void valueTreeChildRemoved (juce::ValueTree&, juce::ValueTree&, int) override   { triggerAsyncUpdate(); }
    void valueTreeChildOrderChanged (juce::ValueTree&, int, int) override           { triggerAsyncUpdate(); }
    void handleAsyncUpdate() override;
    void timerCallback() override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SongWatcher)
};
} // namespace wwd
