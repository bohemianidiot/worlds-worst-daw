#include "TransportBar.h"
#include "PortalIcons.h"
#include "engine/Session.h"
#include "engine/Timeline.h"
#include "StyleMenu.h"
#include "theme/ThemeText.h"
#include "ui/theme/Elements.h"
#include "theme/ThemeLookAndFeel.h"
#include "theme/PostEffect.h"

namespace wwd
{
namespace
{
// "1.1.000   0:00.000"
juce::String formatPosition (te::Edit& edit, te::TimePosition time)
{
    const auto seconds = time.inSeconds();
    const auto minutes = (int) (seconds / 60.0);

    return positionText (edit, edit.tempoSequence.toBeats (time).inBeats()) + "   " + juce::String (minutes) + ":"
           + juce::String (seconds - minutes * 60.0, 3).paddedLeft ('0', 6);
}
} // namespace

TransportBar::TransportBar (te::Edit& e, Transport& t, SongWatcher& w, Actions& a) : edit (e), transport (t), watcher (w), actions (a)
{
    watcher.add (*this);
    // Buttons don't take keyboard focus, so Space always reaches the Play/Stop shortcut.
    for (auto* button : std::initializer_list<juce::Button*> { &playButton, &recordButton, &loopButton, &punchButton, &overdubButton, &backButton, &metronome })
        button->setWantsKeyboardFocus (false);

    playButton.onClick = [this] { actions.run ("transport.play"); };
    playButton.onMenu = [this]
    {
        juce::PopupMenu menu;
        for (const auto* id : { "transport.stopReturns", "transport.stopStays", "transport.stopToStart" })
            actions.addTo (menu, id, nullptr);
        menu.addSeparator();
        actions.addTo (menu, "transport.goToStart", nullptr);
        styleMenu::show (std::move (menu));
    };
    playButton.setTooltip ("Play / Stop{key}. Right-click: where Stop leaves the playhead.");
    for (const auto& [button, id] : { std::pair (&playButton, "transport.play"), std::pair (&recordButton, "transport.record"), std::pair (&loopButton, "transport.loop") })
        button->key = [this, id = juce::String (id)] { return actions.shortcutOf != nullptr ? actions.shortcutOf (id) : juce::String(); };
    recordButton.setTooltip ("Record onto armed tracks{key}");
    bpm.setTooltip ("Tempo. Drag up and down, or type a value.");
    countIn.setTooltip ("Count-in before recording");
    metronome.setTooltip ("Metronome on or off");
    clickVolume.setTooltip ("Metronome volume");
    recordButton.onClick = [this] { actions.run ("transport.record"); };
    loopButton.setTooltip ("Loop: Play repeats the loop range{key}. Shift-drag in the ruler to set it.");
    loopButton.icon = portalIcons::loop().line;
    loopButton.onClick = [this] { actions.run ("transport.loop"); };
    punchButton.setTooltip ("Punch: Rec records only inside the loop range. Start a little before it; the rest plays as it was.");
    punchButton.onClick = [this] { actions.run ("transport.punch"); };
    overdubButton.setTooltip ("Overdub: recorded notes go into the clip that's there and play from the next time round, instead of making a new take. Beat tracks always do this.");
    overdubButton.onClick = [this] { actions.run ("transport.recordAdds"); };
    backButton.setTooltip ("Back to arrangement: every track stops playing its cells in the Session panel and plays its arrangement again.");
    backButton.onClick = [this] { actions.run ("session.backToArrangement"); };
    addChildComponent (backButton);
    ThemeLookAndFeel::setTextStyle (playButton, TextStyle::strong);

    tagElement (position, "transport/position");
    position.setJustificationType (juce::Justification::centred);
    ThemeLookAndFeel::setTextStyle (position, TextStyle::readout);

    // Type a value, or drag up and down on it.
    bpm.setSliderStyle (juce::Slider::LinearBarVertical);
    bpm.setRange (20.0, 300.0, 0.01);   // Tracktion's tempo range
    bpm.setNumDecimalPlacesToDisplay (2);
    bpm.setTextValueSuffix (" BPM");
    ThemeLookAndFeel::setTextStyle (bpm, TextStyle::readout);
    // The tempo and signature at the playhead (timeline.md): typing or dragging changes the change in effect there.
    bpm.setValue (tempoAt (edit, edit.getTransport().getPosition()), juce::dontSendNotification);
    bpm.onDragStart = [this] { edit.getUndoManager().beginNewTransaction(); };
    bpm.onValueChange = [this]
    {
        if (! bpm.isMouseButtonDown())   // typed: its own undo step (a drag's began on the press)
            edit.getUndoManager().beginNewTransaction();
        setTempoAt (edit, edit.getTransport().getPosition(), bpm.getValue());
    };

    for (int n = 1; n <= 16; ++n)
        numerator.addItem (juce::String (n), n);
    numerator.onChange = denominator.onChange = [this] { applyTimeSignature(); };
    showSignature();

    // Item ID = Edit::CountIn value + 1. Saved with the song.
    countIn.addItem ("No count-in", (int) te::Edit::CountIn::none + 1);
    countIn.addItem ("Count-in 1 bar", (int) te::Edit::CountIn::oneBar + 1);
    countIn.addItem ("Count-in 2 bars", (int) te::Edit::CountIn::twoBar + 1);
    countIn.setSelectedId ((int) edit.getCountInMode() + 1, juce::dontSendNotification);
    countIn.onChange = [this] { edit.setCountInMode ((te::Edit::CountIn) (countIn.getSelectedId() - 1)); };

    metronome.setToggleState (edit.clickTrackEnabled, juce::dontSendNotification);
    metronome.onClick = [this] { actions.run ("transport.metronome"); };

    // The engine allows 20-100%; the toggle is what silences the click.
    clickVolume.setSliderStyle (juce::Slider::LinearHorizontal);
    clickVolume.setRange (20.0, 100.0, 1.0);
    clickVolume.setTextValueSuffix ("%");
    clickVolume.setValue (edit.getClickTrackVolume() * 100.0, juce::dontSendNotification);
    clickVolume.onValueChange = [this] { edit.clickTrackGain = (float) clickVolume.getValue() / 100.0f; };

    for (auto* c : std::initializer_list<juce::Component*> { &playButton, &recordButton, &loopButton, &punchButton, &overdubButton, &position, &bpm, &numerator,
                                                             &denominator, &countIn, &metronome, &clickVolume })
        addAndMakeVisible (c);

    lookAndFeelChanged();
    refresh();
}

TransportBar::~TransportBar()
{
    watcher.remove (*this);
}

void TransportBar::paint (juce::Graphics& g)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    // The screen goes through the effects aimed at screens; its digits are a label over it, never touched.
    paintArt (g, *this, Post::Kind::screens, position.getBounds().toFloat(), [&] (juce::Graphics& art)
    {
        paintMaterial (art, position.getBounds().toFloat(), t.material (MaterialRole::screen, "transport/position"), { t, this });
    });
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
    add (playButton, fit (TextStyle::strong, { "Play", "Stop" }, t.size.button), 0);
    add (recordButton, fit (TextStyle::body, { recordButton.getButtonText() }, t.size.button), t.space.m);
    add (loopButton, fit (TextStyle::body, { loopButton.getButtonText() }, t.size.button) + (float) (t.size.portalIcon + t.space.xs), t.space.m);
    add (punchButton, fit (TextStyle::body, { punchButton.getButtonText() }, t.size.button), t.space.m);
    add (overdubButton, fit (TextStyle::body, { overdubButton.getButtonText() }, t.size.button), t.space.m);
    if (backButton.isVisible())
        add (backButton, fit (TextStyle::body, { backButton.getButtonText() }, t.size.button), t.space.m);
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
    backButton.setColour (juce::TextButton::textColourOffId, t.roles.accent);
    punchButton.setColour (juce::TextButton::textColourOnId, t.roles.stateRecord);
    overdubButton.setColour (juce::TextButton::textColourOnId, t.roles.stateRecord);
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
    punchButton.setToggleState (edit.recordingPunchInOut.get(), juce::dontSendNotification);
    overdubButton.setToggleState (actions.isTicked ("transport.recordAdds"), juce::dontSendNotification);
    if (const auto cells = anyPlaysCells (edit); cells != backButton.isVisible())
    {
        backButton.setVisible (cells);
        resized();
    }
    metronome.setToggleState (edit.clickTrackEnabled.get(), juce::dontSendNotification);   // the palette may change it
    position.setText (formatPosition (edit, edit.getTransport().getPosition()), juce::dontSendNotification);
    // Tempo and signature move time under the clips, so not while recording (timeline.md, as the ruler).
    const auto timeEditable = ! edit.getTransport().isRecording();
    for (auto* c : std::initializer_list<juce::Component*> { &bpm, &numerator, &denominator })
        if (c->isEnabled() != timeEditable)
            c->setEnabled (timeEditable);
    if (! bpm.isMouseButtonDown() && ! bpm.hasKeyboardFocus (true))   // not while you're changing it
        bpm.setValue (tempoAt (edit, edit.getTransport().getPosition()), juce::dontSendNotification);
    showSignature();
}

void TransportBar::applyTimeSignature()
{
    edit.getUndoManager().beginNewTransaction();
    setSignatureAt (edit, edit.getTransport().getPosition(), numerator.getSelectedId(), denominator.getSelectedId());
}

void TransportBar::showSignature()
{
    // The signature at the playhead. New ones are x/4 (timeline.md decision 5); a song from before 9.3 in 6/8 lists
    // its 8 too, until it's changed.
    const auto& sig = signatureChangeAt (edit, edit.getTransport().getPosition());
    if (! numerator.isPopupActive())
        numerator.setSelectedId (sig.numerator, juce::dontSendNotification);
    if (! denominator.isPopupActive() && denominator.getSelectedId() != sig.denominator)
    {
        denominator.clear (juce::dontSendNotification);
        denominator.addItem ("4", 4);
        if (sig.denominator != 4)
            denominator.addItem (juce::String (sig.denominator.get()), sig.denominator);
        denominator.setSelectedId (sig.denominator, juce::dontSendNotification);
    }
}
} // namespace wwd
