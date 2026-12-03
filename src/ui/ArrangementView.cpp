#include "ArrangementView.h"
#include "engine/Beat.h"
#include "engine/Devices.h"
#include "engine/Mixer.h"
#include "engine/Sampler.h"
#include "engine/Transport.h"

namespace wwd
{
/** One track's header: name, R (arm), M, S, I (monitor) and the input picker. Click to select, right-click for
    Rename / Delete. */
class ArrangementView::TrackHeader final : public juce::Component
{
public:
    TrackHeader (ArrangementView& v, te::AudioTrack& t) : view (v), track (&t)
    {
        name.setEditable (false, true);   // double-click renames
        name.onTextChange = [this] { rename (*track, name.getText()); };
        name.setInterceptsMouseClicks (false, true);

        arm.onClick     = [this] { setArmed (*track, ! isArmed (*track)); refresh(); };
        arm.setTooltip ("Record-arm: Rec records onto this track.");
        mute.setTooltip ("Mute");
        solo.setTooltip ("Solo: hear only soloed tracks.");
        monitor.setTooltip ("Input monitoring: hear the input through the track.");
        input.setTooltip ("Input: what this track records from.");
        mute.onClick    = [this] { track->setMute (! track->isMuted (false)); };
        solo.onClick    = [this] { toggleSolo (*track); };
        monitor.onClick = [this] { setMonitoring (*track, ! isMonitoring (*track)); refresh(); };
        input.onChange  = [this] { setTrackInput (*track, input.getSelectedItemIndex()); refresh(); };

        for (auto* b : { &arm, &mute, &solo, &monitor })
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
        mute.setToggleState (track->isMuted (false), juce::dontSendNotification);
        solo.setToggleState (track->isSolo (false), juce::dontSendNotification);
        monitor.setToggleState (isMonitoring (*track), juce::dontSendNotification);

        if (const auto names = inputNames (*track); names != inputList)   // don't disturb an open picker
        {
            inputList = names;
            input.clear (juce::dontSendNotification);
            input.addItemList (names, 1);
        }
        input.setSelectedItemIndex (getTrackInput (*track), juce::dontSendNotification);
        arm.setEnabled (getTrackInput (*track) > 0);
        monitor.setEnabled (getTrackInput (*track) > 0);

        // A bus has no input: a B badge stands where its record controls would be. A beat track's keys are always
        // connected and it doesn't record yet: a Beat badge stands there instead.
        const auto bus = isBus (*track), beat = isBeatTrack (*track);
        for (auto* c : std::initializer_list<juce::Component*> { &arm, &monitor, &input })
            c->setVisible (! bus && ! beat);
        badge.setVisible (bus || beat);
        badge.setText (beat ? "Beat" : "B", juce::dontSendNotification);
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        g.fillAll (t.roles.surfaceStrip);
        ThemeLookAndFeel::drawDivider (g, *this, t, getLocalBounds().toFloat(), false);

        // The track type at a glance: a stripe down the left edge.
        g.setColour (playsMidi (*track) ? t.roles.trackMidi : t.roles.trackAudio);
        g.fillRect (getLocalBounds().withWidth (t.size.typeStripe).withTrimmedBottom (t.line));

        if (view.getSelectedTrack() == track.get())
        {
            g.setColour (t.roles.accent);
            g.drawRect (getLocalBounds().withTrimmedBottom (t.line), t.line);
        }
    }

    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        auto area = getLocalBounds().reduced (t.space.m, (getHeight() - 2 * t.size.row - t.space.xs) / 2);
        name.setBounds (area.removeFromTop (t.size.row));
        area.removeFromTop (t.space.xs);

        for (auto* b : { &arm, &mute, &solo, &monitor })
        {
            b->setBounds (area.removeFromLeft (t.size.toggle));
            area.removeFromLeft (t.space.xxs);
        }

        area.removeFromLeft (t.space.xs);
        input.setBounds (area);
        badge.setBounds (isBeatTrack (*track) ? arm.getBounds().getUnion (input.getBounds()).withX (monitor.getRight() + t.space.xs)
                                                                                 .withRight (input.getRight())
                                              : arm.getBounds());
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
        view.selectTrack (track.get());
        if (! e.mods.isPopupMenu())
            return;

        juce::PopupMenu menu;
        menu.addItem ("Rename", [this] { name.showEditor(); });
        menu.addItem ("Delete track", [this]
        {
            deleteTrack (*track);   // destroys this header via the edit change
        });
        menu.showMenuAsync ({});
    }

private:
    ArrangementView& view;
    te::AudioTrack::Ptr track;
    juce::Label name;
    juce::TextButton arm { "R" }, mute { "M" }, solo { "S" }, monitor { "I" };
    juce::Label badge { {}, "B" };
    juce::ComboBox input;
    juce::StringArray inputList;
};

//==============================================================================
ArrangementView::ArrangementView (te::Edit& e) : edit (e)
{
    addAndMakeVisible (headerColumn);
    headerColumn.addAndMakeVisible (addTrack);
    addTrack.setWantsKeyboardFocus (false);
    addTrack.onClick = [this]
    {
        juce::PopupMenu menu;
        const auto add = [this] (auto addFn)
        {
            edit.getUndoManager().beginNewTransaction();
            selectTrack (addFn (edit));
        };
        menu.addItem ("Audio track", [add] { add (addAudioTrack); });
        juce::PopupMenu instruments;
        instruments.addItem ("Empty", [add] { add ([] (te::Edit& e) { return addMidiTrack (e, nullptr); }); });
        instruments.addSeparator();
        instruments.addItem (SamplerPlugin::getPluginName(), [add]
        {
            add ([] (te::Edit& e) { return addMidiTrack (e, e.getPluginCache().createNewPlugin (SamplerPlugin::xmlTypeName, {})); });
        });
        instruments.addSeparator();
        for (const auto& d : availableInstruments (edit.engine))
            instruments.addItem (d.name, [add, d] { add ([d] (te::Edit& e) { return addMidiTrack (e, createHosted (e, d)); }); });
        menu.addSubMenu ("MIDI track", instruments);
        menu.addItem ("Beat track", [this, add]
        {
            add (addBeatTrack);
            if (onShowBeat != nullptr)
                onShowBeat();
        });
        menu.addItem ("Bus", [add] { add (addBus); });
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (addTrack));
    };

    edit.state.addListener (this);
    rebuildHeaders();
    selectTrack (te::getAudioTracks (edit).getFirst());
}

ArrangementView::~ArrangementView()
{
    edit.state.removeListener (this);
}

juce::Rectangle<int> ArrangementView::rulerArea() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    return getLocalBounds().withTrimmedLeft (t.size.trackHeader).withHeight (t.size.ruler);
}

juce::Rectangle<int> ArrangementView::lanesArea() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    return getLocalBounds().withTrimmedLeft (t.size.trackHeader).withTrimmedTop (t.size.ruler);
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
    return lanesArea().getY() + index * ThemeLookAndFeel::theme (*this).size.track - scrollY;
}

te::AudioTrack* ArrangementView::trackAt (int y) const
{
    const auto tracks = te::getAudioTracks (edit);
    const auto index = (y - trackTop (0)) / ThemeLookAndFeel::theme (*this).size.track;
    return y >= trackTop (0) && index < tracks.size() ? tracks[index] : nullptr;
}

juce::Rectangle<int> ArrangementView::clipBounds (te::Clip& clip, int trackIndex) const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto pos = clip.getPosition();
    const auto x1 = juce::roundToInt (timeToX (pos.getStart().inSeconds()));
    const auto x2 = juce::roundToInt (timeToX (pos.getEnd().inSeconds()));
    return { x1, trackTop (trackIndex) + t.space.xxs, std::max (1, x2 - x1), t.size.track - 2 * t.space.xxs };
}

te::Clip* ArrangementView::clipAt (juce::Point<int> p, Drag& mode) const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto tracks = te::getAudioTracks (edit);

    for (int i = 0; i < tracks.size(); ++i)
    {
        for (auto* clip : tracks[i]->getClips())
        {
            const auto r = clipBounds (*clip, i);
            if (! r.contains (p))
                continue;

            const auto grab = std::min (t.size.edgeGrab, r.getWidth() / 3);
            mode = p.x < r.getX() + grab ? Drag::trimStart : p.x >= r.getRight() - grab ? Drag::trimEnd : Drag::move;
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
    const auto content = (int) headers.size() * t.size.track + t.size.row + 2 * t.space.m;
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

    g.fillAll (t.roles.surfaceWindow);

    // Corner above the headers, and the ruler.
    g.setColour (t.roles.surfaceStrip);
    g.fillRect (getLocalBounds().withWidth (t.size.trackHeader).withHeight (t.size.ruler));
    g.fillRect (ruler);
    ThemeLookAndFeel::drawDivider (g, *this, t, getLocalBounds().withHeight (t.size.ruler).toFloat(), false);

    // Track lanes.
    const auto tracks = te::getAudioTracks (edit);
    for (int i = 0; i < tracks.size(); ++i)
    {
        const juce::Rectangle<int> lane (lanes.getX(), trackTop (i), lanes.getWidth(), t.size.track);
        g.setColour (t.roles.trackLane);
        g.fillRect (lane.getIntersection (lanes));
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

    g.setFont (t.font (TextStyle::small));
    for (int bar = firstBar; timeToX (barAt (bar)) < (float) getWidth(); ++bar)
    {
        const auto x = timeToX (barAt (bar));
        g.setColour (t.roles.grid);
        g.fillRect (x, (float) lanes.getY(), lw, (float) lanes.getHeight());

        if (bar % step == 0)
        {
            g.setColour (t.roles.textFaint);
            g.fillRect (x, (float) ruler.getBottom() - (float) t.space.s, lw, (float) t.space.s);
            g.setColour (t.roles.textMuted);
            g.drawText (juce::String (bar + 1), juce::Rectangle<float> (x + (float) t.space.xs, (float) ruler.getY(),
                                                                       (float) t.size.rulerStep, (float) ruler.getHeight()),
                        juce::Justification::centredLeft, false);
        }
    }

    // Clips.
    g.saveState();
    g.reduceClipRegion (lanes);
    for (int i = 0; i < tracks.size(); ++i)
    {
        for (auto* clip : tracks[i]->getClips())
        {
            const auto r = clipBounds (*clip, i);
            if (! r.intersects (lanes))
                continue;

            g.setColour (dynamic_cast<te::MidiClip*> (clip) != nullptr ? t.roles.clipMidiFill : t.roles.clipFill);
            g.fillRoundedRectangle (r.toFloat(), (float) t.radius.s);

            auto inner = r.reduced (t.space.xs, t.space.xxs);
            const auto title = inner.removeFromTop (t.size.row - t.space.s);
            g.setColour (t.roles.clipName);
            g.setFont (t.font (TextStyle::small));
            const auto pattern = isPatternClip (*clip);
            g.drawText (pattern ? patternName (findPattern (*tracks[i], patternIdOf (*clip))) : clip->getName(),
                        title, juce::Justification::centredLeft, true);

            if (pattern)
            {
                drawPattern (g, *clip, inner);
            }
            else if (auto* wave = dynamic_cast<te::WaveAudioClip*> (clip))
            {
                const auto pos = clip->getPosition();
                const auto from = te::TimePosition() + pos.getOffset();
                g.setColour (t.roles.clipWave);
                thumbnailFor (*wave)->drawChannels (g, inner, { from, from + pos.getLength() }, 1.0f);
            }
            else if (auto* midi = dynamic_cast<te::MidiClip*> (clip))
            {
                // Notes as bars, the lowest to highest note spread over the clip's height.
                const auto& notes = midi->getSequence().getNotes();
                int low = 127, high = 0;
                for (auto* note : notes)
                {
                    low = std::min (low, note->getNoteNumber());
                    high = std::max (high, note->getNoteNumber());
                }

                const auto rowHeight = (float) inner.getHeight() / (float) std::max (1, high - low + 1);
                g.setColour (t.roles.clipWave);
                for (auto* note : notes)
                {
                    const auto x1 = timeToX (note->getEditStartTime (*midi).inSeconds());
                    const auto x2 = timeToX (note->getEditEndTime (*midi).inSeconds());
                    const auto y = (float) inner.getBottom() - (float) (note->getNoteNumber() - low + 1) * rowHeight;
                    g.fillRect (juce::Rectangle<float> (x1, y, std::max (lw, x2 - x1), std::max (lw, rowHeight - lw))
                                    .getIntersection (inner.toFloat()));
                }
            }

            if (clip->itemID == selected)
            {
                g.setColour (t.roles.accent);
                g.drawRoundedRectangle (r.toFloat().reduced (lw / 2), (float) t.radius.s, lw);
            }
        }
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
        g.setColour (t.roles.playhead);
        g.fillRect (playheadX, (float) ruler.getY(), lw, (float) getHeight());
    }
}

void ArrangementView::resized()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    if (pixelsPerSecond <= 0.0)
        pixelsPerSecond = t.size.pixelsPerSecond;

    clampScroll();
    headerColumn.setBounds (0, t.size.ruler, t.size.trackHeader, getHeight() - t.size.ruler);

    int y = -scrollY;
    for (auto& header : headers)
    {
        header->setBounds (0, y, t.size.trackHeader, t.size.track);
        y += t.size.track;
    }

    addTrack.setBounds (t.space.m, y + t.space.m, t.size.trackHeader - 2 * t.space.m, t.size.row);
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

    if (selectedTrack.isValid() && getSelectedTrack() == nullptr)   // deleted, or its adding undone
        selectTrack (nullptr);

    // Drop thumbnails of clips that are gone.
    std::erase_if (thumbnails, [this] (auto& entry) { return te::findClipForID (edit, entry.first) == nullptr; });
    resized();
}

void ArrangementView::selectTrack (te::Track* track)
{
    selectedTrack = track != nullptr ? track->itemID : te::EditItemID();
    for (auto& header : headers)
        header->repaint();
    if (onTrackSelected != nullptr)
        onTrackSelected (track);
}

te::Track* ArrangementView::getSelectedTrack() const
{
    return te::findTrackForID (edit, selectedTrack);
}

void ArrangementView::handleAsyncUpdate()
{
    rebuildHeaders();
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
        const auto lw = ThemeLookAndFeel::theme (*this).line;
        repaint (juce::roundToInt (playheadX) - lw, 0, 3 * lw, getHeight());
        repaint (juce::roundToInt (x) - lw, 0, 3 * lw, getHeight());
        playheadX = x;
    }
}

//==============================================================================
void ArrangementView::mouseDown (const juce::MouseEvent& e)
{
    drag = Drag::none;
    auto& transport = edit.getTransport();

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

    Drag mode = Drag::none;
    if (auto* clip = clipAt (e.getPosition(), mode))
    {
        selected = clip->itemID;
        edit.getUndoManager().beginNewTransaction();
        if (e.mods.isPopupMenu())
        {
            showClipMenu (*clip);
            repaint();
            return;
        }
        drag = mode;
        dragFrom = clip->getPosition();
        dragMouseFrom = xToTime ((float) e.x);
    }
    else
    {
        selected = {};
        if (! transport.isRecording())
            transport.setPosition (te::TimePosition::fromSeconds (std::max (0.0, xToTime ((float) e.x))));
    }

    repaint();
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
    auto* track = clip.getTrack();
    if (track == nullptr)
        return;

    // Each item finds the clip again by ID (it may be gone when the menu closes) and is its own undo step.
    const auto onClip = [this, id = clip.itemID] (std::function<void (te::Clip&)> f)
    {
        return [this, id, f]
        {
            if (auto* c = te::findClipForID (edit, id))
            {
                edit.getUndoManager().beginNewTransaction();
                f (*c);
            }
        };
    };

    juce::PopupMenu menu;
    menu.addItem ("Loop this clip", [this, id = clip.itemID]
    {
        if (auto* c = te::findClipForID (edit, id))
            setLoop (edit, c->getEditTimeRange());
    });

    if (isPatternClip (clip))
    {
        juce::PopupMenu patterns;
        for (const auto& pattern : patternsOf (*track))
            patterns.addItem (patternName (pattern), true, patternId (pattern) == patternIdOf (clip),
                              onClip ([id = patternId (pattern)] (te::Clip& c) { setClipPattern (c, id); }));
        menu.addSeparator();
        menu.addSubMenu ("Pattern", patterns);
        menu.addItem ("Make unique", onClip ([] (te::Clip& c) { makeUnique (c); }));
        menu.addItem ("New chance roll", onClip ([] (te::Clip& c) { newChanceRoll (c); }));
    }
    menu.showMenuAsync ({});
}

void ArrangementView::drawPattern (juce::Graphics& g, te::Clip& clip, juce::Rectangle<int> area)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto* track = clip.getTrack();
    const auto pattern = findPattern (*track, patternIdOf (clip));
    const auto rows = rowsOf (*track);
    if (rows.isEmpty() || area.isEmpty())
        return;

    std::vector<std::array<bool, patternSteps>> on ((size_t) rows.size());
    for (int r = 0; r < rows.size(); ++r)
        for (int step = 0; step < patternSteps; ++step)
            on[(size_t) r][(size_t) step] = isStepOn (pattern, *rows[r], step);

    const auto range = clip.getEditTimeRange();
    const auto xOfStep = [&] (juce::int64 k) { return timeToX (clip.getTimeOfContentBeat (te::BeatPosition::fromBeats ((double) k * stepBeats)).inSeconds()); };
    const auto first = (juce::int64) std::floor (clip.getContentBeatAtTime (range.getStart()).inBeats() / stepBeats);
    const auto end = (juce::int64) std::ceil (clip.getContentBeatAtTime (range.getEnd()).inBeats() / stepBeats);
    const auto rowHeight = (float) area.getHeight() / (float) rows.size();
    const auto stepWidth = xOfStep (first + 1) - xOfStep (first);
    const auto dot = std::min (stepWidth, rowHeight) * 0.6f;   // DRAFT look
    const juce::Graphics::ScopedSaveState keep (g);
    g.reduceClipRegion (area);   // a step cut by a trim draws only its part inside the clip
    const auto visible = g.getClipBounds().toFloat();

    g.setColour (t.roles.beatClipDot);
    for (auto k = first; k < end; ++k)
    {
        const auto x = xOfStep (k);
        if (x + stepWidth < visible.getX() || x > visible.getRight())
            continue;
        const auto step = (int) (((k % patternSteps) + patternSteps) % patternSteps);
        if (step == 0 && k != first)   // where a repeat starts
            g.fillRect (x, (float) area.getY(), (float) t.line, (float) area.getHeight());
        if (dot < (float) t.line)
            continue;
        for (size_t r = 0; r < on.size(); ++r)
            if (on[r][(size_t) step])
                g.fillEllipse (x + (stepWidth - dot) / 2.0f, (float) area.getY() + ((float) r + 0.5f) * rowHeight - dot / 2.0f, dot, dot);
    }
}

void ArrangementView::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! lanesArea().contains (e.getPosition()))
        return;

    Drag mode = Drag::none;
    if (auto* clip = clipAt (e.getPosition(), mode))
    {
        if (isPatternClip (*clip) && onOpenPattern != nullptr)
            onOpenPattern (*clip);
        return;
    }

    // An empty spot in a beat track's lane: a clip of the Beat view's current pattern, from that bar, one pattern long.
    auto* track = trackAt (e.y);
    if (track == nullptr || ! isBeatTrack (*track))
        return;
    edit.getUndoManager().beginNewTransaction();
    const auto range = patternClipRangeAt (edit, te::TimePosition::fromSeconds (xToTime ((float) e.x)));
    if (auto* clip = addPatternClip (*track, patternId (currentPattern (*track)), range))
    {
        overwriteUnder (*clip);
        selected = clip->itemID;
    }
    repaint();
}

void ArrangementView::mouseDrag (const juce::MouseEvent& e)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto& tempo = edit.tempoSequence;
    const auto snap = [&] (te::TimePosition time) { return e.mods.isAltDown() ? time : snapToBeat (tempo, time); };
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

    auto* clip = te::findClipForID (edit, selected);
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
            clip->setStart (snap (at (start + delta)), false, true);
            if (auto* target = trackAt (e.y); target != nullptr && target != clip->getTrack() && ! isBus (*target))   // a bus holds no clips
                clip->moveTo (*target);
            break;
        }
        case Drag::trimStart:
            clip->setStart (at (trimmedStart (snap (at (start + delta)).inSeconds(), dragFrom, minLength)),
                            true, false);   // keeps the audio where it was
            break;
        case Drag::trimEnd:
        {
            auto sourceLength = std::numeric_limits<double>::max() / 2;
            if (auto* wave = dynamic_cast<te::WaveAudioClip*> (clip))
                sourceLength = wave->getSourceLength().inSeconds();
            clip->setEnd (at (trimmedEnd (snap (at (end + delta)).inSeconds(), dragFrom, sourceLength, minLength)), true);
            break;
        }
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
    if (e.mouseWasDraggedSinceMouseDown() && (drag == Drag::move || drag == Drag::trimStart || drag == Drag::trimEnd))
        if (auto* clip = te::findClipForID (edit, selected))
            overwriteUnder (*clip);

    drag = Drag::none;
}

void ArrangementView::mouseMove (const juce::MouseEvent& e)
{
    Drag mode = Drag::none;
    const auto inRuler = rulerArea().contains (e.getPosition());
    if (inRuler)
        mode = rulerDragAt (e.x);
    else
        clipAt (e.getPosition(), mode);
    setMouseCursor (mode == Drag::trimStart || mode == Drag::trimEnd || mode == Drag::loopStart || mode == Drag::loopEnd
                        ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
    setTooltip (inRuler ? "Click or drag to move the playhead. Shift-drag to set the loop; drag its ends to change it. Snaps to beats; hold Alt for free." : juce::String());
}

void ArrangementView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto delta = wheel.deltaY != 0.0f ? wheel.deltaY : wheel.deltaX;

    if (e.mods.isCtrlDown())   // zoom time around the mouse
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

void ArrangementView::deleteSelection()
{
    auto* clip = te::findClipForID (edit, selected);
    if (clip == nullptr)
        return;

    edit.getUndoManager().beginNewTransaction();
    clip->removeFromParent();
    selected = {};
    repaint();
}

bool ArrangementView::soundsOver (const juce::Array<juce::File>& files, juce::Point<int> position)
{
    if (files != soundsHover.files)   // read their lengths once per drag
    {
        soundsHover.files = files;
        soundsHover.length = 0.0;
        for (const auto& file : files)
            soundsHover.length += te::AudioFile (edit.engine, file).getLength();
    }

    const auto tracks = te::getAudioTracks (edit);
    const auto row = position.y >= trackTop (0) ? (position.y - trackTop (0)) / ThemeLookAndFeel::theme (*this).size.track : -1;
    auto track = -1;
    if (lanesArea().contains (position) && row >= 0)
        track = row >= tracks.size() || takesSounds (*tracks[row]) ? std::min (row, tracks.size()) : -1;

    const auto at = te::TimePosition::fromSeconds (std::max (0.0, xToTime ((float) position.x)));
    const auto start = juce::ModifierKeys::getCurrentModifiersRealtime().isAltDown() ? at : snapToBeat (edit.tempoSequence, at);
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

void ArrangementView::loadSound (const juce::File& file)
{
    if (auto* track = dynamic_cast<te::AudioTrack*> (getSelectedTrack()); track != nullptr && takesSounds (*track))
        drop (track, edit.getTransport().getPosition(), { file });
}

void ArrangementView::drop (te::AudioTrack* track, te::TimePosition start, const juce::Array<juce::File>& files)
{
    const auto count = te::getAudioTracks (edit).size();
    edit.getUndoManager().beginNewTransaction();
    const auto problem = dropAudioClips (edit, track, start, files);
    if (problem.isNotEmpty() && onNotice != nullptr)
        onNotice (problem);
    if (te::getAudioTracks (edit).size() > count)   // the new track
        selectTrack (te::getAudioTracks (edit).getLast());
}
} // namespace wwd
