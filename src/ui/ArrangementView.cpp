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
#include "theme/PostEffect.h"
#include "theme/RenderCaches.h"

namespace wwd
{
/** One track's header: name, R (arm), M, S, I (monitor) and the input picker. Click to select, right-click for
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
        mute.setToggleState (isMuted (*track), juce::dontSendNotification);
        solo.setToggleState (isSoloed (*track), juce::dontSendNotification);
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
        view.selection.selectTrack (track.get());
        if (! e.mods.isPopupMenu())
            return;

        juce::PopupMenu menu;
        if (arm.isVisible())
            menu.addItem ("Arm", arm.isEnabled(), isArmed (*track), [this] { clickArm (*track, true); refreshAll(); });
        menu.addItem ("Rename", [this] { name.showEditor(); });
        menu.addItem ("Delete track", [this]
        {
            deleteTrack (*track);   // destroys this header via the edit change
        });
        styleMenu::show (std::move (menu));
    }

private:
    ArrangementView& view;
    te::AudioTrack::Ptr track;

    /** Arming one track can disarm the others. */
    void refreshAll() { for (auto& header : view.headers) header->refresh(); }
    juce::Label name;
    juce::TextButton arm { "R" }, mute { "M" }, solo { "S" }, monitor { "I" };
    juce::Label badge { {}, "B" };
    juce::ComboBox input;
    juce::StringArray inputList;
};

//==============================================================================
ArrangementView::ArrangementView (te::Edit& e, Selection& s, SongWatcher& w) : edit (e), selection (s), watcher (w)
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
            selection.selectTrack (addFn (edit));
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

    // Corner above the headers, and the ruler.
    paintHeader (g, *this, t, getLocalBounds().withWidth (t.size.trackHeader).withHeight (t.size.ruler).toFloat(), "arrangement/header", Side::right);
    paintRuler (g, *this, t, ruler.toFloat(), "arrangement/ruler");
    paintDivider (g, *this, t, getLocalBounds().withHeight (t.size.ruler).toFloat(), Side::bottom);

    // Track lanes.
    const auto tracks = te::getAudioTracks (edit);
    for (int i = 0; i < tracks.size(); ++i)
    {
        const juce::Rectangle<int> lane (lanes.getX(), trackTop (i), lanes.getWidth(), t.size.track);
        g.setColour (t.roles.trackLane);
        g.fillRect (lane.getIntersection (lanes));
        if (const auto tint = t.partsOf ("arrangement/track").track.lane; tint > 0.0f)
        {
            g.setColour (t.trackColour (colourIndex (*tracks[i])).withAlpha (tint));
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
        g.setColour (t.roles.grid);
        for (auto beat = std::floor (tempo.toBeats (viewFrom).inBeats() / lineBeats) * lineBeats;; beat += lineBeats)
        {
            const auto x = timeToX (tempo.toTime (te::BeatPosition::fromBeats (beat)).inSeconds());
            if (x >= (float) getWidth())
                break;
            g.fillRect (x, (float) lanes.getY(), lw, (float) lanes.getHeight());
        }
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
            const auto pattern = isPatternClip (*clip);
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

                if (pattern)
                {
                    drawPattern (art, *clip, inner);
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
            ThemeText::draw (g, t, TextStyle::small, pattern ? patternName (findPattern (*tracks[i], patternIdOf (*clip)))
                                                             : clip->getName() + (std::abs (gain) >= 0.05f ? "  " + formatDb (gain) + " dB" : juce::String()),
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

    if (drag == Drag::box)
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

void ArrangementView::resized()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    if (pixelsPerSecond <= 0.0)
        pixelsPerSecond = t.size.pixelsPerSecond;

    clampScroll();
    gridButton.setBounds (juce::Rectangle<int> (0, 0, t.size.trackHeader, t.size.ruler).reduced (t.space.xs));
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

    // Drop thumbnails of clips that are gone.
    std::erase_if (thumbnails, [this] (auto& entry) { return te::findClipForID (edit, entry.first) == nullptr; });
    resized();
}

void ArrangementView::songChanged()
{
    gridButton.setButtonText (gridName (gridOf (edit)));
    rebuildHeaders();
    repaint();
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
    else if (auto* track = e.getNumberOfClicks() == 2 ? trackAt (e.y) : nullptr; track != nullptr && takesNewClips (*track)
             && ! isBeatTrack (*track))
    {
        // A double-click on empty MIDI lane space: a new clip; keep dragging to stretch it.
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
    if (clip.canLoop())   // the clip repeats (clips.md); every selected clip follows this one
        menu.addItem ("Loop", true, loops (clip), [this, on = ! loops (clip)]
        {
            edit.getUndoManager().beginNewTransaction();
            for (auto* c : selection.getClips())
                setLooping (*c, on);
        });
    menu.addItem ("Loop playback over this clip", [this, id = clip.itemID]
    {
        if (auto* c = te::findClipForID (edit, id))
            setLoop (edit, c->getEditTimeRange());
    });

    if (dynamic_cast<te::MidiClip*> (&clip) != nullptr)   // pattern clips too: a track per row
        menu.addItem (juce::String (juce::CharPointer_UTF8 ("Export MIDI file\xe2\x80\xa6")), [this, id = clip.itemID]
        {
            if (auto* c = dynamic_cast<te::MidiClip*> (te::findClipForID (edit, id)); c != nullptr && onExportMidi != nullptr)
                onExportMidi (*c);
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
    styleMenu::show (std::move (menu));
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

te::Clip* ArrangementView::makeClip (te::AudioTrack& track, int x)
{
    edit.getUndoManager().beginNewTransaction();
    auto* clip = addClip (track, newClipRange (edit, te::TimePosition::fromSeconds (xToTime ((float) x))));
    if (clip != nullptr)
    {
        selection.selectTrack (&track);
        selection.selectClips ({ clip });
        if (onOpenClip != nullptr)
            onOpenClip (*clip);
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
            onOpenClip (*clip);
        }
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
        selection.selectClips ({ clip });
    }
    repaint();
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
            // Every selected clip moves by what snaps the one under the mouse, and as many tracks as it moved.
            const auto offset = juce::jmax (0, te::getAudioTracks (edit).indexOf (trackAt (e.y))) - dragTrackFrom;
            moveClips (movedFrom, snap (at (start + delta)) - dragFrom.getStart(), trackAt (e.y) != nullptr ? offset : 0);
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
            overwriteUnder (*moved.clip);
    if (e.mouseWasDraggedSinceMouseDown() && (drag == Drag::trimStart || drag == Drag::trimEnd || drag == Drag::newClip))
        if (auto* clip = te::findClipForID (edit, dragClip))
            overwriteUnder (*clip);

    if (drag == Drag::box)
    {
        if (! e.mouseWasDraggedSinceMouseDown() && ! edit.getTransport().isRecording())   // a click: the playhead goes there
            edit.getTransport().setPosition (te::TimePosition::fromSeconds (std::max (0.0, xToTime ((float) e.x))));
        repaint();
    }
    drag = Drag::none;
    movedFrom.clear();
    boxKeeps.clear();
}

void ArrangementView::mouseMove (const juce::MouseEvent& e)
{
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

    // Sounds go on audio lanes and MIDI files on MIDI lanes (not beat tracks'); either can start a new track.
    const auto anyMidi = std::any_of (files.begin(), files.end(), isMidiFile);
    const auto anySound = ! std::all_of (files.begin(), files.end(), isMidiFile);
    const auto fits = [&] (te::AudioTrack& t) { return (! anySound || takesSounds (t)) && (! anyMidi || (playsMidi (t) && ! isBeatTrack (t))); };
    const auto tracks = te::getAudioTracks (edit);
    const auto row = position.y >= trackTop (0) ? (position.y - trackTop (0)) / ThemeLookAndFeel::theme (*this).size.track : -1;
    auto track = -1;
    if (lanesArea().contains (position) && row >= 0)
        track = row >= tracks.size() || fits (*tracks[row]) ? std::min (row, tracks.size()) : -1;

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
