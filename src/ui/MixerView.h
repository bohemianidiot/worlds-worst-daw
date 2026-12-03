#pragma once

#include "engine/Mixer.h"
#include "Selection.h"
#include "theme/ThemeLookAndFeel.h"

namespace wwd
{
/** The mixer (see docs/systems/mixer.md): one channel strip per track, left to right in track order, scrolling
    sideways, with the Main strip fixed at the right edge and a zoom bar for the strip width below. It polls the song
    at 30 Hz, like the device panel, so it follows every change whoever made it. */
class MixerView final : public juce::Component,
                        private juce::Timer,
                        private juce::ChangeListener
{
public:
    /** The selected track's strip is outlined; clicking a strip selects its track. */
    MixerView (te::Edit&, AppPropertyStorage&, Selection&);
    ~MixerView() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override;

private:
    class Fader;
    class Meter;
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

    bool isSelected (const te::Track& track) const { return selection.getTrack() == &track; }
    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MixerView)
};
} // namespace wwd
