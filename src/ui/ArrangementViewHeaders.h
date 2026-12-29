#pragma once

#include "ArrangementView.h"
#include "DragFeel.h"
#include "TrackMenus.h"
#include "LevelMeter.h"
#include "ColourMenu.h"
#include "AudioView.h"
#include "ClipPicture.h"
#include "ClipRows.h"
#include "engine/CellRecorder.h"
#include "engine/AppSettings.h"
#include "engine/Bounce.h"
#include "engine/Clips.h"
#include "engine/MidiFiles.h"
#include "theme/Icons.h"
#include "theme/ThemeText.h"
#include "theme/TrackMark.h"
#include "StyleMenu.h"
#include "StatusBar.h"
#include "engine/Beat.h"
#include "engine/Devices.h"
#include "engine/Presets.h"
#include "engine/Session.h"
#include "engine/Mixer.h"
#include "engine/Transport.h"
#include "engine/Automation.h"
#include "theme/PostEffect.h"
#include "theme/RenderCaches.h"

namespace wwd
{
inline const char* const backText = "Back to arrangement";

/** Read, Touch, Latch and Write for a track, its own ticked (automation.md "Recording automation"). */
inline juce::PopupMenu modeMenu (te::Track& track)
{
    juce::PopupMenu menu;
    using enum te::AutomationMode;
    for (auto mode : { read, touch, latch, write })
        menu.addItem (modeName (mode), true, modeOf (track) == mode, [t = te::Track::Ptr (&track), mode] { setMode (*t, mode); });
    return menu;
}

/** A header's A toggle (automation.md, DRAFT): click shows or hides the track's lanes, right-click picks its mode. While
    the mode writes, a dot in the record colour sits at its top right (the automated mark's size), open or not. */
class AutomationToggle final : public IconButton
{
public:
    explicit AutomationToggle (te::Track& t) : IconButton ("automation", "A"), track (&t)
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
        IconButton::lookAndFeelChanged();
    }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        IconButton::paintButton (g, over, down);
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

/** One track's header. On top its name, then takes and automation lanes; under them mute and solo, then recording: arm,
    monitor and the input. A row too low for both keeps mute and solo beside the name. Click to select, right-click for
    its menu. */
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
            clickArm (*track, addsToSelection (juce::ModifierKeys::currentModifiers));
            refreshAll();
        };
        arm.setTooltip ("Record-arm: Rec records onto this track. Click arms only this track; Shift-click adds it to the armed ones.");
        mute.setTooltip ("Mute");
        solo.setTooltip ("Solo: hear only soloed tracks.");
        monitor.setTooltip ("Input monitoring: hear the input through the track.");
        input.setTooltip ("Input: what this track records from.");
        mute.onClick    = [this] { toggleTogether (view.selection.tracksFor (*track), *track, isMuted, toggleMute); };
        solo.onClick    = [this] { toggleTogether (view.selection.tracksFor (*track), *track, isSoloed, toggleSolo); };
        fold.setTooltip ("Fold: hide or show the tracks in this group. They play either way.");
        fold.onClick    = [this] { setFolded (*track, ! isFolded (*track)); };
        monitor.onClick = [this] { setMonitoring (*track, ! isMonitoring (*track)); refresh(); };
        input.onChange  = [this] { setTrackInput (*track, input.getSelectedItemIndex()); refresh(); };

        takesButton.setTooltip ("Takes: click to show or hide what you've recorded over this track, and pick the parts that play.");
        takesButton.onClick = [this] { takes::setShown (*track, ! takes::isShown (*track)); };

        for (auto* b : std::initializer_list<juce::Button*> { &arm, &mute, &solo, &monitor, &automation, &takesButton, &fold })
        {
            b->setWantsKeyboardFocus (false);   // Space and R stay transport shortcuts
            addAndMakeVisible (b);
        }

        input.setWantsKeyboardFocus (false);
        addAndMakeVisible (name);
        addAndMakeVisible (input);
        addAndMakeVisible (meter);
        lookAndFeelChanged();
        refresh();
    }

    te::AudioTrack& getTrack() { return *track; }

    void refreshMeter()
    {
        meter.showInput (unmonitoredInputLevel (*track));
        meter.refresh();
    }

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
        arm.setEnabled (canArm (*track));
        monitor.setEnabled (getTrackInput (*track) > 0);

        // A bus has no input: its mark stands where the record controls would be (paint). (A beat track records from the
        // keys like any MIDI track, beat.md 9.0b.)
        const auto bus = isBus (*track);
        for (auto* c : std::initializer_list<juce::Component*> { &arm, &monitor, &input })
            c->setVisible (! bus);
        if (const auto group = isGroup (*track); group != fold.isVisible())
        {
            fold.setVisible (group);
            resized();
        }
        fold.folded = isFolded (*track);
        fold.repaint();
        solo.setColour (juce::TextButton::textColourOffId, isSoloSafe (*track) ? ThemeLookAndFeel::theme (*this).roles.accent : ThemeLookAndFeel::theme (*this).roles.textPrimary);
        solo.setTooltip (isSoloSafe (*track) ? "Solo. This track is solo-safe: soloing others never silences it." : "Solo: hear only soloed tracks.");
        if (const auto d = groupDepth (*track); d != depth)
        {
            depth = d;
            resized();
        }
        takesButton.setToggleState (takes::isShown (*track), juce::dontSendNotification);
        if (const auto any = ! takes::lanesOf (*track).empty(); any != takesButton.isVisible())
        {
            takesButton.setVisible (any);
            resized();
        }
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto bounds = getLocalBounds().withTrimmedLeft (indent()).toFloat();
        paintHeader (g, *this, t, bounds, "arrangement/header");
        const auto& header = t.material (t.partsOf ("arrangement/header").header.material, "arrangement/header");
        const auto radius = materialRadius (header, bounds);

        // The track's mark: its type or its colour.
        const auto& mark = t.partsOf ("arrangement/track").track.mark;
        const auto colour = ! mark.trackColour && ! hasPickedColour (*track) ? (playsMidi (*track) ? t.roles.trackMidi : t.roles.trackAudio)
                                                                             : t.trackColour (colourIndex (*track));
        paintTrackMark (g, *this, t, mark, bounds.withTrimmedBottom ((float) t.line), radius, name.getBounds().toFloat(), colour);

        if (isBus (*track) && ! isGroup (*track))
        {
            g.setColour (t.roles.textFaint);
            if (t.partsOf ("window/icon").icon.letters)
                ThemeText::draw (g, t, TextStyle::button, "B", arm.getBounds().toFloat(), juce::Justification::centred);
            else
                paintIcon (g, t, iconNamed (t, "bus"), arm.getBounds().toFloat().withSizeKeepingCentre ((float) t.size.portalIcon, (float) t.size.portalIcon));
        }
        if (view.selection.isSelected (*track))
            paintSelection (g, t, bounds, radius, "arrangement/header");
    }

    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        auto inside = getLocalBounds().withTrimmedLeft (indent()).withTrimmedBottom (t.line);
        inside.removeFromRight (t.space.s);
        meter.setBounds (inside.removeFromRight (meter.widthNeeded()).reduced (0, t.space.xs));
        const auto small = getHeight() < 2 * t.size.row + t.space.xs;   // only the name fits: the rest is drawn out of the way
        auto area = inside.reduced (t.space.m, std::max (0, small ? (getHeight() - t.size.row) / 2 : (getHeight() - 2 * t.size.row - t.space.xs) / 2));
        auto top = area.removeFromTop (t.size.row);
        const auto atRight = [&] (juce::Component& c)
        {
            c.setBounds (top.removeFromRight (t.size.toggle));
            top.removeFromRight (t.space.xxs);
        };
        const auto atLeft = [&] (juce::Component& c)
        {
            c.setBounds (area.removeFromLeft (t.size.toggle));
            area.removeFromLeft (t.space.xxs);
        };
        atRight (automation);
        if (takesButton.isVisible())
            atRight (takesButton);
        area = small ? area.withY (getHeight()).withHeight (t.size.row) : area.withTrimmedTop (t.space.xs);
        if (small)
        {
            atRight (solo);
            atRight (mute);
        }
        else
        {
            atLeft (mute);
            atLeft (solo);
            area.removeFromLeft (t.space.xs);
        }
        atLeft (arm);
        atLeft (monitor);
        input.setBounds (area.withTrimmedLeft (t.space.xxs));
        if (fold.isVisible())
            fold.setBounds (top.removeFromLeft (t.size.toggle));
        name.setBounds (top.withTrimmedLeft (trackMarkRoom (t, t.partsOf ("arrangement/track").track.mark)));
    }

    int indent() const { return depth * ThemeLookAndFeel::theme (*this).space.m; }

    void lookAndFeelChanged() override
    {
        const auto& r = ThemeLookAndFeel::theme (*this).roles;
        arm.setColour (juce::TextButton::textColourOnId, r.stateRecord);
        mute.setColour (juce::TextButton::textColourOnId, r.stateWarning);
        solo.setColour (juce::TextButton::textColourOnId, r.accent);
        monitor.setColour (juce::TextButton::textColourOnId, r.accent);
        takesButton.setColour (juce::TextButton::textColourOnId, r.accent);
        resized();
    }

    void mouseDoubleClick (const juce::MouseEvent&) override { name.showEditor(); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        pressedInSelection = ! clickTrack (view.selection, *track, e.mods);
        if (! e.mods.isPopupMenu())
        {
            view.headerDown (*track, nullptr, e.getEventRelativeTo (&view));
            return;
        }
        // Actions on the selected tracks, this one among them.
        juce::PopupMenu menu;
        if (arm.isVisible())
            view.actions.addTo (menu, "track.arm", &view);
        view.actions.addTo (menu, "track.showAutomation", &view);
        if (takesButton.isVisible())
            view.actions.addTo (menu, "track.showTakes", &view);
        for (auto* id : { "track.freeze", "track.bounce" })
            view.actions.addTo (menu, id, &view);
        menu.addSubMenu ("Automation mode", modeMenu (*track));
        addOrganiseItems (menu, view.actions, &view, view.selection, *track, ThemeLookAndFeel::theme (*this));
        view.actions.addTo (menu, "track.rename", &view);
        view.actions.addTo (menu, "track.savePreset", &view);
        view.actions.addTo (menu, "track.rack", &view);
        view.actions.addTo (menu, "track.duplicate", &view);
        view.actions.addTo (menu, "track.duplicateEmpty", &view);
        view.actions.addTo (menu, "track.delete", &view);   // destroys this header via the edit change
        styleMenu::show (std::move (menu));
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! e.mods.isPopupMenu())
            view.headerDragged (e.getEventRelativeTo (&view));
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            return;
        if (pressedInSelection && ! e.mouseWasDraggedSinceMouseDown())   // a plain click on one of several: just it
        {
            view.selection.selectTrack (track.get());
            view.selection.pickTracks();
        }
        view.headerUp();   // may rebuild the headers, later
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        setMouseCursor (view.onRowEdge (*track, nullptr, e.getEventRelativeTo (&view).getPosition()) ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
    }

    void editName() { name.showEditor(); }

private:
    ArrangementView& view;
    te::AudioTrack::Ptr track;

    /** Arming one track can disarm the others. */
    void refreshAll() { view.refreshHeaders(); }
    juce::Label name;
    /** A group's fold mark, before its name. */
    struct FoldButton final : juce::TextButton
    {
        bool folded = false;
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            if (over || down)
                getLookAndFeel().drawButtonBackground (g, *this, findColour (buttonColourId), over, down);
            paintChevron (g, ThemeLookAndFeel::theme (*this), getLocalBounds().toFloat().getCentre(), folded ? Chevron::right : Chevron::down);
        }
    };
    IconButton arm { "record", "R" }, mute { "mute", "M" }, solo { "solo", "S" }, monitor { "input", "I" }, takesButton { "takes", "T" };
    FoldButton fold;
    int depth = 0;                     // groups it's inside: how far in it sits
    bool pressedInSelection = false;   // the press kept several selected, in case it's a drag
    AutomationToggle automation { *track };
    LevelMeter meter { *meterOf (*track), "arrangement/header/meter" };
    juce::ComboBox input;
    juce::StringArray inputList;
};

//==============================================================================
/** Main's header, at the bottom of the arrangement: its name and the A toggle for its lanes (automation.md). */
class ArrangementView::MainHeader final : public juce::Component
{
public:
    MainHeader (te::Track& t, Selection& s) : track (&t), selection (s)
    {
        tagElement (*this, "arrangement/track");
        name.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (name);
        addAndMakeVisible (automation);
        addAndMakeVisible (meter);
        lookAndFeelChanged();
        refresh();
    }

    te::Track& getTrack() { return *track; }
    void refresh() { automation.refresh(); }
    void refreshMeter() { meter.refresh(); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        clickTrack (selection, *track, e.mods);
        if (! e.mods.isPopupMenu())
            return;
        juce::PopupMenu menu;
        menu.addItem ("Show automation", true, lanesOpen (*track), [t = track] { setLanesOpen (*t, ! lanesOpen (*t)); });
        menu.addSubMenu ("Automation mode", modeMenu (*track));
        styleMenu::show (std::move (menu));
    }

    void paint (juce::Graphics& g) override
    {
        paintHeader (g, *this, ThemeLookAndFeel::theme (*this), getLocalBounds().toFloat(), "arrangement/header");
    }

    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        auto inside = getLocalBounds().withTrimmedLeft (t.space.m).withTrimmedRight (t.space.s);
        meter.setBounds (inside.removeFromRight (meter.widthNeeded()).reduced (0, t.space.xs));   // in line with the tracks'
        auto area = inside.withTrimmedRight (t.space.s).withSizeKeepingCentre (inside.getWidth() - t.space.s, t.size.row);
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
    Selection& selection;
    juce::Label name { {}, "Main" };
    AutomationToggle automation { *track };
    LevelMeter meter { *meterOf (*track), "arrangement/header/meter" };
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
        name.setTooltip ("The parameter this lane shows: click to choose another. Drag it to move the lane.");
        name.onClick = [this]
        {
            if (view.headerDrag.kind <= HeaderDrag::Kind::pressed)   // not the end of dragging the lane
                choose();
        };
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
        for (auto* b : std::initializer_list<juce::Button*> { &name, &on, &add, &hide })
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

    /** The control's name, and whose it is while Main's lanes scroll under the last track. */
    void showName()
    {
        name.setButtonText ((track->isMasterTrack() && view.pinnedTop > view.tracksBottom && view.isMainPinned() ? "Main " : "") + laneName (*param));
    }

    void refresh()
    {
        showName();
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
        {
            juce::PopupMenu menu;
            menu.addItem ("On", on.isEnabled(), on.getToggleState(), [safe = juce::Component::SafePointer (this)] { if (safe != nullptr) safe->on.onClick(); });
            menu.addItem ("Hide lane", [safe = juce::Component::SafePointer (this)] { if (safe != nullptr) safe->hide.onClick(); });
            menu.addSeparator();
            menu.addSubMenu ("Automation mode", modeMenu (*track));   // the track's, so every lane offers it
            styleMenu::show (std::move (menu));
        }
        else if (e.eventComponent == this || e.eventComponent == &name)
        {
            view.selection.selectTrack (track.get());
            view.selection.selectPoints (param.get(), {});   // the lane is what's picked now, not clips
            view.headerDown (*track, param.get(), e.getEventRelativeTo (&view));
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) view.headerDragged (e.getEventRelativeTo (&view)); }
    void mouseUp (const juce::MouseEvent& e) override   { if (! e.mods.isPopupMenu()) view.headerUp(); }
    void mouseMove (const juce::MouseEvent& e) override
    {
        setMouseCursor (view.onRowEdge (*track, param.get(), e.getEventRelativeTo (&view).getPosition()) ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
    }

    /** Buttons ignore right-clicks here: the header's mouseDown (listening to them) shows the mode menu instead. */
    struct LeftClickButton : juce::TextButton
    {
        using juce::TextButton::TextButton;
        void mouseDown (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) juce::TextButton::mouseDown (e); }
        void mouseUp (const juce::MouseEvent& e) override   { if (! e.mods.isPopupMenu()) juce::TextButton::mouseUp (e); }
    };

private:
    ArrangementView& view;
    te::Track::Ptr track;
    te::AutomatableParameter::Ptr param;
    /** The parameter: a drop-down's mark says there are others to choose. */
    struct ParameterButton final : LeftClickButton
    {
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const auto& t = ThemeLookAndFeel::theme (*this);
            getLookAndFeel().drawButtonBackground (g, *this, findColour (buttonColourId), over, down);
            g.setColour (ThemeLookAndFeel::buttonInk (*this, down));
            ThemeText::draw (g, t, TextStyle::button, getButtonText(), getLocalBounds().withTrimmedLeft (t.space.s).withTrimmedRight (2 * t.space.m).toFloat(), juce::Justification::centredLeft);
            paintChevron (g, t, { (float) (getWidth() - t.space.m), (float) getHeight() / 2.0f }, Chevron::down);
        }
    };
    ParameterButton name;
    LeftClickButton on { "On" }, add { "+" }, hide { "x" };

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
/** One take lane's header: its name (double-click to rename), Use (all of it) and x (delete it). */
class ArrangementView::TakeHeader final : public juce::Component
{
public:
    TakeHeader (ArrangementView& v, te::Track& t, takes::Lane l) : view (v), track (&t), take (l)
    {
        tagElement (*this, "arrangement/header");
        name.setEditable (false, true);
        name.onTextChange = [this]
        {
            track->edit.getUndoManager().beginNewTransaction();
            takes::rename (take, name.getText(), &track->edit.getUndoManager());
        };
        name.addMouseListener (this, false);
        useAll.setTooltip ("Play all of this take. Drag across the take itself to play only a part of it.");
        useAll.onClick = [this] { view.useTake ({ track, {}, 0, 0, take }, std::nullopt); };
        remove.setTooltip ("Delete this take. What the track plays from it stays.");
        remove.onClick = [this]
        {
            view.selection.selectTake (*track, takes::idOf (take));
            view.actions.run ("take.delete", &view);
        };
        for (auto* b : { &useAll, &remove })
        {
            b->setWantsKeyboardFocus (false);
            addAndMakeVisible (b);
        }
        addAndMakeVisible (name);
        refresh();
    }

    te::Track& getTrack()          { return *track; }
    const takes::Lane& getTake()   { return take; }
    void editName()                { name.showEditor(); }
    void refresh()                 { if (! name.isBeingEdited()) name.setText (takes::nameOf (take), juce::dontSendNotification); }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto bounds = getLocalBounds().withTrimmedLeft (t.space.m).toFloat();
        paintHeader (g, *this, t, bounds, "arrangement/header");
        if (view.selection.isSelected (take))
            paintSelection (g, t, bounds, materialRadius (t.material (t.partsOf ("arrangement/header").header.material, "arrangement/header"), bounds), "arrangement/header");
    }

    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        auto area = getLocalBounds().withTrimmedLeft (t.space.m).reduced (t.space.m, 0).withSizeKeepingCentre (getWidth() - 3 * t.space.m, t.size.row);
        remove.setBounds (area.removeFromRight (t.size.toggle));
        area.removeFromRight (t.space.xxs);
        useAll.setBounds (area.removeFromRight (t.size.toggle * 3 / 2));
        area.removeFromRight (t.space.xs);
        name.setBounds (area);
    }

    void lookAndFeelChanged() override { resized(); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        view.selection.selectTake (*track, takes::idOf (take));
        if (e.mods.isPopupMenu())
            view.showTakeMenu (*track, take);
    }

private:
    ArrangementView& view;
    te::Track::Ptr track;
    takes::Lane take;
    juce::Label name;
    juce::TextButton useAll { "Use" }, remove { "x" };
};

//==============================================================================
} // namespace wwd
