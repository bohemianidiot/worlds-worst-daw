#include "TransportBar.h"
#include "theme/ThemeText.h"
#include "ui/theme/Elements.h"
#include "theme/ThemeLookAndFeel.h"
#include "theme/PostEffect.h"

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
    for (auto* button : std::initializer_list<juce::Button*> { &arrangementTab, &mixerTab, &beatTab, &playButton, &recordButton, &loopButton, &metronome })
        button->setWantsKeyboardFocus (false);

    arrangementTab.setConnectedEdges (juce::Button::ConnectedOnRight);
    mixerTab.setConnectedEdges (juce::Button::ConnectedOnLeft | juce::Button::ConnectedOnRight);
    beatTab.setConnectedEdges (juce::Button::ConnectedOnLeft);
    arrangementTab.setTooltip ("Arrangement (Ctrl+1)");
    mixerTab.setTooltip ("Mixer (Ctrl+2)");
    beatTab.setTooltip ("Beat: the selected beat track's steps (Ctrl+3)");
    arrangementTab.onClick = [this] { if (onShowView != nullptr) onShowView (View::arrangement); };
    mixerTab.onClick = [this] { if (onShowView != nullptr) onShowView (View::mixer); };
    beatTab.onClick = [this] { if (onShowView != nullptr) onShowView (View::beat); };

    playButton.onClick = [this] { transport.togglePlay(); };
    playButton.setTooltip ("Play / Stop (Space)");
    recordButton.setTooltip ("Record onto armed tracks (R)");
    bpm.setTooltip ("Tempo. Drag up and down, or type a value.");
    countIn.setTooltip ("Count-in before recording");
    metronome.setTooltip ("Metronome on or off");
    clickVolume.setTooltip ("Metronome volume");
    recordButton.onClick = [this] { transport.toggleRecord(); };
    loopButton.setTooltip ("Loop: Play repeats the loop range (L). Shift-drag in the ruler to set it.");
    loopButton.onClick = [this] { toggleLoop (edit); };
    ThemeLookAndFeel::setTextStyle (playButton, TextStyle::strong);

    tagElement (position, "transport/position");
    position.setJustificationType (juce::Justification::centred);
    ThemeLookAndFeel::setTextStyle (position, TextStyle::readout);

    // Type a value, or drag up and down on it.
    bpm.setSliderStyle (juce::Slider::LinearBarVertical);
    bpm.setRange (20.0, 999.0, 0.01);
    bpm.setNumDecimalPlacesToDisplay (2);
    bpm.setTextValueSuffix (" BPM");
    ThemeLookAndFeel::setTextStyle (bpm, TextStyle::readout);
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

    // Item ID = Edit::CountIn value + 1. Saved with the song.
    countIn.addItem ("No count-in", (int) te::Edit::CountIn::none + 1);
    countIn.addItem ("Count-in 1 bar", (int) te::Edit::CountIn::oneBar + 1);
    countIn.addItem ("Count-in 2 bars", (int) te::Edit::CountIn::twoBar + 1);
    countIn.setSelectedId ((int) edit.getCountInMode() + 1, juce::dontSendNotification);
    countIn.onChange = [this] { edit.setCountInMode ((te::Edit::CountIn) (countIn.getSelectedId() - 1)); };

    metronome.setToggleState (edit.clickTrackEnabled, juce::dontSendNotification);
    metronome.onClick = [this] { edit.clickTrackEnabled = metronome.getToggleState(); };

    // The engine allows 20-100%; the toggle is what silences the click.
    clickVolume.setSliderStyle (juce::Slider::LinearHorizontal);
    clickVolume.setRange (20.0, 100.0, 1.0);
    clickVolume.setTextValueSuffix ("%");
    clickVolume.setValue (edit.getClickTrackVolume() * 100.0, juce::dontSendNotification);
    clickVolume.onValueChange = [this] { edit.clickTrackGain = (float) clickVolume.getValue() / 100.0f; };

    for (auto* c : std::initializer_list<juce::Component*> { &arrangementTab, &mixerTab, &beatTab, &playButton, &recordButton, &loopButton, &position, &bpm, &numerator,
                                                             &denominator, &countIn, &metronome, &clickVolume })
        addAndMakeVisible (c);

    lookAndFeelChanged();
    refresh();
}

void TransportBar::setView (View view)
{
    arrangementTab.setToggleState (view == View::arrangement, juce::dontSendNotification);
    mixerTab.setToggleState (view == View::mixer, juce::dontSendNotification);
    beatTab.setToggleState (view == View::beat, juce::dontSendNotification);
}

void TransportBar::paint (juce::Graphics& g)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    {
        // The screen goes through the effects aimed at screens; its digits are a label over it, never touched.
        PostLayer layer (g, *this, Post::Kind::screens, position.getBounds().toFloat());
        paintMaterial (layer.graphics(), position.getBounds().toFloat(), t.material (MaterialRole::screen, "transport/position"), { t, this });
    }
}

void TransportBar::resized()
{
    // Each control as wide as its text needs (the token sizes are minimums), in one row centred on the strip.
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto fit = [&] (TextStyle style, std::initializer_list<juce::String> texts, int minimum)
    {
        auto w = minimum;
        for (const auto& text : texts)
            w = std::max (w, ThemeText::fitWidth (t, style, text));
        return (float) w;
    };
    const auto widestItem = [&] (juce::ComboBox& box)
    {
        auto w = t.size.button;
        for (int i = 0; i < box.getNumItems(); ++i)
            w = std::max (w, ThemeText::fitWidth (t, TextStyle::body, box.getItemText (i)) + 2 * t.space.m + t.space.xs);   // + the arrow
        return (float) w;
    };

    juce::FlexBox row;
    row.alignItems = juce::FlexBox::AlignItems::center;
    const auto add = [&] (juce::Component& c, float width, int gapBefore)
    {
        row.items.add (juce::FlexItem (c).withWidth (width).withHeight ((float) t.size.row).withMargin ({ 0, 0, 0, (float) gapBefore }));
    };
    // The tabs sit together, with a gap before the transport.
    add (arrangementTab, fit (TextStyle::body, { arrangementTab.getButtonText() }, 0), 0);
    add (mixerTab, fit (TextStyle::body, { mixerTab.getButtonText() }, 0), 0);
    add (beatTab, fit (TextStyle::body, { beatTab.getButtonText() }, 0), 0);
    add (playButton, fit (TextStyle::strong, { "Play", "Stop" }, t.size.button), t.space.m + t.space.l);
    add (recordButton, fit (TextStyle::body, { recordButton.getButtonText() }, t.size.button), t.space.m);
    add (loopButton, fit (TextStyle::body, { loopButton.getButtonText() }, t.size.button), t.space.m);
    add (position, fit (TextStyle::readout, { "999.9.999   99:99.999" }, t.size.fieldWide), t.space.m);
    add (bpm, fit (TextStyle::readout, { "999.00 BPM" }, t.size.field), t.space.m);
    add (numerator, widestItem (numerator), t.space.m);
    add (denominator, widestItem (denominator), t.space.m);
    add (countIn, widestItem (countIn), t.space.m);
    add (metronome, (float) (t.size.switchWidth + t.space.s) + fit (TextStyle::body, { metronome.getButtonText() }, 0), t.space.m);
    add (clickVolume, (float) (t.size.button + clickVolume.getTextBoxWidth()), t.space.m);
    row.performLayout (getLocalBounds());
}

void TransportBar::lookAndFeelChanged()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    playButton.setColour (juce::TextButton::textColourOffId, t.roles.statePlay);
    recordButton.setColour (juce::TextButton::textColourOffId, t.roles.stateRecord);
    recordButton.setColour (juce::TextButton::textColourOnId, t.roles.stateRecord);
    loopButton.setColour (juce::TextButton::textColourOnId, t.roles.accent);
    for (auto* tab : { &arrangementTab, &mixerTab, &beatTab })
        tab->setColour (juce::TextButton::textColourOnId, t.roles.accent);
    // The clock's digits in its screen's own text colour, where the screen has one.
    position.setColour (juce::Label::textColourId, textColour (t.material (MaterialRole::screen, "transport/position"), t.roles.textPrimary));
    clickVolume.setTextBoxStyle (juce::Slider::TextBoxRight, false, ThemeText::fitWidth (t, TextStyle::readout, "100%"), t.size.row);
    resized();
    repaint();
}

void TransportBar::refresh()
{
    const bool playing = transport.isPlaying();
    playButton.setButtonText (playing ? "Stop" : "Play");
    playButton.setToggleState (playing, juce::dontSendNotification);
    recordButton.setToggleState (transport.isRecording(), juce::dontSendNotification);
    loopButton.setToggleState (edit.getTransport().looping.get(), juce::dontSendNotification);
    position.setText (formatPosition (edit, edit.getTransport().getPosition()), juce::dontSendNotification);
}

void TransportBar::applyTimeSignature()
{
    auto& timeSig = *edit.tempoSequence.getTimeSig (0);
    timeSig.setStringTimeSig (juce::String (numerator.getSelectedId()) + "/" + juce::String (denominator.getSelectedId()));
}
} // namespace wwd
