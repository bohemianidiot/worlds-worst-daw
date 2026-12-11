#pragma once

#include "engine/Transport.h"
#include "SongWatcher.h"

namespace wwd
{
/** The top strip: Play/Stop, position, BPM, time signature, metronome toggle and click
    volume. */
class TransportBar final : public juce::Component,
                           private SongWatcher::Listener
{
public:
    TransportBar (te::Edit&, Transport&, SongWatcher&);
    ~TransportBar() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override;

private:
    te::Edit& edit;
    Transport& transport;
    SongWatcher& watcher;

    juce::TextButton playButton { "Play" }, recordButton { "Rec" }, loopButton { "Loop" };
    juce::Label position;
    juce::Slider bpm, clickVolume;
    juce::ComboBox numerator, denominator, countIn;
    juce::ToggleButton metronome { "Metronome" };

    void frame() override { if (isShowing()) refresh(); }
    void refresh();                 // position and play state, every frame
    void applyTimeSignature();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TransportBar)
};
} // namespace wwd
