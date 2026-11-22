#include "TransportBar.h"
#include "Layout.h"

namespace wwd
{
namespace
{
constexpr int ticksPerBeat = 960;
constexpr int denominators[] = { 2, 4, 8, 16 };

// "1.1.000   0:00.000"
juce::String formatPosition (te::Edit& edit, te::TimePosition time)
{
    const auto bb = edit.tempoSequence.toBarsAndBeats (time);
    const auto ticks = juce::jlimit (0, ticksPerBeat - 1, (int) (bb.getFractionalBeats().inBeats() * ticksPerBeat));
    const auto seconds = time.inSeconds();
    const auto minutes = (int) (seconds / 60.0);

    return juce::String (bb.bars + 1) + "." + juce::String (bb.getWholeBeats() + 1) + "."
           + juce::String (ticks).paddedLeft ('0', 3) + "   " + juce::String (minutes) + ":"
           + juce::String (seconds - minutes * 60.0, 3).paddedLeft ('0', 6);
}
} // namespace

TransportBar::TransportBar (te::Edit& e, Transport& t) : edit (e), transport (t)
{
    // Buttons don't take keyboard focus, so Space always reaches the Play/Stop shortcut.
    for (auto* button : std::initializer_list<juce::Button*> { &playButton, &metronome })
        button->setWantsKeyboardFocus (false);

    playButton.onClick = [this] { transport.togglePlay(); };

    position.setJustificationType (juce::Justification::centred);

    // Type a value, or drag up and down on it.
    bpm.setSliderStyle (juce::Slider::LinearBarVertical);
    bpm.setRange (20.0, 999.0, 0.01);
    bpm.setNumDecimalPlacesToDisplay (2);
    bpm.setTextValueSuffix (" BPM");
    bpm.setValue (edit.tempoSequence.getTempo (0)->getBpm(), juce::dontSendNotification);
    bpm.onValueChange = [this] { edit.tempoSequence.getTempo (0)->setBpm (bpm.getValue()); };

    auto& timeSig = *edit.tempoSequence.getTimeSig (0);

    for (int n = 1; n <= 32; ++n)
        numerator.addItem (juce::String (n), n);

    for (auto d : denominators)
        denominator.addItem (juce::String (d), d);

    numerator.setSelectedId (timeSig.numerator, juce::dontSendNotification);
    denominator.setSelectedId (timeSig.denominator, juce::dontSendNotification);
    numerator.onChange = denominator.onChange = [this] { applyTimeSignature(); };

    metronome.setToggleState (edit.clickTrackEnabled, juce::dontSendNotification);
    metronome.onClick = [this] { edit.clickTrackEnabled = metronome.getToggleState(); };

    // The engine allows 20-100%; the toggle is what silences the click.
    clickVolume.setSliderStyle (juce::Slider::LinearHorizontal);
    clickVolume.setTextBoxStyle (juce::Slider::TextBoxRight, false, layout::buttonWidth, layout::rowHeight);
    clickVolume.setRange (20.0, 100.0, 1.0);
    clickVolume.setTextValueSuffix ("%");
    clickVolume.setValue (edit.getClickTrackVolume() * 100.0, juce::dontSendNotification);
    clickVolume.onValueChange = [this] { edit.clickTrackGain = (float) clickVolume.getValue() / 100.0f; };

    for (auto* c : std::initializer_list<juce::Component*> { &playButton, &position, &bpm, &numerator,
                                                             &denominator, &metronome, &clickVolume })
        addAndMakeVisible (c);

    refresh();
}

void TransportBar::resized()
{
    auto area = getLocalBounds().reduced (layout::gap / 2);
    const auto take = [&] (int width)
    {
        auto r = area.removeFromLeft (width);
        area.removeFromLeft (layout::gap);
        return r;
    };

    playButton.setBounds (take (layout::buttonWidth));
    position.setBounds (take (layout::wideFieldWidth));
    bpm.setBounds (take (layout::fieldWidth));
    numerator.setBounds (take (layout::buttonWidth));
    denominator.setBounds (take (layout::buttonWidth));
    metronome.setBounds (take (layout::fieldWidth));
    clickVolume.setBounds (take (layout::wideFieldWidth));
}

void TransportBar::refresh()
{
    const bool playing = transport.isPlaying();
    playButton.setButtonText (playing ? "Stop" : "Play");
    playButton.setToggleState (playing, juce::dontSendNotification);
    position.setText (formatPosition (edit, edit.getTransport().getPosition()), juce::dontSendNotification);
}

void TransportBar::applyTimeSignature()
{
    auto& timeSig = *edit.tempoSequence.getTimeSig (0);
    timeSig.setStringTimeSig (juce::String (numerator.getSelectedId()) + "/" + juce::String (denominator.getSelectedId()));
}
} // namespace wwd
