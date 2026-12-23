#include "MixerView.h"
#include "ColourMenu.h"
#include "TrackMenus.h"
#include "Panel.h"
#include "theme/ThemeText.h"
#include "StyleMenu.h"
#include "ui/theme/Elements.h"
#include "ui/theme/PostEffect.h"
#include "Knob.h"
#include "engine/Automation.h"
#include "StatusBar.h"
#include "engine/LoudnessMeter.h"
#include "engine/Song.h"

namespace wwd
{
namespace
{
// Meter ballistics (DRAFT).
constexpr float meterFloorDb = -60.0f;     // the bottom of the scale
constexpr float meterHotDb = -12.0f;       // green below, amber above
constexpr float meterFallDbPerSecond = 24.0f;
constexpr double peakHoldSeconds = 1.5;


float meterProportion (float dB)
{
    return juce::jlimit (0.0f, 1.0f, (dB - meterFloorDb) / -meterFloorDb);
}
} // namespace

//==============================================================================
/** The track's Volume & Pan level as a vertical fader: −∞ … +6 dB with unity marked. Drag (Ctrl for fine moves),
    wheel, double-click for 0 dB; right-click for MIDI learn. Each move is one undo step. */
class MixerView::Fader final : public juce::Component,
                                public juce::SettableTooltipClient
{
public:
    explicit Fader (te::AutomatableParameter& p) : param (&p), gesture (p)
    {
        tagElement (*this, "mixer/strip/fader");
        setTooltip ("Volume. Drag, Ctrl-drag for fine moves, double-click for 0 dB, right-click to learn MIDI or show its automation.");
        refresh();
    }

    void refresh()
    {
        if (isMouseButtonDown())
            return;
        const auto now = param->getCurrentNormalisedValue();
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
        moveTo (juce::jlimit (0.0f, 1.0f, position + wheel.deltaY * (e.mods.isCommandDown() ? 0.01f : 0.1f)));
    }

private:
    te::AutomatableParameter::Ptr param;
    ParameterGesture gesture;
    float position = 0.0f, lastY = 0.0f;
    bool automated = false;   // shows the automation mark

    struct Follower { std::unique_ptr<ParameterGesture> gesture; float fromDb; };
    std::vector<Follower> followers;
    float fromDb = 0.0f;

    void begin()
    {
        gesture.begin();
        fromDb = te::volumeFaderPositionToDB (position);
        followers.clear();
        if (others != nullptr)
            for (auto* other : others())
            {
                followers.push_back ({ std::make_unique<ParameterGesture> (*other), te::volumeFaderPositionToDB (other->getCurrentNormalisedValue()) });
                followers.back().gesture->begin();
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

    void moveTo (float newPosition)
    {
        position = newPosition;
        gesture.set (position);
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
/** A stereo peak meter after the fader (or, while an armed track isn't monitored, its input): green, amber above
    −12 dBFS, red at 0 dBFS, a peak-hold line, and a clip light on top that stays lit until the meter is clicked. */
class MixerView::Meter final : public juce::Component,
                               public juce::SettableTooltipClient
{
public:
    explicit Meter (te::LevelMeterPlugin& p) : plugin (&p)
    {
        tagElement (*this, "mixer/strip/meter");
        setTooltip ("Level. Click to clear the red clip light.");
        listen (&plugin->measurer);
    }
    ~Meter() override { listen (nullptr); }

    /** Reads `input` instead of the track's own level, or the track again for nullptr. */
    void showInput (te::LevelMeasurer* input)
    {
        if (auto* wanted = input != nullptr ? input : &plugin->measurer; wanted != source.get())
            listen (wanted);
    }

    void refresh()
    {
        const auto now = juce::Time::getMillisecondCounterHiRes() / 1000.0;
        const auto elapsed = (float) std::min (0.1, now - lastRefresh);
        lastRefresh = now;

        const auto mono = client.getNumChannelsUsed() < 2;
        const auto before = std::tuple (channels, clipped);
        for (int ch = 0; ch < 2; ++ch)
        {
            auto& c = channels[(size_t) ch];
            const auto peak = client.getAndClearAudioLevel (mono ? 0 : ch).dB;
            c.level = std::max (peak, c.level - meterFallDbPerSecond * elapsed);
            if (peak >= c.hold || now - c.holdSince > peakHoldSeconds)
            {
                c.hold = c.level;
                c.holdSince = now;
            }
            clipped = clipped || peak >= 0.0f;
        }
        if (std::tuple (channels, clipped) != before)
            repaint();
    }

    void paint (juce::Graphics& g) override
    {
        paintArt (g, *this, Post::Kind::meters, getLocalBounds().toFloat(), [this] (juce::Graphics& art) { paintMeter (art); });
    }

    void paintMeter (juce::Graphics& g) const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        auto area = getLocalBounds().toFloat();
        // The wells are inset surfaces in the meter's shape; the clip light fills its well red.
        const auto& part = t.partsOf ("mixer/strip/meter").meter;
        PaintContext well { t, this };
        well.outline = juce::Colours::transparentBlack;
        if (clipped)
            well.fill = ThemeColour (t.roles.meterClip);
        paintMaterial (g, area.removeFromTop ((float) t.space.s), t.material (MaterialRole::inset), well, part.radius);
        well.fill.reset();
        area.removeFromTop ((float) t.space.xxs);

        for (const auto& c : channels)
        {
            auto bar = area.removeFromLeft (part.width);
            area.removeFromLeft ((float) t.space.xxs);
            paintMaterial (g, bar, t.material (MaterialRole::inset), well, part.radius);

            const auto heightAt = [&] (float dB) { return bar.getHeight() * meterProportion (dB); };
            const auto level = heightAt (c.level);
            const auto bottom = bar.getBottom();
            const auto fill = [&] (juce::Colour colour, float from, float to)
            {
                if (level > from)
                {
                    g.setColour (colour);
                    g.fillRect (bar.getX(), bottom - std::min (level, to), bar.getWidth(), std::min (level, to) - from);
                }
            };
            fill (t.roles.meterOk, 0.0f, heightAt (meterHotDb));
            fill (t.roles.meterHot, heightAt (meterHotDb), heightAt (0.0f) - (float) t.line);
            fill (t.roles.meterClip, heightAt (0.0f) - (float) t.line, bar.getHeight());

            if (c.hold > meterFloorDb)
            {
                g.setColour (t.roles.meterPeakHold);
                g.fillRect (bar.getX(), bottom - heightAt (c.hold), bar.getWidth(), (float) t.line);
            }
        }
    }

    void mouseDown (const juce::MouseEvent&) override
    {
        clipped = false;
        repaint();
    }

    int widthNeeded() const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        return 2 * (int) std::ceil (t.partsOf ("mixer/strip/meter").meter.width) + t.space.xxs;
    }

private:
    struct Channel
    {
        float level = silenceDb, hold = silenceDb;
        double holdSince = 0.0;
        bool operator== (const Channel&) const = default;
    };

    juce::ReferenceCountedObjectPtr<te::LevelMeterPlugin> plugin;
    juce::WeakReference<te::LevelMeasurer> source;   // an input's measurer can go with its device
    te::LevelMeasurer::Client client;

    void listen (te::LevelMeasurer* measurer)
    {
        if (source != nullptr)
            source->removeClient (client);
        source = measurer;
        if (measurer != nullptr)
            measurer->addClient (client);
        client.reset();
    }
    std::array<Channel, 2> channels;
    bool clipped = false;
    double lastRefresh = juce::Time::getMillisecondCounterHiRes() / 1000.0;
};

//==============================================================================
/** One send on a strip: the bus it feeds, its level, and Pre (lit) / post. Right-click: the level's parameter menu, and Remove send. */
class MixerView::SendRow final : public juce::Component
{
public:
    explicit SendRow (te::AuxSendPlugin& s) : send (&s), gesture (*s.gain)
    {
        bus.setInterceptsMouseClicks (false, false);
        ThemeLookAndFeel::setTextStyle (bus, TextStyle::small);
        bus.setBorderSize ({});   // the row is narrow: every pixel goes to the bus name
        level.setRange (0.0, 1.0);
        level.setDoubleClickReturnValue (true, te::decibelsToVolumeFaderPosition (0.0f));
        level.setWantsKeyboardFocus (false);
        level.onDragStart = [this] { gesture.begin(); };
        level.onValueChange = [this] { gesture.set ((float) level.getValue()); };
        level.onDragEnd = [this] { gesture.end(); };
        level.onMenu = [this] { showMenu(); };
        pre.setTooltip ("Pre-fader (lit) or post-fader");
        pre.setWantsKeyboardFocus (false);
        pre.onClick = [this] { setPreFader (*send, ! isPreFader (*send)); };
        for (auto* c : std::initializer_list<juce::Component*> { &bus, &level, &pre })
            addAndMakeVisible (c);
        lookAndFeelChanged();
        refresh();
    }

    te::AuxSendPlugin& getSend() { return *send; }

    void refresh()
    {
        if (auto* target = busOf (*send))
            bus.setText (target->getName(), juce::dontSendNotification);
        if (! level.isMouseButtonDown())
            level.setValue (send->gain->getCurrentNormalisedValue(), juce::dontSendNotification);
        level.setTooltip (formatDb (send->getGainDb()) + " dB");
        pre.setToggleState (isPreFader (*send), juce::dontSendNotification);
    }

    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        auto area = getLocalBounds();
        pre.setBounds (area.removeFromRight (t.size.toggle));
        level.setBounds (area.removeFromRight (t.size.row));
        bus.setBounds (area);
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
/** One track's strip, top to bottom: colour bar and name (B for a bus), output, sends and + Send, pan, M and S, the
    fader beside its meter, the fader's level, and the latency its devices add (when any). The Main strip has only
    the name, fader, meter and readouts. Click to select; double-click the name to rename, right-click it for its
    colour. */
class MixerView::Strip final : public juce::Component
{
public:
    Strip (MixerView& v, te::Track& t)
        : view (v), track (&t), isMain (t.isMasterTrack()), fader (*faderOf (t)->volParam), meter (*meterOf (t))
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

        for (auto* c : std::initializer_list<juce::Component*> { &name, &fader, &meter, &level, &latency })
            addAndMakeVisible (c);

        if (! isMain)
        {
            output.setWantsKeyboardFocus (false);
            output.onChange = [this]
            {
                const auto index = output.getSelectedItemIndex();
                setOutput (audioTrack(), index > 0 ? outputChoices[index - 1] : nullptr);
            };
            addSend.setWantsKeyboardFocus (false);
            addSend.onClick = [this] { showSendMenu(); };
            output.setTooltip ("Output: where this track's sound goes, Main or a bus.");
            addSend.setTooltip ("Send a copy of this track to a bus as well.");
            mute.setTooltip ("Mute");
            solo.setTooltip ("Solo: hear only soloed tracks.");
            addAndMakeVisible (output);
            addAndMakeVisible (addSend);
            pan = std::make_unique<Knob> (*faderOf (t)->panParam);
            addAndMakeVisible (*pan);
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

    int sendCount() const { return (int) sendRows.size(); }
    /** Room for `n` sends, the most any strip has, so every strip's pan, buttons and fader sit at the same height. */
    void setSendSlots (int n)
    {
        if (std::exchange (sendSlots, n) != n)
            resized();
    }

    /** The output and the sends: they walk the routing graph, so only when the song changes. */
    void songChanged()
    {
        if (! isMain)
            refreshRouting();
    }

    /** Every frame: the values. */
    void refresh()
    {
        if (! name.isBeingEdited())
            name.setText (displayName (*track), juce::dontSendNotification);
        mute.setToggleState (isMuted (*track), juce::dontSendNotification);
        solo.setToggleState (isSoloed (*track), juce::dontSendNotification);
        solo.setColour (juce::TextButton::textColourOffId, isSoloSafe (*track) ? ThemeLookAndFeel::theme (*this).roles.accent : ThemeLookAndFeel::theme (*this).roles.textPrimary);
        level.setText (formatDb (faderOf (*track)->getVolumeDb()), juce::dontSendNotification);
        const auto seconds = trackLatency (*track);   // what this track's devices add; delay compensation evens it out
        latency.setText (seconds > 0.0 ? "+" + formatMs (seconds) : juce::String(), juce::dontSendNotification);
        if (isMain)
            refreshLoudness();
        for (auto& row : sendRows)
            row->refresh();
        if (pan != nullptr)
            pan->refresh();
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

        // The track's mark across the top, inside the strip's corners.
        if (const auto& mark = t.parts.track.mark; mark.show)
        {
            const juce::Graphics::ScopedSaveState clip (g);
            clipToShape (g, bounds, materialRadius (card, bounds));
            const auto colour = isMain ? t.roles.accent : t.trackColour (colourIndex (*track));
            const auto bar = getLocalBounds().withHeight (t.space.xs).withTrimmedRight (t.line).toFloat();
            paintGlow (g, bar, 0.0f, colour, mark.glow);
            g.setColour (colour);
            g.fillRect (bar);
        }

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
        if (! view.isSelected (*track))
            return;
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto bounds = getLocalBounds().toFloat();
        paintSelection (g, t, bounds, materialRadius (t.material (MaterialRole::card, "mixer/strip"), bounds));
    }

    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        // Clear of the card's corners, outline and bevel, as a panel's content is.
        auto area = getLocalBounds().withTrimmedRight (t.line).reduced (Panel::insetsFor (t, t.material (MaterialRole::card, "mixer/strip")));
        auto nameRow = area.removeFromTop (t.size.row);
        if (isBus (*track))
            nameRow.removeFromLeft (t.size.toggle);   // room for the B
        name.setBounds (nameRow);
        area.removeFromTop (t.space.s);

        if (! isMain)
        {
            output.setBounds (area.removeFromTop (t.size.row));
            area.removeFromTop (t.space.s);
            for (auto& row : sendRows)
                row->setBounds (area.removeFromTop (t.size.row));
            area.removeFromTop (t.size.row * std::max (0, sendSlots - (int) sendRows.size()));   // rows below line up across strips
            addSend.setBounds (area.removeFromTop (t.size.row));
            area.removeFromTop (t.space.s);
            pan->setBounds (area.removeFromTop (knobHeight()));
            area.removeFromTop (t.space.s);
            auto buttons = area.removeFromTop (t.size.row).withSizeKeepingCentre (2 * t.size.toggle + t.space.xs, t.size.row);
            mute.setBounds (buttons.removeFromLeft (t.size.toggle));
            solo.setBounds (buttons.removeFromRight (t.size.toggle));
            area.removeFromTop (t.space.s);
        }
        else
        {
            for (auto& row : loudness)
            {
                auto line = area.removeFromTop (t.size.row - t.space.s);
                row.caption.setBounds (line.removeFromLeft (t.size.toggle + t.space.s));
                row.value.setBounds (line);
            }
            area.removeFromTop (t.space.xs);
            resetLoudness.setBounds (area.removeFromTop (t.size.row));
            area.removeFromTop (t.space.s);
        }

        // The fader takes what's left above the level and latency readouts, up to its full travel (size.fader).
        latency.setBounds (area.removeFromBottom (t.size.row));
        level.setBounds (area.removeFromBottom (t.size.row));
        area.removeFromBottom (t.space.s);
        auto faderRow = area.removeFromTop (std::min (area.getHeight(), t.size.fader));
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
        if (e.eventComponent != this || e.mods.isPopupMenu() || isMain)
        {
            if (! view.isSelected (*track))
                view.selection.selectTrack (track.get());
        }
        else if (! clickTrack (view.selection, *track, e.mods))
        {
            view.selection.selectTrack (track.get());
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
    int sendSlots = 0;
    juce::TextButton addSend { "+ Send" };
    struct LoudnessRow { juce::Label caption, value; };
    std::array<LoudnessRow, 4> loudness;   // Main only: momentary, short-term, integrated, RMS
    juce::TextButton resetLoudness { "Reset" };
    std::unique_ptr<Knob> pan;
    juce::TextButton mute { "M" }, solo { "S" };
    Fader fader;
    Meter meter;

    int knobHeight() const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        return t.size.knob + 2 * (t.size.row - t.space.s);   // the same cell as a device card's knob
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
        addSend.setEnabled (! unsentBuses().isEmpty());   // outputChoices is fresh: unsentBuses reuses it

        const auto sends = sendsOf (*track);
        if (sends.size() != (int) sendRows.size()
            || ! std::equal (sendRows.begin(), sendRows.end(), sends.begin(), [] (auto& r, auto* s) { return &r->getSend() == s; }))
        {
            sendRows.clear();
            for (auto* send : sends)
                addAndMakeVisible (*sendRows.emplace_back (std::make_unique<SendRow> (*send)));
            resized();
            view.resized();   // every strip makes room for the most sends
        }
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
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (addSend));
    }

    void showTrackMenu()
    {
        juce::PopupMenu menu;
        addOrganiseItems (menu, view.actions, nullptr, view.selection, *track, ThemeLookAndFeel::theme (*this));
        if (isGroup (*track))
            view.actions.addTo (menu, "track.fold", nullptr);
        view.actions.addTo (menu, "track.delete", nullptr);
        styleMenu::show (std::move (menu));
    }
};

//==============================================================================
MixerView::MixerView (te::Edit& e, AppPropertyStorage& s, Selection& sel, SongWatcher& w, Actions& a)
    : edit (e), storage (s), selection (sel), watcher (w), actions (a)
{
    zoom.setSliderStyle (juce::Slider::LinearHorizontal);
    zoom.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    zoom.setWantsKeyboardFocus (false);
    zoom.setTooltip ("Strip width");
    zoom.onValueChange = [this]
    {
        storage.setStripWidth ((int) zoom.getValue());
        resized();
    };
    addAndMakeVisible (zoom);
    viewport.setViewedComponent (&content, false);
    viewport.setScrollBarsShown (false, true);
    addAndMakeVisible (viewport);
    mainStrip = std::make_unique<Strip> (*this, mainTrack (edit));
    addAndMakeVisible (*mainStrip);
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
        resized();
    }
    for (auto& strip : strips)
        strip->songChanged();
    frame();
}

void MixerView::frame()
{
    if (! isShowing())
        return;   // the song keeps the values; nothing to draw
    for (auto& strip : strips)
        strip->refresh();
    mainStrip->refresh();
}

void MixerView::resized()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto area = getLocalBounds();
    mainStrip->setBounds (area.removeFromRight (t.size.stripWidth));   // Main keeps the theme's width: its loudness box needs it
    auto zoomRow = area.removeFromBottom (t.size.row);
    zoom.setBounds (zoomRow.withWidth (t.size.fieldWide).reduced (t.space.m, 0));
    viewport.setBounds (area);

    // The user's width from the zoom bar, or the theme's until they move it.
    zoom.setRange (t.size.stripWidthMin, t.size.stripWidthMax, 1.0);
    const auto width = juce::jlimit (t.size.stripWidthMin, t.size.stripWidthMax, storage.getStripWidth (t.size.stripWidth));
    zoom.setValue (width, juce::dontSendNotification);

    // Strips fill the height; the scrollbar appears below them only when they don't fit across.
    const auto across = (int) strips.size() * width;
    const auto height = area.getHeight() - (across > area.getWidth() ? viewport.getScrollBarThickness() : 0);
    int sends = 0;
    for (auto& strip : strips)
        sends = std::max (sends, strip->sendCount());
    int x = 0;
    for (auto& strip : strips)
    {
        strip->setSendSlots (sends);
        strip->setBounds (x, 0, width, height);
        x += width;
    }
    content.setSize (x, height);
}

void MixerView::lookAndFeelChanged()
{
    resized();
}
} // namespace wwd
