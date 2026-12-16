#include "ArrangementView.h"
#include "engine/Clips.h"
#include "engine/MidiFiles.h"
#include "theme/ThemeText.h"
#include "StyleMenu.h"
#include "StatusBar.h"
#include "engine/Beat.h"
#include "engine/Devices.h"
#include "engine/Mixer.h"
#include "engine/Sampler.h"
#include "engine/Transport.h"
#include "engine/Automation.h"
#include "theme/PostEffect.h"
#include "theme/RenderCaches.h"

namespace wwd
{
namespace
{
/** Read, Touch, Latch and Write for a track, its own ticked (automation.md "Recording automation"). */
juce::PopupMenu modeMenu (te::Track& track)
{
    juce::PopupMenu menu;
    using enum te::AutomationMode;
    for (auto mode : { read, touch, latch, write })
        menu.addItem (modeName (mode), true, modeOf (track) == mode, [t = te::Track::Ptr (&track), mode] { setMode (*t, mode); });
    return menu;
}

/** A header's A toggle (automation.md, DRAFT): click shows or hides the track's lanes, right-click picks its mode. While
    the mode writes, a dot in the record colour sits at its top right (the automated mark's size), open or not. */
class AutomationToggle final : public juce::TextButton
{
public:
    explicit AutomationToggle (te::Track& t) : juce::TextButton ("A"), track (&t)
    {
        setWantsKeyboardFocus (false);
        onClick = [this] { setLanesOpen (*track, ! lanesOpen (*track)); refresh(); };
    }

    void refresh()
    {
        setToggleState (lanesOpen (*track), juce::dontSendNotification);
        setTooltip ("Automation, " + modeName (modeOf (*track)) + ": click to show or hide this track's lanes; right-click for its mode.");
        repaint();
    }

    void lookAndFeelChanged() override
    {
        setColour (textColourOnId, ThemeLookAndFeel::theme (*this).roles.automationLine);
        juce::TextButton::lookAndFeelChanged();
    }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        juce::TextButton::paintButton (g, over, down);
        if (! writes (modeOf (*track)))
            return;
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto d = (float) t.size.knobArc * 2.0f;
        g.setColour (t.roles.stateRecord);
        g.fillEllipse (juce::Rectangle<float> (d, d).withPosition (getLocalBounds().toFloat().reduced ((float) t.space.xxs).getTopRight().translated (-d, 0.0f)));
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            return styleMenu::show (modeMenu (*track));
        juce::TextButton::mouseDown (e);
    }

private:
    te::Track::Ptr track;
};
} // namespace

/** One track's header: name, R (arm), M, S, I (monitor), A (automation lanes) and the input picker. Click to select, right-click for
    Rename / Delete. */
class ArrangementView::TrackHeader final : public juce::Component
{
public:
    TrackHeader (ArrangementView& v, te::AudioTrack& t) : view (v), track (&t)
    {
        tagElement (*this, "arrangement/track");
        name.setEditable (false, true);   // double-click renames
        name.onTextChange = [this] { rename (*track, name.getText()); };
        name.setInterceptsMouseClicks (false, true);

        arm.onClick     = [this]
        {
            clickArm (*track, juce::ModifierKeys::currentModifiers.isCommandDown());
            refreshAll();
        };
        arm.setTooltip ("Record-arm: Rec records onto this track. Click arms only this track; Ctrl-click (Cmd on a Mac) adds it to the armed ones.");
        mute.setTooltip ("Mute");
        solo.setTooltip ("Solo: hear only soloed tracks.");
        monitor.setTooltip ("Input monitoring: hear the input through the track.");
        input.setTooltip ("Input: what this track records from.");
        mute.onClick    = [this] { toggleMute (*track); };
        solo.onClick    = [this] { toggleSolo (*track); };
        monitor.onClick = [this] { setMonitoring (*track, ! isMonitoring (*track)); refresh(); };
        input.onChange  = [this] { setTrackInput (*track, input.getSelectedItemIndex()); refresh(); };

        for (auto* b : std::initializer_list<juce::Button*> { &arm, &mute, &solo, &monitor, &automation })
        {
            b->setWantsKeyboardFocus (false);   // Space and R stay transport shortcuts
            addAndMakeVisible (b);
        }

        input.setWantsKeyboardFocus (false);
        badge.setInterceptsMouseClicks (false, false);
        badge.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (name);
        addAndMakeVisible (input);
        addChildComponent (badge);
        lookAndFeelChanged();
        refresh();
    }

    te::AudioTrack& getTrack() { return *track; }

    void refresh()
    {
        if (! name.isBeingEdited())
            name.setText (track->getName(), juce::dontSendNotification);

        arm.setToggleState (isArmed (*track), juce::dontSendNotification);
        mute.setToggleState (isMuted (*track), juce::dontSendNotification);
        solo.setToggleState (isSoloed (*track), juce::dontSendNotification);
        monitor.setToggleState (isMonitoring (*track), juce::dontSendNotification);
        automation.refresh();

        if (const auto names = inputNames (*track); names != inputList)   // don't disturb an open picker
        {
            inputList = names;
            input.clear (juce::dontSendNotification);
            input.addItemList (names, 1);
        }
        input.setSelectedItemIndex (getTrackInput (*track), juce::dontSendNotification);
        arm.setEnabled (getTrackInput (*track) > 0);
        monitor.setEnabled (getTrackInput (*track) > 0);

        // A bus has no input: a B badge stands where its record controls would be. (A beat track records from the keys
        // like any MIDI track, beat.md 9.0b.)
        const auto bus = isBus (*track);
        for (auto* c : std::initializer_list<juce::Component*> { &arm, &monitor, &input })
            c->setVisible (! bus);
        badge.setVisible (bus);
        badge.setText ("B", juce::dontSendNotification);
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto bounds = getLocalBounds().toFloat();
        paintHeader (g, *this, t, bounds, "arrangement/header");
        const auto& header = t.material (t.partsOf ("arrangement/header").header.material, "arrangement/header");
        const auto radius = materialRadius (header, bounds);

        // The track's mark down the left edge: its type or its colour, inside the header's corners. A hidden mark
        // keeps its space.
        if (const auto& mark = t.partsOf ("arrangement/track").track.mark; mark.show)
        {
            const juce::Graphics::ScopedSaveState clip (g);
            clipToShape (g, bounds, radius);
            const auto bar = getLocalBounds().withTrimmedBottom (t.line).toFloat().reduced (0, mark.inset).withWidth (mark.width);
            const auto colour = ! mark.trackColour ? (playsMidi (*track) ? t.roles.trackMidi : t.roles.trackAudio)
                                                   : t.trackColour (colourIndex (*track));
            paintGlow (g, bar, mark.radius, colour, mark.glow);
            paintArt (g, *this, Post::Kind::lit, bar.withWidth (mark.width + Post::bloomReach (t.post, Post::Kind::lit)), [&] (juce::Graphics& art)
            {
                art.setColour (colour);
                art.fillRoundedRectangle (bar, mark.radius);
            });
        }

        if (view.selection.getTrack() == track.get())
            paintSelection (g, t, bounds, radius, "arrangement/header");
    }

    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        auto area = getLocalBounds().reduced (t.space.m, (getHeight() - 2 * t.size.row - t.space.xs) / 2);
        name.setBounds (area.removeFromTop (t.size.row));
        area.removeFromTop (t.space.xs);

        for (auto* b : std::initializer_list<juce::Component*> { &arm, &mute, &solo, &monitor, &automation })
        {
            b->setBounds (area.removeFromLeft (t.size.toggle));
            area.removeFromLeft (t.space.xxs);
        }

        area.removeFromLeft (t.space.xs);
        input.setBounds (area);
        badge.setBounds (arm.getBounds());
    }

    void lookAndFeelChanged() override
    {
        const auto& r = ThemeLookAndFeel::theme (*this).roles;
        arm.setColour (juce::TextButton::textColourOnId, r.stateRecord);
        mute.setColour (juce::TextButton::textColourOnId, r.stateWarning);
        solo.setColour (juce::TextButton::textColourOnId, r.accent);
        monitor.setColour (juce::TextButton::textColourOnId, r.accent);
        badge.setColour (juce::Label::textColourId, r.textMuted);
        resized();
    }

    void mouseDoubleClick (const juce::MouseEvent&) override { name.showEditor(); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        view.selection.selectTrack (track.get());
        if (! e.mods.isPopupMenu())
            return;

        // Actions on the selected track, which this click just made this one.
        juce::PopupMenu menu;
        if (arm.isVisible())
            view.actions.addTo (menu, "track.arm", &view);
        view.actions.addTo (menu, "track.showAutomation", &view);
        menu.addSubMenu ("Automation mode", modeMenu (*track));
        view.actions.addTo (menu, "track.rename", &view);
        view.actions.addTo (menu, "track.delete", &view);   // destroys this header via the edit change
        styleMenu::show (std::move (menu));
    }

    void editName() { name.showEditor(); }

private:
    ArrangementView& view;
    te::AudioTrack::Ptr track;

    /** Arming one track can disarm the others. */
    void refreshAll() { view.refreshHeaders(); }
    juce::Label name;
    juce::TextButton arm { "R" }, mute { "M" }, solo { "S" }, monitor { "I" };
    AutomationToggle automation { *track };
    juce::Label badge { {}, "B" };
    juce::ComboBox input;
    juce::StringArray inputList;
};

//==============================================================================
/** Main's header, at the bottom of the arrangement: its name and the A toggle for its lanes (automation.md). */
class ArrangementView::MainHeader final : public juce::Component
{
public:
    explicit MainHeader (te::Track& t) : track (&t)
    {
        tagElement (*this, "arrangement/track");
        name.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (name);
        addAndMakeVisible (automation);
        lookAndFeelChanged();
        refresh();
    }

    te::Track& getTrack() { return *track; }
    void refresh() { automation.refresh(); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            styleMenu::show (modeMenu (*track));
    }

    void paint (juce::Graphics& g) override
    {
        paintHeader (g, *this, ThemeLookAndFeel::theme (*this), getLocalBounds().toFloat(), "arrangement/header");
    }

    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        auto area = getLocalBounds().reduced (t.space.m, 0).withSizeKeepingCentre (getWidth() - 2 * t.space.m, t.size.row);
        automation.setBounds (area.removeFromRight (t.size.toggle));
        name.setBounds (area);
    }

    void lookAndFeelChanged() override
    {
        const auto& r = ThemeLookAndFeel::theme (*this).roles;
        name.setColour (juce::Label::textColourId, r.textPrimary);
        resized();
    }

private:
    te::Track::Ptr track;
    juce::Label name { {}, "Main" };
    AutomationToggle automation { *track };
};

//==============================================================================
/** One automation lane's header: the parameter's name (click to choose another), On (play it or not), + (another
    lane below) and x (hide it; its points stay). */
class ArrangementView::LaneHeader final : public juce::Component
{
public:
    LaneHeader (ArrangementView& v, te::Track& t, te::AutomatableParameter& p) : view (v), track (&t), param (&p)
    {
        tagElement (*this, "arrangement/header");
        name.setTooltip ("The parameter this lane shows: click to choose another.");
        name.onClick = [this] { choose(); };
        on.setClickingTogglesState (false);
        on.setTooltip ("On: the lane plays. Off: it's kept but doesn't move the parameter.");
        on.onClick = [this]
        {
            param->getEdit().getUndoManager().beginNewTransaction();
            setLaneOn (*param, ! isLaneOn (*param));
        };
        add.setTooltip ("Another lane below this one.");
        add.onClick = [this] { addLane(); };
        hide.setTooltip ("Hide this lane (its points stay and play).");
        hide.onClick = [this]
        {
            auto lanes = shownLanes (*track);
            lanes.removeFirstMatchingValue (param.get());
            setShownLanes (*track, lanes);
            if (lanes.isEmpty())
                setLanesOpen (*track, false);
        };
        for (auto* b : { &name, &on, &add, &hide })
        {
            b->setWantsKeyboardFocus (false);
            b->addMouseListener (this, false);   // a right-click anywhere on the header is the mode menu
            addAndMakeVisible (b);
        }
        lookAndFeelChanged();
        refresh();
    }

    te::Track& getTrack() { return *track; }
    te::AutomatableParameter& getParameter() { return *param; }

    void refresh()
    {
        name.setButtonText (laneName (*param));
        on.setToggleState (isLaneOn (*param), juce::dontSendNotification);
        on.setEnabled (param->hasAutomationPoints());   // On/off belongs to the points; an empty lane has none
        add.setEnabled (shownLanes (*track).size() < automatableParameters (*track).size());
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        paintHeader (g, *this, t, getLocalBounds().withTrimmedLeft (t.space.m).toFloat(), "arrangement/header");
    }

    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        auto area = getLocalBounds().withTrimmedLeft (t.space.m).reduced (t.space.m, 0).withSizeKeepingCentre (getWidth() - 3 * t.space.m, t.size.row);
        hide.setBounds (area.removeFromRight (t.size.toggle));
        area.removeFromRight (t.space.xxs);
        add.setBounds (area.removeFromRight (t.size.toggle));
        area.removeFromRight (t.space.xxs);
        on.setBounds (area.removeFromRight (t.size.toggle * 3 / 2));
        area.removeFromRight (t.space.xs);
        name.setBounds (area);
    }

    void lookAndFeelChanged() override
    {
        on.setColour (juce::TextButton::textColourOnId, ThemeLookAndFeel::theme (*this).roles.automationLine);
        resized();
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            styleMenu::show (modeMenu (*track));   // the mode is the track's, so every lane offers it
    }

    /** Buttons ignore right-clicks here: the header's mouseDown (listening to them) shows the mode menu instead. */
    struct LeftClickButton final : juce::TextButton
    {
        using juce::TextButton::TextButton;
        void mouseDown (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) juce::TextButton::mouseDown (e); }
        void mouseUp (const juce::MouseEvent& e) override   { if (! e.mods.isPopupMenu()) juce::TextButton::mouseUp (e); }
    };

private:
    ArrangementView& view;
    te::Track::Ptr track;
    te::AutomatableParameter::Ptr param;
    LeftClickButton name, on { "On" }, add { "+" }, hide { "x" };

    /** Volume, Pan and sends, then a submenu per device; a tick marks a parameter with points. */
    juce::PopupMenu chooser (std::function<void (te::AutomatableParameter&)> picked)
    {
        juce::PopupMenu menu;
        view.actions.addTo (menu, "automation.learn", &view);   // or move the control itself
        menu.addSeparator();
        std::map<te::Plugin*, juce::PopupMenu> devices;
        std::vector<te::Plugin*> order;
        for (auto* p : automatableParameters (*track))
        {
            const te::AutomatableParameter::Ptr ptr (p);
            juce::PopupMenu::Item item (p->getPlugin() != nullptr && roleOf (*p->getPlugin()) == PluginRole::device ? p->getParameterName() : laneName (*p));
            item.setTicked (p->hasAutomationPoints()).setAction ([picked, ptr] { picked (*ptr); });
            if (auto* plugin = p->getPlugin(); plugin != nullptr && roleOf (*plugin) == PluginRole::device)
            {
                if (! devices.contains (plugin))
                    order.push_back (plugin);
                devices[plugin].addItem (item);
            }
            else
            {
                menu.addItem (item);
            }
        }
        if (! order.empty())
            menu.addSeparator();
        for (auto* plugin : order)
            menu.addSubMenu (plugin->getName(), devices[plugin]);
        return menu;
    }

    void choose()
    {
        chooser ([t = track, old = param] (te::AutomatableParameter& p)
        {
            auto lanes = shownLanes (*t);
            if (lanes.contains (&p))
                return;
            lanes.set (lanes.indexOf (old.get()), &p);
            setShownLanes (*t, lanes);
        }).showMenuAsync (juce::PopupMenu::Options().withTargetComponent (name));
    }

    void addLane()
    {
        auto lanes = shownLanes (*track);
        for (auto* p : automatableParameters (*track))
            if (! lanes.contains (p))
            {
                lanes.insert (lanes.indexOf (param.get()) + 1, p);
                setShownLanes (*track, lanes);
                return;
            }
    }
};

//==============================================================================
ArrangementView::ArrangementView (te::Edit& e, Selection& s, SongWatcher& w, Actions& a, ClipClipboard& c)
    : edit (e), selection (s), watcher (w), actions (a), clipboard (c),
      timeline (e, s, w, a, *this, { [this] (double seconds) { return timeToX (seconds); },
                                     [this] (float x) { return xToTime (x); },
                                     [this] (te::TimePosition time) { return snapped (time); } })
{
    addAndMakeVisible (timeline);
    addActions();
    addAndMakeVisible (headerColumn);
    headerColumn.addAndMakeVisible (addTrack);
    addTrack.setWantsKeyboardFocus (false);
    addTrack.onClick = [this]
    {
        juce::PopupMenu menu;
        // Which instrument a MIDI track gets is a value, not an action (actions.md).
        const auto add = [this] (auto addFn)
        {
            edit.getUndoManager().beginNewTransaction();
            selection.selectTrack (addFn (edit));
        };
        actions.addTo (menu, "track.newAudio", this, "Audio track");
        juce::PopupMenu instruments;
        actions.addTo (instruments, "track.newMidi", this, "Empty");
        instruments.addSeparator();
        instruments.addItem (SamplerPlugin::getPluginName(), [add]
        {
            add ([] (te::Edit& e) { return addMidiTrack (e, e.getPluginCache().createNewPlugin (SamplerPlugin::xmlTypeName, {})); });
        });
        instruments.addSeparator();
        for (const auto& d : availableInstruments (edit.engine))
            instruments.addItem (d.name, [add, d] { add ([d] (te::Edit& e) { return addMidiTrack (e, createHosted (e, d)); }); });
        menu.addSubMenu ("MIDI track", instruments);
        actions.addTo (menu, "track.newBeat", this, "Beat track");
        actions.addTo (menu, "track.newBus", this, "Bus");
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (addTrack));
    };

    addAndMakeVisible (gridButton);
    gridButton.setWantsKeyboardFocus (false);
    gridButton.setTooltip ("Grid: what moves, trims, the loop and drops snap to. Hold Alt for free.");
    gridButton.onClick = [this] { showGridMenu(); };

    watcher.add (*this);
    selection.addChangeListener (this);
    songChanged();
}

void ArrangementView::showGridMenu()
{
    gridMenu (edit).showMenuAsync (juce::PopupMenu::Options().withTargetComponent (gridButton));
}

te::TimePosition ArrangementView::snapped (te::TimePosition time) const
{
    if (juce::ModifierKeys::getCurrentModifiersRealtime().isAltDown())
        return time;
    return snapToGrid (time, gridOf (edit), edit.tempoSequence, pixelsPerSecond, ThemeLookAndFeel::theme (*this).size.gridStep);
}

ArrangementView::~ArrangementView()
{
    selection.removeChangeListener (this);
    watcher.remove (*this);
}

void ArrangementView::changeListenerCallback (juce::ChangeBroadcaster*)
{
    for (auto& header : headers)
        header->repaint();
    repaint();
}

juce::Rectangle<int> ArrangementView::rulerArea() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    return getLocalBounds().withTrimmedLeft (t.size.trackHeader).withTrimmedTop (timeline.getHeight()).withHeight (t.size.ruler);
}

juce::Rectangle<int> ArrangementView::lanesArea() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    return getLocalBounds().withTrimmedLeft (t.size.trackHeader).withTrimmedTop (timeline.getHeight() + t.size.ruler);
}

float ArrangementView::timeToX (double seconds) const
{
    return (float) lanesArea().getX() + (float) ((seconds - viewStart) * pixelsPerSecond);
}

double ArrangementView::xToTime (float x) const
{
    return viewStart + (x - (float) lanesArea().getX()) / pixelsPerSecond;
}

int ArrangementView::trackTop (int index) const
{
    const auto y = index >= 0 && index < (int) trackTops.size() ? trackTops[(size_t) index] : tracksBottom;
    return lanesArea().getY() - scrollY + y;
}

te::AudioTrack* ArrangementView::trackAt (int y) const
{
    for (const auto& r : rows)
        if (r.lane == nullptr && y >= rowTop (r) && y < rowTop (r) + r.height)
            return dynamic_cast<te::AudioTrack*> (r.track.get());   // Main's row: none
    return nullptr;
}

void ArrangementView::layoutRows()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    rows.clear();
    trackTops.clear();
    int y = 0;
    const auto addRows = [&] (te::Track& track, int height)
    {
        rows.push_back ({ &track, {}, y, height });
        y += height;
        if (lanesOpen (track))
            for (auto* lane : shownLanes (track))
            {
                rows.push_back ({ &track, lane, y, t.size.automationLane });
                y += t.size.automationLane;
            }
    };
    for (auto* track : te::getAudioTracks (edit))
    {
        trackTops.push_back (y);
        addRows (*track, t.size.track);
    }
    tracksBottom = y;
    if (auto* main = edit.getMasterTrack())
        addRows (*main, t.size.row + 2 * t.space.s);
    rowsBottom = y;
}

const ArrangementView::Row* ArrangementView::laneAt (int y) const
{
    for (const auto& r : rows)
        if (r.lane != nullptr && y >= rowTop (r) && y < rowTop (r) + r.height)
            return &r;
    return nullptr;
}

juce::Rectangle<int> ArrangementView::laneArea (const Row& r) const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    return juce::Rectangle<int> (lanesArea().getX(), rowTop (r), lanesArea().getWidth(), r.height).reduced (0, t.space.s);
}

float ArrangementView::laneY (const Row& r, float laneValue) const
{
    const auto area = laneArea (r).toFloat();
    return area.getBottom() - laneValue * area.getHeight();
}

float ArrangementView::laneValueAt (const Row& r, float y) const
{
    const auto area = laneArea (r).toFloat();
    return juce::jlimit (0.0f, 1.0f, (area.getBottom() - y) / std::max (1.0f, area.getHeight()));
}

int ArrangementView::pointAt (const Row& r, juce::Point<int> p) const
{
    const auto reach = (float) ThemeLookAndFeel::theme (*this).size.fadeHandle;
    const auto points = pointsOf (*r.lane);
    for (int i = (int) points.size(); --i >= 0;)
        if (juce::Point<float> (timeToX (points[(size_t) i].time.inSeconds()), laneY (r, toLane (*r.lane, points[(size_t) i].value)))
                .getDistanceFrom (p.toFloat()) <= reach)
            return i;
    return -1;
}

int ArrangementView::segmentAt (const Row& r, juce::Point<int> p) const
{
    auto& curve = r.lane->getCurve();
    const auto time = te::TimePosition::fromSeconds (xToTime ((float) p.x));
    const auto index = curve.indexBefore (time);
    if (index < 0 || index + 1 >= curve.getNumPoints())
        return -1;
    const auto y = laneY (r, toLane (*r.lane, curve.getValueAt (time)));
    return std::abs (y - (float) p.y) <= (float) ThemeLookAndFeel::theme (*this).size.edgeGrab ? index : -1;
}

juce::Rectangle<int> ArrangementView::clipBounds (te::Clip& clip, int trackIndex) const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto pos = clip.getPosition();
    const auto x1 = juce::roundToInt (timeToX (pos.getStart().inSeconds()));
    const auto x2 = juce::roundToInt (timeToX (pos.getEnd().inSeconds()));
    return { x1, trackTop (trackIndex) + t.space.xxs, std::max (1, x2 - x1), t.size.track - 2 * t.space.xxs };   // the track's own row
}

te::Clip* ArrangementView::clipAt (juce::Point<int> p, Drag& mode) const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto tracks = te::getAudioTracks (edit);

    const auto near = [&] (float x) { return std::abs ((float) p.x - x) <= (float) t.size.fadeHandle; };
    const auto onTop = [&] (juce::Rectangle<int> r) { return r.contains (p) && p.y < r.getY() + t.size.fadeHandle * 2; };

    // Join handles first: a crossfade's join sits over both clips' fade handles, and it should win.
    for (int i = 0; i < tracks.size(); ++i)
        for (auto* clip : tracks[i]->getClips())
            if (auto* audio = dynamic_cast<te::AudioClipBase*> (clip))
                if (const auto h = handlesOf (*audio); h.left != nullptr && near (h.join)
                    && (onTop (clipBounds (*clip, i)) || onTop (clipBounds (*h.left, i))))
                {
                    mode = Drag::crossfade;
                    return clip;
                }

    for (int i = 0; i < tracks.size(); ++i)
    {
        for (auto* clip : tracks[i]->getClips())
        {
            const auto r = clipBounds (*clip, i);
            if (! r.contains (p))
                continue;

            if (auto* audio = dynamic_cast<te::AudioClipBase*> (clip); audio != nullptr && onTop (r))
            {
                const auto h = handlesOf (*audio);
                if (near (h.fadeIn))
                {
                    mode = Drag::fadeIn;
                    return clip;
                }
                if (near (h.fadeOut))
                {
                    mode = Drag::fadeOut;
                    return clip;
                }
            }

            const auto grab = std::min (t.size.edgeGrab, r.getWidth() / 3);
            mode = p.x < r.getX() + grab ? Drag::trimStart : p.x >= r.getRight() - grab ? Drag::trimEnd : Drag::move;
            if (auto* audio = dynamic_cast<te::AudioClipBase*> (clip); audio != nullptr && mode == Drag::move
                && std::abs ((float) p.y - gainY (r, audio->getGainDB())) <= (float) t.size.edgeGrab / 2)
                mode = Drag::gain;
            return clip;
        }
    }
    return nullptr;
}

te::SmartThumbnail* ArrangementView::thumbnailFor (te::WaveAudioClip& clip)
{
    auto& thumb = thumbnails[clip.itemID];
    if (thumb == nullptr)
        thumb = std::make_unique<te::SmartThumbnail> (edit.engine, clip.getAudioFile(), *this, &edit);
    return thumb.get();
}

void ArrangementView::clampScroll()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto content = rowsBottom + t.size.row + 2 * t.space.m;
    scrollY = juce::jlimit (0, std::max (0, content - lanesArea().getHeight()), scrollY);
    viewStart = std::max (0.0, viewStart);
}

//==============================================================================
void ArrangementView::paint (juce::Graphics& g)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto lanes = lanesArea();
    const auto ruler = rulerArea();
    const auto lw = (float) t.line;

    // Corner above the headers, and the ruler.
    const auto corner = ruler.withX (0).withWidth (t.size.trackHeader);
    paintHeader (g, *this, t, corner.toFloat(), "arrangement/header", Side::right);
    paintRuler (g, *this, t, ruler.toFloat(), "arrangement/ruler");
    paintDivider (g, *this, t, ruler.withX (0).withWidth (getWidth()).toFloat(), Side::bottom);

    // Track lanes, their automation lanes, and Main's.
    const auto tracks = te::getAudioTracks (edit);
    for (const auto& r : rows)
    {
        const juce::Rectangle<int> lane (lanes.getX(), rowTop (r), lanes.getWidth(), r.height);
        g.setColour (t.roles.trackLane);
        g.fillRect (lane.getIntersection (lanes));
        if (const auto tint = t.partsOf ("arrangement/track").track.lane; tint > 0.0f && ! r.track->isMasterTrack())
        {
            g.setColour (t.trackColour (colourIndex (*r.track)).withAlpha (tint));
            g.fillRect (lane.getIntersection (lanes));
        }
        if (r.lane != nullptr && r.lane.get() == selection.getLane())   // the lane you're working in
        {
            g.setColour (t.roles.selectionBox);
            g.fillRect (lane.getIntersection (lanes));
        }
        g.setColour (t.roles.divider);
        g.fillRect ((float) lane.getX(), (float) lane.getBottom() - lw, (float) lane.getWidth(), lw);
    }

    // The loop range: a band in the ruler, brighter while Loop is on.
    if (const auto loop = edit.getTransport().getLoopRange(); loop.getLength() > te::TimeDuration())
    {
        const auto x1 = std::max ((float) ruler.getX(), timeToX (loop.getStart().inSeconds()));
        const auto x2 = timeToX (loop.getEnd().inSeconds());
        if (x2 > x1)
        {
            g.setColour (edit.getTransport().looping.get() ? t.roles.rulerLoop : t.roles.rulerLoopOff);
            g.fillRect (juce::Rectangle<float> (x1, (float) ruler.getY(), x2 - x1, (float) ruler.getHeight()));
        }
    }

    // Bars: a grid line per bar, a label every `step` bars so labels stay rulerStep apart.
    auto& tempo = edit.tempoSequence;
    const auto barAt = [&] (int bar) { te::tempo::BarsAndBeats bb; bb.bars = bar; return tempo.toTime (bb).inSeconds(); };
    const auto firstBar = tempo.toBarsAndBeats (te::TimePosition::fromSeconds (viewStart)).bars;
    const auto barWidth = std::max (1.0, (barAt (firstBar + 1) - barAt (firstBar)) * pixelsPerSecond);
    int step = 1;
    while (step * barWidth < t.size.rulerStep)
        step *= 2;

    // The grid: a line per step while steps stay gridStep apart (bar lines stronger, below).
    const auto viewFrom = te::TimePosition::fromSeconds (viewStart);
    // Grid detail: none, bars only, the editing grid, or at least eighths or sixteenths.
    const auto gridLines = t.partsOf ("arrangement/grid").gridLines;
    auto lineBeats = gridLines >= 2 ? gridBeats (gridOf (edit), tempo, viewFrom, pixelsPerSecond, t.size.gridStep) : 0.0;
    if (gridLines >= 3)
        lineBeats = std::min (lineBeats > 0.0 ? lineBeats : 1.0, gridLines == 3 ? 0.5 : 0.25);
    if (lineBeats > 0.0 && lineBeats * pixelsPerSecond / tempo.getBeatsPerSecondAt (viewFrom) >= t.size.gridStep)
    {
        // Counted from each bar's start, as snapping is, so a bar of 3/4 doesn't shift the lines after it.
        g.setColour (t.roles.grid);
        const auto beatAtX = [&] (float x) { return tempo.toBeats (te::TimePosition::fromSeconds (std::max (0.0, xToTime (x)))).inBeats(); };
        for (auto beat : gridLinesInBars (tempo, beatAtX ((float) lanes.getX()), beatAtX ((float) getWidth()), lineBeats))
            g.fillRect (timeToX (tempo.toTime (te::BeatPosition::fromBeats (beat)).inSeconds()), (float) lanes.getY(), lw,
                        (float) lanes.getHeight());
    }

    const auto ticks = t.partsOf ("arrangement/ruler").ruler.ticks;
    for (int bar = firstBar; timeToX (barAt (bar)) < (float) getWidth(); ++bar)
    {
        const auto x = timeToX (barAt (bar));
        if (gridLines >= 1)
        {
            g.setColour (t.roles.gridBar);
            g.fillRect (x, (float) lanes.getY(), lw, (float) lanes.getHeight());
        }

        if (bar % step == 0)
        {
            if (ticks)
            {
                g.setColour (t.roles.textFaint);
                g.fillRect (x, (float) ruler.getBottom() - (float) t.space.s, lw, (float) t.space.s);
            }
            g.setColour (t.roles.textMuted);
            ThemeText::draw (g, t, TextStyle::readout, juce::String (bar + 1), juce::Rectangle<float> (x + (float) t.space.xs, (float) ruler.getY(),
                                                                                                   (float) t.size.rulerStep, (float) ruler.getHeight()),
                             juce::Justification::centredLeft);
        }
    }

    // Clips. A track-coloured fill is translucent, as drawn; its lines contrast with it over what's really under it: the
    // track's lane over the panel over the window's background (a near-clear layer is never read as solid).
    const auto panel = shownOver (panelMaterial (t), Backdrop::behind (*this, lanes.getCentre().toFloat(), t));
    const auto laneTint = t.partsOf ("arrangement/track").track.lane;
    g.saveState();
    g.reduceClipRegion (lanes);
    for (int i = 0; i < tracks.size(); ++i)
    {
        for (auto* clip : tracks[i]->getClips())
        {
            const auto r = clipBounds (*clip, i);
            if (! r.intersects (lanes))
                continue;

            const auto& part = t.partsOf ("arrangement/clip").clip;
            const auto trackColour = t.trackColour (colourIndex (*tracks[i]));
            const auto fill = part.trackColour ? trackColour.withAlpha (part.fill)
                                               : dynamic_cast<te::MidiClip*> (clip) != nullptr ? t.roles.clipMidiFill : t.roles.clipFill;
            const auto under = over (trackColour.withAlpha (laneTint), over (t.roles.trackLane, panel));
            const auto drawn = over (fill, under);
            const auto lines = lineColour (part.wave, drawn);
            auto inner = r.reduced (t.space.xs, t.space.xxs);
            const auto title = inner.removeFromTop (t.size.row - t.space.s);
            auto* beats = isBeatTrack (*tracks[i]) ? dynamic_cast<te::MidiClip*> (clip) : nullptr;
            const auto* audio = dynamic_cast<te::AudioClipBase*> (clip);
            const auto gain = audio != nullptr ? audio->getGainDB() : 0.0f;

            paintGlow (g, r.toFloat(), part.radius, trackColour, part.glow);
            // The clip's artwork goes through the post effects aimed at clips; its name and handles never do.
            paintArt (g, *this, Post::Kind::clips, r.toFloat().getIntersection (lanes.toFloat()), [&] (juce::Graphics& art)
            {
                art.setColour (fill);
                art.fillRoundedRectangle (r.toFloat(), part.radius);
                if (part.outline > 0.0f)
                {
                    art.setColour (trackColour);
                    art.drawRoundedRectangle (r.toFloat().reduced (part.outline / 2), part.radius, part.outline);
                }

                if (beats != nullptr)
                {
                    drawBeats (art, *beats, inner);
                }
                else if (auto* wave = dynamic_cast<te::WaveAudioClip*> (clip))
                {
                    // Unlooped: the file from the offset. Looped: the loop's part of the file, once per repeat.
                    const auto pos = clip->getPosition();
                    art.setColour (lines);
                    auto from = te::TimePosition() + pos.getOffset() + (loops (*clip) ? toDuration (clip->getLoopStart()) : te::TimeDuration());
                    auto segmentStart = pos.getStart();
                    std::vector<te::TimePosition> ends;
                    for (auto beat : repeatStarts (*clip))
                        ends.push_back (tempo.toTime (te::BeatPosition::fromBeats (beat)));
                    ends.push_back (pos.getEnd());
                    for (auto end : ends)
                    {
                        const auto x1 = timeToX (segmentStart.inSeconds()), x2 = timeToX (end.inSeconds());
                        const auto area = inner.withLeft (std::max (inner.getX(), juce::roundToInt (x1))).withRight (std::min (inner.getRight(), juce::roundToInt (x2)));
                        if (! area.isEmpty())
                            thumbnailFor (*wave)->drawChannels (art, area, { from, from + (end - segmentStart) }, juce::Decibels::decibelsToGain (gain));
                        segmentStart = end;
                        from = te::TimePosition() + toDuration (clip->getLoopStart());
                    }
                }
                else if (auto* midi = dynamic_cast<te::MidiClip*> (clip))
                {
                    // Notes as they play (a loop's repeats included), the lowest to highest note spread over the clip's height.
                    const auto played = playedNotes (*midi);
                    int low = 127, high = 0;
                    for (const auto& note : played)
                    {
                        low = std::min (low, note.pitch);
                        high = std::max (high, note.pitch);
                    }

                    const auto rowHeight = (float) inner.getHeight() / (float) std::max (1, high - low + 1);
                    const auto xOf = [&] (double beat) { return timeToX (tempo.toTime (te::BeatPosition::fromBeats (beat)).inSeconds()); };
                    for (const auto& note : played)
                    {
                        const auto x1 = xOf (note.start), x2 = xOf (note.end);
                        const auto y = (float) inner.getBottom() - (float) (note.pitch - low + 1) * rowHeight;
                        art.setColour (note.repeat > 0 ? lines.withMultipliedAlpha (0.6f) : lines);   // repeats a little fainter (DRAFT)
                        art.fillRect (juce::Rectangle<float> (x1, y, std::max (lw, x2 - x1), std::max (lw, rowHeight - lw))
                                          .getIntersection (inner.toFloat()));
                    }
                }

                // Where a looped clip's repeats start: a line in the clip's line colour (clips.md).
                art.setColour (lines);
                for (auto beat : repeatStarts (*clip))
                    art.fillRect (juce::Rectangle<float> (timeToX (tempo.toTime (te::BeatPosition::fromBeats (beat)).inSeconds()), (float) inner.getY(),
                                                          lw, (float) inner.getHeight()));
            });

            g.setColour (textOn (t.roles.clipName, drawn));
            ThemeText::draw (g, t, TextStyle::small, clip->getName() + (std::abs (gain) >= 0.05f ? "  " + formatDb (gain) + " dB" : juce::String()),
                             title.toFloat(), juce::Justification::centredLeft);
            if (auto* wave = dynamic_cast<te::WaveAudioClip*> (clip))
            {
                g.setColour (t.roles.clipGain);
                g.fillRect ((float) r.getX(), gainY (r, gain), (float) r.getWidth(), lw);
                drawFades (g, *wave, r);
            }

            if (selection.isSelected (*clip))
                paintSelection (g, t, r.toFloat(), part.radius, "arrangement/clip");
        }
    }

    // Crossfade handles last, over both clips of their join: a diamond where either clip is hovered.
    for (auto* track : tracks)
        for (auto* clip : track->getClips())
            if (auto* audio = dynamic_cast<te::AudioClipBase*> (clip))
                if (const auto h = handlesOf (*audio); h.left != nullptr && (clip->itemID == hovered || h.left->itemID == hovered))
                {
                    const auto size = (float) t.size.fadeHandle;
                    const auto top = (float) clipBounds (*clip, tracks.indexOf (track)).getY();
                    juce::Path diamond;
                    diamond.addPolygon ({ h.join, top + size * 0.75f }, 4, size * 0.75f, 0.0f);
                    g.setColour (t.roles.accent);
                    g.fillPath (diamond);
                }

    for (const auto& r : rows)
        if (r.lane != nullptr && laneArea (r).intersects (lanes))
            paintLane (g, r);

    if (drag == Drag::box || drag == Drag::pointBox)
    {
        g.setColour (t.roles.selectionBox);
        g.fillRect (box);
        g.setColour (t.roles.accent);
        g.drawRect (box, t.line);
    }
    g.restoreState();

    // Sounds dragged over: a ghost of their length where they'd land, and a line where a new track would go.
    if (soundsHover.track >= 0)
    {
        g.saveState();
        g.reduceClipRegion (lanes);
        g.setColour (t.roles.accent);
        const auto top = trackTop (soundsHover.track);
        if (soundsHover.track == te::getAudioTracks (edit).size())
            g.fillRect ((float) lanes.getX(), (float) top - lw, (float) lanes.getWidth(), 2.0f * lw);
        const auto x1 = timeToX (soundsHover.start.inSeconds());
        const auto x2 = timeToX (soundsHover.start.inSeconds() + soundsHover.length);
        g.drawRoundedRectangle (juce::Rectangle<float> (x1, (float) (top + t.space.xxs), std::max (lw, x2 - x1),
                                                        (float) (t.size.track - 2 * t.space.xxs)).reduced (lw / 2),
                                (float) t.radius.s, 2.0f * lw);
        g.restoreState();
    }

    // Playhead.
    if (playheadX >= (float) lanes.getX())
    {
        const auto line = juce::Rectangle<float> (playheadX, (float) ruler.getY(), lw * t.partsOf ("arrangement/playhead").playhead.width, (float) getHeight());
        paintArt (g, *this, Post::Kind::lit, line.expanded (Post::bloomReach (t.post, Post::Kind::lit), 0), [&] (juce::Graphics& art)
        {
            art.setColour (t.roles.playhead);
            art.fillRect (line);
        });
    }
}

void ArrangementView::paintLane (juce::Graphics& g, const Row& r)
{
    // The curve from the first point to the last, flat before and after; a lane with no points shows the value the
    // parameter has, faintly. Points are squares in the line's colour, the selected ones in `automation.point` (automation.md).
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto& param = *r.lane;
    auto& curve = param.getCurve();
    const auto area = laneArea (r).toFloat();
    const auto lw = (float) t.line;
    const auto left = (float) lanesArea().getX(), right = (float) getWidth();
    const auto on = isLaneOn (param);
    const auto yAt = [&] (double seconds) { return laneY (r, toLane (param, curve.getValueAt (te::TimePosition::fromSeconds (seconds)))); };

    juce::Path line;
    const auto count = curve.getNumPoints();
    if (count == 0)
    {
        const auto y = laneY (r, toLane (param, param.getCurrentValue()));
        line.startNewSubPath (left, y);
        line.lineTo (right, y);
        g.setColour (t.roles.automationOff);
        g.strokePath (line, juce::PathStrokeType (lw));
        return;
    }

    line.startNewSubPath (left, laneY (r, toLane (param, curve.getPointValue (0))));
    for (int i = 0; i < count; ++i)
    {
        const auto x = timeToX (curve.getPointTime (i).inSeconds());
        line.lineTo (x, laneY (r, toLane (param, curve.getPointValue (i))));
        if (i + 1 < count && curve.getPointCurve (i) != 0.0f)   // a bent segment: follow it
        {
            const auto from = curve.getPointTime (i).inSeconds(), to = curve.getPointTime (i + 1).inSeconds();
            const auto steps = juce::jlimit (2, 64, juce::roundToInt ((to - from) * pixelsPerSecond / 4.0));
            for (int s = 1; s < steps; ++s)
            {
                const auto at = from + (to - from) * s / steps;
                line.lineTo (timeToX (at), yAt (at));
            }
        }
    }
    line.lineTo (right, laneY (r, toLane (param, curve.getPointValue (count - 1))));
    g.setColour (on ? t.roles.automationLine : t.roles.automationOff);
    g.strokePath (line, juce::PathStrokeType (lw * 1.5f));

    const auto size = (float) t.size.fadeHandle;
    const auto selected = selection.getLane() == &param ? selection.getPoints() : juce::Array<int>();
    for (int i = 0; i < count; ++i)
    {
        const auto x = timeToX (curve.getPointTime (i).inSeconds());
        if (x < left - size || x > right + size)
            continue;
        const auto square = juce::Rectangle<float> (size, size).withCentre ({ x, laneY (r, toLane (param, curve.getPointValue (i))) });
        g.setColour (selected.contains (i) ? t.roles.automationPoint : on ? t.roles.automationLine : t.roles.automationOff);
        g.fillRect (square);
    }

    // While a point moves, its value beside it, as the parameter spells it.
    if ((drag == Drag::points || drag == Drag::segment) && dragLane.get() == &param && pointUnder >= 0 && pointUnder < count)
    {
        const auto x = timeToX (curve.getPointTime (pointUnder).inSeconds());
        const auto y = laneY (r, toLane (param, curve.getPointValue (pointUnder)));
        g.setColour (t.roles.textPrimary);
        ThemeText::draw (g, t, TextStyle::readout, param.valueToString (curve.getPointValue (pointUnder)),
                         juce::Rectangle<float> (x + size, juce::jlimit (area.getY(), area.getBottom() - (float) t.size.row, y - (float) t.size.row),
                                                 (float) t.size.rulerStep * 2, (float) t.size.row),
                         juce::Justification::centredLeft);
    }
}

void ArrangementView::resized()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    if (pixelsPerSecond <= 0.0)
        pixelsPerSecond = t.size.pixelsPerSecond;

    layoutRows();
    clampScroll();
    timeline.setBounds (0, 0, getWidth(), timeline.preferredHeight());
    const auto top = timeline.getHeight() + t.size.ruler;   // the rows, then the bar numbers
    gridButton.setBounds (juce::Rectangle<int> (0, timeline.getHeight(), t.size.trackHeader, t.size.ruler).reduced (t.space.xs));
    headerColumn.setBounds (0, top, t.size.trackHeader, getHeight() - top);

    // Headers follow their rows: a track's, a lane's, Main's.
    size_t track = 0, lane = 0;
    for (const auto& r : rows)
    {
        const juce::Rectangle<int> bounds (0, r.y - scrollY, t.size.trackHeader, r.height);
        if (r.lane != nullptr && lane < laneHeaders.size())
            laneHeaders[lane++]->setBounds (bounds);
        else if (r.lane == nullptr && r.track->isMasterTrack() && mainHeader != nullptr)
            mainHeader->setBounds (bounds);
        else if (r.lane == nullptr && track < headers.size())
            headers[track++]->setBounds (bounds);
    }

    addTrack.setBounds (t.space.m, rowsBottom - scrollY + t.space.m, t.size.trackHeader - 2 * t.space.m, t.size.row);
    repaint();
}

void ArrangementView::lookAndFeelChanged()
{
    resized();
}

void ArrangementView::rebuildHeaders()
{
    const auto tracks = te::getAudioTracks (edit);
    const bool same = (int) headers.size() == tracks.size()
                      && std::equal (headers.begin(), headers.end(), tracks.begin(),
                                     [] (auto& h, auto* track) { return &h->getTrack() == track; });

    if (same)
    {
        for (auto& header : headers)
            header->refresh();
    }
    else
    {
        headers.clear();
        for (auto* track : tracks)
            headerColumn.addAndMakeVisible (*headers.emplace_back (std::make_unique<TrackHeader> (*this, *track)));
    }

    // Main's header, and a header per open lane (rebuilt only when the lanes change, so an open menu survives).
    if (auto* main = edit.getMasterTrack(); main != nullptr && (mainHeader == nullptr || &mainHeader->getTrack() != main))
        headerColumn.addAndMakeVisible (*(mainHeader = std::make_unique<MainHeader> (*main)));
    if (mainHeader != nullptr)
        mainHeader->refresh();

    layoutRows();
    std::vector<std::pair<te::Track*, te::AutomatableParameter*>> lanes;
    for (const auto& r : rows)
        if (r.lane != nullptr)
            lanes.emplace_back (r.track, r.lane);
    const bool sameLanes = lanes.size() == laneHeaders.size()
                           && std::equal (lanes.begin(), lanes.end(), laneHeaders.begin(),
                                          [] (auto& l, auto& h) { return l.first == &h->getTrack() && l.second == &h->getParameter(); });
    if (! sameLanes)
    {
        laneHeaders.clear();
        for (auto& [track, lane] : lanes)
            headerColumn.addAndMakeVisible (*laneHeaders.emplace_back (std::make_unique<LaneHeader> (*this, *track, *lane)));
    }
    for (auto& header : laneHeaders)
        header->refresh();

    // Drop thumbnails of clips that are gone.
    std::erase_if (thumbnails, [this] (auto& entry) { return te::findClipForID (edit, entry.first) == nullptr; });
    resized();
}

void ArrangementView::songChanged()
{
    gridButton.setButtonText (gridName (gridOf (edit)));
    rebuildHeaders();

    // A lane that has just appeared (lanes opened, Show automation, Automate a control, +) on a track that was already
    // here scrolls into view; a song or track arriving doesn't.
    juce::Array<te::EditItemID> known;
    juce::StringArray lanes;
    te::Track* opened = nullptr;
    for (const auto& r : rows)
    {
        if (r.lane == nullptr)
        {
            known.add (r.track->itemID);
            continue;
        }
        lanes.add (laneIdOf (*r.lane));
        if (knownTracks.contains (r.track->itemID) && ! laneRows.contains (lanes[lanes.size() - 1]))
            opened = r.track.get();
    }
    laneRows = lanes;
    knownTracks = known;
    if (opened != nullptr)
        scrollToShow (*opened);
    repaint();
}

void ArrangementView::scrollToShow (te::Track& track)
{
    int top = -1, bottom = 0;
    for (const auto& r : rows)
        if (r.track.get() == &track)
        {
            top = top < 0 ? r.y : top;
            bottom = r.y + r.height;
        }
    if (top < 0)
        return;
    const auto height = lanesArea().getHeight();
    if (bottom - scrollY > height)
        scrollY = bottom - height;   // its last row at the bottom...
    if (top < scrollY)
        scrollY = top;               // ...but never past its own top
    resized();
}

//==============================================================================
void ArrangementView::updatePlayhead()
{
    auto& transport = edit.getTransport();
    const auto now = transport.getPosition().inSeconds();
    const auto lanes = lanesArea();

    // While playing, page the view along when the playhead runs off the right edge.
    if (transport.isPlaying() && timeToX (now) > (float) lanes.getRight())
    {
        viewStart = now;
        playheadX = timeToX (now);
        repaint();
        return;
    }

    const auto x = timeToX (now);
    if (x != playheadX)
    {
        // The playhead, a line either side, and its bloom if lit things glow.
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto reach = t.line * (1 + juce::roundToInt (t.partsOf ("arrangement/playhead").playhead.width))
                         + (int) std::ceil (Post::bloomReach (t.post, Post::Kind::lit));
        repaint (juce::roundToInt (playheadX) - reach, 0, 2 * reach, getHeight());
        repaint (juce::roundToInt (x) - reach, 0, 2 * reach, getHeight());
        playheadX = x;
    }
}

//==============================================================================
const char* ArrangementView::elementAt (juce::Point<int> p) const
{
    if (! lanesArea().contains (p))
        return nullptr;
    if (laneAt (p.y) != nullptr)
        return "arrangement/automation";
    Drag mode = Drag::none;
    if (clipAt (p, mode) != nullptr)
        return "arrangement/clip";
    const auto& t = ThemeLookAndFeel::theme (*this);
    if (std::abs ((float) p.x - timeToX (edit.getTransport().getPosition().inSeconds())) <= (float) t.space.s)
        return "arrangement/playhead";
    return "arrangement/track";
}

void ArrangementView::mouseDown (const juce::MouseEvent& e)
{
    drag = Drag::none;
    auto& transport = edit.getTransport();

    // Right-click on the ruler or empty lane space: the grid menu, where the grid is (editing.md, 9.0).
    const auto showGridHere = [this] { styleMenu::show (gridMenu (edit)); };
    if (e.mods.isPopupMenu() && rulerArea().contains (e.getPosition()))
        return showGridHere();

    if (rulerArea().contains (e.getPosition()) && ! transport.isRecording())
    {
        drag = e.mods.isShiftDown() ? Drag::loopNew : rulerDragAt (e.x);
        dragMouseFrom = xToTime ((float) e.x);
        if (drag == Drag::ruler)
            transport.setPosition (te::TimePosition::fromSeconds (std::max (0.0, dragMouseFrom)));
        return;
    }

    if (! lanesArea().contains (e.getPosition()))
        return;

    if (const auto* lane = laneAt (e.y))
        return laneMouseDown (e, *lane);

    Drag mode = Drag::none;
    if (auto* clip = clipAt (e.getPosition(), mode))
    {
        if (e.mods.isCommandDown() && ! e.mods.isPopupMenu() && mode != Drag::gain)   // Ctrl on the gain line: a fine drag
        {
            selection.toggleClip (*clip);   // Ctrl-click adds or removes; no drag
            return;
        }
        if (! selection.isSelected (*clip))
            selection.selectClips ({ clip });
        dragClip = clip->itemID;
        edit.getUndoManager().beginNewTransaction();
        if (e.mods.isPopupMenu())
        {
            showClipMenu (*clip);
            return;
        }
        drag = mode;
        dragFrom = clip->getPosition();
        dragTrackFrom = te::getAudioTracks (edit).indexOf (dynamic_cast<te::AudioTrack*> (clip->getTrack()));
        movedFrom = clipsFrom (selection.getClips());
        if (auto* audio = dynamic_cast<te::AudioClipBase*> (clip))
        {
            gainFrom = audio->getGainDB();
            if (auto* left = mode == Drag::crossfade ? clipBefore (*audio) : nullptr)
            {
                crossfadeLeft = left->itemID;
                joinFrom = joinOf (*left, *audio).inSeconds();
            }
        }
        dragMouseFrom = xToTime ((float) e.x);
    }
    else if (e.mods.isPopupMenu())
    {
        // Empty lane space: New clip (MIDI and beat lanes) above the grid menu.
        auto* track = trackAt (e.y);
        if (track == nullptr || ! takesNewClips (*track))
            return showGridHere();
        juce::PopupMenu menu;
        menu.addItem ("New clip", [this, id = track->itemID, x = e.x]
        {
            if (auto* t = dynamic_cast<te::AudioTrack*> (te::findTrackForID (edit, id)))
                makeClip (*t, x);
        });
        menu.addSeparator();
        for (juce::PopupMenu::MenuItemIterator it (gridMenu (edit)); it.next();)
            menu.addItem (it.getItem());
        styleMenu::show (std::move (menu));
    }
    else if (auto* track = e.getNumberOfClicks() == 2 ? trackAt (e.y) : nullptr; track != nullptr && takesNewClips (*track))
    {
        // A double-click on empty MIDI or beat lane space: a new clip; keep dragging to stretch it.
        if (auto* made = makeClip (*track, e.x))
        {
            drag = Drag::newClip;
            dragClip = made->itemID;
            dragFrom = made->getPosition();
        }
    }
    else
    {
        // Empty lane space: a press moves the playhead; a drag draws a selection box (Ctrl keeps what's selected).
        boxKeeps = e.mods.isCommandDown() ? selection.getClips() : juce::Array<te::Clip*>();
        selection.selectClips (boxKeeps);
        dragClip = {};
        drag = Drag::box;
        box = { e.x, e.y, 0, 0 };
    }
}

void ArrangementView::laneMouseDown (const juce::MouseEvent& e, const Row& row)
{
    // Click selects, double-click draws (automation.md "Drawing and editing points").
    auto& param = *row.lane;
    selection.selectTrack (row.track.get());
    const auto point = pointAt (row, e.getPosition());
    if (e.mods.isPopupMenu())
        return showLaneMenu (param, point);

    const auto segment = point < 0 ? segmentAt (row, e.getPosition()) : -1;
    const auto here = selection.getLane() == &param ? selection.getPoints() : juce::Array<int>();
    const auto startDrag = [&] (Drag mode, const juce::Array<int>& moving, int under)
    {
        drag = mode;
        dragLane = &param;
        pointsFrom = pointsOf (param);
        pointsDragged = moving;
        pointUnder = under;
        dragMouseFrom = xToTime ((float) e.x);
        laneDragged = 0.0f;
        laneDragY = e.y;
    };

    if (e.getNumberOfClicks() == 2)
    {
        edit.getUndoManager().beginNewTransaction();
        if (point >= 0)   // a point: delete it
        {
            removePoints (param, { point });
            selection.selectPoints (&param, {});
        }
        else if (segment >= 0 && param.getCurve().getPointCurve (segment) != 0.0f)   // a bent segment: straighten it
        {
            setCurve (param, segment, 0.0f);
        }
        else   // anywhere else: a new point; keep dragging to move it
        {
            // On the line, at the line's value, so it stays straight; drag on to move it. An empty lane takes the mouse's height.
            const auto time = snapped (te::TimePosition::fromSeconds (std::max (0.0, xToTime ((float) e.x))));
            const auto index = addPoint (param, time, param.getCurve().getNumPoints() > 0 ? param.getCurve().getValueAt (time)
                                                                                           : fromLane (param, laneValueAt (row, (float) e.y)));
            selection.selectPoints (&param, { index });
            startDrag (Drag::points, { index }, index);
        }
        repaint();
        return;
    }

    if (point >= 0)
    {
        if (e.mods.isCommandDown() || e.mods.isShiftDown())   // Ctrl- or Shift-click adds or removes; no drag
        {
            auto points = here;
            if (points.contains (point))
                points.removeFirstMatchingValue (point);
            else
                points.add (point);
            selection.selectPoints (&param, points);
            return;
        }
        if (! here.contains (point))
            selection.selectPoints (&param, { point });
        edit.getUndoManager().beginNewTransaction();
        startDrag (Drag::points, selection.getPoints(), point);
        return;
    }

    if (segment >= 0)   // a segment: up and down moves both its points; Alt bends it
    {
        edit.getUndoManager().beginNewTransaction();
        startDrag (e.mods.isAltDown() ? Drag::curve : Drag::segment, { segment, segment + 1 }, segment);
        curveFrom = param.getCurve().getPointCurve (segment);
        return;
    }

    // Empty lane space: a press moves the playhead; a drag draws a box over points (Ctrl keeps what's selected).
    pointBoxKeeps = e.mods.isCommandDown() || e.mods.isShiftDown() ? here : juce::Array<int>();
    selection.selectPoints (&param, pointBoxKeeps);
    startDrag (Drag::pointBox, {}, -1);
    box = { e.x, e.y, 0, 0 };
}

void ArrangementView::showLaneMenu (te::AutomatableParameter& param, int point)
{
    // On a point: it and the other selected points; elsewhere on the lane: the lane, then the grid.
    juce::PopupMenu menu;
    const te::AutomatableParameter::Ptr lane (&param);
    if (point >= 0)
    {
        if (selection.getLane() != &param || ! selection.getPoints().contains (point))
            selection.selectPoints (&param, { point });
        menu.addItem ("Reset to default", param.getDefaultValue().has_value(), false, [this, lane, points = selection.getPoints()]
        {
            edit.getUndoManager().beginNewTransaction();
            resetPoints (*lane, points);
        });
        for (auto* id : { "edit.cut", "edit.copy", "edit.duplicate", "edit.delete" })
            actions.addTo (menu, id, this);
    }
    else
    {
        selection.selectPoints (&param, {});
        actions.addTo (menu, "edit.paste", this);
        menu.addItem ("Clear lane", param.getCurve().getNumPoints() > 0, false, [this, lane]
        {
            edit.getUndoManager().beginNewTransaction();
            lane->getCurve().clear();
            selection.selectPoints (lane.get(), {});
        });
        menu.addSeparator();
        for (juce::PopupMenu::MenuItemIterator it (gridMenu (edit)); it.next();)
            menu.addItem (it.getItem());
    }
    styleMenu::show (std::move (menu));
}

void ArrangementView::deletePoints()
{
    auto* lane = selection.getLane();
    if (lane == nullptr || selection.getPoints().isEmpty())
        return;
    edit.getUndoManager().beginNewTransaction();
    removePoints (*lane, selection.getPoints());
    selection.selectPoints (lane, {});
}

void ArrangementView::selectInBox()
{
    auto clips = boxKeeps;
    const auto tracks = te::getAudioTracks (edit);
    for (int i = 0; i < tracks.size(); ++i)
        for (auto* clip : tracks[i]->getClips())
            if (clipBounds (*clip, i).intersects (box))
                clips.addIfNotAlreadyThere (clip);
    selection.selectClips (clips);
}

ArrangementView::Handles ArrangementView::handlesOf (te::AudioClipBase& clip) const
{
    const auto half = (float) ThemeLookAndFeel::theme (*this).size.fadeHandle / 2;
    Handles h;
    h.fadeIn = timeToX ((clip.getPosition().getStart() + clip.getFadeIn()).inSeconds()) + half;
    h.fadeOut = timeToX ((clip.getPosition().getEnd() - clip.getFadeOut()).inSeconds()) - half;
    h.left = clipBefore (clip);
    if (h.left != nullptr)
        h.join = timeToX (joinOf (*h.left, clip).inSeconds());
    return h;
}

void ArrangementView::drawFades (juce::Graphics& g, te::AudioClipBase& clip, juce::Rectangle<int> r)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto area = r.toFloat();
    const auto shade = [&] (float x0, float x1, bool in)
    {
        // An equal-power curve: silence at the clip's edge, full level where the fade ends; shaded above it.
        juce::Path p;
        p.startNewSubPath (in ? x0 : x1, area.getY());
        for (int i = 0; i <= 16; ++i)
        {
            const auto f = (float) i / 16.0f;
            const auto level = std::sin (f * juce::MathConstants<float>::halfPi);
            const auto x = in ? x0 + f * (x1 - x0) : x1 - f * (x1 - x0);
            p.lineTo (x, area.getBottom() - level * area.getHeight());
        }
        p.lineTo (in ? x1 : x0, area.getY());
        p.closeSubPath();
        g.setColour (t.roles.clipFade);
        g.fillPath (p);
    };

    const auto inEnd = timeToX ((clip.getPosition().getStart() + clip.getFadeIn()).inSeconds());
    const auto outStart = timeToX ((clip.getPosition().getEnd() - clip.getFadeOut()).inSeconds());
    if (inEnd > area.getX() + 1.0f)
        shade (area.getX(), inEnd, true);
    if (outStart < area.getRight() - 1.0f)
        shade (outStart, area.getRight(), false);

    const auto size = (float) t.size.fadeHandle;
    const auto handles = handlesOf (clip);
    if (clip.itemID == hovered)
    {
        g.setColour (t.roles.clipName);
        g.fillRect (juce::Rectangle<float> (size, size).withCentre ({ handles.fadeIn, area.getY() + size / 2 }));
        g.fillRect (juce::Rectangle<float> (size, size).withCentre ({ handles.fadeOut, area.getY() + size / 2 }));
    }
}

float ArrangementView::gainY (juce::Rectangle<int> r, float db)
{
    const auto norm = juce::jlimit (0.0f, 1.0f, (db + 48.0f) / 60.0f);
    return (float) r.getBottom() - 1.0f - norm * (float) (r.getHeight() - 2);
}

float ArrangementView::gainAt (juce::Rectangle<int> r, float y)
{
    const auto norm = ((float) r.getBottom() - 1.0f - y) / (float) (r.getHeight() - 2);
    return norm <= 0.0f ? silenceDb : std::min (12.0f, norm * 60.0f - 48.0f);
}

ArrangementView::Drag ArrangementView::rulerDragAt (int x) const
{
    const auto loop = edit.getTransport().getLoopRange();
    if (loop.getLength() <= te::TimeDuration())
        return Drag::ruler;
    const auto grab = (float) ThemeLookAndFeel::theme (*this).size.edgeGrab;
    if (std::abs ((float) x - timeToX (loop.getEnd().inSeconds())) <= grab)
        return Drag::loopEnd;
    if (std::abs ((float) x - timeToX (loop.getStart().inSeconds())) <= grab)
        return Drag::loopStart;
    return Drag::ruler;
}

void ArrangementView::showClipMenu (te::Clip& clip)
{
    // Actions on the selection, which the right-click put this clip in.
    juce::PopupMenu menu;
    if (clip.canLoop())   // the clip repeats (clips.md)
        actions.addTo (menu, "clip.loop", this);
    actions.addTo (menu, "clip.loopPlayback", this);
    if (auto* midi = dynamic_cast<te::MidiClip*> (&clip))
    {
        actions.addTo (menu, "file.exportMidi", this);
        if (usesChance (*midi))
            actions.addTo (menu, "clip.newChanceRoll", this);
    }
    styleMenu::show (std::move (menu));
}

void ArrangementView::addActions()
{
    // Selected points first, else clips (automation.md): the arrangement has one selection at a time.
    const auto hasPoints = [this] { return selection.getLane() != nullptr && ! selection.getPoints().isEmpty(); };
    const auto anySelected = [this, hasPoints] { return hasPoints() || ! selection.getClips().isEmpty(); };
    const auto copy = [this, hasPoints]
    {
        if (hasPoints())
            pointClipboard = copyPoints (*selection.getLane(), selection.getPoints());
        else
            clipboard.copy (selection.getClips());
    };
    // A selected marker or section comes first (timeline.md "Focus and selection"): picking one clears clips and points.
    const auto timelineItem = [this] { return selection.getTimelineItem(); };
    handle ("edit.delete", [this, hasPoints, timelineItem]
    {
        if (te::Clip::Ptr item = timelineItem())
        {
            edit.getUndoManager().beginNewTransaction();
            item->removeFromParent();
        }
        else
            hasPoints() ? deletePoints() : deleteSelection();
    }, [anySelected, timelineItem] { return timelineItem() != nullptr || anySelected(); });
    handle ("timeline.rename", [this, timelineItem]
    {
        auto* item = timelineItem();
        showRow (edit, rowOf (item).value_or (RulerRow::sections), true);
        resized();
        timeline.rename (*item);
    }, [timelineItem] { return timelineItem() != nullptr; });
    // The selected section, else the one at the playhead.
    const auto sectionToLoop = [this]
    {
        auto* section = dynamic_cast<te::ArrangerClip*> (selection.getTimelineItem());
        return section != nullptr ? section : sectionAt (edit, edit.getTransport().getPosition());
    };
    handle ("section.loop", [sectionToLoop] { loopSection (*sectionToLoop()); }, [sectionToLoop] { return sectionToLoop() != nullptr; });
    handle ("edit.selectAll", [this]
    {
        if (auto* lane = selection.getLane())   // the lane last clicked
        {
            juce::Array<int> all;
            for (int i = 0; i < lane->getCurve().getNumPoints(); ++i)
                all.add (i);
            selection.selectPoints (lane, all);
            return;
        }
        juce::Array<te::Clip*> clips;
        for (auto* track : te::getAudioTracks (edit))
            clips.addArray (track->getClips());
        selection.selectClips (clips);
    }, [timelineItem] { return timelineItem() == nullptr; });   // a marker or section: not for it (timeline.md)
    handle ("edit.copy", copy, anySelected);
    handle ("edit.cut", [this, copy, hasPoints]
    {
        const auto points = hasPoints();
        copy();
        points ? deletePoints() : deleteSelection();
    }, anySelected);
    handle ("edit.paste", [this]
    {
        if (auto* lane = selection.getLane(); lane != nullptr && ! pointClipboard.isEmpty())
        {
            edit.getUndoManager().beginNewTransaction();
            selection.selectPoints (lane, pastePoints (*lane, pointClipboard, snapped (edit.getTransport().getPosition())));
            return;
        }
        auto* track = selection.getTrack();
        if (track == nullptr)
            track = te::getAudioTracks (edit).getFirst();
        if (track == nullptr)
            return;
        edit.getUndoManager().beginNewTransaction();
        selection.selectClips (clipboard.paste (edit, *track, snapped (edit.getTransport().getPosition())));
    }, [this, timelineItem]
    {
        return timelineItem() == nullptr && (selection.getLane() != nullptr ? ! pointClipboard.isEmpty() : ! clipboard.isEmpty());
    });
    handle ("edit.duplicate", [this, hasPoints]
    {
        edit.getUndoManager().beginNewTransaction();
        if (auto* section = dynamic_cast<te::ArrangerClip*> (selection.getTimelineItem()))   // right after it, with its music
        {
            selection.selectTimelineItem (moveSection (*section, section->getPosition().getEnd(), true));
            return;
        }
        if (hasPoints())   // right after the last selected point
        {
            auto* lane = selection.getLane();
            const auto copied = copyPoints (*lane, selection.getPoints());
            const auto after = lane->getCurve().getPointTime (selection.getPoints().getLast());
            const auto gap = std::max (snapped (after + te::TimeDuration::fromSeconds (1.0e-3)) - after, te::TimeDuration::fromSeconds (1.0e-3));
            selection.selectPoints (lane, pastePoints (*lane, copied, after + gap));
            return;
        }
        selection.selectClips (duplicateClips (selection.getClips()));
    }, [this, anySelected]
    {
        return anySelected() || (dynamic_cast<te::ArrangerClip*> (selection.getTimelineItem()) != nullptr && ! edit.getTransport().isRecording());
    });

    const auto headerOf = [this]() -> TrackHeader*
    {
        for (auto& header : headers)
            if (&header->getTrack() == selection.getTrack())
                return header.get();
        return nullptr;
    };
    handle ("track.rename", [headerOf] { headerOf()->editName(); }, [headerOf] { return headerOf() != nullptr; });
}

void ArrangementView::drawBeats (juce::Graphics& g, te::MidiClip& clip, juce::Rectangle<int> area)
{
    // A dot per note, one dot row per sound row (the lowest at the bottom, as the Beat view's are), repeats included.
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto soundRows = rowsOf (*clip.getTrack());
    if (soundRows.isEmpty() || area.isEmpty())
        return;

    auto& tempo = edit.tempoSequence;
    const auto xOf = [&] (double beat) { return timeToX (tempo.toTime (te::BeatPosition::fromBeats (beat)).inSeconds()); };
    const auto rowHeight = (float) area.getHeight() / (float) soundRows.size();
    const auto stepWidth = xOf (clip.getStartBeat().inBeats() + stepBeats) - xOf (clip.getStartBeat().inBeats());
    const auto dot = std::min (stepWidth, rowHeight) * 0.6f;   // DRAFT look
    if (dot < (float) t.line)
        return;
    const juce::Graphics::ScopedSaveState keep (g);
    g.reduceClipRegion (area);
    g.setColour (t.roles.beatClipDot);
    std::array<int, 128> rowOfNote;
    rowOfNote.fill (-1);
    for (int r = 0; r < soundRows.size(); ++r)
        rowOfNote[(size_t) soundRows[r]->getRowNote()] = r;
    for (const auto& n : playedNotes (clip))
    {
        const auto r = rowOfNote[(size_t) juce::jlimit (0, 127, n.pitch)];
        if (r < 0)
            continue;
        const auto y = (float) area.getBottom() - ((float) r + 0.5f) * rowHeight;
        g.fillEllipse (xOf (n.start) + (stepWidth - dot) / 2.0f, y - dot / 2.0f, dot, dot);
    }
}

te::Clip* ArrangementView::makeClip (te::AudioTrack& track, int x)
{
    edit.getUndoManager().beginNewTransaction();
    auto* clip = addClip (track, newClipRange (edit, te::TimePosition::fromSeconds (xToTime ((float) x))));
    if (clip != nullptr)
    {
        selection.selectTrack (&track);
        selection.selectClips ({ clip });
        if (onOpenClip != nullptr)
            onOpenClip (track, clip);
    }
    repaint();
    return clip;
}

void ArrangementView::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! lanesArea().contains (e.getPosition()))
        return;

    Drag mode = Drag::none;
    if (auto* clip = clipAt (e.getPosition(), mode))
    {
        if (auto* audio = dynamic_cast<te::AudioClipBase*> (clip); audio != nullptr
            && (mode == Drag::gain || mode == Drag::fadeIn || mode == Drag::fadeOut || mode == Drag::crossfade))
        {
            edit.getUndoManager().beginNewTransaction();
            if (mode == Drag::gain)
                audio->setGainDB (0.0f);
            else if (mode == Drag::fadeIn)
                setFadeIn (*audio, {});
            else if (mode == Drag::fadeOut)
                setFadeOut (*audio, {});
            else if (auto* left = clipBefore (*audio))
                crossfade (*left, *audio, joinOf (*left, *audio), {});
        }
        else if (dynamic_cast<te::MidiClip*> (clip) != nullptr && onOpenClip != nullptr)
        {
            onOpenClip (*clip->getTrack(), clip);
        }
        return;
    }
}

void ArrangementView::mouseDrag (const juce::MouseEvent& e)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto snap = [this] (te::TimePosition time) { return snapped (time); };
    const auto at = [] (double s) { return te::TimePosition::fromSeconds (std::max (0.0, s)); };

    if (drag == Drag::ruler && ! edit.getTransport().isRecording())
    {
        edit.getTransport().setPosition (at (xToTime ((float) e.x)));
        return;
    }

    // The loop: a new range from where the drag began, or one end moved (past the other, they swap). At least as long
    // as the shortest clip.
    if (drag == Drag::loopNew || drag == Drag::loopStart || drag == Drag::loopEnd)
    {
        const auto loop = edit.getTransport().getLoopRange();
        const auto here = snap (at (xToTime ((float) e.x)));
        const auto from = drag == Drag::loopNew ? snap (at (dragMouseFrom)) : drag == Drag::loopStart ? loop.getEnd() : loop.getStart();
        if (std::abs ((here - from).inSeconds()) >= 2.0 * t.size.edgeGrab / pixelsPerSecond)
        {
            setLoop (edit, { std::min (here, from), std::max (here, from) });
            drag = here < from ? Drag::loopStart : Drag::loopEnd;
        }
        return;
    }

    if (drag == Drag::box)
    {
        box = juce::Rectangle<int> (e.getMouseDownPosition(), e.getPosition());
        selectInBox();
        repaint();
        return;
    }

    if (dragLane != nullptr && (drag == Drag::points || drag == Drag::segment || drag == Drag::curve || drag == Drag::pointBox))
    {
        const Row* row = nullptr;
        for (const auto& r : rows)
            if (r.lane.get() == dragLane.get())
                row = &r;
        if (row == nullptr)
            return;
        // Each move adds its own step, a tenth of it while Ctrl is held (fine), so pressing Ctrl mid-drag doesn't jump.
        laneDragged += (float) (laneDragY - e.y) / std::max (1.0f, laneArea (*row).toFloat().getHeight())
                     * (e.mods.isCommandDown() ? 0.1f : 1.0f);
        laneDragY = e.y;
        const auto laneDelta = laneDragged;
        if (drag == Drag::pointBox)
        {
            box = juce::Rectangle<int> (e.getMouseDownPosition(), e.getPosition());
            auto points = pointBoxKeeps;
            for (int i = 0; i < (int) pointsFrom.size(); ++i)
                if (box.toFloat().expanded ((float) t.size.fadeHandle / 2)
                        .contains (timeToX (pointsFrom[(size_t) i].time.inSeconds()), laneY (*row, toLane (*dragLane, pointsFrom[(size_t) i].value))))
                    points.addIfNotAlreadyThere (i);
            selection.selectPoints (dragLane.get(), points);
        }
        else if (drag == Drag::curve && e.mouseWasDraggedSinceMouseDown())
        {
            bendSegment (*dragLane, pointUnder, curveFrom, laneDelta);
        }
        else if (pointUnder >= 0 && pointUnder < (int) pointsFrom.size() && e.mouseWasDraggedSinceMouseDown())
        {
            // The point under the mouse snaps to the grid (Alt: free); the others keep their distance from it.
            // Shift locks the drag to time or to value, whichever way it has gone further.
            const auto across = std::abs (e.getDistanceFromDragStartX()) >= std::abs (e.getDistanceFromDragStartY());
            const auto from = pointsFrom[(size_t) pointUnder].time.inSeconds();
            const auto seconds = drag == Drag::segment || (e.mods.isShiftDown() && ! across) ? 0.0
                               : snapped (at (from + xToTime ((float) e.x) - dragMouseFrom)).inSeconds() - from;
            movePoints (*dragLane, pointsFrom, pointsDragged, seconds, e.mods.isShiftDown() && across && drag == Drag::points ? 0.0f : laneDelta);
        }
        repaint();
        return;
    }

    auto* clip = te::findClipForID (edit, dragClip);
    if (clip == nullptr || drag == Drag::none)
        return;

    const auto delta = xToTime ((float) e.x) - dragMouseFrom;
    const auto minLength = 2.0 * t.size.edgeGrab / pixelsPerSecond;
    const auto start = dragFrom.getStart().inSeconds();
    const auto end = dragFrom.getEnd().inSeconds();

    switch (drag)
    {
        case Drag::move:
        {
            // Every selected clip moves by what snaps the one under the mouse, and as many tracks as it moved. Shift
            // locks whichever way the drag has gone less (midi-tools.md): up or down keeps the clips' time.
            auto offset = trackAt (e.y) != nullptr ? juce::jmax (0, te::getAudioTracks (edit).indexOf (trackAt (e.y))) - dragTrackFrom : 0;
            auto moved = snap (at (start + delta)) - dragFrom.getStart();
            if (e.mods.isShiftDown())
            {
                if (std::abs (e.getDistanceFromDragStartX()) >= std::abs (e.getDistanceFromDragStartY()))
                    offset = 0;
                else
                    moved = {};
            }
            moveClips (movedFrom, moved, offset);
            break;
        }
        case Drag::gain:
            if (auto* audio = dynamic_cast<te::AudioClipBase*> (clip))
            {
                const auto r = clipBounds (*clip, te::getAudioTracks (edit).indexOf (dynamic_cast<te::AudioTrack*> (clip->getTrack())));
                const auto fine = e.mods.isCommandDown() ? 0.1f : 1.0f;
                audio->setGainDB (gainAt (r, gainY (r, gainFrom) + fine * (float) (e.y - e.getMouseDownY())));
            }
            break;
        case Drag::newClip:   // stretched from its bar to the grid line nearest the mouse, at least one grid step
        {
            clip->setEnd (at (std::max (snap (at (xToTime ((float) e.x))).inSeconds(), start + minLength)), true);
            break;
        }
        case Drag::trimStart:
            clip->setStart (at (trimmedStart (snap (at (start + delta)).inSeconds(), dragFrom, minLength)),
                            true, false);   // keeps the audio where it was
            break;
        case Drag::trimEnd:
        {
            auto sourceLength = std::numeric_limits<double>::max() / 2;
            if (auto* wave = dynamic_cast<te::WaveAudioClip*> (clip); wave != nullptr && ! loops (*clip))   // a loop repeats
                sourceLength = wave->getSourceLength().inSeconds();
            clip->setEnd (at (trimmedEnd (snap (at (end + delta)).inSeconds(), dragFrom, sourceLength, minLength)), true);
            break;
        }
        case Drag::fadeIn:
        case Drag::fadeOut:
            if (auto* audio = dynamic_cast<te::AudioClipBase*> (clip))
            {
                const auto here = xToTime ((float) e.x);
                const auto length = te::TimeDuration::fromSeconds (juce::jlimit (0.0, end - start, drag == Drag::fadeIn ? here - start : end - here));
                drag == Drag::fadeIn ? setFadeIn (*audio, length) : setFadeOut (*audio, length);
            }
            break;
        case Drag::crossfade:
            if (auto* left = dynamic_cast<te::AudioClipBase*> (te::findClipForID (edit, crossfadeLeft)))
                if (auto* right = dynamic_cast<te::AudioClipBase*> (clip))
                    crossfade (*left, *right, te::TimePosition::fromSeconds (joinFrom),
                               te::TimeDuration::fromSeconds (2.0 * std::abs (xToTime ((float) e.x) - joinFrom)));
            break;
        case Drag::box:
        case Drag::ruler:
        case Drag::loopNew:
        case Drag::loopStart:
        case Drag::loopEnd:
        case Drag::none:
            break;
    }

    repaint();
}

void ArrangementView::mouseUp (const juce::MouseEvent& e)
{
    // A clip dropped onto others replaces what it covers, as a new take does (same undo step as the drag).
    if (e.mouseWasDraggedSinceMouseDown() && drag == Drag::move)
        for (const auto& moved : movedFrom)
        {
            overwriteUnder (*moved.clip);
            if (isBeatTrack (*moved.clip->getTrack()))
                addRowsForNotes (*moved.clip->getTrack());   // as a paste does (Editing.cpp)
        }
    if (e.mouseWasDraggedSinceMouseDown() && (drag == Drag::trimStart || drag == Drag::trimEnd || drag == Drag::newClip))
        if (auto* clip = te::findClipForID (edit, dragClip))
            overwriteUnder (*clip);

    if (drag == Drag::box || drag == Drag::pointBox)
    {
        if (! e.mouseWasDraggedSinceMouseDown() && ! edit.getTransport().isRecording())   // a click: the playhead goes there
            edit.getTransport().setPosition (te::TimePosition::fromSeconds (std::max (0.0, xToTime ((float) e.x))));
        repaint();
    }
    drag = Drag::none;
    movedFrom.clear();
    boxKeeps.clear();
    dragLane = nullptr;
    pointsFrom.clear();
    pointBoxKeeps.clear();
    pointUnder = -1;
}

void ArrangementView::mouseMove (const juce::MouseEvent& e)
{
    if (const auto* lane = rulerArea().contains (e.getPosition()) ? nullptr : laneAt (e.y))
    {
        const auto point = pointAt (*lane, e.getPosition());
        const auto segment = point < 0 ? segmentAt (*lane, e.getPosition()) : -1;
        setMouseCursor (point >= 0 ? juce::MouseCursor::DraggingHandCursor
                                   : segment >= 0 ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
        auto& curve = lane->lane->getCurve();
        const auto bars = [this] (te::TimePosition time)
        {
            const auto bb = edit.tempoSequence.toBarsAndBeats (time);
            return juce::String (bb.bars + 1) + "." + juce::String (bb.getWholeBeats() + 1);
        };
        setTooltip (point >= 0 ? lane->lane->valueToString (curve.getPointValue (point)) + " at " + bars (curve.getPointTime (point))
                                     + ". Drag to move (Ctrl: fine, Alt: off the grid), Ctrl-click to add to the selection, double-click to delete."
                  : segment >= 0 ? [&]
                    {
                        const auto time = te::TimePosition::fromSeconds (xToTime ((float) e.x));
                        return lane->lane->valueToString (curve.getValueAt (time)) + " at " + bars (time)
                             + ". Drag up or down to move this segment; Alt-drag to bend it; double-click a bent one to straighten it.";
                    }()
                                 : juce::String ("Double-click to add a point. Click to select, drag to select points with a box."));
        return;
    }

    Drag mode = Drag::none;
    const auto inRuler = rulerArea().contains (e.getPosition());
    if (inRuler)
        mode = rulerDragAt (e.x);
    auto* clip = inRuler ? nullptr : clipAt (e.getPosition(), mode);
    if (const auto id = clip != nullptr ? clip->itemID : te::EditItemID(); id != hovered)
    {
        hovered = id;
        repaint();
    }
    setMouseCursor (mode == Drag::trimStart || mode == Drag::trimEnd || mode == Drag::loopStart || mode == Drag::loopEnd
                    || mode == Drag::fadeIn || mode == Drag::fadeOut || mode == Drag::crossfade
                        ? juce::MouseCursor::LeftRightResizeCursor
                        : mode == Drag::gain ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
    setTooltip (inRuler ? "Click or drag to move the playhead. Shift-drag to set the loop; drag its ends to change it. Snaps to the grid; hold Alt for free."
              : mode == Drag::gain ? "Clip gain: drag up or down (Ctrl for fine), double-click for 0 dB."
              : mode == Drag::fadeIn || mode == Drag::fadeOut ? "Fade: drag in or out. Double-click to remove it."
              : mode == Drag::crossfade ? "Crossfade: drag sideways to set its length. Double-click to remove it."
              : mode == Drag::move ? "Click to select, Ctrl-click to add or remove, drag to move every selected clip. Drag on empty space to select with a box."
                                   : juce::String());
}

void ArrangementView::mouseExit (const juce::MouseEvent&)
{
    if (hovered.isValid())
    {
        hovered = {};
        repaint();
    }
}

void ArrangementView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto delta = wheel.deltaY != 0.0f ? wheel.deltaY : wheel.deltaX;

    if (e.mods.isCommandDown())   // zoom time around the mouse
    {
        const auto anchor = xToTime ((float) e.x);
        pixelsPerSecond = juce::jlimit (1.0, 4000.0, pixelsPerSecond * std::pow (2.0, delta * 2.0));
        viewStart = anchor - (e.x - lanesArea().getX()) / pixelsPerSecond;
    }
    else if (e.mods.isShiftDown() || wheel.deltaY == 0.0f)
    {
        viewStart -= delta * 4.0 * t.size.track / pixelsPerSecond;
    }
    else
    {
        scrollY -= juce::roundToInt (delta * 4.0f * (float) t.size.track);
    }

    clampScroll();
    resized();
}

void ArrangementView::refreshHeaders()
{
    for (auto& header : headers)
        header->refresh();
}

void ArrangementView::deleteSelection()
{
    const auto clips = selection.getClips();
    if (clips.isEmpty())
        return;

    edit.getUndoManager().beginNewTransaction();
    for (auto* clip : clips)
        clip->removeFromParent();
    selection.selectClips ({});
}

bool ArrangementView::soundsOver (const juce::Array<juce::File>& files, juce::Point<int> position)
{
    if (files != soundsHover.files)   // read their lengths once per drag
    {
        soundsHover.files = files;
        soundsHover.length = 0.0;
        for (const auto& file : files)
            if (! isMidiFile (file))
                soundsHover.length += te::AudioFile (edit.engine, file).getLength();
    }

    // Sounds go on audio lanes and MIDI files on MIDI and beat lanes; either can start a new track.
    const auto anyMidi = std::any_of (files.begin(), files.end(), isMidiFile);
    const auto anySound = ! std::all_of (files.begin(), files.end(), isMidiFile);
    const auto fits = [&] (te::AudioTrack& t) { return (! anySound || takesSounds (t)) && (! anyMidi || playsMidi (t)); };
    const auto tracks = te::getAudioTracks (edit);
    // Under every row (Main's included): a new track. On a lane or Main's rows: nowhere.
    const auto row = position.y >= lanesArea().getY() - scrollY + rowsBottom ? tracks.size() : tracks.indexOf (trackAt (position.y));
    auto track = -1;
    if (lanesArea().contains (position) && row >= 0)
        track = row >= tracks.size() || fits (*tracks[row]) ? row : -1;

    const auto at = te::TimePosition::fromSeconds (std::max (0.0, xToTime ((float) position.x)));
    const auto start = snapped (at);
    if (track != soundsHover.track || start != soundsHover.start)
    {
        soundsHover.track = track;
        soundsHover.start = start;
        repaint();
    }
    return track >= 0;
}

void ArrangementView::soundsGone()
{
    soundsHover = {};
    repaint();
}

void ArrangementView::dropSounds (const juce::Array<juce::File>& files, juce::Point<int>)
{
    const auto tracks = te::getAudioTracks (edit);
    drop (soundsHover.track < tracks.size() ? tracks[soundsHover.track] : nullptr, soundsHover.start, files);
}

bool ArrangementView::takesFile (const juce::File& file) const
{
    return isSampleFile (file) || isMidiFile (file);
}

void ArrangementView::loadSound (const juce::File& file)
{
    if (auto* track = dynamic_cast<te::AudioTrack*> (selection.getTrack()); track != nullptr && takesSounds (*track))
        drop (track, edit.getTransport().getPosition(), { file });
}

void ArrangementView::importSounds (const juce::Array<juce::File>& files)
{
    auto* track = dynamic_cast<te::AudioTrack*> (selection.getTrack());
    drop (track != nullptr && takesSounds (*track) ? track : nullptr, edit.getTransport().getPosition(), files);
}

void ArrangementView::drop (te::AudioTrack* track, te::TimePosition start, const juce::Array<juce::File>& files)
{
    const auto count = te::getAudioTracks (edit).size();
    edit.getUndoManager().beginNewTransaction();
    auto sounds = files;
    sounds.removeIf (isMidiFile);
    auto problem = sounds.isEmpty() ? juce::String() : dropAudioClips (edit, track, start, sounds);
    juce::Array<te::Clip*> imported;
    for (const auto& file : files)
        if (isMidiFile (file))
        {
            // The first file's first part goes on the lane it was dropped on; everything else on new tracks.
            const auto result = importMidiFile (edit, imported.isEmpty() ? track : nullptr, file, start);
            for (auto* clip : result.clips)
                imported.add (clip);
            if (problem.isEmpty())
                problem = result.problem;
        }
    if (! imported.isEmpty())
        selection.selectClips (imported);
    if (problem.isNotEmpty() && onNotice != nullptr)
        onNotice (problem);
    if (te::getAudioTracks (edit).size() > count)   // the new track
        selection.selectTrack (te::getAudioTracks (edit).getLast());
}
} // namespace wwd
