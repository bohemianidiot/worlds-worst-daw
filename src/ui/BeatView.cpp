#include "BeatView.h"
#include "DragFeel.h"
#include "GrooveShape.h"
#include "Panel.h"
#include "theme/Icons.h"
#include "theme/ThemeText.h"
#include "StyleMenu.h"
#include "engine/Bounce.h"
#include "engine/Clips.h"
#include "engine/Devices.h"
#include "engine/NoteLayers.h"
#include "engine/Notes.h"
#include "engine/RowChannels.h"
#include "engine/Session.h"

namespace wwd
{
namespace
{
juce::String valueText (StepValue value, int v)
{
    switch (value)
    {
        case StepValue::velocity: return "Velocity " + juce::String (v);
        case StepValue::pitch:    return "Pitch " + juce::String (v > 0 ? "+" : "") + juce::String (v) + " semitones";
        case StepValue::chance:   return "Chance " + juce::String (v) + "%";
    }
    return {};
}

juce::String valueTooltip (StepValue value)   // DRAFT wording
{
    switch (value)
    {
        case StepValue::velocity: return "How hard this step hits. Softer is quieter (set by the Sampler's Velocity).";
        case StepValue::pitch:    return "Raises or lowers this step's pitch.";
        case StepValue::chance:   return "How likely this step is to play each time round. 100%: always.";
    }
    return {};
}
} // namespace

/** The edge under a row: dragged, it sets every row's height (the setting); a double-click goes back to automatic. */
class BeatView::RowEdge final : public juce::Component,
                                public juce::SettableTooltipClient
{
public:
    RowEdge (BeatView& v, std::function<int()> rowsAbove) : view (v), above (std::move (rowsAbove))
    {
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
        setTooltip ("Drag to make every row taller or lower. Double-click: as tall as the steps.");
    }
    void mouseDown (const juce::MouseEvent&) override { from = view.rowHeight(); }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        view.storage.set (settings::beatRowHeight, juce::jlimit (t.size.row, (int) settings::beatRowHeight.max, from + e.getDistanceFromDragStartY() / (above() + 1)));   // it stays under the mouse
    }
    void mouseDoubleClick (const juce::MouseEvent&) override { view.storage.set (settings::beatRowHeight, 0); }

private:
    BeatView& view;
    std::function<int()> above;
    int from = 0;
};

/** One row: M (mute), the row name over its waveform, then the clip's steps in groups of a beat. Click a name to hear and
    select it, drag it up or down to move the row, right-click it for more. In Steps mode, click a step to turn it on or
    off, drag to paint; in a value mode, drag an on step up or down to set its value, across steps to draw a line,
    double-click to reset it. With no clip being edited the steps are shown off and do nothing. */
class BeatView::Row final : public juce::Component,
                            public juce::SettableTooltipClient,
                            public DrawsElements
{
public:
    const char* elementAt (juce::Point<int> p) const override { return stepAt (p.x) >= 0 ? "beat/step" : nullptr; }

    Row (BeatView& v, SamplerPlugin& s) : view (v), sampler (&s)
    {
        mute.setWantsKeyboardFocus (false);
        mute.setTooltip ("Mute this row.");
        mute.onClick = [this] { setDeviceOn (*sampler, ! sampler->isEnabled()); };
        addAndMakeVisible (mute);
        addAndMakeVisible (edge);
        lookAndFeelChanged();
    }

    SamplerPlugin& getSampler() { return *sampler; }

    void refresh()
    {
        mute.setToggleState (! sampler->isEnabled(), juce::dontSendNotification);
        repaint();
    }

    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        mute.setBounds (getLocalBounds().removeFromLeft (t.size.toggle).withSizeKeepingCentre (t.size.toggle, t.size.toggle));
        edge.setBounds (getLocalBounds().removeFromBottom ((t.size.beatRow - t.size.beatStep) / 2));   // the gap under the steps
    }

    void lookAndFeelChanged() override
    {
        mute.setColour (juce::TextButton::textColourOnId, ThemeLookAndFeel::theme (*this).roles.stateWarning);
        resized();
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto name = nameArea().toFloat();

        if (const auto wave = sampler->getWaveform(); wave != nullptr && ! wave->empty())
        {
            const auto area = name.reduced ((float) t.space.xs);
            g.setColour (t.roles.beatWave);
            for (int x = 0; x < (int) area.getWidth(); ++x)
            {
                const auto range = (*wave)[(size_t) (x * (int) wave->size() / (int) area.getWidth())];
                const auto top = area.getCentreY() - range.getEnd() * area.getHeight() / 2.0f;
                const auto bottom = area.getCentreY() - range.getStart() * area.getHeight() / 2.0f;
                g.fillRect (area.getX() + (float) x, top, 1.0f, std::max ((float) t.line, bottom - top));
            }
        }

        const auto status = sampler->getStatus();
        const auto text = name.reduced ((float) t.space.s, 0.0f);
        if (view.showNotes)
        {
            g.setColour (t.roles.textMuted);
            ThemeText::draw (g, t, TextStyle::small, pitchName (note()), text, juce::Justification::centredRight);
        }
        g.setColour (status == SamplerPlugin::Status::missing ? t.roles.stateWarning
                     : status == SamplerPlugin::Status::empty ? t.roles.textMuted : t.roles.textPrimary);
        ThemeText::draw (g, t, TextStyle::body, rowName (*sampler), text, juce::Justification::centredLeft);

        if (note() == selectedRow (*view.track))
            paintSelection (g, t, name, (float) t.radius.s);

        // Each step's first note, from one pass over the clip's notes.
        std::vector<te::MidiNote*> onSteps ((size_t) view.stepCount, nullptr);
        if (auto* clip = view.clip())
        {
            const auto first = firstStepBeat (*clip);
            for (auto* n : clip->getSequence().getNotes())
            {
                const auto step = (int) std::floor ((n->getStartBeat().inBeats() - first) / stepBeats (*clip) + 1.0e-6);
                if (n->getNoteNumber() == note() && juce::isPositiveAndBelow (step, view.stepCount) && onSteps[(size_t) step] == nullptr)
                    onSteps[(size_t) step] = n;
            }
        }
        te::MidiNote* valued = nullptr;
        for (int step = 0; step < view.stepCount; ++step)
        {
            const auto r = stepArea (step).toFloat();
            auto* n = onSteps[(size_t) step];
            const auto offColour = (step / view.beatSteps) % 2 == 1 ? t.roles.beatStepShade : t.roles.beatStepOff;
            g.setColour (n != nullptr && ! view.mode.has_value() ? t.roles.beatStepOn : offColour);
            g.fillRoundedRectangle (r, (float) t.radius.s);

            if (n != nullptr && view.mode.has_value())   // the value as a fill from the bottom
            {
                const auto range = rangeOf (*view.mode);
                const auto amount = (float) (getValue (*n, *view.mode) - range.min) / (float) (range.max - range.min);
                g.setColour (t.roles.beatValue);
                g.fillRoundedRectangle (r.withTop (r.getBottom() - std::max ((float) t.line * 2.0f, amount * r.getHeight())), (float) t.radius.s);
            }

            if (n != nullptr && view.mode.has_value() && step == (valueDrag.has_value() ? valueDrag->step : hoverStep))
                valued = n;
            if (step == view.playingStep)
            {
                g.setColour (t.roles.beatStepPlaying);
                g.drawRoundedRectangle (r.reduced ((float) t.line / 2.0f), (float) t.radius.s, (float) t.line);
            }
        }
        if (valued != nullptr)   // the number of the step under the mouse, over its neighbours if it's wider
        {
            const auto text = valueText (*view.mode, getValue (*valued, *view.mode)).fromFirstOccurrenceOf (" ", false, false);
            const auto step = stepArea (valueDrag.has_value() ? valueDrag->step : hoverStep).toFloat();
            const auto width = std::max (step.getWidth(), (float) ThemeText::fitWidth (t, TextStyle::readout, text));
            const auto tag = step.withSizeKeepingCentre (width, std::min (step.getHeight(), (float) t.size.row)).constrainedWithin (getLocalBounds().toFloat());
            g.setColour (t.roles.beatStepOff);
            g.fillRoundedRectangle (tag, (float) t.radius.s);
            g.setColour (t.roles.textPrimary);
            ThemeText::draw (g, t, TextStyle::readout, text, tag, juce::Justification::centred);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const auto step = stepAt (e.x);
        if (std::exchange (hoverStep, step) != step && view.mode.has_value())
            repaint();
        auto* clip = view.clip();
        auto* n = clip != nullptr && step >= 0 ? stepNote (*clip, note(), step) : nullptr;
        juce::String tip;
        if (nameArea().contains (e.getPosition()))
            tip = "Click to hear this row. Drag up or down to move it. Drop a sound or a clip here to replace its sound. Right-click for more.";
        else if (step >= 0 && clip == nullptr)
            tip = "Click a step to start a clip here (one bar, at the playhead's bar) with that step on.";
        else if (step >= 0 && ! view.mode.has_value())
            tip = "A step: click to turn it on or off, drag to paint several.";
        else if (n != nullptr)
            tip = valueText (*view.mode, getValue (*n, *view.mode)) + ". "
                  + valueTooltip (*view.mode) + " Drag up or down (" + commandKey() + ": finer), across to draw; double-click to reset.";
        else if (step >= 0)
            tip = "An off step: turn it on in Steps mode to set its value.";
        setTooltip (tip);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (nameArea().contains (e.getPosition()))
        {
            view.selectRow (index());
            if (e.mods.isPopupMenu())
                showMenu();
            else
                audition();
            return;
        }

        auto* clip = view.clip();
        const auto step = stepAt (e.x);
        if (step >= 0 && e.mods.isPopupMenu() && view.mode == StepValue::chance)
        {
            juce::PopupMenu menu;
            menu.addItem ("New chance roll", clip != nullptr && usesChance (*clip), false, [safe = juce::Component::SafePointer (&view)] { if (safe != nullptr) safe->rollChance(); });
            return styleMenu::show (std::move (menu));
        }
        if (step < 0 || ! e.mods.isLeftButtonDown())
            return;

        sampler->edit.getUndoManager().beginNewTransaction();   // a drag is one undo step
        if (clip == nullptr)
            if (auto* there = view.clipToOpen())   // the steps shown aren't its own: the click opens it
                return view.selection.editClip (there);
        if (clip == nullptr)   // a beat track with no clip yet: the step clicked makes one at the playhead's bar
        {
            auto* made = view.clipOrNew();
            if (made == nullptr)
                return;
            setStepOn (*made, note(), std::min (step, stepsOf (*made) - 1), true);
            if (! sampler->edit.getTransport().isPlaying())
                audition();
            view.mode.reset();   // its buttons were hidden with no clip: back to Steps
            view.modeButtons.front().setToggleState (true, juce::dontSendNotification);
            view.selection.editClip (made);   // last: the view refreshes and may rebuild this row (a bar of 3/4 has 12 steps)
            return;
        }
        if (view.mode.has_value())
        {
            if (auto* n = stepNote (*clip, note(), step))
                valueDrag = ValueDrag { (double) getValue (*n, *view.mode), e.y, step };
            return;
        }

        painting = ! isStepOn (*clip, note(), step);
        paintStep (step);
        if (*painting && ! sampler->edit.getTransport().isPlaying())
            audition();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (nameArea().contains (e.getMouseDownPosition()))
        {
            // Dragging a name: where the row would go shows as a line in the view; it moves on release.
            if (! e.mods.isLeftButtonDown() || std::abs (e.getDistanceFromDragStartY()) < ThemeLookAndFeel::theme (*this).space.s)
                return;
            const auto at = view.rowAt (view.getLocalPoint (this, e.getPosition()).y);
            const auto to = at < 0 ? index() : at >= (int) view.rows.size() ? view.placeOf ((int) view.rows.size() - 1) : at;   // past the last: its end
            setMouseCursor (juce::MouseCursor::DraggingHandCursor);
            if (to != view.moveTo)
            {
                view.moveFrom = index();
                view.moveTo = to;
                view.repaint();
            }
            return;
        }

        if (painting.has_value())
        {
            if (const auto step = stepAt (e.x); step >= 0)
                paintStep (step);
        }
        else if (valueDrag.has_value() && view.mode.has_value())
        {
            // Up raises the value; moving across draws a line from the last step's value to this one's.
            const auto range = rangeOf (*view.mode);
            auto& d = *valueDrag;
            const auto lastValue = juce::roundToInt (d.value);
            d.value = juce::jlimit ((double) range.min, (double) range.max,
                                    d.value + (d.y - e.y) * (range.max - range.min) / dragPixels (e.mods.isCommandDown()));
            d.y = e.y;
            const auto step = nearestStep (e.x);
            setValues (d.step, lastValue, step, juce::roundToInt (d.value));
            d.step = step;
            mouseMove (e);   // the tooltip and info line show the new value
        }
    }

    void mouseExit (const juce::MouseEvent&) override { hoverStep = -1; repaint(); }

    void mouseUp (const juce::MouseEvent&) override
    {
        painting.reset();
        if (auto* clip = view.clip(); valueDrag.has_value() && clip != nullptr)
            updateNotes (*clip);   // once, at the end: the values are the ones drawn until then
        valueDrag.reset();
        if (view.moveTo < 0)
            return;

        const auto to = view.moveTo;
        view.moveTo = -1;
        setMouseCursor (juce::MouseCursor::NormalCursor);
        view.repaint();
        if (to != index())
        {
            sampler->edit.getUndoManager().beginNewTransaction();
            moveRow (*sampler, view.placeOf (to));
        }
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        auto* clip = view.clip();
        const auto step = stepAt (e.x);
        auto* n = clip != nullptr && step >= 0 ? stepNote (*clip, note(), step) : nullptr;
        if (! view.mode.has_value() || n == nullptr)
            return;
        sampler->edit.getUndoManager().beginNewTransaction();
        setValue (*n, *view.mode, rangeOf (*view.mode).defaultValue, &sampler->edit.getUndoManager());
        updateNotes (*clip);
        repaint();
    }

    /** The row's own dialogs (the Beat actions run them on the selected row). */
    void askNote()
    {
        juce::StringArray names;
        for (int n = 0; n < 128; ++n)
            names.add (pitchName (n) + "  (" + juce::String (n) + ")");
        auto* window = new juce::AlertWindow ("Row note", "The note this row answers. A row already on it swaps places with this one.",
                                              juce::MessageBoxIconType::NoIcon, this);
        window->addComboBox ("note", names);
        window->getComboBoxComponent ("note")->setSelectedItemIndex (note(), juce::dontSendNotification);
        window->addButton ("Set", 1, juce::KeyPress (juce::KeyPress::returnKey));
        window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        window->enterModalState (true, juce::ModalCallbackFunction::create ([window, s = sampler] (int result)
        {
            if (const auto n = window->getComboBoxComponent ("note")->getSelectedItemIndex(); result == 1 && n >= 0)
            {
                s->edit.getUndoManager().beginNewTransaction();
                setRowNote (*s, n);
            }
        }), true);
    }

    void rename()
    {
        auto* window = new juce::AlertWindow ("Rename row", {}, juce::MessageBoxIconType::NoIcon, this);
        window->addTextEditor ("name", sampler->getSampleName());
        window->addButton ("Rename", 1, juce::KeyPress (juce::KeyPress::returnKey));
        window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        window->enterModalState (true, juce::ModalCallbackFunction::create ([window, s = sampler] (int result)
        {
            if (const auto name = window->getTextEditorContents ("name").trim(); result == 1 && name.isNotEmpty())
            {
                s->edit.getUndoManager().beginNewTransaction();
                s->setSampleName (name);
            }
        }), true);
    }

    void chooseSample()
    {
        chooser = std::make_unique<juce::FileChooser> ("Replace sample", juce::File(), sampleFilePattern);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [s = sampler] (const juce::FileChooser& fc)
                              {
                                  if (! fc.getResult().existsAsFile())
                                      return;
                                  s->edit.getUndoManager().beginNewTransaction();
                                  loadSample (*s, fc.getResult());
                              });
    }

private:
    struct ValueDrag
    {
        double value;   // unrounded, so slow drags still move it
        int y, step;    // where the mouse was last
    };

    BeatView& view;
    juce::ReferenceCountedObjectPtr<SamplerPlugin> sampler;
    IconButton mute { "mute", "M" };
    RowEdge edge { view, [this] { return index(); } };
    std::optional<bool> painting;           // during a Steps drag that began on a step: what it paints (on or off)
    int hoverStep = -1;
    std::optional<ValueDrag> valueDrag;     // during a value drag that began on an on step
    std::unique_ptr<juce::FileChooser> chooser;

    /** How far to drag for a value's whole range: 4 rows' height, or 16 with Ctrl for fine moves (DRAFT feel). */
    double dragPixels (bool fine) const { return (fine ? 16.0 : 4.0) * getHeight(); }

    int note() const { return sampler->getRowNote(); }

    /** Where the view lists it: 0 at the top. */
    int index() const
    {
        for (size_t i = 0; i < view.rows.size(); ++i)
            if (view.rows[i].get() == this)
                return (int) i;
        return -1;
    }

    /** Plays the row now, by its note (Tracktion's guide note, as the Notes panel's keyboard). */
    void audition()
    {
        if (auto* t = dynamic_cast<te::AudioTrack*> (view.track.get()))
            t->playGuideNote (note(), te::MidiChannel (1), 100, true, true, true);
    }

    juce::Rectangle<int> nameArea() const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        return getLocalBounds().withTrimmedLeft (t.size.toggle + t.space.s).withWidth (view.nameWidth);
    }

    int stepsLeft() const { return nameArea().getRight() + ThemeLookAndFeel::theme (*this).space.m; }

    juce::Rectangle<int> stepArea (int step) const
    {
        const auto x = stepsLeft() + step * (view.stepSize + view.stepGap) + (step / view.beatSteps) * view.stepGap;
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto height = view.storage.get (settings::beatRowHeight) > 0 ? getHeight() - (t.size.beatRow - t.size.beatStep) : view.stepSize;   // they fill a height of your own
        return { x, (getHeight() - height) / 2, view.stepSize, height };
    }

    /** The step under x, counting the gaps as the step to their left; -1 outside the steps. */
    int stepAt (int x) const
    {
        return x < stepArea (0).getX() || x >= stepArea (view.stepCount - 1).getRight() ? -1 : nearestStep (x);
    }

    /** The step under x, or the first or last step when x is beyond them. */
    int nearestStep (int x) const
    {
        for (int step = view.stepCount; --step > 0;)
            if (x >= stepArea (step).getX())
                return step;
        return 0;
    }

    void paintStep (int step)
    {
        if (auto* clip = view.clip(); clip != nullptr && isStepOn (*clip, note(), step) != *painting)
            setStepOn (*clip, note(), step, *painting);
        repaint();
    }

    /** Sets the on steps from `from` to `to` along a straight line between the two values. */
    void setValues (int from, int fromValue, int to, int toValue)
    {
        auto* clip = view.clip();
        for (int step = std::min (from, to); clip != nullptr && step <= std::max (from, to); ++step)
        {
            const auto value = from == to ? toValue
                                          : juce::roundToInt (fromValue + (toValue - fromValue) * (double) (step - from) / (to - from));
            if (auto* n = stepNote (*clip, note(), step); n != nullptr && getValue (*n, *view.mode) != value)
                setValue (*n, *view.mode, value, &sampler->edit.getUndoManager());
        }
        repaint();
    }

    /** Right-click on the name (the row is selected first): the Beat actions, on the selected row. */
    void showMenu()
    {
        juce::PopupMenu menu;
        for (const auto* id : { "beat.editInPianoRoll", "beat.renameRow", "beat.replaceSample", "beat.rowNote", "beat.showNotes" })
            view.actions.addTo (menu, id, &view);
        menu.addSeparator();
        for (const auto* id : { "beat.fill2", "beat.fill4", "beat.fill8" })
            view.actions.addTo (menu, id, &view);
        menu.addSeparator();
        view.actions.addTo (menu, "beat.rowChannel", &view);
        if (rowChannel (*sampler) != nullptr)
            view.actions.addTo (menu, "beat.showRowChannel", &view);
        menu.addSeparator();
        for (const auto* id : { "beat.moveRowUp", "beat.moveRowDown", "beat.removeRow" })
            view.actions.addTo (menu, id, &view);
        styleMenu::show (std::move (menu));
    }

};

//==============================================================================
BeatView::BeatView (Song& s, AppPropertyStorage& store, Selection& sel, SongWatcher& w, Actions& a)
    : song (s), edit (s.getEdit()), storage (store), selection (sel), watcher (w), actions (a)
{
    addActions();
    makeProperties (*this, describe(), &storage, actions, *this, true);
    ThemeLookAndFeel::setTextStyle (title, TextStyle::title);
    hint.setJustificationType (juce::Justification::centredLeft);

    lengthButton.setWantsKeyboardFocus (false);
    lengthButton.setTooltip ("How long the clip's loop is, so how many steps it has.");   // DRAFT wording
    lengthButton.onClick = [this] { showLengthMenu(); };

    stepSizeButton.setWantsKeyboardFocus (false);
    stepSizeButton.setTooltip ("How long one step is, in this clip. Notes already there stay where they are.");
    stepSizeButton.onClick = [this] { showStepSizeMenu(); };
    for (int i = 0; i < maxVariations; ++i)
    {
        auto& button = variationButtons[(size_t) i];
        button.setWantsKeyboardFocus (false);
        button.setTooltip ("Variation " + button.getButtonText() + ": another pattern in the same clip. A new one starts as a copy of the one you're on.");
        button.onClick = [this, i] { change ([i] (te::MidiClip& c) { showVariation (c, i); }); };
        addAndMakeVisible (button);
    }

    const juce::StringArray modeTips { "Steps: click a step to turn it on or off.",
                                       "Velocity: drag an on step up or down to set how hard it hits.",
                                       "Pitch: drag an on step up or down to raise or lower it.",
                                       "Chance: drag an on step up or down to set how likely it is to play." };
    for (int i = 0; i < (int) modeButtons.size(); ++i)
    {
        auto& button = modeButtons[(size_t) i];
        button.setRadioGroupId (1);
        button.setClickingTogglesState (true);
        button.setWantsKeyboardFocus (false);
        button.setTooltip (modeTips[i]);
        button.onClick = [this, i]
        {
            mode = i == 0 ? std::nullopt : std::optional<StepValue> ((StepValue) (i - 1));
            for (auto& row : rows)
                row->repaint();
        };
        addAndMakeVisible (button);
    }
    modeButtons[0].setToggleState (true, juce::dontSendNotification);

    addRowButton.setWantsKeyboardFocus (false);
    addRowButton.setTooltip ("Add an empty row on the next note up (up to " + juce::String (maxRows) + " rows).");
    addRowButton.onClick = [this]
    {
        edit.getUndoManager().beginNewTransaction();
        if (auto* sampler = addRow (*track))
        {
            setSelectedRow (*track, sampler->getRowNote());
            if (onRowSelected != nullptr)
                onRowSelected (sampler);
            refresh();
        }
    };

    viewport.setViewedComponent (&content, false);
    viewport.setScrollBarsShown (true, true);
    content.addAndMakeVisible (addRowButton);
    empty.set ("No beat track selected", "New beat track");   // DRAFT wording
    empty.button.onClick = [this] { actions.run ("track.newBeat", this); };
    for (auto* c : std::initializer_list<juce::Component*> { &title, &lengthButton, &stepSizeButton, &groove, &viewport, &hint, &empty })
        addAndMakeVisible (c);
    lookAndFeelChanged();
    selection.addChangeListener (this);
    refresh();
    watcher.add (*this);
}

BeatView::~BeatView()
{
    watcher.remove (*this);
    selection.removeChangeListener (this);
}

te::MidiClip* BeatView::clip() const
{
    auto* c = dynamic_cast<te::MidiClip*> (selection.getEditedClip());
    return c != nullptr && c->getTrack() != nullptr && isBeatTrack (*c->getTrack()) ? c : nullptr;
}

te::MidiClip* BeatView::clipToOpen() const
{
    auto* owner = dynamic_cast<te::AudioTrack*> (track.get());
    if (owner == nullptr)
        return nullptr;
    for (auto* c : selection.getClips())
        if (auto* midi = dynamic_cast<te::MidiClip*> (c); midi != nullptr && midi->getTrack() == owner)
            return midi;
    const auto bar = newClipRange (edit, edit.getTransport().getPosition());
    for (auto* c : owner->getClips())
        if (auto* midi = dynamic_cast<te::MidiClip*> (c); midi != nullptr && midi->getEditTimeRange().overlaps (bar))
            return midi;
    return nullptr;
}

te::MidiClip* BeatView::clipOrNew()
{
    if (auto* c = clip())
        return c;
    if (auto* c = clipToOpen())
        return c;
    auto* audio = dynamic_cast<te::AudioTrack*> (track.get());
    return audio != nullptr ? addClip (*audio, newClipRange (edit, edit.getTransport().getPosition())) : nullptr;
}

void BeatView::showLengthMenu()
{
    auto* c = clip();
    if (c == nullptr)
        return;
    juce::PopupMenu menu;
    for (int bars : { 1, 2, 3, 4, 8 })   // DRAFT choices
        menu.addItem (juce::String (bars) + (bars == 1 ? " bar" : " bars"), true, std::abs (lengthInBars (*c) - bars) < 1.0e-6,
                      [this, bars] { change ([bars] (te::MidiClip& m) { setLengthInBars (m, bars); }); });
    menu.addSeparator();
    // A bar of another metre: the pattern goes round against the song's own.
    for (const auto& [name, beats] : { std::pair { "3/4", 3.0 }, { "5/4", 5.0 }, { "6/8", 3.0 }, { "7/8", 3.5 } })
        if (const auto steps = beats * stepsPerBeat (*c); steps == std::floor (steps))
            menu.addItem (juce::String ("A bar of ") + name, [this, steps] { change ([steps] (te::MidiClip& m) { setLengthInSteps (m, (int) steps); }); });
    menu.addSeparator();
    menu.addItem ("Steps...", [this] { askLength(); });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (lengthButton));
}

void BeatView::showStepSizeMenu()
{
    auto* c = clip();
    if (c == nullptr)
        return;
    juce::PopupMenu menu;
    for (const auto& size : stepSizes)
        menu.addItem (size.name, true, stepsPerBeat (*c) == size.perBeat, [this, per = size.perBeat] { change ([per] (te::MidiClip& m) { setStepsPerBeat (m, per); }); });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (stepSizeButton));
}

void BeatView::askLength()
{
    auto* c = clip();
    if (c == nullptr)
        return;
    auto* window = new juce::AlertWindow ("Length", "How many steps the pattern has before it repeats.", juce::MessageBoxIconType::NoIcon, this);
    window->addTextEditor ("steps", juce::String (stepsOf (*c)));
    window->getTextEditor ("steps")->setInputRestrictions (3, "0123456789");
    window->addButton ("Set", 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    window->enterModalState (true, juce::ModalCallbackFunction::create ([window, safe = juce::Component::SafePointer (this)] (int result)
    {
        if (const auto steps = window->getTextEditorContents ("steps").getIntValue(); result == 1 && steps > 0 && safe != nullptr)
            safe->change ([steps] (te::MidiClip& m) { setLengthInSteps (m, steps); });
    }), true);
}

void BeatView::change (const std::function<void (te::MidiClip&)>& how)
{
    if (auto* c = clip())
    {
        edit.getUndoManager().beginNewTransaction();
        how (*c);
        refresh();
        refreshProperties();
    }
}

void BeatView::rollChance()
{
    if (auto* c = clip())
    {
        edit.getUndoManager().beginNewTransaction();
        newChanceRoll (*c);
    }
}

void BeatView::updateLoop()
{
    if (auto* c = clip(); c != nullptr && isCell (*c))   // it loops by itself, off the timeline
        song.returnLoop();
    else if (c != nullptr)
        song.borrowLoop (c->getEditTimeRange());   // the view may show before there's a clip to loop
}

void BeatView::selectRow (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) rows.size()))
        return;
    auto& sampler = rows[(size_t) index]->getSampler();
    setSelectedRow (*track, sampler.getRowNote());
    if (onRowSelected != nullptr)
        onRowSelected (&sampler);
    for (auto& row : rows)
        row->repaint();
    refreshProperties();
}

int BeatView::selectedIndex() const
{
    if (! showsBeatTrack())
        return -1;
    for (size_t i = 0; i < rows.size(); ++i)
        if (rows[i]->getSampler().getRowNote() == selectedRow (*track))
            return (int) i;
    return -1;
}

void BeatView::addActions()
{
    const auto row = [this]() -> Row* { const auto i = selectedIndex(); return i >= 0 ? rows[(size_t) i].get() : nullptr; };
    const auto hasRow = [row] { return row() != nullptr; };
    // Each change to the song is its own undo step.
    const auto undoable = [this] (std::function<void()> f) { return [this, f] { edit.getUndoManager().beginNewTransaction(); f(); }; };

    handle ("edit.delete", undoable ([this, row] { clearRow (*clip(), row()->getSampler().getRowNote()); }),
            [this, row] { return clip() != nullptr && row() != nullptr; });
    // The groove is this clip's (as in the Notes panel; the app's handlers take selected clips).
    handle ("notes.shapeGroove", [this]
    {
        showGrooveShape ([view = juce::Component::SafePointer<BeatView> (this)] { return view != nullptr ? view->clip() : nullptr; }, groove.getScreenBounds());
    },
            [this] { return clip() != nullptr && ! grooveOf (*clip()).isOff(); });
    handle ("notes.extractGroove", undoable ([this] { extractGroove (*clip()); }),
            [this] { return clip() != nullptr && ! clip()->getSequence().getNotes().isEmpty(); });   // as the Notes panel: a groove needs notes
    handle ("notes.commitGroove", undoable ([this] { commitGroove (*clip()); groove.refresh(); }),
            [this] { return clip() != nullptr && ! grooveOf (*clip()).isOff(); });
    handle ("beat.editInPianoRoll", [this] { if (onEditRow != nullptr) onEditRow (*clip()); }, [this] { return clip() != nullptr; });
    handle ("beat.renameRow", [row] { row()->rename(); }, hasRow);
    handle ("edit.rename", [this, row, hasRow] { if (hasRow()) row()->rename(); else actions.run ("edit.rename", nullptr); },
            [this, hasRow] { return hasRow() || actions.isEnabled ("edit.rename", nullptr); });
    handle ("beat.replaceSample", [row] { row()->chooseSample(); }, hasRow);
    handle ("beat.rowNote", [row] { row()->askNote(); }, hasRow);
    handle ("beat.showNotes", [this]
    {
        storage.set (settings::beatShowNotes, ! storage.get (settings::beatShowNotes));
    }, [this] { return showsBeatTrack(); }, [this] { return storage.get (settings::beatShowNotes); });
    const auto channel = [row] { return row() != nullptr ? rowChannel (row()->getSampler()) : nullptr; };
    handle ("beat.rowChannel", undoable ([row, channel]
    {
        if (channel() != nullptr)
            removeRowChannel (row()->getSampler());
        else
            addRowChannel (row()->getSampler());
    }), [this, hasRow] { return hasRow() && ! isFrozen (*track); }, [channel] { return channel() != nullptr; });
    handle ("beat.showRowChannel", [this, channel] { if (onShowTrack != nullptr) onShowTrack (*channel()); }, [channel] { return channel() != nullptr; });
    handle ("beat.firstRowAtTop", [this]
    {
        storage.set (settings::beatFirstRowAtTop, ! storage.get (settings::beatFirstRowAtTop));
    }, [this] { return showsBeatTrack(); }, [this] { return storage.get (settings::beatFirstRowAtTop); });
    handle ("beat.nextVariation", undoable ([this]
    {
        auto& c = *clip();
        auto next = variationOf (c);
        do
            next = (next + 1) % maxVariations;
        while (! hasVariation (c, next));
        showVariation (c, next);
    }), [this] { return clip() != nullptr && hasVariations (*clip()); });
    handle ("beat.removeVariation", [this]
    {
        change ([] (te::MidiClip& m)
        {
            const auto gone = variationOf (m);
            auto to = gone;
            do
                to = (to + maxVariations - 1) % maxVariations;
            while (! hasVariation (m, to));
            showVariation (m, to);
            removeVariation (m, gone);
        });
    }, [this] { return clip() != nullptr && hasVariations (*clip()); });
    for (const auto& [id, every] : { std::pair { "beat.fill2", 2 }, { "beat.fill4", 4 }, { "beat.fill8", 8 } })
        handle (id, undoable ([this, row, every]
        {
            const auto note = row()->getSampler().getRowNote();
            if (auto* c = clipOrNew())
            {
                fillRow (*c, note, every);
                selection.editClip (c);
                refresh();
            }
        }), hasRow);
    handle ("beat.moveRowUp", undoable ([this, row] { moveRow (row()->getSampler(), placeOf (selectedIndex() - 1)); }),
            [this] { return selectedIndex() > 0; });
    handle ("beat.moveRowDown", undoable ([this, row] { moveRow (row()->getSampler(), placeOf (selectedIndex() + 1)); }),
            [this] { return selectedIndex() >= 0 && selectedIndex() < (int) rows.size() - 1; });
    handle ("beat.removeRow", undoable ([row] { removeRow (row()->getSampler()); }), hasRow);   // the view drops the row on its next poll
}

void BeatView::visibilityChanged()
{
    // Showing borrows the song's loop for the edited clip, with Loop on; hiding gives it back as it was.
    if (isVisible())
        updateLoop();
    else
        song.returnLoop();
}

void BeatView::refresh()
{
    // The edited beat clip's track; with none, the selected track (rows show only if it's a beat track).
    auto* c = clip();
    te::Track* shown = c != nullptr ? c->getTrack() : selection.isHoldingClip() ? track.get() : selection.getTrack();
    if (shown != track.get())
    {
        track = shown;
        rows.clear();
        moveTo = dropRow = -1;
    }

    const auto beat = showsBeatTrack();
    const juce::String hintText = beat && c == nullptr ? "Click a step to start a clip" : "";   // DRAFT wording
    const auto layoutChanged = hint.getText() != hintText || lengthButton.isVisible() != (c != nullptr) || title.isVisible() != beat;
    hint.setText (hintText, juce::dontSendNotification);
    hint.setVisible (hintText.isNotEmpty());
    empty.setVisible (! beat);
    title.setVisible (beat);
    viewport.setVisible (beat);
    for (auto* comp : std::initializer_list<juce::Component*> { &lengthButton, &stepSizeButton, &groove })
        comp->setVisible (c != nullptr);
    for (auto& button : modeButtons)
        button.setVisible (c != nullptr);
    for (auto& button : variationButtons)
        button.setVisible (c != nullptr);
    if (layoutChanged)
        resized();
    if (isVisible())
        updateLoop();   // follows the edited clip as it moves or changes length

    // Rows top first: the lowest note as a channel rack lists them, or the highest as the piano roll does.
    auto samplers = beat ? rowsOf (*track) : juce::Array<SamplerPlugin*>();
    if (! firstAtTop)
        std::reverse (samplers.begin(), samplers.end());
    const auto steps = c != nullptr ? stepsOf (*c) : 16;
    const auto perBeat = c != nullptr ? stepsPerBeat (*c) : 4;
    if (samplers.size() != (int) rows.size() || steps != stepCount || perBeat != beatSteps
        || ! std::equal (rows.begin(), rows.end(), samplers.begin(), [] (auto& r, auto* s) { return &r->getSampler() == s; }))
    {
        rows.clear();   // a drag over the old rows ends with them
        moveTo = dropRow = -1;
        stepCount = steps;
        beatSteps = perBeat;
        for (auto* sampler : samplers)
            content.addAndMakeVisible (*rows.emplace_back (std::make_unique<Row> (*this, *sampler)));
        layoutRows();
    }
    if (! beat)
        return;

    title.setText (track->getName() + (c != nullptr ? juce::String (juce::CharPointer_UTF8 (" \xc2\xb7 ")) + c->getName() : juce::String()),
                   juce::dontSendNotification);
    addRowButton.setEnabled (samplers.size() < maxRows);
    if (c != nullptr)
    {
        const auto bars = lengthInBars (*c);
        const auto whole = std::abs (bars - std::round (bars)) < 1.0e-6;
        lengthButton.setButtonText ((whole ? juce::String (juce::roundToInt (bars)) + (std::round (bars) == 1.0 ? " bar" : " bars") : juce::String (steps) + " steps")
                                    + juce::String (juce::CharPointer_UTF8 (" \xe2\x96\xbe")));
        for (const auto& size : stepSizes)
            if (size.perBeat == perBeat)
                stepSizeButton.setButtonText (size.name + juce::String (juce::CharPointer_UTF8 (" \xe2\x96\xbe")));
        for (int i = 0; i < maxVariations; ++i)
        {
            auto& button = variationButtons[(size_t) i];
            button.setToggleState (variationOf (*c) == i, juce::dontSendNotification);
            const auto& r = ThemeLookAndFeel::theme (*this).roles;
            button.setColour (juce::TextButton::textColourOffId, hasVariation (*c, i) ? r.textPrimary : r.textDisabled);
        }
        groove.refresh();
    }

    // The step under the playhead, while the clip plays.
    auto& transport = edit.getTransport();
    const auto at = c != nullptr ? playheadIn (*c) : std::nullopt;
    playingStep = c != nullptr && transport.isPlaying() && at.has_value() ? wwd::stepAt (*c, edit.tempoSequence.toTime (*at)) : -1;

    for (auto& row : rows)
        row->refresh();
}

int BeatView::rowHeight() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto own = storage.get (settings::beatRowHeight);
    return own > 0 ? std::max (t.size.row, own) : std::max (stepSize, t.size.beatStep) + t.size.beatRow - t.size.beatStep;
}

int BeatView::wholeRowsShown() const { return viewport.getMaximumVisibleHeight() / rowHeight(); }

bool BeatView::stepsFit() const { return content.getWidth() <= viewport.getMaximumVisibleWidth(); }

void BeatView::layoutRows()
{
    // Steps (and their gaps, and the rows around them) fit the view's width, from half the theme's size up to 3x (DRAFT
    // cap): a big window gets big pads, a long loop smaller ones. Past half size the names give up to half their width
    // (sixteen steps then fit a side panel), and then the view scrolls sideways.
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto gapsPerStep = (double) (stepCount + stepCount / beatSteps) / stepCount * t.size.beatStepGap / t.size.beatStep;
    const auto beside = t.size.toggle + t.space.s + t.space.m;
    const auto room = viewport.getWidth() - viewport.getScrollBarThickness() - beside;   // for names and steps
    const auto smallest = std::max (1, t.size.beatStep / 2);
    nameWidth = juce::jlimit (t.size.beatRowName / 2, t.size.beatRowName, room - (int) std::ceil (stepCount * smallest * (1.0 + gapsPerStep)));
    const auto left = beside + nameWidth;
    stepSize = juce::jlimit (smallest, 3 * t.size.beatStep, (int) ((room - nameWidth) / (stepCount * (1.0 + gapsPerStep))));
    // A short panel gets smaller pads before it shows fewer than eight rows, never under the theme's size
    // (workspaces.md "What ships").
    stepSize = std::min (stepSize, std::max (t.size.beatStep, viewport.getHeight() / 8 - (t.size.beatRow - t.size.beatStep)));
    stepGap = t.size.beatStepGap * stepSize / t.size.beatStep;   // rounded down, so the steps never overshoot the room
    const auto width = left + stepCount * (stepSize + stepGap) + (stepCount / beatSteps) * stepGap;
    // + Row where the next row would go: under the last, or over the first when they run the piano roll's way.
    int y = 0;
    const auto placeAdd = [&] { addRowButton.setBounds (0, y + (y > 0 ? t.space.s : 0), t.size.button, t.size.row); y = addRowButton.getBottom() + t.space.s; };
    if (! firstAtTop)
        placeAdd();
    for (auto& row : rows)
    {
        row->setBounds (0, y, width, rowHeight());
        y += rowHeight();
    }
    if (firstAtTop)
        placeAdd();
    content.setSize (std::max (width, addRowButton.getRight()), y + t.space.m);
}

int BeatView::rowAt (int y)
{
    // The row under y (in the view); past the end + Row stands at, rows.size(): "new rows"; past the other, the last there.
    if (! viewport.getBounds().contains (viewport.getX(), y))
        return -1;
    const auto contentY = content.getLocalPoint (this, juce::Point<int> (0, y)).y;
    for (int i = 0; i < (int) rows.size(); ++i)
        if (contentY >= rows[(size_t) i]->getY() && contentY < rows[(size_t) i]->getBottom())
            return i;
    const auto below = ! rows.empty() && contentY >= rows.back()->getBottom();
    return rows.empty() || below == firstAtTop ? (int) rows.size() : below ? (int) rows.size() - 1 : 0;
}

bool BeatView::soundsOver (const juce::Array<juce::File>&, juce::Point<int> position)
{
    if (const auto row = rowAt (position.y); row != dropRow)
    {
        dropRow = row;
        repaint();
    }
    return dropRow >= 0;
}

void BeatView::soundsGone()
{
    dropRow = -1;
    repaint();
}

void BeatView::dropSounds (const juce::Array<juce::File>& files, juce::Point<int> position)
{
    dropOnRow (files, rowAt (position.y));
}

void BeatView::loadSound (const juce::File& file)
{
    if (! showsBeatTrack())
        return;
    auto row = (int) rows.size();
    for (size_t i = 0; i < rows.size(); ++i)
        if (rows[i]->getSampler().getRowNote() == selectedRow (*track))
            row = (int) i;
    dropOnRow ({ file }, row);
}

SamplerPlugin* BeatView::samplerAt (int row) const { return row < (int) rows.size() ? &rows[(size_t) row]->getSampler() : nullptr; }

void BeatView::dropOnRow (const juce::Array<juce::File>& files, int row)
{
    edit.getUndoManager().beginNewTransaction();
    const auto problem = isPresetFile (files.getFirst()) ? dropPreset (*track, files.getFirst())
                                                         : dropSamples (*track, files, samplerAt (row));
    if (problem.isNotEmpty() && onNotice != nullptr)
        onNotice (problem);
    refresh();
}

void BeatView::dropClips (const juce::Array<te::Clip*>& clips, juce::Point<int> position)
{
    const auto row = rowAt (position.y);
    if (soundsOfClips == nullptr || row < 0)
        return;
    soundsOfClips (clips, [safe = juce::Component::SafePointer (this), onto = track, into = juce::ReferenceCountedObjectPtr<SamplerPlugin> (samplerAt (row))] (const std::vector<ClipSound>& sounds)
    {
        const auto problem = wwd::dropClips (*onto, sounds, into.get());
        if (safe == nullptr)
            return;
        if (problem.isNotEmpty() && safe->onNotice != nullptr)
            safe->onNotice (problem);
        safe->selection.selectTrack (onto.get());
        safe->refresh();
    });
}

void BeatView::paint (juce::Graphics& g)
{
    if (hint.isVisible())
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        paintMaterial (g, hint.getBounds().toFloat(), t.material (MaterialRole::card), { t, this });
    }
}

void BeatView::paintOverChildren (juce::Graphics& g)
{
    if (dropRow < 0 && moveTo < 0)
        return;

    // Where dropped files would go: the row they'd replace, or a line above the rows for new ones. Where a dragged row
    // would go: a line above that row.
    const auto& t = ThemeLookAndFeel::theme (*this);
    g.reduceClipRegion (viewport.getBounds());
    g.setColour (t.roles.accent);
    if (moveTo < 0 && juce::isPositiveAndBelow (dropRow, (int) rows.size()))
    {
        auto& row = *rows[(size_t) dropRow];
        g.drawRoundedRectangle (getLocalArea (&row, row.getLocalBounds()).toFloat().reduced ((float) t.line), (float) t.radius.s, (float) t.line * 2.0f);
        return;
    }
    const auto lineY = moveTo >= 0 ? (moveTo > moveFrom ? rows[(size_t) moveTo]->getBottom() : rows[(size_t) moveTo]->getY())   // moving down: under it
                     : rows.empty() ? addRowButton.getBottom() : firstAtTop ? rows.back()->getBottom() : rows.front()->getY();
    const auto line = getLocalArea (&content, juce::Rectangle<int> (0, lineY, content.getWidth(), 0));
    g.fillRect (line.withHeight (t.line * 2));
}

void BeatView::resized()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto area = getLocalBounds().reduced (t.space.l);
    const auto cardInset = containerInset (t, t.material (MaterialRole::card));
    // The header: the name, then Length, Groove and the modes at the right. Too narrow for one line (a panel at the
    // side), the modes get a line of their own below.
    const auto modesWidth = (int) modeButtons.size() * t.size.button + 3 * t.space.xs;
    const auto restWidth = groove.idealWidth() + 2 * t.size.button + maxVariations * (t.size.toggle + t.space.xs) + 5 * t.space.l;
    auto header = area.removeFromTop (t.size.row);
    const auto twoLines = lengthButton.isVisible() && header.getWidth() < modesWidth + restWidth + t.size.field;
    auto modesLine = header;
    if (twoLines)
    {
        area.removeFromTop (t.space.s);
        modesLine = area.removeFromTop (t.size.row);
    }
    area.removeFromTop (t.space.m);
    viewport.setBounds (area);

    empty.setBounds (getLocalBounds());
    // With no clip, the hint sits in a card at the header's right (DRAFT).
    const auto hintWidth = juce::roundToInt (ThemeText::width (t, TextStyle::body, hint.getText())) + 2 * (cardInset + t.space.m);
    hint.setBounds (header.withLeft (header.getRight() - hintWidth)
                        .withSizeKeepingCentre (hintWidth, t.size.row + 2 * cardInset).getIntersection (getLocalBounds()));
    hint.setBorderSize ({ 0, cardInset + t.space.m, 0, cardInset + t.space.m });
    for (int i = (int) modeButtons.size(); --i >= 0;)
    {
        modeButtons[(size_t) i].setBounds (modesLine.removeFromRight (t.size.button));
        modesLine.removeFromRight (i == 0 ? t.space.l : t.space.xs);
    }
    if (! twoLines)
        header = modesLine;
    groove.setBounds (header.removeFromRight (groove.idealWidth()));
    header.removeFromRight (t.space.l);
    stepSizeButton.setBounds (header.removeFromRight (t.size.button));
    header.removeFromRight (t.space.xs);
    lengthButton.setBounds (header.removeFromRight (t.size.button));
    header.removeFromRight (t.space.l);
    for (int i = maxVariations; --i >= 0;)
    {
        variationButtons[(size_t) i].setBounds (header.removeFromRight (t.size.toggle).withSizeKeepingCentre (t.size.toggle, t.size.toggle));
        header.removeFromRight (i == 0 ? t.space.l : t.space.xs);
    }
    title.setBounds (twoLines ? modesLine : header);   // beside the modes, where there's room
    layoutRows();
}

void BeatView::lookAndFeelChanged()
{
    const auto& r = ThemeLookAndFeel::theme (*this).roles;
    hint.setColour (juce::Label::textColourId, r.textMuted);
    title.setColour (juce::Label::textColourId, r.textPrimary);
    for (auto& button : modeButtons)
        button.setColour (juce::TextButton::textColourOnId, r.accent);
    for (auto& button : variationButtons)
        button.setColour (juce::TextButton::textColourOnId, r.accent);
    resized();
}
} // namespace wwd
