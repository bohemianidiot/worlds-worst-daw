#pragma once

#include "engine/Transport.h"

namespace wwd
{
/** What the middle of the window shows. */
enum class View { arrangement, mixer, beat };

/** The top strip: the Arrangement / Mixer / Beat tabs, Play/Stop, position, BPM, time signature, metronome toggle and click
    volume. */
class TransportBar final : public juce::Component
{
public:
    TransportBar (te::Edit&, Transport&);

    /** The tabs: which view shows (the owner switches it), and a click on one. */
    void setView (View);
    std::function<void (View)> onShowView;

    void paint (juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override;

private:
    te::Edit& edit;
    Transport& transport;

    juce::TextButton arrangementTab { "Arrangement" }, mixerTab { "Mixer" }, beatTab { "Beat" };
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
