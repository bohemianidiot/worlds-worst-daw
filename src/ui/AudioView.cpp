#include "AudioView.h"
#include "ClipPicture.h"
#include "ColourMenu.h"
#include "engine/Clips.h"
#include "engine/Grid.h"
#include "engine/Onsets.h"
#include "engine/Session.h"
#include "engine/Song.h"
#include "engine/Transport.h"
#include "PortalRows.h"
#include "theme/RenderCaches.h"
#include "theme/ThemeText.h"

namespace wwd
{
void addTimeAndPitch (juce::PopupMenu& menu, Actions& actions, ActionScope* scope)
{
    juce::PopupMenu items;
    for (auto* id : { "clip.followTempo", "clip.halfTempo", "clip.doubleTempo", "", "clip.transposeUp", "clip.transposeDown", "clip.octaveUp", "clip.octaveDown", "",
                      "clip.percussive", "clip.clearMarkers" })
        if (*id == 0)
            items.addSeparator();
        else
            actions.addTo (items, id, scope);
    menu.addSubMenu ("Time and pitch", items);
}

void handleTimeAndPitch (ActionScope& scope, std::function<juce::Array<te::AudioClipBase*>()> targets)
{
    using Clip = te::AudioClipBase;
    const auto any = [targets] (std::function<bool (Clip&)> is) { return [targets, is] { const auto all = targets(); return std::any_of (all.begin(), all.end(), [&] (auto* c) { return is (*c); }); }; };
    const auto every = [targets] (std::function<bool (Clip&)> is) { return [targets, is] { const auto all = targets(); return ! all.isEmpty() && std::all_of (all.begin(), all.end(), [&] (auto* c) { return is (*c); }); }; };
    const auto each = [targets] (std::function<void (Clip&)> change)
    {
        const auto all = targets();
        all.getFirst()->edit.getUndoManager().beginNewTransaction();
        for (auto* c : all)
            change (*c);
    };
    const auto follow = every ([] (Clip& c) { return followsTempo (c); });
    scope.handle ("clip.followTempo", [each, follow] { each ([on = ! follow()] (Clip& c) { setFollowsTempo (c, on); }); }, any ([] (Clip& c) { return ! isCell (c); }), follow);
    for (const auto& [id, by] : { std::pair { "clip.halfTempo", 0.5 }, { "clip.doubleTempo", 2.0 } })
        scope.handle (id, [each, by] { each ([by] (Clip& c) { if (soundTempo (c) > 0.0 && soundTempos.contains (soundTempo (c) * by)) setSoundTempo (c, soundTempo (c) * by); }); },
                      any ([by] (Clip& c) { return soundTempo (c) > 0.0 && soundTempos.contains (soundTempo (c) * by); }));
    for (const auto& [id, by] : { std::pair { "clip.transposeUp", 1.0 }, { "clip.transposeDown", -1.0 }, { "clip.octaveUp", 12.0 }, { "clip.octaveDown", -12.0 } })
        scope.handle (id, [each, by] { each ([by] (Clip& c) { if (std::abs (transposeOf (c) + by) <= mostTranspose) setTranspose (c, transposeOf (c) + by); }); },
                      any ([by] (Clip& c) { return std::abs (transposeOf (c) + by) <= mostTranspose; }));
    const auto percussive = every ([] (Clip& c) { return isPercussive (c); });
    scope.handle ("clip.percussive", [each, percussive] { each ([on = ! percussive()] (Clip& c) { setPercussive (c, on); }); }, any ([] (Clip&) { return true; }), percussive);
    scope.handle ("clip.clearMarkers", [each] { each ([] (Clip& c) { clearWarpMarks (c); }); }, any ([] (Clip& c) { return ! warpMarks (c).empty(); }));
}

AudioView::AudioView (te::Edit& e, AppPropertyStorage& storage, Selection& s, SongWatcher& w, Actions& a)
    : edit (e), selection (s), watcher (w), actions (a)
{
    setWantsKeyboardFocus (true);
    portal = std::make_unique<Portal> (describe(), &storage);
    portal->onPlaceChanged = [this]
    {
        const auto place = portal->getPlace();
        layout.properties = place.left ? DockSide::left : DockSide::right;
        layout.propertiesFolded = place.folded;
        layout.propertiesWidth = place.width;
        placePortal();
        if (onInnerLayoutChanged != nullptr)
            onInnerLayoutChanged();
    };
    portal->onGripDrag = [this] (const juce::MouseEvent& grip)
    {
        dock.drag (grip, [this]
        {
            grabKeyboardFocus();   // Esc cancels
            const auto width = portal->widthIn (getWidth());
            return std::vector<InnerDock::Place> { { DockSide::left, getLocalBounds().withWidth (width), "Properties down the left" },
                                                   { DockSide::right, getLocalBounds().withLeft (getWidth() - width), "Properties down the right" } };
        });
    };
    portal->onGripDrop = [this]
    {
        if (const auto side = dock.drop())
        {
            auto place = portal->getPlace();
            place.left = *side == DockSide::left;
            portal->setPlace (place);
            portal->onPlaceChanged();
        }
    };
    addChildComponent (*portal);
    addChildComponent (dock);
    across.addListener (this);
    across.setAutoHide (true);
    addAndMakeVisible (across);

    const auto hasClip = [this] { return clip() != nullptr; };
    handle ("view.properties", [this] { showProperties (! layout.propertiesShown); }, hasClip, [this] { return layout.propertiesShown; });
    handle ("edit.delete", [this] { removeMarker (marker); }, [this] { return marker >= 0; });
    handleTimeAndPitch (*this, [this] { return targets(); });
    const auto looped = [this] { auto* c = clip(); return c != nullptr && loops (*c); };
    handle ("clip.loop", [this, looped]   // the clip shown, whatever else is selected
    {
        const auto on = ! looped();
        edit.getUndoManager().beginNewTransaction();
        for (auto* c : targets())
            setLooping (*c, on);
    }, [this] { auto* c = clip(); return c != nullptr && c->canLoop(); }, looped);

    selection.addChangeListener (this);
    watcher.add (*this);
    changeListenerCallback (nullptr);
}

AudioView::~AudioView()
{
    if (search != nullptr)
        search->stop = true;
    watcher.remove (*this);
    selection.removeChangeListener (this);
}

//==============================================================================
// What it shows

te::WaveAudioClip* AudioView::clip() const { return dynamic_cast<te::WaveAudioClip*> (te::findClipForID (edit, shown)); }

juce::Array<te::AudioClipBase*> AudioView::targets() const
{
    juce::Array<te::AudioClipBase*> found;
    auto* one = clip();
    if (one == nullptr)
        return found;
    for (auto* c : selection.getClips())
        if (auto* audio = dynamic_cast<te::AudioClipBase*> (c))
            found.add (audio);
    return found.contains (one) ? found : juce::Array<te::AudioClipBase*> { one };
}

double AudioView::length() const
{
    const auto* c = clip();
    return c != nullptr ? c->getSourceLength().inSeconds() : 0.0;
}

void AudioView::show (te::WaveAudioClip* c)
{
    const auto file = c != nullptr ? c->getOriginalFile() : juce::File();
    const auto other = (c != nullptr ? c->itemID : te::EditItemID()) != shown;
    shown = c != nullptr ? c->itemID : te::EditItemID();
    if (other)
        marker = hover = -1;
    if (file != drawnFile)
    {
        drawnFile = file;
        thumbnail = c != nullptr ? std::make_unique<te::SmartThumbnail> (edit.engine, te::AudioFile (edit.engine, file), *this, &edit) : nullptr;
        hits.clear();
        if (search != nullptr)
            search->stop = true;
        search = nullptr;
        if (c != nullptr)
        {
            search = std::make_shared<Search>();
            finder.addJob ([job = search, file, &formats = edit.engine.getAudioFileFormatManager().readFormatManager]
            {
                if (const std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file)); reader != nullptr)
                    job->found = findOnsets (*reader, job->stop);
                job->done = true;
            });
        }
    }
    wantsFit = wantsFit || other;
    placePortal();
}

void AudioView::changeListenerCallback (juce::ChangeBroadcaster*)
{
    // The last audio clip selected stays until another is: picking notes or a track doesn't empty the panel.
    te::WaveAudioClip* next = clip();
    const auto picked = selection.getClips();
    if (next == nullptr || ! picked.contains (next))
        for (auto* c : picked)
            if (auto* wave = dynamic_cast<te::WaveAudioClip*> (c))
            {
                next = wave;
                break;
            }
    show (next);
    portal->refresh();
    repaint();
}

void AudioView::songChanged()
{
    show (clip());
    if (auto* c = clip(); c == nullptr || marker >= (int) warpMarks (*c).size())
        marker = -1;
    portal->refresh();
    repaint();
}

void AudioView::frame()
{
    if (! isShowing())
        return;
    if (search != nullptr && search->done)
    {
        hits = std::move (search->found);
        search = nullptr;
        repaint();
    }
    auto x = -1.0f;
    if (auto* c = clip())
        if (const auto beat = playheadIn (*c))
        {
            auto at = placeOfBeat (beat->inBeats());
            if (const auto part = played(); loops (*c) && part.getLength() > 0.0 && at >= part.getEnd())
                at = part.getStart() + std::fmod (at - part.getStart(), part.getLength());
            if (played().contains (at))
                x = xOf (at);
        }
    if (std::abs (x - playheadX) >= 0.5f)
    {
        playheadX = x;
        repaint();
    }
}

//==============================================================================
// Where things are

void AudioView::setInnerLayout (const juce::String& text)
{
    dock.cancel();
    layout = NotesLayout::fromString (text);
    placePortal();
}

void AudioView::showProperties (bool show)
{
    layout.propertiesShown = show;
    placePortal();
    if (onInnerLayoutChanged != nullptr)
        onInnerLayoutChanged();
    actions.onRun();   // menus' ticks
    if (auto* panel = findParentComponentOfClass<Panel>())
        panel->repaint();   // its header's Properties button
}

void AudioView::placePortal()
{
    portal->setPlace ({ layout.properties == DockSide::left, layout.propertiesFolded, layout.propertiesWidth });
    portal->setVisible (clip() != nullptr && layout.propertiesShown);
    resized();
    repaint();
}

juce::Rectangle<int> AudioView::contentArea() const
{
    auto area = getLocalBounds();
    if (portal->isVisible())
    {
        const auto width = portal->widthIn (getWidth());
        layout.properties == DockSide::left ? area.removeFromLeft (width) : area.removeFromRight (width);
    }
    return area;
}

juce::Rectangle<int> AudioView::rulerArea() const   { return contentArea().withHeight (ThemeLookAndFeel::theme (*this).size.ruler); }
juce::Rectangle<int> AudioView::handlesArea() const { return rulerArea().withY (rulerArea().getBottom()).withHeight (ThemeLookAndFeel::theme (*this).size.rulerRow); }
juce::Rectangle<int> AudioView::waveArea() const    { return contentArea().withTop (handlesArea().getBottom()).withTrimmedBottom (across.getHeight()); }

void AudioView::resized()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    if (portal->isVisible())
    {
        const auto width = portal->widthIn (getWidth());
        portal->setBounds (layout.properties == DockSide::left ? getLocalBounds().withWidth (width) : getLocalBounds().withLeft (getWidth() - width));
    }
    dock.setBounds (getLocalBounds());
    across.setBounds (contentArea().removeFromBottom (t.size.scrollbar));
    if (wantsFit && contentArea().getWidth() > 0)
        zoomToFit();
    else
        setView (viewStart, pixelsPerSecond);
}

void AudioView::zoomToFit()
{
    wantsFit = false;
    const auto part = played();
    const auto margin = part.getLength() * 0.02;
    if (part.getLength() > 0.0 && contentArea().getWidth() > 0)
        setView (part.getStart() - margin, contentArea().getWidth() / (part.getLength() + 2 * margin));
}

void AudioView::setView (double start, double pixels)
{
    const auto width = (double) contentArea().getWidth();
    if (width <= 0.0 || length() <= 0.0)
        return;
    pixelsPerSecond = juce::jlimit (width / (length() * 1.1), 20000.0, pixels);
    const auto seen = width / pixelsPerSecond, spare = length() * 0.05;
    viewStart = juce::jlimit (-spare, std::max (-spare, length() + spare - seen), start);
    across.setRangeLimits (-spare, length() + spare, juce::dontSendNotification);
    across.setCurrentRange (viewStart, seen, juce::dontSendNotification);
    repaint();
}

void AudioView::scrollBarMoved (juce::ScrollBar*, double start) { setView (start, pixelsPerSecond); }

juce::Range<double> AudioView::played() const
{
    const auto* c = clip();
    if (c == nullptr)
        return {};
    const auto speed = playSpeed (*c);
    if (loops (*c))
        return { c->getLoopStart().inSeconds() * speed, (c->getLoopStart() + c->getLoopLength()).inSeconds() * speed };
    const auto from = c->getPosition().getOffset().inSeconds() * speed;
    return { from, std::max (from, placeOfBeat (c->getEndBeat().inBeats())) };
}

double AudioView::beatOf (double at) const
{
    const auto* c = clip();
    if (c == nullptr)
        return 0.0;
    if (const auto tempo = soundTempo (*c); followsTempo (*c) && tempo > 0.0)
        return (c->getStartBeat() - c->getOffsetInBeats()).inBeats() + at * tempo / 60.0 - (loops (*c) ? c->getLoopStartBeats().inBeats() : 0.0);
    return edit.tempoSequence.toBeats (c->getPosition().getStartOfSource() + te::TimeDuration::fromSeconds (at) - (loops (*c) ? toDuration (c->getLoopStart()) : te::TimeDuration())).inBeats();
}

double AudioView::placeOfBeat (double beat) const
{
    const auto* c = clip();
    if (c == nullptr)
        return 0.0;
    if (const auto tempo = soundTempo (*c); followsTempo (*c) && tempo > 0.0)
        return (beat - beatOf (0.0)) * 60.0 / tempo;
    return (edit.tempoSequence.toTime (te::BeatPosition::fromBeats (beat)) - c->getPosition().getStartOfSource()).inSeconds() + (loops (*c) ? c->getLoopStart().inSeconds() : 0.0);
}

double AudioView::gridStep() const
{
    const auto* c = clip();
    return c == nullptr ? 0.0 : gridBeats (gridOf (edit), edit.tempoSequence, c->getPosition().getStart(), pixelsPerSecond * playSpeed (*c), ThemeLookAndFeel::theme (*this).size.gridStep);
}

int AudioView::markerAt (juce::Point<int> p) const
{
    const auto* c = clip();
    if (c == nullptr || p.y < handlesArea().getY() || p.y >= waveArea().getBottom() || ! contentArea().contains (p))
        return -1;
    const auto marks = warpMarks (*c);
    auto nearest = (float) ThemeLookAndFeel::theme (*this).size.edgeGrab;
    int found = -1;
    for (int i = 0; i < (int) marks.size(); ++i)
        if (const auto away = std::abs (xOf (marks[(size_t) i].at) - (float) p.x); away <= nearest)
        {
            nearest = away;
            found = i;
        }
    return found;
}

double AudioView::nearHit (double sound) const
{
    const auto reach = 2.0 * ThemeLookAndFeel::theme (*this).size.edgeGrab / pixelsPerSecond;
    auto best = sound;
    auto away = reach;
    for (const auto hit : hits)
        if (std::abs (hit - sound) < away)
        {
            away = std::abs (hit - sound);
            best = hit;
        }
    return best;
}

//==============================================================================
// Drawing

const char* AudioView::elementAt (juce::Point<int> p) const
{
    if (rulerArea().contains (p))
        return "arrangement/ruler";
    if (handlesArea().contains (p) || markerAt (p) >= 0)
        return "arrangement/audio/marker";
    return waveArea().contains (p) ? "arrangement/audio/sound" : nullptr;
}

void AudioView::paint (juce::Graphics& g)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto* c = clip();
    if (c == nullptr)
    {
        g.setColour (t.roles.textMuted);
        return ThemeText::draw (g, t, TextStyle::body, "Select an audio clip to see it here.", getLocalBounds().toFloat(), juce::Justification::centred);
    }
    const auto lw = (float) t.line;
    const auto ruler = rulerArea(), handles = handlesArea(), wave = waveArea();
    const auto left = (float) wave.getX(), right = (float) wave.getRight(), top = (float) ruler.getBottom(), bottom = (float) wave.getBottom();
    const juce::Graphics::ScopedSaveState keep (g);
    g.reduceClipRegion (contentArea());
    g.setColour (t.roles.trackLane);
    g.fillRect (handles.getUnion (wave));

    // The song's grid where the clip has it, and its bar numbers.
    paintRuler (g, *this, t, ruler.toFloat(), "arrangement/ruler");
    auto& tempo = edit.tempoSequence;
    const auto fromBeat = beatOf (atX (left)), toBeat = beatOf (atX (right));
    const auto gridLines = t.partsOf ("arrangement/grid").gridLines;
    const auto x = [this] (double beat) { return xOf (placeOfBeat (beat)); };
    if (const auto step = gridStep(); gridLines >= 2 && step > 0.0)
    {
        g.setColour (t.roles.grid);
        for (auto beat : gridLinesInBars (tempo, fromBeat, toBeat, step))
            g.fillRect (x (beat), top, lw, bottom - top);
    }
    const auto beatOfBar = [&tempo] (int bar) { te::tempo::BarsAndBeats bb; bb.bars = bar; return tempo.toBeats (tempo.toTime (bb)).inBeats(); };
    const auto first = tempo.toBarsAndBeats (tempo.toTime (te::BeatPosition::fromBeats (fromBeat))).bars;
    int every = 1;
    while (every * (x (beatOfBar (first + 1)) - x (beatOfBar (first))) < (float) t.size.rulerStep && every < 4096)
        every *= 2;
    for (int bar = first; beatOfBar (bar) < toBeat; ++bar)
    {
        const auto at = x (beatOfBar (bar));
        if (gridLines >= 1)
        {
            g.setColour (t.roles.gridBar);
            g.fillRect (at, top, lw, bottom - top);
        }
        if (bar % every == 0)
        {
            g.setColour (t.roles.textMuted);
            ThemeText::draw (g, t, TextStyle::readout, juce::String (bar + 1), { at + (float) t.space.xs, (float) ruler.getY(), (float) t.size.rulerStep, (float) ruler.getHeight() },
                             juce::Justification::centredLeft);
        }
    }

    // The sound, in the clip's colour.
    const auto& part = t.partsOf ("arrangement/audio/sound").clip;
    const auto colour = clipColour (t, part, *c);
    const auto from = std::max (0.0, atX (left)), to = std::min (length(), atX (right));
    if (const auto speed = playSpeed (*c); to > from && thumbnail != nullptr)
    {
        const auto area = wave.withLeft (juce::roundToInt (xOf (from))).withRight (juce::roundToInt (xOf (to))).reduced (0, t.space.s);
        g.setColour (colour);
        drawSound (g, *thumbnail, *c, area, { te::TimePosition::fromSeconds (from / speed), te::TimePosition::fromSeconds (to / speed) });
    }

    // What the clip doesn't play is dimmed, as in the Notes panel.
    const auto part2 = played();
    const auto x1 = juce::jlimit (left, right, xOf (part2.getStart())), x2 = juce::jlimit (left, right, xOf (part2.getEnd()));
    g.setColour (t.roles.notesOutside);
    g.fillRect (juce::Rectangle<float>::leftTopRightBottom (left, (float) ruler.getY(), x1, bottom));
    g.fillRect (juce::Rectangle<float>::leftTopRightBottom (x2, (float) ruler.getY(), right, bottom));

    // Its hits: ticks under the ruler. Its markers: a line down the sound with a handle over it.
    const auto marks = warpMarks (*c);
    g.setColour (t.roles.textMuted);
    for (const auto hit : hits)
        g.fillRect (xOf (placeOfSound (marks, length(), hit)), (float) handles.getCentreY(), lw, (float) handles.getHeight() / 2.0f);
    const auto& look = t.partsOf ("arrangement/audio/marker").handle;
    const auto size = look.size > 0.0f ? look.size : (float) t.size.fadeHandle;
    for (int i = 0; i < (int) marks.size(); ++i)
    {
        const auto at = xOf (marks[(size_t) i].at) + lw / 2.0f;
        const auto ink = i == marker ? t.roles.accent : t.roles.automationPoint;
        const auto big = i == hover || i == marker ? size * 1.25f : size;
        const auto box = juce::Rectangle<float> (big, big).withCentre ({ at, (float) handles.getCentreY() });
        paintGlow (g, box, big / 2.0f, ink, look.glow);
        g.setColour (ink);
        g.fillRect (at - lw / 2.0f, (float) handles.getCentreY(), lw, bottom - (float) handles.getCentreY());
        juce::Path shape;
        shape.addPolygon (box.getCentre(), 4, big / 2.0f, 0.0f);
        g.fillPath (shape);
    }

    if (playheadX >= left && playheadX <= right)
    {
        g.setColour (t.roles.playhead);
        g.fillRect (playheadX, (float) ruler.getY(), t.partsOf ("arrangement/playhead").playhead.width, bottom - (float) ruler.getY());
    }
}

//==============================================================================
// The mouse

void AudioView::mouseDown (const juce::MouseEvent& e)
{
    drag = Drag::none;
    moved = false;
    auto* c = clip();
    if (c == nullptr)
        return;
    marker = markerAt (e.getPosition());
    repaint();
    if (e.mods.isPopupMenu())
        return showMenu (e.getPosition());
    if (marker >= 0)
    {
        drag = Drag::marker;
        leftAt = warpMarks (*c)[(size_t) marker].at;
        grabbed = atX ((float) e.x) - leftAt;
    }
    else if (rulerArea().contains (e.getPosition()) && ! isCell (*c))
    {
        drag = Drag::ruler;
        mouseDrag (e);
    }
}

void AudioView::mouseDrag (const juce::MouseEvent& e)
{
    auto* c = clip();
    if (c == nullptr || drag == Drag::none)
        return;
    const auto snapped = [this, free = e.mods.isAltDown()] (double at)
    {
        const auto step = gridStep();
        return free || step <= 0.0 ? at : placeOfBeat (snapBeat (edit.tempoSequence, beatOf (at), step));
    };
    if (drag == Drag::ruler)
    {
        if (onJump != nullptr && ! edit.getTransport().isRecording())
            onJump (edit.tempoSequence.toTime (te::BeatPosition::fromBeats (std::max (0.0, beatOf (snapped (atX ((float) e.x)))))));
        return;
    }
    if (! moved && e.getDistanceFromDragStart() < dragSlop)
        return;
    if (const auto marks = warpMarks (*c); ! juce::isPositiveAndBelow (marker, (int) marks.size()) || std::abs (marks[(size_t) marker].at - leftAt) > 1.0e-6)
    {
        drag = Drag::none;
        return;
    }
    if (! std::exchange (moved, true))
        edit.getUndoManager().beginNewTransaction();
    moveWarpMark (*c, marker, snapped (atX ((float) e.x) - grabbed));
    leftAt = warpMarks (*c)[(size_t) marker].at;
    repaint();
}

void AudioView::mouseUp (const juce::MouseEvent&) { drag = Drag::none; }

void AudioView::mouseMove (const juce::MouseEvent& e)
{
    const auto now = markerAt (e.getPosition());
    setMouseCursor (now >= 0 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
    if (std::exchange (hover, now) != now)
        repaint();
    updateTooltip (e.getPosition());
}

void AudioView::mouseExit (const juce::MouseEvent&)
{
    if (std::exchange (hover, -1) >= 0)
        repaint();
}

void AudioView::updateTooltip (juce::Point<int> p)
{
    if (clip() == nullptr)
        return setTooltip ({});
    if (hover >= 0)
        return setTooltip ("Warp marker: drag it to move this moment of the sound (it lands on the grid; Alt for free). Double-click to remove it.");
    if (rulerArea().contains (p))
        return setTooltip ("Click to move the playhead.");
    setTooltip ("Double-click to pin this moment of the sound with a warp marker; near a hit, it takes the hit. Ctrl+wheel zooms.");
}

void AudioView::mouseDoubleClick (const juce::MouseEvent& e)
{
    auto* c = clip();
    if (c == nullptr || ! handlesArea().getUnion (waveArea()).contains (e.getPosition()))
        return;
    if (const auto on = markerAt (e.getPosition()); on >= 0)
        return removeMarker (on);
    addMarkerAt (nearHit (soundAtPlace (warpMarks (*c), length(), atX ((float) e.x))));
}

void AudioView::addMarkerAt (double sound)
{
    if (auto* c = clip())
    {
        edit.getUndoManager().beginNewTransaction();
        marker = addWarpMark (*c, sound);
        repaint();
    }
}

void AudioView::removeMarker (int index)
{
    auto* c = clip();
    if (c == nullptr || index < 0)
        return;
    drag = Drag::none;
    edit.getUndoManager().beginNewTransaction();
    removeWarpMark (*c, index);
    marker = hover = -1;
    repaint();
}

void AudioView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (clip() == nullptr)
        return;
    if (e.mods.isCommandDown())
    {
        const auto at = atX ((float) e.x);   // stays under the mouse
        const auto before = pixelsPerSecond;
        setView (viewStart, pixelsPerSecond * std::pow (1.5, wheel.deltaY != 0.0f ? wheel.deltaY : wheel.deltaX));
        return setView (at - (at - viewStart) * before / pixelsPerSecond, pixelsPerSecond);
    }
    const auto along = std::abs (wheel.deltaX) > std::abs (wheel.deltaY) ? wheel.deltaX : wheel.deltaY;   // time is the only way to go
    setView (viewStart - along * 200.0 / pixelsPerSecond, pixelsPerSecond);
}

void AudioView::showMenu (juce::Point<int> p)
{
    auto* c = clip();
    juce::PopupMenu menu;
    if (marker >= 0)
        menu.addItem ("Remove marker", [this, index = marker] { removeMarker (index); });
    else if (handlesArea().getUnion (waveArea()).contains (p))
        menu.addItem ("Add marker", [this, sound = nearHit (soundAtPlace (warpMarks (*c), length(), atX ((float) p.x)))] { addMarkerAt (sound); });
    actions.addTo (menu, "clip.clearMarkers", this);
    menu.addSeparator();
    if (c->canLoop())
        actions.addTo (menu, "clip.loop", this);
    addTimeAndPitch (menu, actions, this);
    menu.addSeparator();
    menu.addItem ("Zoom to the clip", [this] { zoomToFit(); });
    actions.addTo (menu, "view.properties", this);
    styleMenu::show (std::move (menu));
}

void AudioView::addPanelMenu (juce::PopupMenu& menu) { actions.addTo (menu, "view.properties", this); }

//==============================================================================
// Properties

PortalDescription AudioView::describe()
{
    const auto each = [this] (std::function<void (te::AudioClipBase&)> change)
    {
        edit.getUndoManager().beginNewTransaction();
        for (auto* c : targets())
            change (*c);
    };
    const auto read = [this] (std::function<double (te::AudioClipBase&)> value) { return [this, value] { auto* c = clip(); return c != nullptr ? value (*c) : 0.0; }; };
    const auto differs = [this] (std::function<double (te::AudioClipBase&)> value)
    {
        return [this, value]
        {
            const auto all = targets();
            return std::any_of (all.begin(), all.end(), [&] (auto* c) { return std::abs (value (*c) - value (*all.getFirst())) > 0.005; });
        };
    };
    const auto number = [&] (const juce::String& id, const juce::String& label, const juce::String& tip, juce::Range<double> travel, double step, double neutral,
                             std::function<double (te::AudioClipBase&)> get, std::function<void (te::AudioClipBase&, double)> set)
    {
        auto row = rowOf (PortalRow::Kind::number, id, label, tip);
        row.min = travel.getStart();
        row.max = travel.getEnd();
        row.step = step;
        row.neutral = neutral;
        row.get = read (get);
        row.mixed = differs (get);
        row.set = [this, set] (double v) { for (auto* c : targets()) set (*c, v); };
        row.dragStarted = [this] { edit.getUndoManager().beginNewTransaction(); };
        return row;
    };

    auto follow = toggleRow ("audio.follow", "Follow tempo", "The clip keeps to the song's tempo, at its own pitch. Off, it plays at its own speed. A Session cell always follows",
                             [this] { auto* c = clip(); return c != nullptr && followsTempo (*c); },
                             [each] (bool on) { each ([on] (te::AudioClipBase& c) { setFollowsTempo (c, on); }); });
    follow.enabled = [this] { auto* c = clip(); return c != nullptr && ! isCell (*c); };
    auto tempo = number ("audio.tempo", "Its tempo", "The tempo the sound was made at, in beats a minute. Unknown: it's taken as the song's when it starts to follow",
                         soundTempos, 0.01, 120.0, [] (te::AudioClipBase& c) { return soundTempo (c) > 0.0 ? soundTempo (c) : tempoNow (c.edit); },
                         [] (te::AudioClipBase& c, double v) { setSoundTempo (c, v); });   // unknown: a drag starts from the song's
    tempo.text = [this] (double v) { auto* c = clip(); return c == nullptr || soundTempo (*c) <= 0.0 ? juce::String ("unknown") : juce::String (v, 2).trimCharactersAtEnd ("0").trimCharactersAtEnd ("."); };
    auto scale = rowOf (PortalRow::Kind::buttons, "audio.scaleTempo", {}, "Its tempo was read at half or double what it is");
    for (auto* id : { "clip.halfTempo", "clip.doubleTempo" })
        scale.buttons.push_back ({ findAction (id)->name, findAction (id)->description, [this, id] { actions.run (id, this); }, [this, id] { return actions.isEnabled (id, this); }, nullptr });
    auto semitones = number ("audio.transpose", "Transpose", "Moves the pitch in semitones; the length stays", { -mostTranspose, mostTranspose }, 1.0, 0.0,
                             [] (te::AudioClipBase& c) { return std::round (transposeOf (c)); },
                             [] (te::AudioClipBase& c, double v) { setTranspose (c, v + transposeOf (c) - std::round (transposeOf (c))); });
    semitones.kind = PortalRow::Kind::slider;
    semitones.text = [] (double v) { return (v > 0.0 ? "+" : "") + juce::String (juce::roundToInt (v)) + " st"; };
    auto cents = number ("audio.fine", "Fine", "Moves the pitch in cents, hundredths of a semitone", { -50.0, 50.0 }, 1.0, 0.0,
                         [] (te::AudioClipBase& c) { return (transposeOf (c) - std::round (transposeOf (c))) * 100.0; },
                         [] (te::AudioClipBase& c, double v) { setTranspose (c, std::round (transposeOf (c)) + juce::jlimit (-49.0, 49.0, v) / 100.0); });
    cents.min = -49.0;
    cents.max = 49.0;
    cents.kind = PortalRow::Kind::slider;
    cents.text = [] (double v) { return (v > 0.0 ? "+" : "") + juce::String (juce::roundToInt (v)) + " ct"; };
    auto sound = choiceRow ("audio.sound", "Sound", "How it's stretched. Melodic keeps notes and voices smooth; Percussive keeps the snap of drums", { "Melodic", "Percussive" },
                            [this] { auto* c = clip(); return c != nullptr && isPercussive (*c) ? 1 : 0; },
                            [each] (int i) { each ([i] (te::AudioClipBase& c) { setPercussive (c, i == 1); }); });
    auto loop = toggleRow ("audio.loop", "Loop", "The clip repeats to its end", [this] { auto* c = clip(); return c != nullptr && loops (*c); },
                           [each] (bool on) { each ([on] (te::AudioClipBase& c) { setLooping (c, on); }); });
    loop.enabled = [this] { auto* c = clip(); return c != nullptr && c->canLoop(); };
    auto gain = number ("audio.gain", "Gain", "The clip's level, as its handle in the arrangement sets it", { -48.0, 12.0 }, 0.1, 0.0,
                        [] (te::AudioClipBase& c) { return (double) c.getGainDB(); }, [] (te::AudioClipBase& c, double v) { c.setGainDB ((float) v); });
    gain.kind = PortalRow::Kind::slider;
    gain.text = [] (double v) { return juce::String (v, 1) + " dB"; };
    auto clear = rowOf (PortalRow::Kind::buttons, "audio.clearMarkers", {}, "Takes every warp marker off: the sound is as it was");
    clear.buttons = { { "Clear markers", clear.tip, [this] { actions.run ("clip.clearMarkers", this); }, [this] { return actions.isEnabled ("clip.clearMarkers", this); }, nullptr } };

    const auto block = [] (const juce::String& id, const juce::String& name, std::vector<PortalRow> rows)
    {
        PortalBlock b;
        b.id = id;
        b.heading = [name] { return name; };
        b.rows = std::move (rows);
        return b;
    };
    PortalDescription d;
    d.key = "audio";
    d.element = "arrangement/notes/portal";   // one look for every Properties panel
    d.now = { block ("time", "Time", { follow, tempo, scale, clear }), block ("pitch", "Pitch", { semitones, cents, sound }) };
    d.settings = { block ("clip", "Clip", { fieldRow ("audio.name", "Name", "The clip's name", [this] { auto* c = clip(); return c != nullptr ? c->getName() : juce::String(); },
                                                      [this] (const juce::String& name) { if (auto* c = clip(); c != nullptr && name.trim().isNotEmpty()) { edit.getUndoManager().beginNewTransaction(); c->setName (name.trim()); } }),
                                            loop, gain }) };
    return d;
}
} // namespace wwd
