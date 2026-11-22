#pragma once

#include "engine/Transport.h"

namespace wwd
{
/** The top strip: Play/Stop, position, BPM, time signature, metronome toggle and click volume.
    Plain JUCE widgets until theme tokens (1.3). */
class TransportBar final : public juce::Component
{
public:
    TransportBar (te::Edit&, Transport&);

    void resized() override;

private:
    te::Edit& edit;
    Transport& transport;

    juce::TextButton playButton { "Play" };
    juce::Label position;
    juce::Slider bpm, clickVolume;
    juce::ComboBox numerator, denominator;
    juce::ToggleButton metronome { "Metronome" };
    juce::VBlankAttachment refresher { this, [this] { refresh(); } };

    void refresh();                 // position and play state, at screen rate
    void applyTimeSignature();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TransportBar)
};
} // namespace wwd
