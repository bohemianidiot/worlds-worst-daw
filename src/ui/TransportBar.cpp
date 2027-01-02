#include "TransportBar.h"
#include "engine/Session.h"
#include "engine/Timeline.h"
#include "Panel.h"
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
    for (auto* button : std::initializer_list<juce::Button*> { &playButton, &recordButton, &loopButton, &punchButton,
                                                                   &overdubButton, &captureButton, &metronome, &tapButton, &countButton, &backButton })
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
    for (const auto& [button, id] : { std::pair (&playButton, "transport.play"), std::pair (&recordButton, "transport.record"), std::pair (&loopButton, "transport.loop"),
                                      std::pair (&punchButton, "transport.punch"), std::pair (&overdubButton, "transport.recordAdds"),
                                      std::pair (&captureButton, "transport.capture"), std::pair (&metronome, "transport.metronome") })
        button->key = [this, id = juce::String (id)] { return actions.shortcutOf != nullptr ? actions.shortcutOf (id) : juce::String(); };
    recordButton.setTooltip ("Record onto armed tracks{key}");
    bpm.setTooltip ("Tempo. Drag up and down, or type a value.");
    metre.setTooltip ("Time signature");
    metronome.setTooltip ("Metronome: the click on or off{key}. Right-click: count-in.");
    countButton.setTooltip ("Count-in before recording");
    captureButton.setTooltip ("Capture: a clip of what you just played, though you weren't recording{key}");
    tapButton.setTooltip ("Tap tempo: tap in time, and from the fourth tap the tempo follows");
    clickVolume.setTooltip ("Metronome volume");
    recordButton.onClick = [this] { actions.run ("transport.record"); };
    loopButton.setTooltip ("Loop: Play repeats the loop range{key}. Shift-drag in the ruler to set it.");
    loopButton.onClick = [this] { actions.run ("transport.loop"); };
    captureButton.onClick = [this] { actions.run ("transport.capture"); };
    tapButton.onClick = [this] { actions.run ("transport.tapTempo"); };
    countButton.onClick = [this] { showCountIn(); };
    metronome.onMenu = [this] { showCountIn(); };
    punchButton.setTooltip ("Punch: Rec records only inside the loop range. Start a little before it; the rest plays as it was.{key}");
    punchButton.onClick = [this] { actions.run ("transport.punch"); };
    overdubButton.setTooltip ("Overdub: recorded notes go into the clip that's there and play from the next time round, instead of making a new take. Beat tracks always do this.{key}");
    overdubButton.onClick = [this] { actions.run ("transport.recordAdds"); };
    backButton.setTooltip ("Back to arrangement: every track stops playing its cells in the Session panel and plays its arrangement again.");
    backButton.onClick = [this] { actions.run ("session.backToArrangement"); };
    addChildComponent (backButton);
    more.setTooltip ("The transport's other controls");
    more.setTitle ("More of the transport");
    more.setWantsKeyboardFocus (false);
    more.onClick = [this] { showRest(); };
    addChildComponent (more);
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
    bpm.editOf = [this] { return &edit; };
    bpm.onDragStart = [this]
    {
        if (! bpm.wheeling())
            edit.getUndoManager().beginNewTransaction();
    };
    bpm.onValueChange = [this]
    {
        if (! bpm.isMouseButtonDown() && ! bpm.wheeling())   // typed: its own undo step (a drag's began on the press)
            edit.getUndoManager().beginNewTransaction();
        setTempoAt (edit, edit.getTransport().getPosition(), bpm.getValue());
    };

    metre.onChange = [this] { applyTimeSignature(); };
    showSignature();
    showCountInState();

    metronome.setToggleState (edit.clickTrackEnabled, juce::dontSendNotification);
    metronome.onClick = [this] { actions.run ("transport.metronome"); };

    // The engine allows 20-100%; the toggle is what silences the click.
    clickVolume.setSliderStyle (juce::Slider::LinearHorizontal);
    clickVolume.setRange (20.0, 100.0, 1.0);
    clickVolume.setTextValueSuffix ("%");
    clickVolume.setValue (edit.getClickTrackVolume() * 100.0, juce::dontSendNotification);
    clickVolume.onValueChange = [this] { edit.clickTrackGain = (float) clickVolume.getValue() / 100.0f; edit.markAsChanged(); };

    for (auto* c : std::initializer_list<juce::Component*> { &playButton, &recordButton, &loopButton, &punchButton, &overdubButton, &captureButton, &position,
                                                             &bpm, &tapButton, &metre, &metronome, &countButton, &clickVolume })
        addAndMakeVisible (c);

    lookAndFeelChanged();
    refresh();
}

TransportBar::~TransportBar()
{
    watcher.remove (*this);
    closeRest();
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
    // Each control as wide as its text needs (the token sizes are minimums), in one row. Without room for all, some wait in
    // the popover behind the last button.
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto fit = [&] (TextStyle style, std::initializer_list<juce::String> texts, int minimum)
    {
        auto w = minimum;
        for (const auto& text : texts)
            w = std::max (w, ThemeText::fitWidth (t, style, text));
        return w;
    };
    const auto button = [&] (const juce::Button& b) { return fit (TextStyle::body, { b.getButtonText() }, t.size.button); };
    const auto icon = [&] (const juce::Button& b) { return t.partsOf ("window/icon").icon.letters ? button (b) : t.size.button; };
    auto widestMetre = t.size.button;
    for (int i = 0; i < metre.getNumItems(); ++i)
        widestMetre = std::max (widestMetre, ThemeText::fitWidth (t, TextStyle::body, metre.getItemText (i)) + 2 * t.space.m + t.space.xs);   // + the arrow

    // In the order they stand. `leaves`: which goes first when there isn't room for all (what
    // stays keeps its whole width); Play, Rec and the clock never go.
    struct Item { Parts parts; int leaves = 0; int width = 0; };
    std::vector<Item> items {
        { { { &playButton, t.partsOf ("window/icon").icon.letters ? fit (TextStyle::strong, { "Play", "Stop" }, t.size.button) : t.size.button } } },
        { { { &recordButton, icon (recordButton) } } },
        { { { &loopButton, icon (loopButton) } }, 9 },
        { { { &punchButton, icon (punchButton) } }, 5 },
        { { { &overdubButton, icon (overdubButton) } }, 3 },
        { { { &captureButton, icon (captureButton) } }, 2 } };
    if (anyPlaysCells (edit))
        items.push_back ({ { { &backButton, button (backButton) } }, 10 });
    for (auto& item : std::vector<Item> {
             { { { &position, fit (TextStyle::readout, { "999.9.999   99:99.999" }, t.size.fieldWide) } } },
             { { { &bpm, fit (TextStyle::readout, { "999.00 BPM" }, t.size.field) } }, 8 },
             { { { &tapButton, button (tapButton) } }, 6 },
             { { { &metre, widestMetre } }, 4 },
             { { { &metronome, icon (metronome) }, { &countButton, t.size.row } }, 7 },
             { { { &clickVolume, t.size.button + clickVolume.getTextBoxWidth() } }, 1 } })
        items.push_back (std::move (item));

    std::vector<std::pair<int, int>> asked;
    for (auto& item : items)
    {
        for (const auto& [c, w] : item.parts)
            item.width += w + (item.width > 0 ? t.space.m : 0);
        asked.push_back ({ item.width, item.leaves });
    }
    const auto stays = whatFits (asked, getWidth(), t.space.m, t.size.row);

    closeRest();   // it shows what didn't fit before
    rest.clear();
    auto area = getLocalBounds().withSizeKeepingCentre (getWidth(), t.size.row);
    for (size_t i = 0; i < items.size(); ++i)
    {
        if (! stays[i])
            rest.push_back (items[i].parts);
        for (const auto& [c, w] : items[i].parts)
        {
            if (! stays[i])
            {
                if (c->getParentComponent() == this)
                    c->setVisible (false);
                continue;
            }
            if (c->getParentComponent() != this || ! c->isVisible())   // back from the popover, or from being left out
                addAndMakeVisible (c);
            c->setBounds (area.removeFromLeft (w));
            area.removeFromLeft (t.space.m);
        }
    }
    more.setVisible (! rest.empty());
    more.setBounds (area.removeFromLeft (t.size.row));
}

/** What the bar has no room for, in a popover: the controls themselves, back in the bar when it closes. */
void TransportBar::showRest()
{
    struct Rest final : juce::Component
    {
        Rest (TransportBar& b) : bar (&b)
        {
            const auto& t = ThemeLookAndFeel::theme (*this);
            int width = 0, y = t.space.s;
            for (const auto& parts : b.rest)
            {
                int x = t.space.s;
                for (const auto& [c, w] : parts)
                {
                    addAndMakeVisible (c);
                    c->setBounds (x, y, w, t.size.row);
                    x += w + t.space.s;
                }
                y += t.size.row + t.space.s;
                width = std::max (width, x);
            }
            setSize (width, y);
        }
        ~Rest() override
        {
            removeAllChildren();
            if (bar != nullptr)
            {
                bar->popover = nullptr;
                bar->addBack();
                bar->resized();
            }
        }
        juce::Component::SafePointer<TransportBar> bar;
    };
    popover = &juce::CallOutBox::launchAsynchronously (std::make_unique<Rest> (*this), more.getScreenBounds(), nullptr);
    ThemeLookAndFeel::setZone (*popover, Zone::transport);
}

void TransportBar::closeRest()
{
    if (popover != nullptr)
        popover->exitModalState (0);
}

void TransportBar::addBack()
{
    for (const auto& parts : rest)
        for (const auto& [c, w] : parts)
            addChildComponent (c);
}

void TransportBar::lookAndFeelChanged()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    playButton.setColour (juce::TextButton::textColourOffId, t.roles.statePlay);
    recordButton.setColour (juce::TextButton::textColourOffId, t.roles.stateRecord);
    recordButton.setColour (juce::TextButton::textColourOnId, t.roles.stateRecord);
    loopButton.setColour (juce::TextButton::textColourOnId, t.roles.accent);
    metronome.setColour (juce::TextButton::textColourOnId, t.roles.accent);
    countButton.setColour (juce::TextButton::textColourOnId, t.roles.accent);
    backButton.setColour (juce::TextButton::textColourOffId, t.roles.accent);
    punchButton.setColour (juce::TextButton::textColourOnId, t.roles.stateRecord);
    overdubButton.setColour (juce::TextButton::textColourOnId, t.roles.stateRecord);
    // The clock's digits in its screen's own text colour, where the screen has one.
    position.setColour (juce::Label::textColourId, textColour (t, t.material (MaterialRole::screen, "transport/position"), t.roles.textPrimary));
    clickVolume.setTextBoxStyle (juce::Slider::TextBoxRight, false, ThemeText::fitWidth (t, TextStyle::readout, "100%"), t.size.row);
    resized();
    repaint();
}

void TransportBar::refresh()
{
    const bool playing = transport.isPlaying();
    playButton.setButtonText (playing ? "Stop" : "Play");
    playButton.setIcon (playing ? "stop" : "play");
    playButton.setToggleState (playing, juce::dontSendNotification);
    recordButton.setToggleState (edit.getTransport().isRecording(), juce::dontSendNotification);
    loopButton.setToggleState (edit.getTransport().looping.get(), juce::dontSendNotification);
    punchButton.setToggleState (edit.recordingPunchInOut.get(), juce::dontSendNotification);
    overdubButton.setToggleState (actions.isTicked ("transport.recordAdds"), juce::dontSendNotification);
    if (const auto cells = anyPlaysCells (edit); cells != playedCells)
    {
        playedCells = cells;
        backButton.setVisible (false);
        resized();
    }
    metronome.setToggleState (edit.clickTrackEnabled.get(), juce::dontSendNotification);   // the palette may change it
    position.setText (formatPosition (edit, edit.getTransport().getPosition()), juce::dontSendNotification);
    // Tempo and signature move time under the clips, so not while recording (timeline.md, as the ruler).
    const auto timeEditable = ! isAnythingRecording (edit);
    captureButton.setEnabled (timeEditable);
    if (const auto taps = transport.tapCount (juce::Time::getMillisecondCounterHiRes() / 1000.0); taps != shownTaps)
    {
        shownTaps = taps;
        tapButton.setButtonText (taps > 0 && taps < TapTempo::enough ? juce::String (taps) : juce::String ("Tap"));
    }
    showCountInState();
    for (auto* c : std::initializer_list<juce::Component*> { &bpm, &tapButton, &metre })
        if (c->isEnabled() != timeEditable)
            c->setEnabled (timeEditable);
    if (! bpm.isMouseButtonDown() && ! bpm.hasKeyboardFocus (true))   // not while you're changing it
        bpm.setValue (tempoAt (edit, edit.getTransport().getPosition()), juce::dontSendNotification);
    showSignature();
}

void TransportBar::applyTimeSignature()
{
    const auto id = metre.getSelectedId();
    if (id == 0)
        return;
    edit.getUndoManager().beginNewTransaction();
    setSignatureAt (edit, edit.getTransport().getPosition(), id % 100, id > 100 ? 8 : 4);
}

void TransportBar::showSignature()
{
    // The signature at the playhead. New ones are x/4 (timeline.md decision 5); a song from before 9.3 in 6/8 lists
    // the eighths too, until it's changed.
    if (metre.isPopupActive())
        return;
    const auto& sig = signatureChangeAt (edit, edit.getTransport().getPosition());
    const auto eighths = sig.denominator.get() == 8;
    if (const auto items = eighths ? 32 : 16; metre.getNumItems() != items)
    {
        metre.clear (juce::dontSendNotification);
        for (const auto denominator : { 4, 8 })
            for (int n = 1; n <= 16 && (denominator == 4 || eighths); ++n)
                metre.addItem (juce::String (n) + "/" + juce::String (denominator), n + (denominator == 8 ? 100 : 0));
    }
    metre.setSelectedId (sig.numerator.get() + (eighths ? 100 : 0), juce::dontSendNotification);
}

void TransportBar::showCountInState()
{
    const auto bars = (int) edit.getCountInMode();
    const auto text = bars == (int) te::Edit::CountIn::none ? juce::String (juce::CharPointer_UTF8 ("\xe2\x96\xbe"))
                                                            : juce::String (bars == (int) te::Edit::CountIn::oneBar ? 1 : 2);
    if (countButton.getButtonText() != text)
        countButton.setButtonText (text);
    countButton.setToggleState (bars != (int) te::Edit::CountIn::none, juce::dontSendNotification);
}

void TransportBar::showCountIn()
{
    juce::PopupMenu menu;   // DRAFT wording
    for (const auto& [mode, name] : { std::pair (te::Edit::CountIn::none, "No count-in"), std::pair (te::Edit::CountIn::oneBar, "Count-in 1 bar"),
                                      std::pair (te::Edit::CountIn::twoBar, "Count-in 2 bars") })
        menu.addItem (name, true, edit.getCountInMode() == mode, [this, self = juce::Component::SafePointer<TransportBar> (this), mode = mode]
        {
            if (self == nullptr)
                return;
            edit.setCountInMode (mode);   // the app keeps it, for every song
            showCountInState();
        });
    styleMenu::show (std::move (menu));
}
} // namespace wwd
