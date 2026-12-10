#pragma once

#include "engine/Transport.h"

namespace wwd
{
/** The top strip: Play/Stop, position, BPM, time signature, metronome toggle and click
    volume. */
class TransportBar final : public juce::Component
{
public:
    TransportBar (te::Edit&, Transport&);

    void paint (juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override;

private:
    te::Edit& edit;
    Transport& transport;

    juce::TextButton playButton { "Play" }, recordButton { "Rec" }, loopButton { "Loop" };
    juce::Label position;
    juce::Slider bpm, clickVolume;
    juce::ComboBox numerator, denominator, countIn;
    juce::ToggleButton metronome { "Metronome" };
    juce::VBlankAttachment refresher { this, [this] { refresh(); } };

    void refresh();                 // position and play state, at screen rate
    void applyTimeSignature();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TransportBar)
};
} // namespace wwd
