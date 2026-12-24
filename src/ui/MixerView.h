#pragma once

#include "engine/Mixer.h"
#include "Actions.h"
#include "Panel.h"
#include "Selection.h"
#include "theme/ThemeLookAndFeel.h"

namespace wwd
{
class Actions;

/** The mixer (see docs/systems/mixer.md): one channel strip per track, left to right in track order, scrolling
    sideways, with the Main strip fixed at the right edge and a zoom bar for the strip width below. Strips follow the
    song's tracks on songChanged() and read their values and meters every frame(), so they follow every change whoever
    made it (a fader under MIDI learn included). */
class MixerView final : public juce::Component,
                        public ActionScope,
                        public PanelMenu,
                        public MinimumContent,
                        private SongWatcher::Listener,
                        private juce::ChangeListener
{
public:
    /** The selected track's strip is outlined; clicking a strip selects its track. */
    MixerView (te::Edit&, AppPropertyStorage&, Selection&, SongWatcher&, Actions&);
    ~MixerView() override;

    void resized() override;
    void lookAndFeelChanged() override;
    void addPanelMenu (juce::PopupMenu&) override;
    /** Main and one strip, with a fader short but usable. */
    juce::Point<int> minimumContent() const override;
    std::function<void()> onMinimumChanged;   // a strip gained or lost a send

private:
    class Fader;
    class SendRow;
    class Strip;

    te::Edit& edit;
    AppPropertyStorage& storage;
    juce::Viewport viewport;
    juce::Slider zoom;   // the track strips' width
    juce::Component content;
    std::vector<std::unique_ptr<Strip>> strips;
    std::unique_ptr<Strip> mainStrip;
    Selection& selection;
    SongWatcher& watcher;
    Actions& actions;

    bool isSelected (const te::Track& track) const { return selection.isSelected (track); }
    void songChanged() override;
    void frame() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    int mostSends = 0;   // the most sends on a strip, at the last layout
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MixerView)
};
} // namespace wwd
