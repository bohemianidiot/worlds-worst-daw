#include "BeatView.h"
#include "engine/Devices.h"

namespace wwd
{
/** One row: M (mute), the row name, then 16 steps in groups of 4. Click a name to hear and select it, right-click it
    for more; click a step to turn it on or off, drag to paint. */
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
        const auto selected = index() == selectedRow (*view.track);

        if (selected)
        {
            g.setColour (t.roles.surfaceHighlight);
            g.fillRoundedRectangle (name, (float) t.radius.s);
        }

        const auto status = sampler->getStatus();
        g.setColour (status == SamplerPlugin::Status::missing ? t.roles.stateWarning
                     : status == SamplerPlugin::Status::empty ? t.roles.textMuted : t.roles.textPrimary);
        g.setFont (t.font (TextStyle::body));
        g.drawText (rowName(), name.reduced ((float) t.space.s, 0.0f), juce::Justification::centredLeft, true);

        const auto pattern = currentPattern (*view.track);
        for (int step = 0; step < patternSteps; ++step)
        {
            const auto r = stepArea (step).toFloat();
            const auto on = isStepOn (pattern, *sampler, step);
            g.setColour (on ? t.roles.beatStepOn : (step / 4) % 2 == 1 ? t.roles.beatStepShade : t.roles.beatStepOff);
            g.fillRoundedRectangle (r, (float) t.radius.s);
            if (step == view.playingStep)
            {
                g.setColour (t.roles.beatStepPlaying);
                g.drawRoundedRectangle (r.reduced ((float) t.line / 2.0f), (float) t.radius.s, (float) t.line);
            }
        }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        setTooltip (nameArea().contains (e.getPosition())
                        ? "Click to hear this row and play it from the keys. Right-click for more."
                        : stepAt (e.x) >= 0 ? "A 16th-note step: click to turn it on or off, drag to paint several." : juce::String());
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

        sampler->edit.getUndoManager().beginNewTransaction();   // a drag is one undo step
        painting = ! isStepOn (currentPattern (*view.track), *sampler, step);
        paintStep (step);
        if (*painting && ! sampler->edit.getTransport().isPlaying())
            if (auto* player = playerOf (*view.track))
                player->audition (sampler->getChannel());
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (painting.has_value())
            if (const auto step = stepAt (e.x); step >= 0)
                paintStep (step);
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        painting.reset();
    }

private:
    BeatView& view;
    juce::ReferenceCountedObjectPtr<SamplerPlugin> sampler;
    juce::TextButton mute { "M" };
    std::optional<bool> painting;   // during a drag that began on a step: what it paints (on or off)
    std::unique_ptr<juce::FileChooser> chooser;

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
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto x = stepsLeft() + step * (t.size.beatStep + t.size.beatStepGap) + (step / 4) * t.size.beatStepGap;
        return { x, (getHeight() - t.size.beatStep) / 2, t.size.beatStep, t.size.beatStep };
    }

    /** The step under x, counting the gaps as the step to their left; -1 outside the steps. */
    int stepAt (int x) const
    {
        for (int step = patternSteps; --step >= 0;)
            if (x >= stepArea (step).getX())
                return x < stepArea (patternSteps - 1).getRight() ? step : -1;
        return -1;
    }

    void paintStep (int step)
    {
        auto pattern = currentPattern (*view.track);
        if (isStepOn (pattern, *sampler, step) != *painting)
            setStepOn (pattern, *sampler, step, *painting, &sampler->edit.getUndoManager());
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
        menu.addItem ("Rename", [this] { rename(); });
        menu.addItem (juce::String (juce::CharPointer_UTF8 ("Replace sample\xe2\x80\xa6")), [this] { chooseSample(); });
        menu.addItem ("Move up", index() > 0, false, undoable ([s = sampler] { moveRow (*s, -1); }));
        menu.addItem ("Move down", index() < rowCount - 1, false, undoable ([s = sampler] { moveRow (*s, 1); }));
        menu.addItem ("Remove row", undoable ([s = sampler] { removeRow (*s); }));   // the view drops this row on its next poll
        menu.showMenuAsync ({});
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
BeatView::BeatView (te::Edit& e) : edit (e)
{
    ThemeLookAndFeel::setTextStyle (title, TextStyle::title);
    hint.setJustificationType (juce::Justification::centred);
    hint.setText ("Select a beat track, or add one with + Track > Beat track", juce::dontSendNotification);   // DRAFT wording

    loop.setClickingTogglesState (true);
    loop.setToggleState (true, juce::dontSendNotification);
    loop.setWantsKeyboardFocus (false);
    loop.setTooltip ("Loop: Play repeats the pattern clip you're editing.");
    loop.onClick = [this] { updateLoop(); };

    addRowButton.setWantsKeyboardFocus (false);
    addRowButton.setTooltip ("Add an empty row (up to 16).");
    addRowButton.onClick = [this]
    {
        edit.getUndoManager().beginNewTransaction();
        if (auto* sampler = addRow (*track))
        {
            timerCallback();
            selectRow (rowsOf (*track).indexOf (sampler));
        }
    };

    viewport.setViewedComponent (&content, false);
    viewport.setScrollBarsShown (true, true);
    content.addAndMakeVisible (addRowButton);
    for (auto* c : std::initializer_list<juce::Component*> { &title, &loop, &viewport, &hint })
        addAndMakeVisible (c);
    lookAndFeelChanged();
    startTimerHz (30);
}

BeatView::~BeatView()
{
    if (isVisible())
        edit.getTransport().looping = false;
}

void BeatView::setTrack (te::Track* newTrack)
{
    if (newTrack == track.get())
        return;
    track = newTrack;
    loopClip = {};
    rows.clear();
    timerCallback();
}

te::Clip* BeatView::editedClip()
{
    if (! showsBeatTrack())
        return nullptr;

    const auto pattern = currentPattern (*track);
    auto* clip = te::findClipForID (edit, loopClip);
    if (clip != nullptr && clip->getTrack() == track.get() && isPatternClip (*clip) && patternIdOf (*clip) == (int) pattern["id"])
        return clip;

    for (auto* candidate : dynamic_cast<te::ClipTrack&> (*track).getClips())
    {
        if (isPatternClip (*candidate) && patternIdOf (*candidate) == (int) pattern["id"])
        {
            loopClip = candidate->itemID;
            return candidate;
        }
    }
    return nullptr;
}

void BeatView::updateLoop()
{
    auto& transport = edit.getTransport();
    auto* clip = isVisible() && loop.getToggleState() ? editedClip() : nullptr;
    if (clip == nullptr)
    {
        if (transport.looping.get())
            transport.looping = false;
        return;
    }

    if (transport.getLoopRange() != clip->getEditTimeRange())
        transport.setLoopRange (clip->getEditTimeRange());
    if (! transport.looping.get())
        transport.looping = true;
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
    if (isVisible())
        loop.setToggleState (true, juce::dontSendNotification);   // Loop is on each time the view opens
    updateLoop();
}

void BeatView::timerCallback()
{
    const auto beat = showsBeatTrack();
    title.setVisible (beat);
    loop.setVisible (beat);
    viewport.setVisible (beat);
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
    addRowButton.setEnabled (samplers.size() < maxRows);

    // The step under the playhead, while a clip of this pattern plays.
    auto& transport = edit.getTransport();
    playingStep = -1;
    if (transport.isPlaying())
        for (auto* clip : dynamic_cast<te::ClipTrack&> (*track).getClips())
            if (isPatternClip (*clip) && patternIdOf (*clip) == (int) currentPattern (*track)["id"])
                if (const auto step = wwd::stepAt (*clip, transport.getPosition()); step >= 0)
                    playingStep = step;

    for (auto& row : rows)
        row->refresh();
}

void BeatView::layoutRows()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto width = t.size.toggle + t.space.s + t.size.beatRowName + t.space.m
                       + patternSteps * (t.size.beatStep + t.size.beatStepGap) + (patternSteps / 4) * t.size.beatStepGap;
    int y = 0;
    for (auto& row : rows)
    {
        row->setBounds (0, y, width, t.size.beatRow);
        y += t.size.beatRow;
    }
    addRowButton.setBounds (0, y + t.space.s, t.size.button, t.size.row);
    content.setSize (width, addRowButton.getBottom() + t.space.m);
}

void BeatView::paint (juce::Graphics& g)
{
    g.fillAll (ThemeLookAndFeel::theme (*this).roles.surfaceWindow);
}

void BeatView::resized()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto area = getLocalBounds().reduced (t.space.l);
    hint.setBounds (getLocalBounds());
    auto header = area.removeFromTop (t.size.row);
    loop.setBounds (header.removeFromRight (t.size.button));
    title.setBounds (header);
    area.removeFromTop (t.space.m);
    viewport.setBounds (area);
    layoutRows();
}

void BeatView::lookAndFeelChanged()
{
    const auto& r = ThemeLookAndFeel::theme (*this).roles;
    hint.setColour (juce::Label::textColourId, r.textFaint);
    title.setColour (juce::Label::textColourId, r.textPrimary);
    loop.setColour (juce::TextButton::textColourOnId, r.accent);
    resized();
}
} // namespace wwd
