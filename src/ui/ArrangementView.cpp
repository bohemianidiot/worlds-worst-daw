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
#include "AppearanceControls.h"
#include "engine/Mixer.h"
#include "engine/Transport.h"
#include "engine/Automation.h"
#include "theme/PostEffect.h"
#include "theme/RenderCaches.h"

namespace wwd
{
namespace
{
const char* const backText = "Back to arrangement";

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
} // namespace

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
ArrangementView::ArrangementView (te::Edit& e, AppPropertyStorage& store, Selection& s, SongWatcher& w, Actions& a, ClipClipboard& c)
    : curves (*this, a, *this), edit (e), storage (store), selection (s), watcher (w), actions (a), clipboard (c),
      timeline (e, s, w, a, *this, { [this] (double seconds) { return timeToX (seconds); },
                                     [this] (float x) { return xToTime (x); },
                                     [this] (te::TimePosition time) { return snapped (time); },
                                     [this] { return storage.get (settings::sectionsMoveMusic); },
                                     [this] { return std::pair (storage.get (settings::newSectionBars), storage.get (settings::newSectionsNumbered)); } })
{
    // Automation lanes: the shared curve-lane gestures, on the selection's lane and points (automation.md).
    const auto parameterOf = [] (const CurveLane& lane) { return &dynamic_cast<const ParameterLane&> (lane).parameter(); };
    curves.selectedIn = [this, parameterOf] (const CurveLane& lane)
    {
        return selection.getLane() == parameterOf (lane) ? selection.getPoints() : juce::Array<int>();
    };
    curves.select = [this, parameterOf] (const CurveLane& lane, const juce::Array<int>& points) { selection.selectPoints (parameterOf (lane), points); };
    curves.colourOf = [this, parameterOf] (const CurveLane& lane) -> std::optional<juce::Colour>
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto* parameter = parameterOf (lane);
        const auto row = std::find_if (rows.begin(), rows.end(), [&] (const Row& r) { return r.lane.get() == parameter; });
        if (row == rows.end() || row->track->isMasterTrack() || ! t.partsOf ("arrangement/track").track.laneColour)
            return {};
        // A track colour too near the lane's to follow gives way to the usual line.
        const auto colour = t.trackColour (colourIndex (*row->track));
        const auto under = over (t.roles.trackLane, shownOver (panelMaterial (t), Backdrop::behind (*this, lanesArea().getCentre().toFloat(), t)));
        return contrastRatio (colour, under) >= 2.0 ? std::optional (colour) : std::nullopt;
    };
    curves.snap = [this] (double seconds, const juce::ModifierKeys&) { return snapped (te::TimePosition::fromSeconds (seconds)).inSeconds(); };
    curves.movePlayhead = [this] (double seconds, bool)   // snapped() sees Alt itself
    {
        if (! isAnythingRecording (edit))
            placePlayhead (seconds);
    };
    curves.shared = &clipboard;
    curves.geometryOf = [this] (const CurveLane& lane)
    {
        const auto* row = rowFor (lane);
        return row != nullptr ? geometryOf (*row) : LaneGeometry();   // gone: the drag ends
    };
    curves.timeText = [this] (double seconds)
    {
        const auto bb = edit.tempoSequence.toBarsAndBeats (te::TimePosition::fromSeconds (seconds));
        return juce::String (bb.bars + 1) + "." + juce::String (bb.getWholeBeats() + 1);
    };
    curves.laneMenuItems = [this] (juce::PopupMenu& menu, std::shared_ptr<const CurveLane>)
    {
        menu.addSeparator();
        menu.addSubMenu ("Grid", gridMenu (edit));
    };

    addAndMakeVisible (timeline);
    addActions();
    makeProperties (*this, describe(), &storage, actions, *this, true);
    addAndMakeVisible (headerColumn);
    addAndMakeVisible (mainColumn);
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
        for (const auto& d : stockDevices())
            if (d.kind == DeviceKind::instrument)
                instruments.addItem (d.name, [add, type = juce::String (d.type)] { add ([type] (te::Edit& e) { return addMidiTrack (e, createStock (e, type)); }); });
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

void ArrangementView::placePlayhead (double seconds)
{
    const auto time = te::TimePosition::fromSeconds (std::max (0.0, seconds));
    movePlayhead (edit, clicksSnap == nullptr || clicksSnap() ? snapped (time) : time);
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
    for (auto& header : takeHeaders)
        header->repaint();
    refreshProperties();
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

bool ArrangementView::isMainPinned() const
{
    return pinsMain (edit) && 2 * (rowsBottom - tracksBottom) <= lanesArea().getHeight();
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
        if (r.isTrack() && isInRow (r, y))
            return dynamic_cast<te::AudioTrack*> (r.track.get());   // Main's row: none
    return nullptr;
}

void ArrangementView::layoutRows()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    rows.clear();
    trackTops.clear();
    trackHeights.clear();
    int y = 0;
    const auto addRows = [&] (te::Track& track, int height)
    {
        rows.push_back ({ &track, {}, y, height });
        y += height;
        if (takes::isShown (track))
            for (const auto& take : takes::lanesOf (track))
            {
                rows.push_back ({ &track, {}, y, laneHeightOf (track), take });
                y += laneHeightOf (track);
            }
        if (lanesOpen (track))
            for (auto* lane : shownLanes (track))
            {
                rows.push_back ({ &track, lane, y, laneHeightOf (track) });
                y += laneHeightOf (track);
            }
    };
    for (auto* track : te::getAudioTracks (edit))
    {
        trackTops.push_back (y);
        trackHeights.push_back (isHiddenByFold (*track) ? 0 : heightOf (*track));
        if (trackHeights.back() > 0)
            addRows (*track, trackHeights.back());
    }
    tracksBottom = y;
    if (auto* main = edit.getMasterTrack())
        addRows (*main, t.size.row + 2 * t.space.s);
    rowsBottom = y;
}

const ArrangementView::Row* ArrangementView::laneAt (int y) const
{
    for (const auto& r : rows)
        if (r.lane != nullptr && isInRow (r, y))
            return &r;
    return nullptr;
}

const ArrangementView::Row* ArrangementView::takeAt (int y) const
{
    for (const auto& r : rows)
        if (r.take.isValid() && isInRow (r, y))
            return &r;
    return nullptr;
}

juce::Rectangle<int> ArrangementView::laneArea (const Row& r) const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    return juce::Rectangle<int> (lanesArea().getX(), rowTop (r), lanesArea().getWidth(), r.height).reduced (0, t.space.s);
}

LaneGeometry ArrangementView::geometryOf (const Row& r) const
{
    return { laneArea (r).toFloat(), (float) lanesArea().getX(), (float) getWidth(),
             [this] (double seconds) { return timeToX (seconds); }, [this] (float x) { return xToTime (x); } };
}

const ArrangementView::Row* ArrangementView::rowFor (const CurveLane& lane) const
{
    for (const auto& r : rows)
        if (r.lane != nullptr && laneIdOf (*r.lane) == lane.id())
            return &r;
    return nullptr;
}

std::unique_ptr<ParameterLane> ArrangementView::selectedLane() const
{
    return selection.getLane() != nullptr ? std::make_unique<ParameterLane> (*selection.getLane()) : nullptr;
}

juce::Rectangle<int> ArrangementView::clipBounds (te::Clip& clip, int trackIndex) const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto pos = clip.getPosition();
    const auto x1 = juce::roundToInt (timeToX (pos.getStart().inSeconds()));
    const auto x2 = juce::roundToInt (timeToX (pos.getEnd().inSeconds()));
    if (trackPixels (trackIndex) == 0)
        return {};   // in a folded group
    return { x1, trackTop (trackIndex) + t.space.xxs, std::max (1, x2 - x1), trackPixels (trackIndex) - 2 * t.space.xxs };   // the track's own row
}

te::Clip* ArrangementView::clipAt (juce::Point<int> p, Drag& mode) const
{
    if (! tracksArea().contains (p))
        return nullptr;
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

juce::Rectangle<int> ArrangementView::backArea (int trackIndex) const
{
    auto* track = te::getAudioTracks (edit)[trackIndex];
    if (track == nullptr || trackPixels (trackIndex) == 0 || ! playsCells (*track))
        return {};
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto height = std::min (t.size.row, trackPixels (trackIndex) - 2 * t.space.xxs);
    return { lanesArea().getX() + t.space.m, trackTop (trackIndex) + (trackPixels (trackIndex) - height) / 2, ThemeText::fitWidth (t, TextStyle::button, backText), height };
}

te::AudioTrack* ArrangementView::backAt (juce::Point<int> p) const
{
    if (! tracksArea().contains (p))
        return nullptr;
    const auto tracks = te::getAudioTracks (edit);
    for (int i = 0; i < tracks.size(); ++i)
        if (backArea (i).contains (p))
            return tracks[i];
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
    const auto content = underTracks() + t.size.row + 2 * t.space.m;
    scrollY = juce::jlimit (0, std::max (0, content - tracksArea().getHeight()), scrollY);
    viewStart = std::max (0.0, viewStart);
}

//==============================================================================
void ArrangementView::paint (juce::Graphics& g)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto lanes = lanesArea();
    const auto trackLanes = tracksArea();   // above Main's strip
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
        const juce::Graphics::ScopedSaveState keep (g);
        g.reduceClipRegion (areaOf (r).expanded (0, t.line));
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
        if (isPinned (r) && r.isTrack())   // over the last track, wherever the scroll cut it
            g.fillRect ((float) lane.getX(), (float) lane.getY(), (float) lane.getWidth(), lw);
    }

    // One header down the corner: the ruler rows' names and the grid button under them read as a single column.
    paintHeader (g, *this, t, juce::Rectangle<float> (0.0f, 0.0f, (float) t.size.trackHeader, (float) (timeline.getHeight() + t.size.ruler)), "arrangement/header", Side::right);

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

    // Sections washed down the tracks, if asked for (timeline.md "Sections").
    if (const auto shading = storage.get (settings::sectionShading); shading != SectionShading::off)
    {
        const auto alpha = t.partsOf ("arrangement/sectionShade").clip.fill;
        const auto all = sections (edit);
        for (int i = 0; i < (int) all.size(); ++i)
        {
            if (shading == SectionShading::bands && i % 2 == 0)
                continue;
            const auto x1 = std::max ((float) lanes.getX(), timeToX (all[(size_t) i]->getPosition().getStart().inSeconds()));
            const auto x2 = std::min ((float) getWidth(), timeToX (all[(size_t) i]->getPosition().getEnd().inSeconds()));
            if (x2 <= x1)
                continue;
            const auto colour = shading == SectionShading::bands ? t.roles.textPrimary : t.trackColour (sectionColourIndex (*all[(size_t) i]));
            g.setColour (colour.withAlpha (alpha));
            g.fillRect (juce::Rectangle<float> (x1, (float) lanes.getY(), x2 - x1, (float) lanes.getHeight()));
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
    g.reduceClipRegion (trackLanes);
    for (int i = 0; i < tracks.size(); ++i)
    {
        for (auto* clip : tracks[i]->getClips())
        {
            const auto r = clipBounds (*clip, i);
            if (! r.intersects (lanes))
                continue;

            const auto& part = t.partsOf ("arrangement/clip").clip;
            const auto trackColour = t.trackColour (colourIndex (*clip));   // its own, else the track's
            const auto fill = usesTrackColour (part, *clip) ? trackColour.withAlpha (part.fill) : clipColour (t, part, *clip);
            const auto under = over (t.trackColour (colourIndex (*tracks[i])).withAlpha (laneTint), over (t.roles.trackLane, panel));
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
                    drawBeats (art, *beats, inner, drawn);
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
                            drawSound (art, *thumbnailFor (*wave), *wave, area, { from, from + (end - segmentStart) });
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
                        art.setColour (note.repeat > 0 ? lines.withMultipliedAlpha (part.repeat) : lines);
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
            ThemeText::draw (g, t, TextStyle::small, clip->getName() + variationName (*clip) + (std::abs (gain) >= 0.05f ? "  " + formatDb (gain) + " dB" : juce::String()),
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

    // A track playing its cells: its arrangement isn't heard, so it's dimmed, with the way back on it (session.md).
    for (int i = 0; i < tracks.size(); ++i)
        if (const auto back = backArea (i); ! back.isEmpty())
        {
            g.setColour (t.roles.notesOutside);
            g.fillRect (lanes.withY (trackTop (i)).withHeight (trackPixels (i)));
            const auto& material = t.material (MaterialRole::raised, "arrangement/back");
            paintMaterial (g, back.toFloat(), material, { t, this });
            g.setColour (textColour (material, t.roles.accent));
            ThemeText::draw (g, t, TextStyle::button, backText, back.toFloat(), juce::Justification::centred);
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

    g.restoreState();
    for (const auto& r : rows)
    {
        if (r.isTrack() || ! laneArea (r).intersects (areaOf (r)))
            continue;
        const juce::Graphics::ScopedSaveState keep (g);
        g.reduceClipRegion (areaOf (r));
        r.lane != nullptr ? curves.paint (g, ParameterLane (*r.lane), geometryOf (r)) : drawTake (g, r);
    }
    g.saveState();
    g.reduceClipRegion (lanes);

    if (const auto drawn = drag == Drag::box ? box : curves.boxBeingDrawn(); ! drawn.isEmpty())
    {
        g.setColour (t.roles.selectionBox);
        g.fillRect (drawn);
        g.setColour (t.roles.accent);
        g.drawRect (drawn, t.line);
    }
    g.restoreState();

    // Sounds dragged over: a ghost of their length where they'd land, and a line where a new track would go.
    if (soundsHover.track >= 0)
    {
        g.saveState();
        g.reduceClipRegion (trackLanes);
        g.setColour (t.roles.accent);
        const auto isNew = soundsHover.track == te::getAudioTracks (edit).size();
        const auto top = isNew ? std::min (trackTop (soundsHover.track), trackLanes.getBottom() - 2 * t.line) : trackTop (soundsHover.track);   // scrolled out of sight: along the bottom
        if (isNew)
            g.fillRect ((float) lanes.getX(), (float) top - lw, (float) lanes.getWidth(), 2.0f * lw);
        const auto x1 = timeToX (soundsHover.start.inSeconds());
        const auto x2 = timeToX (soundsHover.start.inSeconds() + soundsHover.length);
        g.drawRoundedRectangle (juce::Rectangle<float> (x1, (float) (top + t.space.xxs), std::max (lw, x2 - x1),
                                                        (float) ((trackPixels (soundsHover.track) > 0 ? trackPixels (soundsHover.track) : t.size.track) - 2 * t.space.xxs)).reduced (lw / 2),
                                (float) t.radius.s, 2.0f * lw);
        g.restoreState();
    }

    // The time range, or the edit cursor.
    if (const auto range = selection.getRange())
    {
        const juce::Graphics::ScopedSaveState keep (g);
        g.reduceClipRegion (trackLanes);
        const auto x1 = timeToX (range->time.getStart().inSeconds()), x2 = timeToX (range->time.getEnd().inSeconds());
        const auto all = te::getAudioTracks (edit);
        for (auto* track : range->tracks)
        {
            const auto i = all.indexOf (dynamic_cast<te::AudioTrack*> (track));
            const auto area = juce::Rectangle<float>::leftTopRightBottom (x1, (float) trackTop (i), x2, (float) (trackTop (i) + trackPixels (i)));
            g.setColour (t.roles.selectionBox);
            g.fillRect (area);
            const auto& look = t.partsOf ("arrangement/range").selection;
            const auto colour = look.colour.value_or (t.roles.accent);
            const auto edge = std::max (lw, look.width);
            paintGlow (g, area, 0.0f, colour, look.glow);
            g.setColour (colour);
            g.fillRect (area.withWidth (edge));
            if (! range->isCursor())
                g.fillRect (area.withLeft (x2 - edge));
        }
    }

    // A guide down the tracks at every marker, in its colour.
    if (storage.get (settings::markerLines))
    {
        const auto& part = t.partsOf ("arrangement/markerLine").clip;
        for (auto* marker : markers (edit))
        {
            const auto x = timeToX (marker->getPosition().getStart().inSeconds());
            if (x < (float) lanes.getX() || x > (float) getWidth())
                continue;
            const auto index = paletteColour (*marker);
            const auto colour = index.has_value() ? t.trackColour (*index) : t.roles.accent;
            const auto line = juce::Rectangle<float> (x, (float) lanes.getY(), lw, (float) lanes.getHeight());
            paintGlow (g, line, 0.0f, colour, part.glow);
            g.setColour (colour.withAlpha (part.fill));
            g.fillRect (line);
        }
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

int ArrangementView::heightOf (te::Track& track) const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto own = trackHeight (track);
    return own > 0 ? juce::jlimit (t.size.row + 2 * t.space.xs, 5 * t.size.track, own) : t.size.track;
}

int ArrangementView::laneHeightOf (te::Track& track) const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto own = laneHeight (track);
    return own > 0 ? juce::jlimit (t.size.row + 2 * t.space.xs, 5 * t.size.track, own) : t.size.automationLane;
}

bool ArrangementView::onRowEdge (te::Track& track, te::AutomatableParameter* lane, juce::Point<int> p) const
{
    for (const auto& r : rows)
        if (r.track.get() == &track && r.lane.get() == lane && ! r.take.isValid())
            return std::abs (p.y - (isPinned (r) ? rowTop (r) : rowTop (r) + r.height)) <= ThemeLookAndFeel::theme (*this).size.edgeGrab;
    return false;
}

void ArrangementView::headerDown (te::Track& track, te::AutomatableParameter* lane, const juce::MouseEvent& e)
{
    headerDrag = {};
    headerDrag.kind = onRowEdge (track, lane, e.getPosition()) ? HeaderDrag::Kind::height : HeaderDrag::Kind::pressed;
    headerDrag.track = &track;
    headerDrag.upward = track.isMasterTrack() && isMainPinned();
    headerDrag.lane = lane;
    headerDrag.fromY = e.y;
    headerDrag.heightFrom = lane != nullptr ? laneHeightOf (track) : heightOf (track);
}

void ArrangementView::headerDragged (const juce::MouseEvent& e)
{
    auto& d = headerDrag;
    if (d.kind == HeaderDrag::Kind::height)
    {
        const auto height = std::max (1, d.heightFrom + (d.upward ? d.fromY - e.y : e.y - d.fromY));
        if (d.upward)   // Main's, held at the bottom: only as far as keeps it there
        {
            const auto lanes = (int) std::count_if (rows.begin(), rows.end(), [&] (const Row& r) { return r.track == d.track && r.lane != nullptr; });
            const auto room = lanesArea().getHeight() / 2 - (rowsBottom - tracksBottom);
            return setLaneHeight (*d.track, std::min (height, laneHeightOf (*d.track) + room / std::max (1, lanes)));
        }
        if (d.lane != nullptr)
            return setLaneHeight (*d.track, height);
        for (auto* track : selection.tracksFor (*d.track))
            setTrackHeight (*track, height);
        return;
    }
    if (d.kind == HeaderDrag::Kind::pressed && std::abs (e.y - d.fromY) > ThemeLookAndFeel::theme (*this).size.edgeGrab)
        d.kind = HeaderDrag::Kind::move;
    if (d.kind != HeaderDrag::Kind::move)
        return;
    d.lane != nullptr ? findLaneDrop (e.y) : findTrackDrop (e.y);
    repaint();
}

void ArrangementView::findTrackDrop (int y)
{
    auto& d = headerDrag;
    d.before = d.group = nullptr;
    y = std::min (y, tracksArea().getBottom() - 1);   // Main's strip hides what's under it
    d.lineY = trackTop ((int) trackTops.size());   // under every track, in no group
    d.indent = 0;
    const auto all = te::getAudioTracks (edit);
    for (int i = 0; i < all.size(); ++i)
    {
        const auto top = trackTop (i), height = trackPixels (i);
        if (height == 0)
            continue;
        int bottom = top;   // with its lanes
        for (const auto& r : rows)
            if (r.track.get() == all[i])
                bottom = rowTop (r) + r.height;
        if (y >= bottom)
            continue;
        auto* track = all[i];
        if (y < top + height / 3 || (! isGroup (*track) && y < (top + bottom) / 2))   // before it
        {
            d.before = track;
            d.group = groupOf (*track);
            d.lineY = top;
        }
        else
        {
            // After it: on a group, that's into it.
            d.group = isGroup (*track) ? track : groupOf (*track);
            d.lineY = bottom;
            auto next = i + 1;
            if (isGroup (*track) && isFolded (*track))
                next += everythingIn (*track).size();
            d.before = next < all.size() ? all[next] : nullptr;
        }
        d.indent = groupDepth (*track) + (d.group.get() == track ? 1 : 0);
        return;
    }
}

void ArrangementView::findLaneDrop (int y)
{
    auto& d = headerDrag;
    int index = 0;
    for (const auto& r : rows)
        if (r.track == d.track && r.lane != nullptr)
        {
            d.laneIndex = index;
            d.lineY = rowTop (r);
            if (y < rowTop (r) + r.height / 2)
                return;
            d.laneIndex = ++index;
            d.lineY = rowTop (r) + r.height;
        }
}

void ArrangementView::headerUp()
{
    const auto d = std::exchange (headerDrag, {});
    repaint();
    if (d.kind != HeaderDrag::Kind::move || d.track == nullptr)
        return;
    // Later: moving rebuilds the header this came from.
    juce::MessageManager::callAsync ([view = juce::Component::SafePointer<ArrangementView> (this), d]
    {
        if (view == nullptr)
            return;
        if (d.lane != nullptr)
        {
            auto lanes = shownLanes (*d.track);
            const auto from = lanes.indexOf (d.lane.get());
            if (from >= 0 && d.laneIndex >= 0)
            {
                lanes.move (from, juce::jlimit (0, lanes.size() - 1, d.laneIndex > from ? d.laneIndex - 1 : d.laneIndex));
                setShownLanes (*d.track, lanes);
            }
            return;
        }
        view->edit.getUndoManager().beginNewTransaction();
        moveTracks (view->edit, view->selection.tracksFor (*d.track), d.before.get(), d.group.get());
    });
}

void ArrangementView::paintOverChildren (juce::Graphics& g)
{
    // The playhead carries on up through the ruler's rows, which are a child over this view.
    if (const auto& t = ThemeLookAndFeel::theme (*this); playheadX >= (float) lanesArea().getX() && timeline.getHeight() > 0)
    {
        const auto line = juce::Rectangle<float> (playheadX, 0.0f, (float) t.line * t.partsOf ("arrangement/playhead").playhead.width, (float) timeline.getHeight());
        paintArt (g, *this, Post::Kind::lit, line.expanded (Post::bloomReach (t.post, Post::Kind::lit), 0), [&] (juce::Graphics& art)
        {
            art.setColour (t.roles.playhead);
            art.fillRect (line);
        });
    }
    if (headerDrag.kind != HeaderDrag::Kind::move || headerDrag.lineY < 0)
        return;
    const auto& t = ThemeLookAndFeel::theme (*this);
    g.setColour (t.roles.accent);
    g.fillRect (getLocalBounds().withTrimmedLeft (headerDrag.indent * t.space.m).withY (std::min (headerDrag.lineY, headerDrag.lane != nullptr ? getHeight() : tracksArea().getBottom()) - t.line).withHeight (2 * t.line));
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
    headerColumn.setBounds (0, top, t.size.trackHeader, tracksArea().getHeight());
    mainColumn.setBounds (0, tracksArea().getBottom(), t.size.trackHeader, lanesArea().getBottom() - tracksArea().getBottom());

    // Headers follow their rows: a track's, a lane's, Main's.
    size_t track = 0, lane = 0, take = 0;
    for (const auto& r : rows)
    {
        auto& column = isPinned (r) ? mainColumn : headerColumn;
        const juce::Rectangle<int> bounds (0, rowTop (r) - column.getY(), t.size.trackHeader, r.height);
        if (r.lane != nullptr && lane < laneHeaders.size())
        {
            column.addAndMakeVisible (*laneHeaders[lane]);
            laneHeaders[lane++]->setBounds (bounds);
        }
        else if (r.take.isValid() && take < takeHeaders.size())
            takeHeaders[take++]->setBounds (bounds);
        else if (r.isTrack() && r.track->isMasterTrack() && mainHeader != nullptr)
        {
            column.addAndMakeVisible (*mainHeader);
            mainHeader->setBounds (bounds);
        }
        else if (r.isTrack() && track < headers.size())
            headers[track++]->setBounds (bounds);
    }

    addTrack.setBounds (t.space.m, underTracks() - scrollY + t.space.m, t.size.trackHeader - 2 * t.space.m, t.size.row);
    repaint();
}

void ArrangementView::lookAndFeelChanged()
{
    resized();
}

void ArrangementView::rebuildHeaders()
{
    auto tracks = te::getAudioTracks (edit);
    tracks.removeIf ([] (te::AudioTrack* track) { return isHiddenByFold (*track); });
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
        headerColumn.addAndMakeVisible (*(mainHeader = std::make_unique<MainHeader> (*main, selection)));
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

    std::vector<std::pair<te::Track*, takes::Lane>> takeRows;
    for (const auto& r : rows)
        if (r.take.isValid())
            takeRows.emplace_back (r.track.get(), r.take);
    if (takeRows.size() != takeHeaders.size()
        || ! std::equal (takeRows.begin(), takeRows.end(), takeHeaders.begin(), [] (auto& a, auto& h) { return a.first == &h->getTrack() && a.second == h->getTake(); }))
    {
        takeHeaders.clear();
        for (auto& [track, take] : takeRows)
            headerColumn.addAndMakeVisible (*takeHeaders.emplace_back (std::make_unique<TakeHeader> (*this, *track, take)));
    }
    for (auto& header : takeHeaders)
        header->refresh();
    if (takeRows.empty())
        takeThumbnails.clear();

    // Drop thumbnails of clips that are gone.
    std::erase_if (thumbnails, [this] (auto& entry) { return te::findClipForID (edit, entry.first) == nullptr; });
    resized();
}

void ArrangementView::songChanged()
{
    gridButton.setButtonText (gridName (gridOf (edit)));
    rebuildHeaders();
    refreshProperties();

    // A lane that has just appeared (lanes opened, Show automation, Automate a control, +) on a track that was already
    // here scrolls into view; a song or track arriving doesn't.
    juce::Array<te::EditItemID> known;
    juce::StringArray lanes;
    te::Track* opened = nullptr;
    for (const auto& r : rows)
    {
        if (r.isTrack())
        {
            known.add (r.track->itemID);
            continue;
        }
        lanes.add (r.take.isValid() ? takes::idOf (r.take) : laneIdOf (*r.lane));
        if (knownTracks.contains (r.track->itemID) && ! laneRows.contains (lanes[lanes.size() - 1]))
            opened = r.track.get();
    }
    laneRows = lanes;
    knownTracks = known;
    if (opened != nullptr)
        scrollToShow (*opened);
    repaint();
}

te::Clip* ArrangementView::chosenClip() const
{
    auto* pressed = te::findClipForID (edit, dragClip);
    return pressed != nullptr && selection.isSelected (*pressed) ? pressed : timelineClips().getFirst();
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
    if (top < 0 || (track.isMasterTrack() && isMainPinned()))   // Main's in sight already
        return;
    const auto height = tracksArea().getHeight();
    if (bottom - scrollY > height)
        scrollY = bottom - height;   // its last row at the bottom...
    if (top < scrollY)
        scrollY = top;               // ...but never past its own top
    resized();
}

//==============================================================================
void ArrangementView::updatePlayhead()
{
    for (auto& header : headers)
        header->refreshMeter();
    if (mainHeader != nullptr)
        mainHeader->refreshMeter();

    auto& transport = edit.getTransport();
    const auto now = transport.getPosition().inSeconds();
    const auto lanes = lanesArea();

    // Properties' tempo and metre are the playhead's: it's come to another mark.
    const auto time = transport.getPosition();
    const void* tempo = &tempoChangeAt (edit, time);
    const void* metre = &signatureChangeAt (edit, time);
    if (tempo != tempoShown || metre != metreShown || isAnythingRecording (edit) != recordingShown)   // some can't change in a take
    {
        recordingShown = isAnythingRecording (edit);
        tempoShown = tempo;
        metreShown = metre;
        refreshProperties();
    }

    // While playing, page the view along when the playhead runs off the right edge.
    if (transport.isPlaying() && timeToX (now) > (float) lanes.getRight() && storage.get (settings::arrangementFollow))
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
    if (backAt (p) != nullptr)
        return "arrangement/back";
    if (const auto* lane = laneAt (p.y))   // the bend handle under the mouse, else the lane
    {
        const auto* under = curves.elementAt (ParameterLane (*lane->lane), geometryOf (*lane), p);
        return under != nullptr ? under : "arrangement/automation";
    }
    if (takeAt (p.y) != nullptr)
        return "arrangement/take";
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
    narrowsTo = {};
    selection.dropTrackPick();
    auto& transport = edit.getTransport();

    // Right-click on the ruler or empty lane space: the grid menu, where the grid is (editing.md, 9.0).
    const auto showGridHere = [this] { styleMenu::show (gridMenu (edit)); };
    if (e.mods.isPopupMenu() && rulerArea().contains (e.getPosition()))
        return showGridHere();

    if (rulerArea().contains (e.getPosition()) && ! isAnythingRecording (edit))
    {
        drag = e.mods.isShiftDown() ? Drag::loopNew : rulerDragAt (e.x);
        dragMouseFrom = xToTime ((float) e.x);
        if (drag == Drag::ruler)
            placePlayhead (dragMouseFrom);
        return;
    }

    if (! lanesArea().contains (e.getPosition()))
        return;

    if (auto* track = e.mods.isPopupMenu() ? nullptr : backAt (e.getPosition()))
        return backToArrangement (*track);

    if (const auto* lane = laneAt (e.y))
    {
        selection.selectTrack (lane->track.get());
        curves.mouseDown (e, std::make_shared<ParameterLane> (*lane->lane), geometryOf (*lane));
        return;
    }
    if (const auto* row = takeAt (e.y))
    {
        selection.selectTake (*row->track, takes::idOf (row->take));
        if (e.mods.isPopupMenu())
            return showTakeMenu (*row->track, row->take);
        if (e.getNumberOfClicks() == 2)
            return useTake (Row (*row), std::nullopt);
        drag = Drag::take;
        swipedTake = takes::idOf (row->take);
        dragMouseFrom = xToTime ((float) e.x);
        swiped = {};
        return;
    }

    Drag mode = Drag::none;
    if (auto* clip = clipAt (e.getPosition(), mode))
    {
        takesOut = {};
        const auto adds = addsToSelection (e.mods) && ! e.mods.isPopupMenu() && mode != Drag::gain;   // Ctrl on the gain line: a fine drag
        if (adds && selection.isSelected (*clip))
            takesOut = clip->itemID;
        else if (adds)
            selection.toggleClip (*clip);
        else if (! selection.isSelected (*clip) || (selection.getRange().has_value() && ! e.mods.isPopupMenu()))   // the clip, not the stretch of time over it
            selection.selectClips ({ clip });
        else if (! e.mods.isAnyModifierKeyDown() && ! e.mods.isPopupMenu() && timelineClips().size() > 1)
            narrowsTo = clip->itemID;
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
        movedFrom = clipsFrom (timelineClips());
        if (auto* audio = dynamic_cast<te::AudioClipBase*> (clip))
        {
            gainFrom = audio->getGainDB();
            fadeFrom = mode == Drag::fadeOut ? audio->getFadeOutType() : audio->getFadeInType();
            if ((mode == Drag::fadeOut ? audio->getFadeOut() : audio->getFadeIn()) <= te::TimeDuration())
                fadeFrom = te::AudioFadeCurve::convex;   // a new one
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
        menu.addSubMenu ("Grid", gridMenu (edit));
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
    else if (! tracksArea().contains (e.getPosition()))   // Main's own row
    {
        selection.selectClips ({});
        selection.selectTrack (edit.getMasterTrack());
    }
    else
    {
        // Empty lane space: a click puts the edit cursor there, on that track; a drag selects a stretch of time on the
        // tracks it crosses. Shift-drag draws a box that adds whole clips. (The bar numbers move the playhead.)
        boxKeeps = addsToSelection (e.mods) ? timelineClips() : juce::Array<te::Clip*>();
        selection.selectClips (boxKeeps);
        dragClip = {};
        drag = addsToSelection (e.mods) ? Drag::box : Drag::range;
        box = {};
        dragMouseFrom = xToTime ((float) e.x);
        rangeFromY = e.y;
        if (drag == Drag::range)
        {
            if (auto* clicked = trackAt (e.y))
                selection.selectTrack (clicked);
            selectRangeTo (e.getPosition());
        }
    }
}

void ArrangementView::selectRangeTo (juce::Point<int> to)
{
    const auto at = [this] (double s) { return snapped (te::TimePosition::fromSeconds (std::max (0.0, s))); };
    const auto from = at (dragMouseFrom), here = at (xToTime ((float) to.x));
    const te::TimeRange time (std::min (from, here), std::max (from, here));
    const auto fromY = rangeFromY;
    const auto seen = tracksArea();   // not what's under Main's strip, or scrolled past the ruler
    const auto top = juce::jlimit (seen.getY(), seen.getBottom() - 1, std::min (fromY, to.y)), bottom = juce::jlimit (seen.getY(), seen.getBottom() - 1, std::max (fromY, to.y));

    juce::Array<te::Track*> tracks;
    const auto all = te::getAudioTracks (edit);
    for (int i = 0; i < all.size(); ++i)
        if (trackPixels (i) > 0 && trackTop (i) <= bottom && trackTop (i) + trackPixels (i) > top)
            tracks.add (all[i]);
    if (! tracks.isEmpty())
        selectTime (time, tracks);
}

void ArrangementView::selectTime (te::TimeRange time, const juce::Array<te::Track*>& tracks)
{
    juce::Array<te::Clip*> touched;
    for (auto* track : tracks)
        if (auto* clips = dynamic_cast<te::ClipTrack*> (track))
            for (auto* clip : clips->getClips())
                if (! time.isEmpty() && clip->getEditTimeRange().overlaps (time))
                    touched.add (clip);
    selection.selectRange (time, tracks, touched);
}

void ArrangementView::pasteClips()
{
    const auto range = selection.getRange();
    auto* track = range.has_value() ? range->tracks.getFirst() : selection.getTrack();
    if (track == nullptr)
        track = te::getAudioTracks (edit).getFirst();
    if (track == nullptr)
        return;
    const auto time = range.has_value() ? range->time.getStart() : snapped (edit.getTransport().getPosition());
    edit.getUndoManager().beginNewTransaction();
    const auto pasted = clipboard.paste (edit, *track, time);
    if (range.has_value())   // the cursor goes to its end, so pasting again follows on
        selection.selectRange (te::TimeRange::emptyRange (time + clipboard.getLength()), { track }, pasted);
    else
        selection.selectClips (pasted);
}

void ArrangementView::selectInBox()
{
    auto clips = boxKeeps;
    const auto seen = box.getIntersection (tracksArea());   // not what's under Main's strip
    const auto tracks = te::getAudioTracks (edit);
    for (int i = 0; i < tracks.size(); ++i)
        for (auto* clip : tracks[i]->getClips())
            if (clipBounds (*clip, i).intersects (seen))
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
        // Its shape: silence at the clip's edge, full level where the fade ends; shaded above it.
        juce::Path p;
        p.startNewSubPath (in ? x0 : x1, area.getY());
        for (int i = 0; i <= 16; ++i)
        {
            const auto f = (float) i / 16.0f;
            const auto level = te::AudioFadeCurve::alphaToGainForType (in ? clip.getFadeInType() : clip.getFadeOutType(), f);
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
    actions.addTo (menu, "clip.loopPlayback", this);
    if (clip.canLoop())   // the clip repeats (clips.md)
        actions.addTo (menu, "clip.loop", this);
    if (dynamic_cast<te::MidiClip*> (&clip) != nullptr)
        actions.addTo (menu, "notes.earlyNotes", this);
    if (dynamic_cast<te::AudioClipBase*> (&clip) != nullptr)
    {
        addTimeAndPitch (menu, actions, this);
        auto& audio = dynamic_cast<te::AudioClipBase&> (clip);
        for (const auto in : { true, false })
            if ((in ? audio.getFadeIn() : audio.getFadeOut()) > te::TimeDuration())
            {
                juce::PopupMenu shapes;
                for (const auto& shape : fadeShapes())
                    shapes.addItem (shape.name, true, (in ? audio.getFadeInType() : audio.getFadeOutType()) == shape.type, [this, in, type = shape.type]
                    {
                        edit.getUndoManager().beginNewTransaction();
                        for (auto* c : timelineClips())
                            if (auto* a = dynamic_cast<te::AudioClipBase*> (c))
                                in ? a->setFadeInType (type) : a->setFadeOutType (type);
                    });
                menu.addSubMenu (in ? "Fade in shape" : "Fade out shape", shapes);
            }
        if (dynamic_cast<te::WaveAudioClip*> (&clip) != nullptr)
            addSlicing (menu, actions, this);
        actions.addTo (menu, "clip.edit", this);
    }
    if (auto* midi = dynamic_cast<te::MidiClip*> (&clip))
    {
        actions.addTo (menu, "file.exportMidi", this);
        if (usesChance (*midi))
            actions.addTo (menu, "clip.newChanceRoll", this);
    }
    const auto choose = [this] (int index)
    {
        edit.getUndoManager().beginNewTransaction();
        for (auto* c : timelineClips())
            setOwnColour (*c, index);
    };
    auto colours = colourMenu (ThemeLookAndFeel::theme (*this), ownColour (clip), choose);
    colours.addSeparator();
    colours.addItem ("As its track", true, ownColour (clip) < 0, [choose] { choose (-1); });
    menu.addSubMenu ("Colour", colours);
    styleMenu::show (std::move (menu));
}

void ArrangementView::addActions()
{
    // Selected points first, else clips (automation.md): the arrangement has one selection at a time.
    const auto hasPoints = [this] { return selection.getLane() != nullptr && ! selection.getPoints().isEmpty(); };
    const auto stretch = [this]   // a time range, not just the cursor
    {
        auto range = selection.getRange();
        return range.has_value() && ! range->isCursor() ? range : std::nullopt;
    };
    const auto anySelected = [this, hasPoints, stretch] { return hasPoints() || stretch().has_value() || ! timelineClips().isEmpty(); };
    const auto copy = [this, hasPoints, stretch]
    {
        if (hasPoints())
            curves.copySelected (*selectedLane());
        else if (const auto range = stretch())
            clipboard.copy (range->tracks, range->time);
        else
            clipboard.copy (timelineClips());
    };
    // A selected marker or section comes first (timeline.md "Focus and selection"): picking one clears clips and points.
    const auto timelineItem = [this] { return selection.getTimelineItem(); };
    const auto hasTake = [this] { return selection.getTake().has_value(); };
    handle ("edit.delete", [this, hasPoints, anySelected, timelineItem, hasTake]
    {
        if (hasTake())
            actions.run ("take.delete", nullptr);
        else if (const auto mark = selection.getTempoMark())
            timeline.deleteChange (mark->tempo, mark->beat);
        else if (te::Clip::Ptr item = timelineItem())
        {
            std::vector<te::Clip::Ptr> gone { item };   // a marker, or every selected section
            for (auto* section : selection.getSections())
                gone.emplace_back (section);
            edit.getUndoManager().beginNewTransaction();
            for (auto& each : gone)
                if (each->getParent() != nullptr)
                    each->removeFromParent();
        }
        else
        {
            if (hasPoints())
                curves.deleteSelected (*selectedLane());
            else if (anySelected())
                deleteSelection();
            else
                actions.run ("track.delete", nullptr);
        }
    }, [this, anySelected, timelineItem, hasTake]
    {
        if (hasTake())
            return actions.isEnabled ("take.delete", nullptr);
        if (const auto mark = selection.getTempoMark())
            return mark->beat > 1.0e-6 && ! isAnythingRecording (edit);
        return timelineItem() != nullptr || anySelected() || (selection.areTracksPicked() && actions.isEnabled ("track.delete", nullptr));
    });
    handle ("timeline.rename", [this, timelineItem]
    {
        auto* item = timelineItem();
        showRow (edit, rowOf (item).value_or (RulerRow::sections), true);
        resized();
        timeline.rename (*item);
    }, [timelineItem] { return timelineItem() != nullptr; });
    // The selected sections, else the one at the playhead.
    const auto sectionsToLoop = [this]
    {
        auto chosen = selection.getSections();
        if (chosen.empty())
            if (auto* at = sectionAt (edit, edit.getTransport().getPosition()))
                chosen.push_back (at);
        return chosen;
    };
    handle ("section.loop", [sectionsToLoop] { loopSections (sectionsToLoop()); }, [sectionsToLoop] { return ! sectionsToLoop().empty(); });
    handle ("view.markerLines", [this] { storage.set (settings::markerLines, ! storage.get (settings::markerLines)); }, nullptr,
            [this] { return storage.get (settings::markerLines); });
    handle ("section.movesMusic", [this] { storage.set (settings::sectionsMoveMusic, ! storage.get (settings::sectionsMoveMusic)); }, nullptr,
            [this] { return storage.get (settings::sectionsMoveMusic); });
    handle ("edit.selectAll", [this]
    {
        if (const auto lane = selectedLane())   // the lane last clicked
            return curves.selectAll (*lane);
        juce::Array<te::Clip*> clips;
        for (auto* track : te::getAudioTracks (edit))
            clips.addArray (track->getClips());
        selection.selectClips (clips);
    }, [this, timelineItem] { return timelineItem() == nullptr && ! selection.getTempoMark(); });   // the timeline's own: not for it (timeline.md)
    handle ("edit.copy", copy, anySelected);
    handle ("edit.cut", [this, copy, hasPoints]
    {
        const auto points = hasPoints();
        copy();
        points ? curves.deleteSelected (*selectedLane()) : deleteSelection();
    }, anySelected);
    handle ("edit.paste", [this]
    {
        if (curves.canPaste())   // points were copied last
            return curves.paste (*selectedLane(), snapped (edit.getTransport().getPosition()).inSeconds());
        pasteClips();
    }, [this, timelineItem]
    {
        if (timelineItem() != nullptr || selection.getTempoMark())
            return false;
        if (curves.canPaste())
            return selection.getLane() != nullptr;
        auto* track = selection.getTrack();   // Main takes no clips
        return ! clipboard.isEmpty() && (track == nullptr || dynamic_cast<te::AudioTrack*> (track) != nullptr);
    });
    handle ("edit.duplicate", [this, hasPoints, stretch]
    {
        edit.getUndoManager().beginNewTransaction();
        if (const auto chosen = selection.getSections(); ! chosen.empty())   // right after the last of them
        {
            selection.selectSections (moveSections (edit, chosen, chosen.back()->getPosition().getEnd(), true, storage.get (settings::sectionsMoveMusic)));
            return;
        }
        if (hasPoints())   // right after the last selected point
            return curves.duplicateSelected (*selectedLane());
        if (const auto range = stretch())   // right after it, silence included; the copy is the range now
        {
            ClipClipboard once;
            once.copy (range->tracks, range->time);
            const auto pasted = once.paste (edit, *range->tracks.getFirst(), range->time.getEnd());
            return selection.selectRange ({ range->time.getEnd(), range->time.getLength() }, range->tracks, pasted);
        }
        if (const auto copies = duplicateClips (timelineClips()); ! copies.isEmpty())
            selection.selectClips (copies);
    }, [this, anySelected]
    {
        return anySelected() || (! selection.getSections().empty() && ! isAnythingRecording (edit));
    });

    const auto headerOf = [this]() -> TrackHeader*
    {
        for (auto& header : headers)
            if (&header->getTrack() == selection.getTrack())
                return header.get();
        return nullptr;
    };
    // What's selected, whichever it is (one key for all of them): a marker or section, clips, else the track.
    handle ("edit.rename", [this, timelineItem]
    {
        if (timelineItem() != nullptr)
            return (void) actions.run ("timeline.rename", this);
        if (const auto mark = selection.getTempoMark())
        {
            showRow (edit, RulerRow::tempo, true);
            resized();
            return timeline.editChange (mark->tempo, mark->beat);
        }
        if (const auto take = selection.getTake())
            return renameTake (*take);
        const auto clips = timelineClips();
        if (clips.isEmpty())
            return (void) (actions.run ("track.rename", this) || actions.run ("edit.rename", nullptr));
        std::vector<te::SafeSelectable<te::Clip>> refs;
        for (auto* clip : clips)
            refs.push_back (te::makeSafeRef (*clip));
        const auto done = [this, refs] (const juce::String& name)
        {
            if (name.isEmpty())
                return;
            edit.getUndoManager().beginNewTransaction();
            for (const auto& ref : refs)
                if (auto* clip = ref.get())
                    clip->setName (name);
        };
        auto& first = *clips.getFirst();
        const auto row = te::getAudioTracks (edit).indexOf (dynamic_cast<te::AudioTrack*> (first.getTrack()));
        const auto over = row >= 0 ? clipBounds (first, row).getIntersection (lanesArea()) : juce::Rectangle<int>();
        if (over.getWidth() < ThemeLookAndFeel::theme (*this).size.button)   // out of view, or too narrow to type in
            appearance::askForName (clips.size() == 1 ? "Rename clip" : "Rename clips", first.getName(), [safe = juce::Component::SafePointer (this), done] (juce::String name)
            {
                if (safe != nullptr)
                    done (name);
            });
        else
            nameEditor.open (*this, over, first.getName(), done);
    }, [this, timelineItem]
    {
        return timelineItem() != nullptr || selection.getTempoMark() || selection.getTake().has_value() || ! timelineClips().isEmpty() || actions.isEnabled ("track.rename", this) || actions.isEnabled ("edit.rename", nullptr);
    });
    handle ("track.rename", [headerOf] { headerOf()->editName(); }, [headerOf] { return headerOf() != nullptr; });
}

void ArrangementView::drawBeats (juce::Graphics& g, te::MidiClip& clip, juce::Rectangle<int> area, juce::Colour on)
{
    // A dot per note, one dot row per sound row (the lowest at the bottom, as in any MIDI clip), repeats included.
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto soundRows = rowsOf (*clip.getTrack());
    if (soundRows.isEmpty() || area.isEmpty())
        return;

    auto& tempo = edit.tempoSequence;
    const auto xOf = [&] (double beat) { return timeToX (tempo.toTime (te::BeatPosition::fromBeats (beat)).inSeconds()); };
    const auto rowHeight = (float) area.getHeight() / (float) soundRows.size();
    const auto stepWidth = xOf (clip.getStartBeat().inBeats() + stepBeats (clip)) - xOf (clip.getStartBeat().inBeats());
    const auto dot = std::min (stepWidth, rowHeight) * 0.6f;   // DRAFT look
    if (dot < (float) t.line)
        return;
    const juce::Graphics::ScopedSaveState keep (g);
    g.reduceClipRegion (area);
    // The theme's dot, unless it would vanish into this clip's colour.
    g.setColour (contrastRatio (over (t.roles.beatClipDot, on), on) >= 2.5 ? t.roles.beatClipDot : lineColour ({}, on));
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
        else if (onOpenClip != nullptr)
        {
            onOpenClip (*clip->getTrack(), clip);
        }
        return;
    }
}

void ArrangementView::mouseDrag (const juce::MouseEvent& e)
{
    if (curves.mouseDrag (e))
        return;
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto snap = [this] (te::TimePosition time) { return snapped (time); };
    const auto at = [] (double s) { return te::TimePosition::fromSeconds (std::max (0.0, s)); };

    if (drag == Drag::ruler && ! isAnythingRecording (edit))
    {
        placePlayhead (xToTime ((float) e.x));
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

    if (drag == Drag::take)
    {
        const auto from = snap (at (dragMouseFrom)), here = snap (at (xToTime ((float) e.x)));
        swiped = { std::min (from, here), std::max (from, here) };
        repaint();
        return;
    }

    if (drag == Drag::range)
        return selectRangeTo (e.getPosition());

    if (drag == Drag::box)
    {
        box = juce::Rectangle<int> (e.getMouseDownPosition(), e.getPosition());
        selectInBox();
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
            if (outside.isOver (e, timelineClips(), *this))   // over the Session grid: they stay here, and copies land there
            {
                moveClips (movedFrom, {}, 0);
                break;
            }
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
            moveEnd (*clip, snap (at (end + delta)), te::TimeDuration::fromSeconds (minLength));
            break;
        case Drag::fadeIn:
        case Drag::fadeOut:
            if (auto* audio = dynamic_cast<te::AudioClipBase*> (clip))
            {
                const auto here = xToTime ((float) e.x);
                const auto length = te::TimeDuration::fromSeconds (juce::jlimit (0.0, end - start, drag == Drag::fadeIn ? here - start : end - here));
                drag == Drag::fadeIn ? setFadeIn (*audio, length) : setFadeOut (*audio, length);
                // Down and up go through the shapes, a row's height each, from the one it had.
                const auto& shapes = fadeShapes();
                const auto from = (int) (std::find_if (shapes.begin(), shapes.end(), [this] (auto& shape) { return shape.type == fadeFrom; }) - shapes.begin());
                const auto shape = shapes[(size_t) juce::jlimit (0, (int) shapes.size() - 1, from + e.getDistanceFromDragStartY() / t.size.row)].type;
                drag == Drag::fadeIn ? audio->setFadeInType (shape) : audio->setFadeOutType (shape);
            }
            break;
        case Drag::crossfade:
            if (auto* left = dynamic_cast<te::AudioClipBase*> (te::findClipForID (edit, crossfadeLeft)))
                if (auto* right = dynamic_cast<te::AudioClipBase*> (clip))
                    crossfade (*left, *right, te::TimePosition::fromSeconds (joinFrom),
                               te::TimeDuration::fromSeconds (2.0 * std::abs (xToTime ((float) e.x) - joinFrom)));
            break;
        case Drag::take:
        case Drag::box:
        case Drag::range:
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
    if (curves.mouseUp (e))
        return;
    if (const auto id = std::exchange (takesOut, {}); id.isValid() && ! e.mouseWasDraggedSinceMouseDown())
        if (auto* clip = te::findClipForID (edit, id))
            selection.toggleClip (*clip);
    if (const auto id = std::exchange (narrowsTo, {}); id.isValid() && ! e.mouseWasDraggedSinceMouseDown())
        if (auto* clip = te::findClipForID (edit, id))
            selection.selectClips ({ clip });
    if (drag == Drag::move && outside.drop (timelineClips()))
        drag = Drag::none;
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

    if (drag == Drag::take)
    {
        drag = Drag::none;
        for (const auto& r : rows)
            if (r.take.isValid() && takes::idOf (r.take) == swipedTake && swiped.getLength() > te::TimeDuration())
            {
                useTake (Row (r), swiped);   // a copy: the change rebuilds the rows
                break;
            }
        swipedTake = {};
        repaint();
        return;
    }

    if (drag == Drag::box)
    {
        box = {};
        repaint();
    }
    drag = Drag::none;
    movedFrom.clear();
    boxKeeps.clear();
}

void ArrangementView::mouseMove (const juce::MouseEvent& e)
{
    if (const auto* lane = rulerArea().contains (e.getPosition()) ? nullptr : laneAt (e.y))
    {
        const ParameterLane curve (*lane->lane);
        const auto geo = geometryOf (*lane);
        setTooltip (curves.mouseMove (e, curve, geo));
        setMouseCursor (curves.cursorAt (curve, geo, e.getPosition()));
        return;
    }
    curves.mouseExit();
    if (! rulerArea().contains (e.getPosition()) && takeAt (e.y) != nullptr)
    {
        setMouseCursor (juce::MouseCursor::IBeamCursor);
        setTooltip ("Drag across the part to play from this take; double-click for all of it. Snaps to the grid; hold Alt for free.");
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
              : mode == Drag::fadeIn || mode == Drag::fadeOut ? "Fade: drag in or out for its length, up or down for its shape. Double-click to remove it."
              : mode == Drag::crossfade ? "Crossfade: drag sideways to set its length. Double-click to remove it."
              : mode == Drag::move ? "Click to select, Shift-click to add or remove, drag to move every selected clip. Drag on empty space to select a stretch of time, Shift-drag to box whole clips."
                                   : juce::String());
}

void ArrangementView::mouseExit (const juce::MouseEvent&)
{
    curves.mouseExit();   // the hovered segment's bend handle goes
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

    const auto sideways = scrollDirection.isSideways (e.eventTime.toMilliseconds(), wheel.deltaX, wheel.deltaY) || e.mods.isShiftDown();

    if (e.mods.isCommandDown())   // zoom time around the mouse
    {
        const auto anchor = xToTime ((float) e.x);
        pixelsPerSecond = juce::jlimit (1.0, 4000.0, pixelsPerSecond * std::pow (2.0, delta * 2.0));
        viewStart = anchor - (e.x - lanesArea().getX()) / pixelsPerSecond;
    }
    else if (sideways)
    {
        const auto along = std::abs (wheel.deltaX) > std::abs (wheel.deltaY) ? wheel.deltaX : wheel.deltaY;   // Shift turns some wheels sideways
        viewStart -= along * 4.0 * t.size.track / pixelsPerSecond;
    }
    else
    {
        scrollY -= juce::roundToInt (wheel.deltaY * 4.0f * (float) t.size.track);
    }

    clampScroll();
    resized();
}

void ArrangementView::useTake (const Row& row, std::optional<te::TimeRange> part)
{
    if (isAnythingRecording (edit))
        return;
    edit.getUndoManager().beginNewTransaction();
    part.has_value() ? takes::use (*row.track, row.take, *part) : takes::useAll (*row.track, row.take);
}

void ArrangementView::showTakeMenu (te::Track& track, const takes::Lane& take)
{
    selection.selectTake (track, takes::idOf (take));   // what the items act on
    juce::PopupMenu menu;
    actions.addTo (menu, "take.use", this, "Use all of " + takes::nameOf (take));
    actions.addTo (menu, "edit.rename", this);
    menu.addSeparator();
    actions.addTo (menu, "take.delete", this);
    actions.addTo (menu, "take.deleteAll", this, "Delete all takes (keep what plays)");
    menu.addSeparator();
    actions.addTo (menu, "track.showTakes", this);
    styleMenu::show (std::move (menu));
}

void ArrangementView::renameTake (const Selection::Take& take)
{
    for (auto& header : takeHeaders)
        if (header->getTake() == take.lane && headerColumn.getLocalBounds().contains (header->getBounds()))
            return header->editName();
    appearance::askForName ("Rename take", takes::nameOf (take.lane), [track = te::makeSafeRef (*take.track), id = takes::idOf (take.lane)] (const juce::String& name)
    {
        auto* owner = track.get();
        const auto lane = owner != nullptr ? takes::laneWithID (*owner, id) : takes::Lane();
        if (! lane.isValid() || name.isEmpty())
            return;
        owner->edit.getUndoManager().beginNewTransaction();
        takes::rename (lane, name, &owner->edit.getUndoManager());
    });
}

void ArrangementView::drawTake (juce::Graphics& g, const Row& r)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto& part = t.partsOf ("arrangement/take").clip;
    const auto colour = t.trackColour (colourIndex (*r.track));
    const auto area = laneArea (r);
    const auto plays = takes::playing (*r.track, r.take);
    const auto under = shownOver (panelMaterial (t), Backdrop::behind (*this, lanesArea().getCentre().toFloat(), t));
    const auto xOf = [this] (te::TimePosition time) { return timeToX (time.inSeconds()); };

    for (const auto& piece : takes::piecesOf (r.take))
    {
        const auto bounds = juce::Rectangle<float>::leftTopRightBottom (xOf (piece.range.getStart()), (float) area.getY(), xOf (piece.range.getEnd()), (float) area.getBottom());
        if (! bounds.intersects (lanesArea().toFloat()))
            continue;
        const auto body = [&] (juce::Graphics& art, float strength)
        {
            const auto base = usesTrackColour (part, r.track) ? colour.withAlpha (part.fill) : piece.isMidi ? t.roles.clipMidiFill : t.roles.clipFill;   // as its clip
            const auto fill = base.withMultipliedAlpha (strength);
            art.setColour (fill);
            art.fillRoundedRectangle (bounds, part.radius);
            art.setColour (lineColour (part.wave, over (fill, over (t.roles.trackLane, under))).withMultipliedAlpha (strength));
            const auto inner = bounds.reduced (0.0f, (float) t.space.xxs);
            if (! piece.isMidi)
            {
                const auto file = takes::fileOf (edit, piece);
                auto& thumb = takeThumbnails[file.getFullPathName()];
                if (thumb == nullptr)
                    thumb = std::make_unique<te::SmartThumbnail> (edit.engine, te::AudioFile (edit.engine, file), *this, &edit);
                const auto from = te::TimePosition() + piece.offset;
                thumb->drawChannels (art, inner.toNearestInt(), { from, from + piece.range.getLength() }, 1.0f);
                return;
            }
            int low = 127, high = 0;
            juce::Array<juce::ValueTree> notes;
            for (const auto& e : piece.state.getChildWithName (te::IDs::SEQUENCE))
                if (e.hasType (te::IDs::NOTE))
                {
                    notes.add (e);
                    low = std::min (low, (int) e[te::IDs::p]);
                    high = std::max (high, (int) e[te::IDs::p]);
                }
            const auto& tempo = edit.tempoSequence;
            const auto start = tempo.toBeats (piece.range.getStart() - piece.offset).inBeats();
            const auto height = inner.getHeight() / (float) std::max (1, high - low + 1);
            for (const auto& note : notes)
            {
                const auto beat = start + (double) note[te::IDs::b];
                const auto x1 = xOf (tempo.toTime (te::BeatPosition::fromBeats (beat))), x2 = xOf (tempo.toTime (te::BeatPosition::fromBeats (beat + (double) note[te::IDs::l])));
                art.fillRect (juce::Rectangle<float> (x1, inner.getBottom() - (float) ((int) note[te::IDs::p] - low + 1) * height,
                                                      std::max ((float) t.line, x2 - x1), std::max ((float) t.line, height - (float) t.line)).getIntersection (inner));
            }
        };
        paintArt (g, *this, Post::Kind::clips, bounds.getIntersection (lanesArea().toFloat()), [&] (juce::Graphics& art)
        {
            body (art, 0.4f);   // what doesn't play is faint (DRAFT); what plays is drawn as its clip is
            for (const auto& playing : plays)
            {
                const auto lit = bounds.getIntersection (bounds.withLeft (xOf (playing.getStart())).withRight (xOf (playing.getEnd())));
                juce::Graphics::ScopedSaveState state (art);
                if (art.reduceClipRegion (lit.toNearestInt()))
                    body (art, 1.0f);
            }
            if (part.outline > 0.0f)
            {
                art.setColour (colour);
                art.drawRoundedRectangle (bounds.reduced (part.outline / 2), part.radius, part.outline);
            }
        });
        if (selection.isSelected (r.take))
        {
            juce::Graphics::ScopedSaveState state (g);
            g.reduceClipRegion (lanesArea());
            paintSelection (g, t, bounds, part.radius, "arrangement/take");
        }
    }

    if (takes::idOf (r.take) == swipedTake && swiped.getLength() > te::TimeDuration())
    {
        const auto band = juce::Rectangle<float>::leftTopRightBottom (xOf (swiped.getStart()), (float) area.getY(), xOf (swiped.getEnd()), (float) area.getBottom());
        g.setColour (t.roles.selectionBox);
        g.fillRect (band);
        g.setColour (t.roles.accent);
        g.drawRect (band, (float) t.line);
    }
}

void ArrangementView::refreshHeaders()
{
    for (auto& header : headers)
        header->refresh();
}

void ArrangementView::deleteSelection()
{
    if (const auto range = selection.getRange(); range.has_value() && ! range->isCursor())
    {
        edit.getUndoManager().beginNewTransaction();
        clearRange (range->tracks, range->time);
        return selection.selectRange (te::TimeRange::emptyRange (range->time.getStart()), range->tracks, {});
    }
    const auto clips = timelineClips();
    if (clips.isEmpty())
        return;

    edit.getUndoManager().beginNewTransaction();
    for (auto* clip : clips)
        clip->removeFromParent();
    selection.selectClips ({});
}

bool ArrangementView::soundsOver (const juce::Array<juce::File>& files, juce::Point<int> position)
{
    if (isPresetFile (files.getFirst()))   // on a track it fits, or below them all to start one
    {
        const auto tracks = te::getAudioTracks (edit);
        const auto below = isUnderTracks (position.y);
        const auto row = below ? tracks.size() : tracks.indexOf (trackAt (position.y));
        const auto info = readPreset (files.getFirst());
        const auto fits = lanesArea().contains (position) && row >= 0
                          && (below ? info.isKit || info.hasInstrument : takesPreset (*tracks[row], files.getFirst()));
        soundsHover.files = files;
        soundsHover.length = xToTime ((float) lanesArea().getRight()) - viewStart;   // the whole lane: it isn't placed in time
        soundsHover.start = te::TimePosition::fromSeconds (std::max (0.0, viewStart));
        if (std::exchange (soundsHover.track, fits ? row : -1) != soundsHover.track)
            repaint();
        return fits;
    }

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
    const auto fits = [&] (te::AudioTrack& t) { return (! anySound || takesSounds (t)) && (! anyMidi || takesNewClips (t)); };
    const auto tracks = te::getAudioTracks (edit);
    // Under every row (Main's included): a new track. On a lane or Main's rows: nowhere.
    const auto row = isUnderTracks (position.y) ? tracks.size() : tracks.indexOf (trackAt (position.y));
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

bool ArrangementView::clipsOver (const juce::Array<te::Clip*>& clips, juce::Point<int> position)
{
    const auto tracks = te::getAudioTracks (edit);
    auto to = soundsHover;
    to.track = lanesArea().contains (position) ? tracks.indexOf (trackAt (position.y)) : -1;
    if (to.track >= 0 && std::any_of (clips.begin(), clips.end(), [&] (auto* clip) { return ! takesClip (*tracks[to.track], clip->state); }))
        to.track = -1;
    to.start = snapped (te::TimePosition::fromSeconds (std::max (0.0, xToTime ((float) position.x))));
    to.length = 0.0;
    for (auto* clip : clips)
        to.length += clip->getPosition().getLength().inSeconds();
    if (to.track != soundsHover.track || to.start != soundsHover.start || to.length != soundsHover.length)
    {
        soundsHover = to;
        repaint();
    }
    return to.track >= 0;
}

void ArrangementView::dropClips (const juce::Array<te::Clip*>& clips, juce::Point<int>)
{
    auto* track = te::getAudioTracks (edit)[soundsHover.track];
    auto time = soundsHover.start;
    juce::Array<te::Clip*> made;
    for (auto* clip : clips)
        if (auto* copy = copyToTimeline (*clip, *track, time))
        {
            made.add (copy);
            time = copy->getPosition().getEnd();
        }
    selection.selectTrack (track);
    selection.selectClips (made);
}

void ArrangementView::soundsGone()
{
    soundsHover = {};
    repaint();
}

void ArrangementView::dropSounds (const juce::Array<juce::File>& files, juce::Point<int>)
{
    const auto tracks = te::getAudioTracks (edit);
    if (isPresetFile (files.getFirst()))
    {
        loadPreset (soundsHover.track < tracks.size() ? tracks[soundsHover.track] : nullptr, files.getFirst());
        return;
    }
    drop (soundsHover.track < tracks.size() ? tracks[soundsHover.track] : nullptr, soundsHover.start, files);
}

bool ArrangementView::songPartOver (const SongPart& part, juce::Point<int> position)
{
    const auto tracks = te::getAudioTracks (edit);
    auto to = soundsHover;
    to.track = -1;
    if (part.kind != SongPart::Kind::clip)   // tracks go at the end, wherever they're dropped
    {
        to.track = getLocalBounds().contains (position) ? tracks.size() : -1;
        to.start = te::TimePosition::fromSeconds (std::max (0.0, viewStart));
        to.length = xToTime ((float) lanesArea().getRight()) - viewStart;
    }
    else if (lanesArea().contains (position))
    {
        const auto row = isUnderTracks (position.y) ? tracks.size() : tracks.indexOf (trackAt (position.y));
        const auto fits = row == tracks.size() || (row >= 0 && (part.isMidi ? takesNewClips (*tracks[row]) : takesSounds (*tracks[row])));
        to.track = fits ? row : -1;
        to.start = snapped (te::TimePosition::fromSeconds (std::max (0.0, xToTime ((float) position.x))));
        const auto& tempo = edit.tempoSequence;
        to.length = part.isMidi ? (tempo.toTime (tempo.toBeats (to.start) + te::BeatDuration::fromBeats (part.beats)) - to.start).inSeconds() : part.seconds;
    }
    if (to.track != soundsHover.track || to.start != soundsHover.start || to.length != soundsHover.length)
    {
        soundsHover = to;
        repaint();
    }
    return to.track >= 0;
}

void ArrangementView::dropSongPart (const SongPart& part, juce::Point<int>)
{
    bring (part, te::getAudioTracks (edit)[soundsHover.track], soundsHover.start);
}

void ArrangementView::loadSongPart (const SongPart& part)
{
    auto* track = dynamic_cast<te::AudioTrack*> (selection.getTrack());
    const auto fits = track != nullptr && (part.isMidi ? takesNewClips (*track) : takesSounds (*track));
    bring (part, fits ? track : nullptr, edit.getTransport().getPosition());
}

void ArrangementView::bring (const SongPart& part, te::AudioTrack* track, te::TimePosition start)
{
    edit.getUndoManager().beginNewTransaction();
    juce::String problem;
    if (part.kind == SongPart::Kind::clip)
    {
        if (auto* clip = bringClip (edit, part, track, start, problem))
            selection.selectClips ({ clip });
    }
    else if (const auto made = bringTracks (edit, part, problem); ! made.isEmpty())
        selection.selectTrack (made.getFirst());
    if (problem.isNotEmpty() && onNotice != nullptr)
        onNotice (problem);
}

bool ArrangementView::takesFile (const juce::File& file) const
{
    return isSampleFile (file) || isMidiFile (file) || isPresetFile (file);
}

void ArrangementView::loadPreset (te::Track* track, const juce::File& file)
{
    edit.getUndoManager().beginNewTransaction();
    juce::String problem;
    if (track != nullptr)
        problem = dropPreset (*track, file);
    else
        track = addTrackFromPreset (edit, file, problem);
    if (track != nullptr)
        selection.selectTrack (track);
    if (problem.isNotEmpty() && onNotice != nullptr)
        onNotice (problem);
}

void ArrangementView::loadSound (const juce::File& file)
{
    if (isPresetFile (file))
    {
        auto* track = selection.getTrack();
        return loadPreset (track != nullptr && takesPreset (*track, file) ? track : nullptr, file);
    }
    if (isMidiFile (file))
        return importSounds ({ file });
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
    if (onSoundsAdded != nullptr)
        onSoundsAdded (sounds);
}
} // namespace wwd
