#include "BeatView.h"
#include "Panel.h"
#include "theme/ThemeText.h"
#include "StyleMenu.h"
#include "engine/Devices.h"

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

/** One row: M (mute), the row name over its waveform, then 16 steps in groups of 4. Click a name to hear and select
    it, right-click it for more. In Steps mode, click a step to turn it on or off, drag to paint; in a value mode, drag
    an on step up or down to set its value, across steps to draw a line, double-click to reset it. */
class BeatView::Row final : public juce::Component,
                            public juce::SettableTooltipClient
{
public:
    Row (BeatView& v, SamplerPlugin& s) : view (v), sampler (&s)
    {
        mute.setWantsKeyboardFocus (false);
        mute.setTooltip ("Mute this row.");
        mute.onClick = [this] { setDeviceOn (*sampler, ! sampler->isEnabled()); };
        addAndMakeVisible (mute);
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
        g.setColour (status == SamplerPlugin::Status::missing ? t.roles.stateWarning
                     : status == SamplerPlugin::Status::empty ? t.roles.textMuted : t.roles.textPrimary);
        ThemeText::draw (g, t, TextStyle::body, rowName(), name.reduced ((float) t.space.s, 0.0f), juce::Justification::centredLeft);

        if (index() == selectedRow (*view.track))
            paintSelection (g, t, name, (float) t.radius.s);

        const auto pattern = currentPattern (*view.track);
        for (int step = 0; step < patternSteps; ++step)
        {
            const auto r = stepArea (step).toFloat();
            const auto on = isStepOn (pattern, *sampler, step);
            const auto offColour = (step / 4) % 2 == 1 ? t.roles.beatStepShade : t.roles.beatStepOff;
            g.setColour (on && ! view.mode.has_value() ? t.roles.beatStepOn : offColour);
            g.fillRoundedRectangle (r, (float) t.radius.s);

            if (on && view.mode.has_value())   // the value as a fill from the bottom
            {
                const auto range = rangeOf (*view.mode);
                const auto amount = (float) (getStepValue (pattern, *sampler, *view.mode, step) - range.min) / (float) (range.max - range.min);
                g.setColour (t.roles.beatValue);
                g.fillRoundedRectangle (r.withTop (r.getBottom() - std::max ((float) t.line * 2.0f, amount * r.getHeight())), (float) t.radius.s);
            }

            if (step == view.playingStep)
            {
                g.setColour (t.roles.beatStepPlaying);
                g.drawRoundedRectangle (r.reduced ((float) t.line / 2.0f), (float) t.radius.s, (float) t.line);
            }
        }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const auto step = stepAt (e.x);
        juce::String tip;
        if (nameArea().contains (e.getPosition()))
            tip = "Click to hear this row and play it from the keys. Drop audio files here to replace its sound. Right-click for more.";
        else if (step >= 0 && ! view.mode.has_value())
            tip = "A 16th-note step: click to turn it on or off, drag to paint several.";
        else if (step >= 0 && isStepOn (currentPattern (*view.track), *sampler, step))
            tip = valueText (*view.mode, getStepValue (currentPattern (*view.track), *sampler, *view.mode, step)) + ". "
                  + valueTooltip (*view.mode) + " Drag up or down (Ctrl: finer), across to draw; double-click to reset.";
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
            else if (auto* player = playerOf (*view.track))
                player->audition (sampler->getChannel());
            return;
        }

        const auto step = stepAt (e.x);
        if (step < 0 || ! e.mods.isLeftButtonDown())
            return;

        auto pattern = currentPattern (*view.track);
        sampler->edit.getUndoManager().beginNewTransaction();   // a drag is one undo step
        if (view.mode.has_value())
        {
            if (isStepOn (pattern, *sampler, step))
                valueDrag = ValueDrag { (double) getStepValue (pattern, *sampler, *view.mode, step), e.y, step };
            return;
        }

        painting = ! isStepOn (pattern, *sampler, step);
        paintStep (step);
        if (*painting && ! sampler->edit.getTransport().isPlaying())
            if (auto* player = playerOf (*view.track))
                player->audition (sampler->getChannel());
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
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

    void mouseUp (const juce::MouseEvent&) override
    {
        painting.reset();
        valueDrag.reset();
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const auto step = stepAt (e.x);
        auto pattern = currentPattern (*view.track);
        if (! view.mode.has_value() || step < 0 || ! isStepOn (pattern, *sampler, step))
            return;
        sampler->edit.getUndoManager().beginNewTransaction();
        setStepValue (pattern, *sampler, *view.mode, step, rangeOf (*view.mode).defaultValue, &sampler->edit.getUndoManager());
        repaint();
    }

private:
    struct ValueDrag
    {
        double value;   // unrounded, so slow drags still move it
        int y, step;    // where the mouse was last
    };

    BeatView& view;
    juce::ReferenceCountedObjectPtr<SamplerPlugin> sampler;
    juce::TextButton mute { "M" };
    std::optional<bool> painting;           // during a Steps drag that began on a step: what it paints (on or off)
    std::optional<ValueDrag> valueDrag;     // during a value drag that began on an on step
    std::unique_ptr<juce::FileChooser> chooser;

    /** How far to drag for a value's whole range: 4 rows' height, or 16 with Ctrl for fine moves (DRAFT feel). */
    double dragPixels (bool fine) const { return (fine ? 16.0 : 4.0) * getHeight(); }

    int index() { return rowsOf (*view.track).indexOf (sampler.get()); }

    juce::String rowName() const
    {
        switch (sampler->getStatus())
        {
            case SamplerPlugin::Status::empty:   return "Empty";
            case SamplerPlugin::Status::missing: return sampler->getReadout().text;
            case SamplerPlugin::Status::loading:
            case SamplerPlugin::Status::ready:   break;
        }
        return sampler->getSampleName();
    }

    juce::Rectangle<int> nameArea() const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        return getLocalBounds().withTrimmedLeft (t.size.toggle + t.space.s).withWidth (t.size.beatRowName);
    }

    int stepsLeft() const { return nameArea().getRight() + ThemeLookAndFeel::theme (*this).space.m; }

    juce::Rectangle<int> stepArea (int step) const
    {
        const auto x = stepsLeft() + step * (view.stepSize + view.stepGap) + (step / 4) * view.stepGap;
        return { x, (getHeight() - view.stepSize) / 2, view.stepSize, view.stepSize };
    }

    /** The step under x, counting the gaps as the step to their left; -1 outside the steps. */
    int stepAt (int x) const
    {
        return x < stepArea (0).getX() || x >= stepArea (patternSteps - 1).getRight() ? -1 : nearestStep (x);
    }

    /** The step under x, or the first or last step when x is beyond them. */
    int nearestStep (int x) const
    {
        for (int step = patternSteps; --step > 0;)
            if (x >= stepArea (step).getX())
                return step;
        return 0;
    }

    void paintStep (int step)
    {
        auto pattern = currentPattern (*view.track);
        if (isStepOn (pattern, *sampler, step) != *painting)
            setStepOn (pattern, *sampler, step, *painting, &sampler->edit.getUndoManager());
        repaint();
    }

    /** Sets the on steps from `from` to `to` along a straight line between the two values. */
    void setValues (int from, int fromValue, int to, int toValue)
    {
        auto pattern = currentPattern (*view.track);
        for (int step = std::min (from, to); step <= std::max (from, to); ++step)
        {
            const auto value = from == to ? toValue
                                          : juce::roundToInt (fromValue + (toValue - fromValue) * (double) (step - from) / (to - from));
            if (isStepOn (pattern, *sampler, step) && getStepValue (pattern, *sampler, *view.mode, step) != value)
                setStepValue (pattern, *sampler, *view.mode, step, value, &sampler->edit.getUndoManager());
        }
        repaint();
    }

    void showMenu()
    {
        const auto rowCount = rowsOf (*view.track).size();
        const auto undoable = [s = sampler] (std::function<void()> f)
        {
            return [s, f]
            {
                s->edit.getUndoManager().beginNewTransaction();
                f();
            };
        };

        juce::PopupMenu menu;
        menu.addItem ("Edit in piano roll", [this]
        {
            view.selectRow (index());
            if (view.onEditRow != nullptr)
                view.onEditRow (*view.track);
        });
        menu.addItem ("Rename", [this] { rename(); });
        menu.addItem (juce::String (juce::CharPointer_UTF8 ("Replace sample\xe2\x80\xa6")), [this] { chooseSample(); });
        menu.addItem ("Move up", index() > 0, false, undoable ([s = sampler] { moveRow (*s, -1); }));
        menu.addItem ("Move down", index() < rowCount - 1, false, undoable ([s = sampler] { moveRow (*s, 1); }));
        menu.addItem ("Remove row", undoable ([s = sampler] { removeRow (*s); }));   // the view drops this row on its next poll
        styleMenu::show (std::move (menu));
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
        chooser = std::make_unique<juce::FileChooser> ("Replace sample", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [s = sampler] (const juce::FileChooser& fc)
                              {
                                  if (! fc.getResult().existsAsFile())
                                      return;
                                  s->edit.getUndoManager().beginNewTransaction();
                                  loadSample (*s, fc.getResult());
                              });
    }
};

//==============================================================================
BeatView::BeatView (Song& s, Selection& sel, SongWatcher& w) : song (s), edit (s.getEdit()), selection (sel), watcher (w)
{
    ThemeLookAndFeel::setTextStyle (title, TextStyle::title);
    hint.setJustificationType (juce::Justification::centredLeft);
    hint.setText ("Select a beat track, or add one with + Track > Beat track", juce::dontSendNotification);   // DRAFT wording

    patternButton.setWantsKeyboardFocus (false);
    patternButton.setTooltip ("The pattern you're editing. Click to pick another, or to make, copy, rename or delete one.");
    patternButton.onClick = [this] { showPatternMenu(); };

    const juce::String swingTip = "Delays every second step for a shuffled feel. 0%: straight.";   // DRAFT wording
    swingLabel.setTooltip (swingTip);
    swing.setTooltip (swingTip);
    swing.setSliderStyle (juce::Slider::LinearHorizontal);
    swing.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    swing.setRange (0.0, 100.0, 1.0);
    swing.setDoubleClickReturnValue (true, 0.0);
    swing.setWantsKeyboardFocus (false);
    swing.setScrollWheelEnabled (false);   // a wheel flick would be many undo steps
    swing.onDragStart = [this] { edit.getUndoManager().beginNewTransaction(); };   // a drag is one undo step
    swing.onValueChange = [this]
    {
        if (! swing.isMouseButtonDown())
            edit.getUndoManager().beginNewTransaction();   // a double-click reset
        setSwing (currentPattern (*track), (float) swing.getValue(), &edit.getUndoManager());
        swingLabel.setText ("Swing " + juce::String (juce::roundToInt (swing.getValue())) + "%", juce::dontSendNotification);
    };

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
    addRowButton.setTooltip ("Add an empty row (up to 16).");
    addRowButton.onClick = [this]
    {
        edit.getUndoManager().beginNewTransaction();
        if (auto* sampler = addRow (*track))
        {
            refresh();
            selectRow (rowsOf (*track).indexOf (sampler));
        }
    };

    viewport.setViewedComponent (&content, false);
    viewport.setScrollBarsShown (true, true);
    content.addAndMakeVisible (addRowButton);
    for (auto* c : std::initializer_list<juce::Component*> { &title, &patternButton, &swingLabel, &swing, &viewport, &hint })
        addAndMakeVisible (c);
    lookAndFeelChanged();
    selection.addChangeListener (this);
    setTrack (selection.getTrack());
    watcher.add (*this);
}

BeatView::~BeatView()
{
    watcher.remove (*this);
    selection.removeChangeListener (this);
}

void BeatView::setTrack (te::Track* newTrack)
{
    if (newTrack == track.get())
        return;
    track = newTrack;
    loopClip = {};
    rows.clear();
    refresh();
}

void BeatView::showClip (te::Clip& clip)
{
    if (! showsBeatTrack() || clip.getTrack() != track.get())
        return;
    setCurrentPattern (*track, patternIdOf (clip));
    loopClip = clip.itemID;
    refresh();
}

void BeatView::showPatternMenu()
{
    if (! showsBeatTrack())
        return;

    const auto current = currentPattern (*track);
    const auto undoable = [this] (std::function<void()> f)
    {
        return [this, f]
        {
            edit.getUndoManager().beginNewTransaction();
            f();
            refresh();
        };
    };
    const auto pick = [this] (int id)
    {
        setCurrentPattern (*track, id);
        refresh();
    };

    juce::PopupMenu menu;
    for (const auto& pattern : patternsOf (*track))
        menu.addItem (patternName (pattern), true, pattern == current, [pick, id = patternId (pattern)] { pick (id); });
    menu.addSeparator();
    menu.addItem ("New pattern", undoable ([this, pick] { pick (addPattern (*track)); }));
    menu.addItem ("Duplicate pattern", undoable ([this, pick] { pick (addPattern (*track, currentPattern (*track))); }));
    menu.addItem (juce::String (juce::CharPointer_UTF8 ("Rename\xe2\x80\xa6")), [this] { askPatternName(); });

    // Only a pattern no clip plays can go (and never the last one).
    const auto used = clipsUsing (*track, patternId (current));
    menu.addItem (used > 0 ? "Delete pattern (used by " + juce::String (used) + (used == 1 ? " clip)" : " clips)") : "Delete pattern",
                  used == 0 && patternsOf (*track).size() > 1, false,
                  undoable ([this, id = patternId (current)] { deletePattern (*track, id); }));
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (patternButton));
}

void BeatView::askPatternName()
{
    auto* window = new juce::AlertWindow ("Rename pattern", {}, juce::MessageBoxIconType::NoIcon, this);
    window->addTextEditor ("name", patternName (currentPattern (*track)));
    window->addButton ("Rename", 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    window->enterModalState (true, juce::ModalCallbackFunction::create (
        [safe = juce::Component::SafePointer<BeatView> (this), window, t = track, id = patternId (currentPattern (*track))] (int result)
    {
        if (const auto name = window->getTextEditorContents ("name").trim(); safe != nullptr && result == 1 && name.isNotEmpty())
        {
            t->edit.getUndoManager().beginNewTransaction();
            renamePattern (*t, id, name);
        }
    }), true);
}

te::Clip* BeatView::editedClip()
{
    if (! showsBeatTrack())
        return nullptr;

    const auto pattern = currentPattern (*track);
    auto* clip = te::findClipForID (edit, loopClip);
    if (clip != nullptr && clip->getTrack() == track.get() && isPatternClip (*clip) && patternIdOf (*clip) == patternId (pattern))
        return clip;

    for (auto* candidate : dynamic_cast<te::ClipTrack&> (*track).getClips())
    {
        if (isPatternClip (*candidate) && patternIdOf (*candidate) == patternId (pattern))
        {
            loopClip = candidate->itemID;
            return candidate;
        }
    }
    return nullptr;
}

void BeatView::updateLoop()
{
    if (auto* clip = editedClip())
        song.borrowLoop (clip->getEditTimeRange());   // the view may show before there's a clip to loop
}

void BeatView::selectRow (int index)
{
    setSelectedRow (*track, index);
    if (onRowSelected != nullptr)
        onRowSelected (rowsOf (*track)[index]);
    for (auto& row : rows)
        row->repaint();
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
    const auto beat = showsBeatTrack();
    for (auto* c : std::initializer_list<juce::Component*> { &title, &patternButton, &swingLabel, &swing, &viewport })
        c->setVisible (beat);
    for (auto& button : modeButtons)
        button.setVisible (beat);
    hint.setVisible (! beat);
    if (isVisible())
        updateLoop();   // follows the edited clip as it moves or changes length

    const auto samplers = beat ? rowsOf (*track) : juce::Array<SamplerPlugin*>();
    if (samplers.size() != (int) rows.size()
        || ! std::equal (rows.begin(), rows.end(), samplers.begin(), [] (auto& r, auto* s) { return &r->getSampler() == s; }))
    {
        rows.clear();
        for (auto* sampler : samplers)
            content.addAndMakeVisible (*rows.emplace_back (std::make_unique<Row> (*this, *sampler)));
        layoutRows();
    }
    if (! beat)
        return;

    title.setText (track->getName(), juce::dontSendNotification);
    patternButton.setButtonText (patternName (currentPattern (*track)) + juce::String (juce::CharPointer_UTF8 (" \xe2\x96\xbe")));
    addRowButton.setEnabled (samplers.size() < maxRows);
    if (! swing.isMouseButtonDown())
    {
        swing.setValue (getSwing (currentPattern (*track)), juce::dontSendNotification);
        swingLabel.setText ("Swing " + juce::String (juce::roundToInt (swing.getValue())) + "%", juce::dontSendNotification);
    }

    // The step under the playhead, while a clip of this pattern plays.
    auto& transport = edit.getTransport();
    playingStep = -1;
    if (transport.isPlaying())
        for (auto* clip : dynamic_cast<te::ClipTrack&> (*track).getClips())
            if (isPatternClip (*clip) && patternIdOf (*clip) == patternId (currentPattern (*track)))
                if (const auto step = wwd::stepAt (*clip, transport.getPosition()); step >= 0)
                    playingStep = step;

    for (auto& row : rows)
        row->refresh();
}

void BeatView::layoutRows()
{
    // Steps (and their gaps, and the rows around them) grow with the view's width, from the theme's sizes up to 3x,
    // so a big window gets big pads (DRAFT cap). Narrower than the theme's sizes, the view scrolls sideways.
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto left = t.size.toggle + t.space.s + t.size.beatRowName + t.space.m;
    const auto gapsPerStep = (double) (patternSteps + patternSteps / 4) / patternSteps * t.size.beatStepGap / t.size.beatStep;
    const auto room = viewport.getWidth() - viewport.getScrollBarThickness() - left;
    stepSize = juce::jlimit (t.size.beatStep, 3 * t.size.beatStep, (int) (room / (patternSteps * (1.0 + gapsPerStep))));
    stepGap = t.size.beatStepGap * stepSize / t.size.beatStep;   // rounded down, so the steps never overshoot the room
    const auto rowHeight = stepSize + t.size.beatRow - t.size.beatStep;
    const auto width = left + patternSteps * (stepSize + stepGap) + (patternSteps / 4) * stepGap;
    int y = 0;
    for (auto& row : rows)
    {
        row->setBounds (0, y, width, rowHeight);
        y += rowHeight;
    }
    addRowButton.setBounds (0, y + t.space.s, t.size.button, t.size.row);
    content.setSize (width, addRowButton.getBottom() + t.space.m);
}

int BeatView::rowAt (int y)
{
    if (! viewport.getBounds().contains (viewport.getX(), y))
        return -1;
    const auto contentY = content.getLocalPoint (this, juce::Point<int> (0, y)).y;
    for (int i = 0; i < (int) rows.size(); ++i)
        if (contentY < rows[(size_t) i]->getBottom())
            return i;
    return (int) rows.size();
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
    if (showsBeatTrack())
    {
        const auto row = selectedRow (*track);
        dropOnRow ({ file }, juce::isPositiveAndBelow (row, (int) rows.size()) ? row : (int) rows.size());
    }
}

void BeatView::dropOnRow (const juce::Array<juce::File>& files, int row)
{
    edit.getUndoManager().beginNewTransaction();
    const auto problem = dropSamples (*track, files, row < (int) rows.size() ? &rows[(size_t) row]->getSampler() : nullptr);
    if (problem.isNotEmpty() && onNotice != nullptr)
        onNotice (problem);
    refresh();
}

void BeatView::paint (juce::Graphics& g)
{
    // No beat track: the hint sits in a card at the top, where the pattern would start (DRAFT).
    if (hint.isVisible())
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        paintMaterial (g, hint.getBounds().toFloat(), t.material (MaterialRole::card), { t, this });
    }
}

void BeatView::paintOverChildren (juce::Graphics& g)
{
    if (dropRow < 0)
        return;

    // Where dropped files would go: the row they'd replace, or a line under the rows for new ones.
    const auto& t = ThemeLookAndFeel::theme (*this);
    g.reduceClipRegion (viewport.getBounds());
    g.setColour (t.roles.accent);
    if (dropRow < (int) rows.size())
    {
        auto& row = *rows[(size_t) dropRow];
        g.drawRoundedRectangle (getLocalArea (&row, row.getLocalBounds()).toFloat().reduced ((float) t.line), (float) t.radius.s, (float) t.line * 2.0f);
    }
    else
    {
        const auto line = getLocalArea (&content, juce::Rectangle<int> (0, rows.empty() ? 0 : rows.back()->getBottom(), content.getWidth(), 0));
        g.fillRect (line.withHeight (t.line * 2));
    }
}

void BeatView::resized()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto area = getLocalBounds().reduced (t.space.l);
    const auto cardInset = Panel::insetsFor (t, t.material (MaterialRole::card));
    hint.setBounds (area.withSize (juce::roundToInt (ThemeText::width (t, TextStyle::body, hint.getText())) + 2 * (cardInset + t.space.m),
                                   t.size.row + 2 * cardInset).getIntersection (area));
    hint.setBorderSize ({ 0, cardInset + t.space.m, 0, cardInset + t.space.m });
    auto header = area.removeFromTop (t.size.row);
    for (int i = (int) modeButtons.size(); --i >= 0;)
    {
        modeButtons[(size_t) i].setBounds (header.removeFromRight (t.size.button));
        header.removeFromRight (i == 0 ? t.space.l : t.space.xs);
    }
    swing.setBounds (header.removeFromRight (t.size.field));
    swingLabel.setBounds (header.removeFromRight (t.size.button + t.space.l));
    header.removeFromRight (t.space.l);
    patternButton.setBounds (header.removeFromRight (t.size.field));
    title.setBounds (header);
    area.removeFromTop (t.space.m);
    viewport.setBounds (area);
    layoutRows();
}

void BeatView::lookAndFeelChanged()
{
    const auto& r = ThemeLookAndFeel::theme (*this).roles;
    hint.setColour (juce::Label::textColourId, r.textMuted);
    title.setColour (juce::Label::textColourId, r.textPrimary);
    swingLabel.setColour (juce::Label::textColourId, r.textMuted);
    for (auto& button : modeButtons)
        button.setColour (juce::TextButton::textColourOnId, r.accent);
    resized();
}
} // namespace wwd
