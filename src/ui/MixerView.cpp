#include "MixerView.h"
#include "RackHead.h"
#include "engine/Bounce.h"
#include "DragFeel.h"
#include "engine/RowChannels.h"
#include "engine/Modulation.h"
#include "ColourMenu.h"
#include "TrackMenus.h"
#include "Panel.h"
#include "theme/ThemeText.h"
#include "theme/TrackMark.h"
#include "StyleMenu.h"
#include "ui/theme/Elements.h"
#include "ui/theme/Icons.h"
#include "ui/theme/PostEffect.h"
#include "Knob.h"
#include "LevelMeter.h"
#include "engine/Automation.h"
#include "StatusBar.h"
#include "engine/LoudnessMeter.h"
#include "engine/Song.h"

namespace wwd
{
//==============================================================================
/** The track's Volume & Pan level as a vertical fader: −∞ … +6 dB with unity marked. Drag (Ctrl for fine moves),
    wheel, double-click for 0 dB; right-click for MIDI learn. Each move is one undo step. */
class MixerView::Fader final : public juce::Component,
                                public juce::SettableTooltipClient
{
public:
    explicit Fader (te::AutomatableParameter& p) : param (&p), gesture (p), spot (p)
    {
        addChildComponent (spot);
        tagElement (*this, "mixer/strip/fader");
        setTooltip ("Volume. Drag, " + commandKey() + "-drag for fine moves, double-click for 0 dB, right-click to modulate it, learn MIDI or show its automation.");
        refresh();
    }

    void resized() override { spot.setBounds (getLocalBounds()); }

    void refresh()
    {
        spot.refresh();
        if (isMouseButtonDown())
            return;
        const auto now = baseNormalised (*param);
        if (const bool nowAutomated = isAutomated (*param); now != position || nowAutomated != automated)
        {
            position = now;
            automated = nowAutomated;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto travel = travelArea();
        const auto centreX = (float) getWidth() * 0.5f;
        const auto lw = (float) t.line;

        // The groove, and a tick at unity across it.
        const auto& fader = t.parts.fader;
        const auto groove = juce::Rectangle<float> (fader.width > 0.0f ? fader.width : (float) t.size.sliderTrack, travel.getHeight())
                                .withCentre ({ centreX, travel.getCentreY() });
        PaintContext grooveCtx { t, this };
        grooveCtx.outline = juce::Colours::transparentBlack;
        paintArt (g, *this, Post::Kind::controls, groove, [&] (juce::Graphics& art)
        {
            paintMaterial (art, groove, t.material (fader.track), grooveCtx);
        });
        g.setColour (t.roles.textFaint);
        g.fillRect (juce::Rectangle<float> ((float) getWidth(), lw).withCentre ({ centreX, yFor (unity()) }));

        // The cap, with a line at its centre that reads the level.
        const auto cap = capBounds();
        PaintContext capCtx { t, this };
        capCtx.outline = t.roles.edge;
        paintMaterial (g, cap, t.material (isMouseButtonDown() ? MaterialRole::active : MaterialRole::raised, "mixer/strip/fader"),
                       capCtx, (float) t.radius.s);
        g.setColour (t.roles.textPrimary);
        g.fillRect (juce::Rectangle<float> (cap.getWidth() - 2.0f * (float) t.space.xs, lw).withCentre (cap.getCentre()));
        if (automated)
            paintAutomatedMark (g, t, getLocalBounds().toFloat());
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
        {
            showParameterMenu (*param);
            return;
        }
        begin();
        lastY = (float) e.position.y;
        repaint();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            return;
        const auto scale = e.mods.isCommandDown() ? 0.1f : 1.0f;   // DRAFT fine-move ratio
        const auto y = (float) e.position.y;
        position = juce::jlimit (0.0f, 1.0f, position + (lastY - y) / travelArea().getHeight() * scale);
        lastY = y;
        setAll();
        repaint();
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            return;
        end();
        repaint();
    }

    /** The other selected tracks' faders, which move by as many dB as this one. */
    std::function<juce::Array<te::AutomatableParameter*>()> others;

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (! e.mods.isPopupMenu())
            moveTo (unity());
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        if (e.mods.isAnyMouseButtonDown())
            return;
        wheelTurn.next (param->getEdit());
        moveTo (juce::jlimit (0.0f, 1.0f, position + wheel.deltaY * (e.mods.isCommandDown() ? 0.01f : 0.1f)), false);
    }

    void mouseExit (const juce::MouseEvent&) override
    {
        wheelTurn.end();
    }

private:
    te::AutomatableParameter::Ptr param;
    ParameterGesture gesture;
    WheelTurn wheelTurn;
    MapSpot spot;
    float position = 0.0f, lastY = 0.0f;
    bool automated = false;   // shows the automation mark

    struct Follower { std::unique_ptr<ParameterGesture> gesture; float fromDb; };
    std::vector<Follower> followers;
    float fromDb = 0.0f;

    void begin (bool newStep = true)
    {
        gesture.begin (newStep);
        fromDb = te::volumeFaderPositionToDB (position);
        followers.clear();
        if (others != nullptr)
            for (auto* other : others())
            {
                followers.push_back ({ std::make_unique<ParameterGesture> (*other), te::volumeFaderPositionToDB (baseNormalised (*other)) });
                followers.back().gesture->begin (newStep);
            }
    }

    void setAll()
    {
        gesture.set (position);
        const auto by = te::volumeFaderPositionToDB (position) - fromDb;
        for (auto& f : followers)
            f.gesture->set (juce::jlimit (0.0f, 1.0f, te::decibelsToVolumeFaderPosition (f.fromDb + by)));
    }

    void end()
    {
        gesture.end();
        for (auto& f : followers)
            f.gesture->end();
        followers.clear();
    }

    static float unity() { return te::decibelsToVolumeFaderPosition (0.0f); }

    void moveTo (float newPosition, bool newStep = true)
    {
        begin (newStep);   // with the other selected tracks', as a drag
        position = newPosition;
        setAll();
        end();
        repaint();
    }

    /** Where the cap's centre line travels: the full height less half a cap at each end. */
    juce::Rectangle<float> travelArea() const
    {
        const auto capHeight = (float) ThemeLookAndFeel::theme (*this).size.toggle;
        return getLocalBounds().toFloat().reduced (0.0f, capHeight * 0.5f);
    }

    float yFor (float pos) const { return travelArea().getBottom() - pos * travelArea().getHeight(); }

    juce::Rectangle<float> capBounds() const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        return juce::Rectangle<float> ((float) t.size.knob, (float) t.size.toggle).withCentre ({ (float) getWidth() * 0.5f, yFor (position) });
    }
};

//==============================================================================
/** One send on a strip: the bus it feeds, its level, and Pre (lit) / post. Right-click: the level's parameter menu, and Remove send. */
class MixerView::SendRow final : public juce::Component
{
public:
    explicit SendRow (te::AuxSendPlugin& s) : send (&s), gesture (*s.gain), spot (*s.gain)
    {
        bus.setInterceptsMouseClicks (false, false);
        ThemeLookAndFeel::setTextStyle (bus, TextStyle::small);
        bus.setBorderSize ({});   // the row is narrow: every pixel goes to the bus name
        level.setRange (0.0, 1.0);
        level.setDoubleClickReturnValue (true, te::decibelsToVolumeFaderPosition (0.0f));
        level.setWantsKeyboardFocus (false);
        level.editOf = [this] { return &send->edit; };
        level.onDragStart = [this] { gesture.begin (! level.wheeling()); };
        level.onValueChange = [this] { gesture.set ((float) level.getValue()); };
        level.onDragEnd = [this] { gesture.end(); };
        level.onMenu = [this] { showMenu(); };
        pre.setTooltip ("Pre-fader (lit) or post-fader");
        pre.setWantsKeyboardFocus (false);
        pre.onClick = [this] { setPreFader (*send, ! isPreFader (*send)); };
        for (auto* c : std::initializer_list<juce::Component*> { &bus, &level, &pre })
            addAndMakeVisible (c);
        addChildComponent (spot);
        lookAndFeelChanged();
        refresh();
    }

    te::AuxSendPlugin& getSend() { return *send; }

    void refresh()
    {
        spot.refresh();
        if (auto* target = busOf (*send))
            bus.setText (target->getName(), juce::dontSendNotification);
        if (! level.isMouseButtonDown())
            level.setValue (baseNormalised (*send->gain), juce::dontSendNotification);
        level.setTooltip (formatDb (te::volumeFaderPositionToDB (baseValue (*send->gain))) + " dB");
        pre.setToggleState (isPreFader (*send), juce::dontSendNotification);
    }

    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        auto area = getLocalBounds();
        pre.setBounds (area.removeFromRight (t.size.toggle));
        level.setBounds (area.removeFromRight (t.size.row));
        bus.setBounds (area);
        spot.setBounds (getLocalBounds().withTrimmedRight (pre.getWidth()));
    }

    void lookAndFeelChanged() override
    {
        const auto& r = ThemeLookAndFeel::theme (*this).roles;
        bus.setColour (juce::Label::textColourId, r.textMuted);
        pre.setColour (juce::TextButton::textColourOnId, r.accent);
        resized();
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            showMenu();
    }

private:
    juce::ReferenceCountedObjectPtr<te::AuxSendPlugin> send;
    ParameterGesture gesture;
    MapSpot spot;
    juce::Label bus;
    Dial level;
    juce::TextButton pre { "P" };

    void showMenu()
    {
        juce::PopupMenu remove;
        remove.addItem ("Remove send", [s = send] { removeDevice (*s); });   // the strip drops this row on its next poll
        showParameterMenu (*send->gain, std::move (remove));   // the level's Show automation and MIDI learn, as any knob
    }
};

//==============================================================================
/** A part's heading on a strip: a fold mark, its name, a few words at the right, and + if the part takes more. */
class MixerView::PartHead final : public juce::Component,
                                  public juce::SettableTooltipClient
{
public:
    PartHead (const juce::String& n, bool adds) : name (n), hasAdd (adds) {}

    std::function<void()> onFold;
    std::function<void (juce::Component& from)> onAdd;

    void set (bool open, const juce::String& text, const juce::String& shownName = {}, bool canAdd = true)
    {
        const auto now = std::tuple { open, text, shownName.isEmpty() ? name : shownName, canAdd };
        if (std::exchange (state, now) != now)
            repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto& [open, text, title, canAdd] = state;
        auto area = getLocalBounds().toFloat();
        const auto quiet = textColour (t, t.material (MaterialRole::card, "mixer/strip"), isMouseOver() ? t.roles.textPrimary : t.roles.textMuted);
        paintChevron (g, t, area.removeFromLeft ((float) t.space.m).getCentre(), open ? Chevron::down : Chevron::right, quiet);
        area.removeFromLeft ((float) t.space.xxs);
        if (hasAdd)
        {
            const auto plus = area.removeFromRight ((float) addWidth()).getCentre();
            const auto arm = (float) t.space.xs;
            g.setColour (canAdd ? quiet : t.roles.textDisabled);
            g.fillRect (juce::Rectangle<float> (2.0f * arm, (float) t.line).withCentre (plus));
            g.fillRect (juce::Rectangle<float> ((float) t.line, 2.0f * arm).withCentre (plus));
        }
        g.setColour (quiet);
        // On a narrow strip the name goes before the words.
        if (const auto words = ThemeText::width (t, TextStyle::small, text) + 1.0f; text.isNotEmpty() && words + ThemeText::width (t, TextStyle::small, title) + (float) t.space.xxs <= area.getWidth())
            ThemeText::draw (g, t, TextStyle::small, text, area.removeFromRight (words), juce::Justification::centredRight);
        ThemeText::draw (g, t, TextStyle::small, title, area, juce::Justification::centredLeft);
    }

    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() || ! contains (e.getPosition()))
            return;
        if (! hasAdd || e.x < getWidth() - addWidth())
            onFold();
        else if (std::get<3> (state))
            onAdd (*this);
    }

private:
    const juce::String name;
    const bool hasAdd;
    std::tuple<bool, juce::String, juce::String, bool> state { true, {}, {}, true };
    int addWidth() const { return ThemeLookAndFeel::theme (*this).space.m + ThemeLookAndFeel::theme (*this).space.xxs; }
};

//==============================================================================
/** The pan as a small slider, in its folded part's heading. */
class MixerView::PanLine final : public juce::Component
{
public:
    explicit PanLine (te::AutomatableParameter& p) : param (&p), gesture (p), spot (p)
    {
        slider.setSliderStyle (juce::Slider::LinearHorizontal);
        slider.setRange (0.0, 1.0);
        slider.setDoubleClickReturnValue (true, 0.5);
        slider.getProperties().set ("arcOrigin", 0.5);
        slider.setWantsKeyboardFocus (false);
        slider.editOf = [this] { return &param->getEdit(); };
        slider.onDragStart = [this] { gesture.begin (! slider.wheeling()); };
        slider.onValueChange = [this] { gesture.set ((float) slider.getValue()); };
        slider.onDragEnd = [this] { gesture.end(); };
        slider.onMenu = [this] { showParameterMenu (*param); };
        addAndMakeVisible (slider);
        addChildComponent (spot);
    }

    void refresh()
    {
        spot.refresh();
        if (! slider.isMouseButtonDown())
            slider.setValue (baseNormalised (*param), juce::dontSendNotification);
        if (const auto text = "Pan: " + param->valueToString (baseValue (*param)); text != slider.getTooltip())
            slider.setTooltip (text);
    }

    void resized() override
    {
        slider.setBounds (getLocalBounds());
        spot.setBounds (getLocalBounds());
    }

private:
    te::AutomatableParameter::Ptr param;
    ParameterGesture gesture;
    MapSpot spot;
    Dial slider;
};

//==============================================================================
/** One track's strip, top to bottom: colour bar and name (B for a bus), output, inserts, sends, pan, M and S, the
    fader beside its meter, the fader's level, and the latency its devices add (when any). The Main strip has
    the name, inserts, loudness, fader, meter and readouts. Devices dragged onto it land among its inserts. Click to select; double-click the name to rename, right-click it for its
    colour. */
class MixerView::Strip final : public juce::Component,
                               public juce::DragAndDropTarget
{
public:
    Strip (MixerView& v, te::Track& t)
        : view (v), track (&t), isMain (t.isMasterTrack()), inserts (t, v.insertHost), fader (*faderOf (t)->volParam), meter (*meterOf (t), "mixer/strip/meter")
    {
        tagElement (*this, "mixer/strip");
        name.setJustificationType (juce::Justification::centred);
        name.setInterceptsMouseClicks (false, false);
        name.setEditable (false, ! isMain);
        if (! isMain)
            name.setTooltip ("Double-click to rename, right-click for its colour.");
        name.onTextChange = [this] { rename (*track, name.getText()); };
        ThemeLookAndFeel::setTextStyle (level, TextStyle::readout);
        ThemeLookAndFeel::setTextStyle (latency, TextStyle::small);
        for (auto* label : { &level, &latency })
        {
            label->setJustificationType (juce::Justification::centred);
            label->setInterceptsMouseClicks (false, false);
        }

        for (auto* c : std::initializer_list<juce::Component*> { &name, &insertHead, &insertView, &fader, &meter, &level, &latency, &insertEdge, &secondEdge })
            addAndMakeVisible (c);
        insertView.setViewedComponent (&inserts, false);
        insertView.setScrollBarsShown (false, false, true, false);
        insertHead.setTooltip ("The track's devices, in the order the sound passes them. Click to fold them on every strip");
        insertHead.onFold = [this] { fold (view.parts.inserts, view.shown.inserts >= 0); };
        insertHead.onAdd = [this] (juce::Component& from) { view.insertHost.add (*track, from); };
        insertEdge.setStacked (true);
        insertEdge.onDrag = [this] (int y) { size (view.parts.inserts, y - insertHead.getBottom(), InsertList::rowHeight (ThemeLookAndFeel::theme (*this))); };
        secondEdge.setStacked (true);

        if (! isMain)
        {
            output.setWantsKeyboardFocus (false);
            output.onChange = [this]
            {
                const auto index = output.getSelectedItemIndex();
                setOutput (audioTrack(), index > 0 ? outputChoices[index - 1] : nullptr);
            };
            sendHead.onFold = [this] { fold (view.parts.sends, view.shown.sends >= 0); };
            sendHead.onAdd = [this] (juce::Component&) { showSendMenu(); };
            sendView.setViewedComponent (&sendList, false);
            sendView.setScrollBarsShown (false, false, true, false);
            panHead.setTooltip ("Left or right. Click to fold it to a small slider on every strip");
            panHead.onFold = [this] { fold (view.parts.pan, view.shown.pan); };
            secondEdge.onDrag = [this] (int y) { size (view.parts.sends, y - sendHead.getBottom(), ThemeLookAndFeel::theme (*this).size.row); };
            panEdge.setStacked (true);
            panEdge.onDrag = [this] (int y) { foldTo (view.parts.pan, y - panHead.getBottom() > panHeight() / 2, view.shown.pan); };
            output.setTooltip ("Output: where this track's sound goes, Main or a bus.");
            sendHead.setTooltip ("Copies of this track to buses: + adds one. Click to fold them on every strip");
            mute.setTooltip ("Mute");
            solo.setTooltip ("Solo: hear only soloed tracks.");
            addAndMakeVisible (output);
            pan = std::make_unique<Knob> (*faderOf (t)->panParam, " ");   // its part's heading names it
            panLine = std::make_unique<PanLine> (*faderOf (t)->panParam);
            for (auto* c : std::initializer_list<juce::Component*> { &sendHead, &sendView, &panHead, pan.get(), panLine.get(), &panEdge })
                addAndMakeVisible (c);
            mute.onClick = [this] { toggleTogether (view.selection.tracksFor (*track), *track, isMuted, toggleMute); };
            solo.onClick = [this] { toggleTogether (view.selection.tracksFor (*track), *track, isSoloed, toggleSolo); };
            for (auto* b : { &mute, &solo })
            {
                b->setWantsKeyboardFocus (false);   // Space and R stay transport shortcuts
                addAndMakeVisible (b);
            }
        }
        if (isMain)
        {
            const char* captions[] = { "Now", "3 s", "Song", "Avg" };   // DRAFT plain labels
            const char* tips[] = { "Loudness right now (last 0.4 s), in LUFS", "Loudness over the last 3 seconds, in LUFS",
                                   "Loudness of everything played since Reset, in LUFS", "Average level over the last 0.3 s (RMS), in dBFS" };
            for (size_t i = 0; i < loudness.size(); ++i)
            {
                auto& row = loudness[i];
                row.caption.setText (captions[i], juce::dontSendNotification);
                ThemeLookAndFeel::setTextStyle (row.caption, TextStyle::small);
                ThemeLookAndFeel::setTextStyle (row.value, TextStyle::readout);
                row.value.setJustificationType (juce::Justification::centredRight);
                for (auto* label : { &row.caption, &row.value })
                {
                    label->setInterceptsMouseClicks (false, false);
                    label->setBorderSize ({});
                    label->setTooltip (tips[i]);
                    addAndMakeVisible (label);
                }
            }
            loudnessHead.setTooltip ("How loud the song is. Click to fold it to the whole song's loudness, in LUFS");
            loudnessHead.onFold = [this] { fold (view.parts.loudness, loudnessOpen); };
            secondEdge.onDrag = [this] (int y) { foldTo (view.parts.loudness, y - loudnessHead.getBottom() > loudnessHeight() / 2, loudnessOpen); };
            addAndMakeVisible (loudnessHead);
            resetLoudness.setWantsKeyboardFocus (false);
            resetLoudness.setTooltip ("Start integrated loudness afresh");
            resetLoudness.onClick = [this] { loudnessOf (track->edit)->resetReadings(); };
            addAndMakeVisible (resetLoudness);
        }
        fader.others = [this]
        {
            juce::Array<te::AutomatableParameter*> params;
            if (! isMain)
                for (auto* other : view.selection.tracksFor (*track))
                    if (other != track.get() && ! other->isMasterTrack() && faderOf (*other) != nullptr)
                        params.add (faderOf (*other)->volParam.get());
            return params;
        };
        addMouseListener (this, true);   // a click anywhere on the strip, controls included, selects its track
        lookAndFeelChanged();
        refresh();   // MixerView::songChanged, which builds strips, reads their routing next
    }

    ~Strip() override { removeMouseListener (this); }

    te::Track& getTrack() { return *track; }
    static int panHeight (const Theme& t) { return t.size.knob + t.size.row - t.space.s; }

    int sendCount() const { return (int) sendRows.size(); }
    int insertCount() const { return inserts.count(); }
    bool hasLatency() const { return latency.getText().isNotEmpty(); }
    juce::Rectangle<int> faderBounds() const { return fader.getBounds(); }

    /** What a track's strip holds whatever its parts do, but for the fader: the headings among it (as resized() stacks them). */
    static int fixedHeight (const Theme& t, bool withLatency)
    {
        return 2 * containerInset (t, t.material (MaterialRole::card, "mixer/strip")) + 4 * t.size.row + 7 * t.space.xs
               + (withLatency ? 4 : 3) * InsertList::rowHeight (t);
    }
    static int leastFader (const Theme& t)  { return 2 * t.size.row; }
    static int wantedFader (const Theme& t) { return t.size.fader + t.size.toggle; }   // its travel, and half a cap at each end

    /** The inserts, the output and the sends: they walk the song, so only when it changes. */
    void songChanged()
    {
        if (inserts.songChanged())
            view.countParts();   // the list's length, and every strip's room for the longest
        refreshHeads();
        if (! isMain)
            refreshRouting();
    }

    //==============================================================================
    bool isInterestedInDragSource (const SourceDetails& d) override { return DeviceDrag::trackOf (track->edit, d.description) != nullptr; }
    void itemDragMove (const SourceDetails& d) override
    {
        if (const auto at = insertView.getLocalPoint (this, d.localPosition); insertView.getLocalBounds().contains (at))
            insertView.autoScroll (at.x, at.y, InsertList::rowHeight (ThemeLookAndFeel::theme (*this)), ThemeLookAndFeel::theme (*this).space.xs);
        const auto lands = inserts.dragOver (d.description, listY (d));
        if (std::exchange (dropLands, lands) != lands)
            repaint();
    }
    void itemDragExit (const SourceDetails&) override { dragGone(); }
    void itemDropped (const SourceDetails& d) override
    {
        const auto y = listY (d);
        dragGone();
        inserts.drop (d.description, y);
    }

    /** Every frame: the values. */
    void refresh()
    {
        if (! name.isBeingEdited())
            name.setText (displayName (*track), juce::dontSendNotification);
        mute.setToggleState (isMuted (*track), juce::dontSendNotification);
        solo.setToggleState (isSoloed (*track), juce::dontSendNotification);
        solo.setColour (juce::TextButton::textColourOffId, isSoloSafe (*track) ? ThemeLookAndFeel::theme (*this).roles.accent : ThemeLookAndFeel::theme (*this).roles.textPrimary);
        level.setText (formatDb (te::volumeFaderPositionToDB (baseValue (*faderOf (*track)->volParam))), juce::dontSendNotification);
        const auto seconds = trackLatency (*track);   // what this track's devices add; delay compensation evens it out
        latency.setText (seconds > 0.0 ? "+" + formatMs (seconds) : juce::String(), juce::dontSendNotification);
        if (isMain)
        {
            refreshLoudness();
            if (hasLatency() != (latency.getHeight() > 0))
                resized();
        }
        for (auto& row : sendRows)
            row->refresh();
        if (pan != nullptr)
            view.shown.pan ? pan->refresh() : panLine->refresh();
        fader.refresh();
        meter.showInput (isMain ? nullptr : unmonitoredInputLevel (audioTrack()));
        meter.refresh();
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto bounds = getLocalBounds().toFloat();
        const auto& card = t.material (MaterialRole::card, "mixer/strip");
        paintMaterial (g, bounds, card, { t, this });
        paintDivider (g, *this, t, bounds, Side::right);

        paintTrackMark (g, *this, t, t.parts.track.mark, bounds.withTrimmedRight ((float) t.line), materialRadius (card, bounds), name.getBounds().toFloat(),
                        isMain ? t.roles.accent : t.trackColour (colourIndex (*track)), Side::top);

        if (isBus (*track))
        {
            g.setColour (t.roles.textMuted);
            ThemeText::draw (g, t, TextStyle::small, isGroup (*track) ? (isFolded (*track) ? "G+" : "G") : "B", name.getBounds().withX (name.getX() - t.size.toggle).withWidth (t.size.toggle).toFloat(), juce::Justification::centred);
        }

        // The output picker shows where it goes in that bus's colour.
        if (auto* dest = isMain ? nullptr : outputOf (audioTrack()))
        {
            g.setColour (t.trackColour (colourIndex (*dest)));
            g.fillRect (output.getBounds().withY (output.getBottom()).withHeight (t.space.xxs));
        }
    }

    void paintOverChildren (juce::Graphics& g) override
    {
        if (! view.isSelected (*track) && ! dropLands)   // where a dragged device would land, too
            return;
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto bounds = getLocalBounds().toFloat();
        paintSelection (g, t, bounds, materialRadius (t.material (MaterialRole::card, "mixer/strip"), bounds));
    }

    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        // Clear of the card's corners, outline and bevel, as a panel's content is.
        auto area = getLocalBounds().withTrimmedRight (t.line).reduced (containerInset (t, t.material (MaterialRole::card, "mixer/strip")));
        auto nameRow = area.removeFromTop (t.size.row);
        if (isBus (*track))
            nameRow.removeFromLeft (t.size.toggle);   // room for the B
        name.setBounds (nameRow);
        area.removeFromTop (t.space.xs);
        if (! isMain)
        {
            output.setBounds (area.removeFromTop (t.size.row));
            area.removeFromTop (t.space.xs);
        }

        // Every strip gives a part the same room, so what's below lines up across them.
        const auto slim = InsertList::rowHeight (t);
        const auto list = [&] (PartHead& head, juce::Viewport& window, juce::Component& rows, PartEdge& edge, int shownRows, int count, int rowHeight)
        {
            head.setBounds (area.removeFromTop (slim));
            window.setVisible (shownRows > 0);
            window.setBounds (area.removeFromTop (std::max (0, shownRows) * rowHeight));
            rows.setSize (window.getWidth(), std::max (window.getHeight(), count * rowHeight));
            placeEdge (edge, area.removeFromTop (t.space.xs));
        };
        list (insertHead, insertView, inserts, insertEdge, view.shown.inserts, inserts.count(), slim);

        if (! isMain)
        {
            list (sendHead, sendView, sendList, secondEdge, view.shown.sends, (int) sendRows.size(), t.size.row);
            for (int i = 0; i < (int) sendRows.size(); ++i)
                sendRows[(size_t) i]->setBounds (0, i * t.size.row, sendList.getWidth(), t.size.row);

            auto panRow = area.removeFromTop (slim);
            pan->setVisible (view.shown.pan);
            panLine->setVisible (! view.shown.pan);
            if (view.shown.pan)
                pan->setBounds (panRow.getUnion (area.removeFromTop (panHeight())));   // the heading stands where its name would
            else
                panLine->setBounds (panRow.removeFromRight (panRow.getWidth() / 2));
            panHead.setBounds (panRow);
            panHead.toFront (false);
            placeEdge (panEdge, area.removeFromTop (t.space.xs));
            auto buttons = area.removeFromTop (t.size.row).withSizeKeepingCentre (2 * t.size.toggle + t.space.xs, t.size.row);
            mute.setBounds (buttons.removeFromLeft (t.size.toggle));
            solo.setBounds (buttons.removeFromRight (t.size.toggle));
            area.removeFromTop (t.space.xs);
        }
        else
        {
            loudnessHead.setBounds (area.removeFromTop (slim));
            // It folds by itself only while the fader has under half its length.
            const auto forFader = area.getHeight() - loudnessHeight() - 2 * t.space.xs - t.size.row - (hasLatency() ? slim : 0);
            loudnessOpen = ! view.parts.loudness.folded && forFader >= (view.parts.loudness.kept ? leastFader (t) : t.size.fader / 2 + t.size.toggle);
            for (auto& row : loudness)
            {
                row.caption.setVisible (loudnessOpen);
                row.value.setVisible (loudnessOpen);
                if (! loudnessOpen)
                    continue;
                auto line = area.removeFromTop (slim);
                row.caption.setBounds (line.removeFromLeft (t.size.toggle + t.space.s));
                row.value.setBounds (line);
            }
            resetLoudness.setVisible (loudnessOpen);
            if (loudnessOpen)
            {
                area.removeFromTop (t.space.xs);
                resetLoudness.setBounds (area.removeFromTop (t.size.row));
            }
            placeEdge (secondEdge, area.removeFromTop (t.space.xs));
        }
        refreshHeads();

        // The fader takes what's left above the level, and the latency while there is any.
        latency.setBounds (area.removeFromBottom ((isMain ? hasLatency() : view.anyLatency) ? slim : 0));
        level.setBounds (area.removeFromBottom (t.size.row));
        area.removeFromBottom (t.space.xs);
        auto faderRow = area;
        const auto width = t.size.knob + t.space.xs + meter.widthNeeded();
        faderRow = faderRow.withSizeKeepingCentre (width, faderRow.getHeight());
        fader.setBounds (faderRow.removeFromLeft (t.size.knob));
        meter.setBounds (faderRow.removeFromRight (meter.widthNeeded()));
    }

    void lookAndFeelChanged() override
    {
        const auto& r = ThemeLookAndFeel::theme (*this).roles;
        name.setColour (juce::Label::textColourId, r.textPrimary);
        level.setColour (juce::Label::textColourId, r.textMuted);
        latency.setColour (juce::Label::textColourId, r.textMuted);
        for (auto& row : loudness)
        {
            row.caption.setColour (juce::Label::textColourId, r.textMuted);
            row.value.setColour (juce::Label::textColourId, r.textPrimary);
        }
        mute.setColour (juce::TextButton::textColourOnId, r.stateWarning);
        solo.setColour (juce::TextButton::textColourOnId, r.accent);
        resized();
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        // A press on a control keeps several selected, as it's for all of them.
        if (e.eventComponent != this || isMain)
        {
            if (! view.isSelected (*track))
                view.selection.selectTrack (track.get());
            view.selection.dropTrackPick();   // the control is what was clicked, so Delete isn't for the track
        }
        else if (! clickTrack (view.selection, *track, e.mods))
        {
            view.selection.selectTrack (track.get());
            view.selection.pickTracks();
        }
        if (! isMain && e.mods.isPopupMenu() && e.eventComponent == this && name.getBounds().contains (e.getPosition()))
            showTrackMenu();
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (! isMain && e.eventComponent == this && name.getBounds().contains (e.getPosition()))
            name.showEditor();
    }

private:
    MixerView& view;
    te::Track::Ptr track;
    const bool isMain;
    juce::Label name, level, latency;
    juce::ComboBox output;
    juce::Array<te::AudioTrack*> outputChoices;   // the buses after "Main", as the picker lists them
    juce::StringArray outputNames;
    std::vector<std::unique_ptr<SendRow>> sendRows;
    PartHead insertHead { "Inserts", true }, sendHead { "Sends", true }, panHead { "Pan", false }, loudnessHead { "Loudness", false };
    InsertList inserts;
    juce::Viewport insertView, sendView;
    juce::Component sendList;
    PartEdge insertEdge, secondEdge, panEdge;   // under each part; the second's is the sends', or Main's loudness
    std::unique_ptr<PanLine> panLine;
    bool canSend = false, loudnessOpen = true, dropLands = false;
    struct LoudnessRow { juce::Label caption, value; };
    std::array<LoudnessRow, 4> loudness;   // Main only: momentary, short-term, integrated, RMS
    juce::TextButton resetLoudness { "Reset" };
    std::unique_ptr<Knob> pan;
    IconButton mute { "mute", "M" }, solo { "solo", "S" };
    Fader fader;
    LevelMeter meter;

    /** The pan knob and its value, under the heading that stands for its name. */
    int panHeight() const { return panHeight (ThemeLookAndFeel::theme (*this)); }
    int loudnessHeight() const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        return (int) loudness.size() * InsertList::rowHeight (t) + t.space.xs + t.size.row;
    }

    void placeEdge (PartEdge& edge, juce::Rectangle<int> gap)
    {
        edge.setBounds (gap.expanded (0, ThemeLookAndFeel::theme (*this).line));
        edge.toFront (false);
    }

    void fold (MixerParts::Part& part, bool shut)
    {
        part.fold (shut);
        view.partsChanged();
    }
    void foldTo (MixerParts::Part& part, bool open, bool isOpen)
    {
        if (open != isOpen)
            fold (part, ! open);
    }
    void size (MixerParts::Part& part, int height, int rowHeight)
    {
        const auto before = part;
        part.size (juce::jlimit (0, MixerParts::mostRows, juce::roundToInt ((float) height / (float) rowHeight)));
        if (! (part == before))
            view.partsChanged();
    }

    /** The parts' headings: how many there are, where some don't show. */
    void refreshHeads()
    {
        const auto countOf = [] (int count, int shownRows) { return count > std::max (0, shownRows) ? juce::String (count) : juce::String(); };
        insertHead.set (view.shown.inserts >= 0, countOf (inserts.count(), view.shown.inserts), isFrozen (*track) ? "Frozen" : juce::String(), ! isFrozen (*track));
        sendHead.set (view.shown.sends >= 0, countOf ((int) sendRows.size(), view.shown.sends), {}, canSend);
        panHead.set (view.shown.pan, {});
    }

    /** Where a drag is among the inserts; anywhere else on the strip is below them all. */
    int listY (const SourceDetails& d) const
    {
        const auto overThem = insertView.isVisible() && d.localPosition.y >= insertView.getY() && d.localPosition.y < insertView.getBottom();
        return overThem ? inserts.getLocalPoint (this, d.localPosition).y : inserts.getHeight();
    }
    void dragGone()
    {
        inserts.dragGone();
        if (std::exchange (dropLands, false))
            repaint();
    }

    te::AudioTrack& audioTrack() { return static_cast<te::AudioTrack&> (*track); }   // every strip but Main's

    /** Follows the output and the sends, whoever changed them. */
    void refreshRouting()
    {
        outputChoices = busesFor (*track);   // also the send choices, less the buses already sent to
        juce::StringArray names { "Main" };
        for (auto* bus : outputChoices)
            names.add (bus->getName());
        if (names != outputNames)   // don't disturb an open picker
        {
            outputNames = names;
            output.clear (juce::dontSendNotification);
            output.addItemList (names, 1);
        }
        output.setSelectedItemIndex (outputChoices.indexOf (outputOf (audioTrack())) + 1, juce::dontSendNotification);
        canSend = ! unsentBuses().isEmpty();   // outputChoices is fresh: unsentBuses reuses it

        const auto sends = ownSendsOf (*track);
        if (sends.size() != (int) sendRows.size()
            || ! std::equal (sendRows.begin(), sendRows.end(), sends.begin(), [] (auto& r, auto* s) { return &r->getSend() == s; }))
        {
            sendRows.clear();
            for (auto* send : sends)
                sendList.addAndMakeVisible (*sendRows.emplace_back (std::make_unique<SendRow> (*send)));
            view.countParts();   // every strip makes room for the most sends
        }
        refreshHeads();
    }

    /** Main's loudness box. The mixer's timer has just updated the meter. */
    void refreshLoudness()
    {
        const auto r = loudnessOf (track->edit)->getReadings();
        const float values[] = { r.momentary, r.shortTerm, r.integrated, r.rms };
        for (size_t i = 0; i < loudness.size(); ++i)
            loudness[i].value.setText (values[i] <= LoudnessMeterPlugin::Readings::none ? juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x94"))
                                                                                         : juce::String (values[i], 1),
                                       juce::dontSendNotification);
        loudnessHead.set (loudnessOpen, loudnessOpen ? juce::String() : loudness[2].value.getText(), loudnessOpen ? juce::String() : "LUFS");
    }

    /** The buses this track may send to and doesn't yet (from the last refresh's outputChoices). */
    juce::Array<te::AudioTrack*> unsentBuses()
    {
        auto buses = outputChoices;
        for (auto* send : sendsOf (*track))
            buses.removeFirstMatchingValue (busOf (*send));
        return buses;
    }

    void showSendMenu()
    {
        juce::PopupMenu menu;
        for (auto* bus : unsentBuses())
            menu.addItem (bus->getName(), [t = track, b = te::AudioTrack::Ptr (bus)] { wwd::addSend (*t, *b); });
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (sendHead));
    }

    void showTrackMenu()
    {
        juce::PopupMenu menu;
        addOrganiseItems (menu, view.actions, nullptr, view.selection, *track, ThemeLookAndFeel::theme (*this));
        if (isGroup (*track))
            view.actions.addTo (menu, "track.fold", nullptr);
        view.actions.addTo (menu, "track.duplicate", nullptr);
        view.actions.addTo (menu, "track.duplicateEmpty", nullptr);
        view.actions.addTo (menu, "track.delete", nullptr);
        styleMenu::show (std::move (menu));
    }
};

//==============================================================================
MixerView::MixerView (te::Edit& e, AppPropertyStorage& s, Selection& sel, SongWatcher& w, Actions& a)
    : edit (e), storage (s), selection (sel), watcher (w), actions (a)
{
    viewport.setViewedComponent (&content, false);
    viewport.setScrollBarsShown (false, true);
    addAndMakeVisible (viewport);
    mainStrip = std::make_unique<Strip> (*this, mainTrack (edit));
    addAndMakeVisible (*mainStrip);
    handle ("edit.delete", [this] { actions.run ("track.delete", nullptr); }, [this] { return selection.areTracksPicked() && actions.isEnabled ("track.delete", nullptr); });
    makeProperties (*this, describe(), &storage, actions, *this, true);
    selection.addChangeListener (this);
    watcher.add (*this);
    songChanged();
}

MixerView::~MixerView()
{
    watcher.remove (*this);
    selection.removeChangeListener (this);
}

void MixerView::changeListenerCallback (juce::ChangeBroadcaster*)
{
    for (auto& strip : strips)
        strip->repaint();
    mainStrip->repaint();
    refreshProperties();
}

void MixerView::songChanged()
{
    auto tracks = te::getAudioTracks (edit);
    tracks.removeIf ([] (te::AudioTrack* track) { return isHiddenByFold (*track); });
    if ((int) strips.size() != tracks.size()
        || ! std::equal (strips.begin(), strips.end(), tracks.begin(), [] (auto& s, auto* t) { return &s->getTrack() == t; }))
    {
        strips.clear();
        for (auto* track : tracks)
            content.addAndMakeVisible (*strips.emplace_back (std::make_unique<Strip> (*this, *track)));
        stripEdges.clear();
        for (int i = 1; i <= tracks.size(); ++i)
        {
            auto& edge = *stripEdges.emplace_back (std::make_unique<PartEdge>());
            edge.onDrag = [this, i] (int x) { setStripWidth (std::max (1, (x + ThemeLookAndFeel::theme (*this).space.xs) / i)); };
            content.addAndMakeVisible (edge);
        }
        countParts();
        resized();
    }
    for (auto& strip : strips)
        strip->songChanged();
    mainStrip->songChanged();
    refreshProperties();
    frame();
}

/** Counts what the fullest strip has; every strip makes room for that. */
void MixerView::countParts()
{
    int inserts = mainStrip->insertCount(), sends = 0;
    for (auto& strip : strips)
    {
        inserts = std::max (inserts, strip->insertCount());
        sends = std::max (sends, strip->sendCount());
    }
    mostInserts = inserts;
    mostSends = sends;
    resized();
}

void MixerView::partsChanged()
{
    resized();
    refreshProperties();
    if (onInnerLayoutChanged != nullptr)
        onInnerLayoutChanged();
}

void MixerView::setStripWidth (int width)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    storage.setStripWidth (width > 0 ? juce::jlimit (t.size.stripWidthMin, t.size.stripWidthMax, width) : 0);
    resized();
    refreshProperties();
}

juce::String MixerView::innerLayout() const
{
    const auto beside = PropertiesBeside::innerLayout();
    const auto ours = parts.toVar();
    if (ours.isVoid())
        return beside;
    auto all = juce::JSON::parse (beside);
    if (! all.isObject())
        all = juce::var (new juce::DynamicObject());
    all.getDynamicObject()->setProperty ("parts", ours);
    return juce::JSON::toString (all, true);
}

void MixerView::setInnerLayout (const juce::String& text)
{
    parts = MixerParts::fromVar (juce::JSON::parse (text)["parts"]);
    PropertiesBeside::setInnerLayout (text);
    resized();
}

void MixerView::frame()
{
    if (! isShowing())
        return;   // the song keeps the values; nothing to draw
    for (auto& strip : strips)
        strip->refresh();
    mainStrip->refresh();
    if (const auto any = std::any_of (strips.begin(), strips.end(), [] (auto& s) { return s->hasLatency(); }); std::exchange (anyLatency, any) != any)
        resized();
}

void MixerView::addPanelMenu (juce::PopupMenu& menu)
{
    for (const auto* id : { "track.newAudio", "track.newMidi", "track.newBeat", "track.newBus" })
        actions.addTo (menu, id, nullptr);
    menu.addSeparator();
    PropertiesBeside::addPanelMenu (menu);
}

juce::Point<int> MixerView::minimumContent() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    return { t.size.stripWidth + t.size.stripWidthMin,
             Strip::fixedHeight (t, true) + InsertList::rowHeight (t) + Strip::leastFader (t) + viewport.getScrollBarThickness() };
}

void MixerView::resized()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto area = getLocalBounds();
    auto mainArea = area.removeFromRight (t.size.stripWidth);   // Main keeps the theme's width: its loudness box needs it
    if (area.getWidth() < t.size.stripWidthMin)
        mainArea = mainArea.getUnion (std::exchange (area, {}));   // no room for a whole strip: Main alone (Mastering)
    viewport.setBounds (area);

    // The user's width, or the theme's until they set one.
    const auto chosen = storage.getStripWidth (0);
    const auto width = juce::jlimit (t.size.stripWidthMin, t.size.stripWidthMax, chosen > 0 ? chosen : t.size.stripWidth);

    // Strips fill the height; the scrollbar appears below them only when they don't fit across.
    const auto across = (int) strips.size() * width;
    const auto height = area.getHeight() - (across > area.getWidth() ? viewport.getScrollBarThickness() : 0);
    const auto forParts = height - Strip::fixedHeight (t, anyLatency);
    shown = parts.shownIn ({ mostInserts, mostSends, InsertList::rowHeight (t), t.size.row, Strip::panHeight (t),
                                      forParts - Strip::wantedFader (t), forParts - Strip::leastFader (t) });
    const auto place = [] (Strip& strip, juce::Rectangle<int> bounds)
    {
        const auto resizes = strip.getWidth() != bounds.getWidth() || strip.getHeight() != bounds.getHeight();
        strip.setBounds (bounds);
        if (! resizes)
            strip.resized();   // its parts, or what's in them, may have changed
    };
    place (*mainStrip, mainArea);
    int x = 0;
    for (size_t i = 0; i < strips.size(); ++i)
    {
        place (*strips[i], { x, 0, width, height });
        x += width;
        stripEdges[i]->setBounds (x - t.space.xs, 0, t.space.xs, height);
        stripEdges[i]->toFront (false);
    }
    content.setSize (x, height);
}

void MixerView::lookAndFeelChanged()
{
    resized();
}
} // namespace wwd
