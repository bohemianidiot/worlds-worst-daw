#include "AudioView.h"
#include "DragFeel.h"
#include "ClipPicture.h"
#include "ClipRows.h"
#include "ColourMenu.h"
#include "engine/Bounce.h"
#include "engine/Clips.h"
#include "engine/Editing.h"
#include "engine/Grid.h"
#include "engine/Onsets.h"
#include "engine/Session.h"
#include "engine/Song.h"
#include "engine/Transport.h"
#include "PortalRows.h"
#include "SeveralRows.h"
#include "theme/RenderCaches.h"
#include "theme/ThemeText.h"

namespace wwd
{
void addTimeAndPitch (juce::PopupMenu& menu, Actions& actions, ActionScope* scope)
{
    juce::PopupMenu items;
    for (auto* id : { "clip.followTempo", "clip.halfTempo", "clip.doubleTempo", "", "clip.reverse", "", "clip.transposeUp", "clip.transposeDown", "clip.octaveUp", "clip.octaveDown", "",
                      "clip.percussive", "clip.clearMarkers" })
        if (*id == 0)
            items.addSeparator();
        else
            actions.addTo (items, id, scope);
    menu.addSubMenu ("Time and pitch", items);
}

void addSlicing (juce::PopupMenu& menu, Actions& actions, ActionScope* scope)
{
    juce::PopupMenu items;
    actions.addTo (items, "clip.sliceHits", scope, "At its hits");
    actions.addTo (items, "clip.sliceMarkers", scope, "At its warp markers");
    items.addSeparator();
    actions.addTo (items, "clip.sliceBeats", scope, "Every beat");
    actions.addTo (items, "clip.sliceEighths", scope, "Every 1/8");
    actions.addTo (items, "clip.sliceSixteenths", scope, "Every 1/16");
    menu.addSubMenu ("Slice to a beat track", items);
}

void handleSlicing (ActionScope& scope, std::function<te::Clip*()> target, std::function<void (te::WaveAudioClip&, SliceBy)> slice)
{
    const auto sound = [target]() -> te::WaveAudioClip*   // a cell has no place in the arrangement to make its beat at
    {
        auto* wave = dynamic_cast<te::WaveAudioClip*> (target());
        return wave != nullptr && ! isCell (*wave) ? wave : nullptr;
    };
    for (const auto& [id, how] : { std::pair ("clip.sliceHits", SliceBy::hits), std::pair ("clip.sliceMarkers", SliceBy::markers), std::pair ("clip.sliceBeats", SliceBy::quarters),
                                   std::pair ("clip.sliceEighths", SliceBy::eighths), std::pair ("clip.sliceSixteenths", SliceBy::sixteenths) })
        scope.handle (id, [sound, slice, by = how] { slice (*sound(), by); },
                      [sound, by = how] { return sound() != nullptr && (by != SliceBy::markers || ! warpMarks (*sound()).empty()); });
}

namespace
{
/** Taps on clips' tempos: one hand taps, whichever window it's in. */
struct ClipTaps
{
    TapTempo tempo;
    te::EditItemID clip;
};
ClipTaps clipTaps;

double secondsNow() { return juce::Time::getMillisecondCounterHiRes() / 1000.0; }
int beatsPerBar (const te::Clip& clip) { return clip.edit.tempoSequence.getTimeSigAt (clip.getPosition().getStart()).numerator; }

juce::String nameOf (const TempoOffer& offer)
{
    const auto bpm = juce::String (offer.bpm, 1);
    return juce::String (offer.bars) + (offer.bars == 1 ? " bar at " : " bars at ") + (bpm.endsWith (".0") ? bpm.dropLastCharacters (2) : bpm);
}
} // namespace

void handleTimeAndPitch (ActionScope& scope, std::function<juce::Array<te::AudioClipBase*>()> targets, std::function<void (const juce::String&)> notice)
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
    scope.handle ("clip.tapTempo", [targets]
    {
        const auto all = targets();
        auto& first = *all.getFirst();
        if (std::exchange (clipTaps.clip, first.itemID) != first.itemID)
            clipTaps.tempo = {};
        const auto now = secondsNow();
        const auto bpm = clipTaps.tempo.tap (now, playSpeed (first));
        if (! bpm.has_value())
            return;
        setTapped (first.edit, clipTaps.tempo, now, "Tap its tempo", [&]
        {
            const auto tempo = settleTapped (*bpm, playedPlaces (first).getLength(), beatsPerBar (first));
            for (auto* c : all)
                setSoundTempo (*c, tempo);
        });
    }, any ([] (Clip&) { return true; }));
    const auto reversed = [targets]   // of those that can be
    {
        const auto all = targets();
        return std::all_of (all.begin(), all.end(), [] (auto* c) { return ! canReverse (*c) || isReversed (*c); });
    };
    const auto reversible = any ([] (Clip& c) { return canReverse (c); });
    scope.handle ("clip.reverse", [targets, reversed, notice]
    {
        const auto all = targets();
        all.getFirst()->edit.getUndoManager().beginNewTransaction();
        if (const auto problem = setReversed (all, ! reversed()); problem.isNotEmpty() && notice != nullptr)
            notice (problem);
    }, reversible, [reversed, reversible] { return reversible() && reversed(); });
    const auto percussive = every ([] (Clip& c) { return isPercussive (c); });
    scope.handle ("clip.percussive", [each, percussive] { each ([on = ! percussive()] (Clip& c) { setPercussive (c, on); }); }, any ([] (Clip&) { return true; }), percussive);
    scope.handle ("clip.clearMarkers", [each] { each ([] (Clip& c) { clearWarpMarks (c); }); }, any ([] (Clip& c) { return ! warpMarks (c).empty(); }));
}

AudioView::AudioView (te::Edit& e, AppPropertyStorage& storage, Selection& s, SongWatcher& w, Actions& a)
    : edit (e), selection (s), watcher (w), actions (a)
{
    setWantsKeyboardFocus (true);
    across.addListener (this);
    across.setAutoHide (true);
    addAndMakeVisible (across);
    addChildComponent (toolRow);
    empty.set ("Select an audio clip to see it here", "Import audio file...");   // DRAFT wording
    empty.button.onClick = [this] { actions.run ("file.importAudio", this); };
    addChildComponent (empty);
    for (const auto& item : tools.items)
        handle (item.action, [this, &item] { tools.choose (item); }, [this] { return clip() != nullptr; }, [this, &item] { return tools.get() == item.tool; });
    tools.onChange = [this] { cutAt = {}; toolRow.refresh(); };

    makeProperties (*this, describe(), &storage, actions, *this, false);
    // On a stretch of the clip shown, what they do in the Arrangement; Delete takes off a marker first.
    for (const juce::String id : { "edit.delete", "edit.cut", "edit.copy", "edit.duplicate" })
    {
        const auto theirs = [this, id]() -> const ActionHandler*
        {
            const auto range = selection.getRange();
            const auto* c = clip();
            const auto isHere = c != nullptr && range.has_value() && ! range->isCursor() && range->tracks.contains (c->getTrack());
            return isHere && arrangement != nullptr && arrangement() != nullptr ? arrangement()->handlerFor (id) : nullptr;
        };
        const auto isMarker = [this, deletes = id == "edit.delete"] { return deletes && marker >= 0; };
        handle (id, [this, theirs, isMarker] { isMarker() ? removeMarker (marker) : theirs()->run(); },
                [theirs, isMarker] { return isMarker() || (theirs() != nullptr && (theirs()->enabled == nullptr || theirs()->enabled())); });
    }
    handleTimeAndPitch (*this, [this] { return targets(); }, [this] (const juce::String& message) { if (onNotice != nullptr) onNotice (message); });
    handleSlicing (*this, [this]() -> te::Clip* { return clip(); }, [this] (te::WaveAudioClip& sound, SliceBy by) { if (onSlice != nullptr) onSlice (sound, by); });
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
    refreshProperties();
    resized();
    repaint();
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
    refreshProperties();
    repaint();
}

void AudioView::songChanged()
{
    show (clip());
    if (auto* c = clip(); c == nullptr || marker >= (int) warpMarks (*c).size())
        marker = -1;
    refreshProperties();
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
        refreshProperties();   // what they offer goes by the hits
        repaint();
    }
    if (const auto taps = clipTaps.clip == shown ? clipTaps.tempo.count (secondsNow()) : 0; std::exchange (tapsShown, taps) != taps)
        refreshProperties();
    auto x = -1.0f;
    if (auto* c = clip())
        if (const auto beat = playheadIn (*c))
        {
            auto at = placeOf (beat->inBeats());
            if (const auto part = played(); loops (*c) && part.getLength() > 0.0 && at >= part.getEnd())
                at = part.getStart() + std::fmod (at - part.getStart(), part.getLength());
            if (played().contains (at))
                x = xOf (at);
        }
    if (std::abs (x - playheadX) >= 0.5f)
    {
        const auto reach = 2 + juce::roundToInt (ThemeLookAndFeel::theme (*this).partsOf ("arrangement/playhead").playhead.width);
        for (const auto at : { playheadX, x })
            if (at >= 0.0f)
                repaint (juce::roundToInt (at) - reach, 0, 2 * reach, getHeight());
        playheadX = x;
    }
}

std::vector<TempoOffer> AudioView::offers() const
{
    const auto* c = clip();
    if (c == nullptr || isTempoSaid (*c) || hasWarpMarks (*c))
        return {};
    const auto part = played();
    std::vector<double> inside;
    for (const auto hit : hits)
        if (part.contains (hit))
            inside.push_back (hit - part.getStart());
    return offerTempos (part.getLength(), inside, beatsPerBar (*c), tempoNow (edit));
}

void AudioView::take (TempoOffer offer)
{
    auto* c = clip();
    if (c == nullptr)
        return;
    edit.getUndoManager().beginNewTransaction();
    setSoundTempo (*c, offer.bpm);
    setFollowsTempo (*c, true);
}

//==============================================================================
// Where things are

juce::Rectangle<int> AudioView::toolsArea() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    return getLocalBounds().withHeight (t.size.row + 2 * t.space.xxs);
}
juce::Rectangle<int> AudioView::rulerArea() const   { return toolsArea().withY (toolsArea().getBottom()).withHeight (ThemeLookAndFeel::theme (*this).size.ruler); }
juce::Rectangle<int> AudioView::handlesArea() const { return rulerArea().withY (rulerArea().getBottom()).withHeight (ThemeLookAndFeel::theme (*this).size.rulerRow); }
juce::Rectangle<int> AudioView::waveArea() const    { return getLocalBounds().withTop (handlesArea().getBottom()).withTrimmedBottom (across.getHeight()); }

void AudioView::resized()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    across.setBounds (getLocalBounds().removeFromBottom (t.size.scrollbar));
    toolRow.setVisible (clip() != nullptr);
    empty.setVisible (clip() == nullptr);
    empty.setBounds (getLocalBounds());
    toolRow.setBounds (toolsArea().reduced (t.space.xs, t.space.xxs));
    if (wantsFit && getLocalBounds().getWidth() > 0)
        zoomToFit();
    else
        setView (viewStart, pixelsPerSecond);
}

void AudioView::zoomToFit()
{
    wantsFit = false;
    const auto part = played();
    const auto margin = part.getLength() * 0.02;
    if (part.getLength() > 0.0 && getLocalBounds().getWidth() > 0)
        setView (part.getStart() - margin, getLocalBounds().getWidth() / (part.getLength() + 2 * margin));
}

void AudioView::setView (double start, double pixels)
{
    const auto width = (double) getLocalBounds().getWidth();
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

juce::Range<double> AudioView::played() const { const auto* c = clip(); return c != nullptr ? playedPlaces (*c) : juce::Range<double>(); }
double AudioView::beatOf (double at) const { const auto* c = clip(); return c != nullptr ? beatOfPlace (*c, at) : 0.0; }
double AudioView::placeOf (double beat) const { const auto* c = clip(); return c != nullptr ? placeOfBeat (*c, beat) : 0.0; }

double AudioView::gridStep() const
{
    const auto* c = clip();
    return c == nullptr ? 0.0 : gridBeats (gridOf (edit), edit.tempoSequence, c->getPosition().getStart(), pixelsPerSecond * playSpeed (*c), ThemeLookAndFeel::theme (*this).size.gridStep);
}

double AudioView::snapped (double at, bool free) const
{
    const auto step = gridStep();
    return free || step <= 0.0 ? at : placeOf (snapBeat (edit.tempoSequence, beatOf (at), step));
}

te::TimePosition AudioView::timeOf (double at) const { return edit.tempoSequence.toTime (te::BeatPosition::fromBeats (std::max (0.0, beatOf (at)))); }

bool AudioView::cuts (double at) const
{
    auto* c = clip();
    if (c == nullptr || isCell (*c) || c->getTrack() == nullptr || isFrozen (*c->getTrack()) || ! played().contains (at))
        return false;
    const auto range = c->getEditTimeRange();
    const auto time = timeOf (at);
    return time > range.getStart() && time < range.getEnd();
}

void AudioView::cut (double at)
{
    if (! cuts (at))
        return;
    auto* c = clip();
    const auto range = selection.getRange();
    const auto both = selection.isSelected (*c) && (! range.has_value() || range->isCursor());
    edit.getUndoManager().beginNewTransaction();
    for (auto* half : splitClips (juce::Array<te::Clip*> { c }, timeOf (at)))
        if (both)   // a selected clip's halves are both selected
            selection.toggleClip (*half);
}

int AudioView::markerAt (juce::Point<int> p) const
{
    const auto* c = clip();
    if (c == nullptr || p.y < handlesArea().getY() || p.y >= waveArea().getBottom() || ! getLocalBounds().contains (p))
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
    if (toolsArea().contains (p))
        return "arrangement/audio/tools";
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
        return;   // `empty` shows
    const auto lw = (float) t.line;
    const auto ruler = rulerArea(), handles = handlesArea(), wave = waveArea();
    const auto left = (float) wave.getX(), right = (float) wave.getRight(), top = (float) ruler.getBottom(), bottom = (float) wave.getBottom();
    const juce::Graphics::ScopedSaveState keep (g);
    g.reduceClipRegion (getLocalBounds());
    paintHeader (g, *this, t, toolsArea().toFloat(), "arrangement/audio/tools", Side::bottom);
    g.setColour (t.roles.textMuted);
    ThemeText::draw (g, t, TextStyle::small, c->getName(), toolsArea().withLeft (toolRow.getX() + toolRow.end()).reduced (t.space.s, 0).toFloat(), juce::Justification::centredRight);
    g.setColour (t.roles.trackLane);
    g.fillRect (handles.getUnion (wave));

    // The song's grid where the clip has it, and its bar numbers.
    paintRuler (g, *this, t, ruler.toFloat(), "arrangement/ruler");
    auto& tempo = edit.tempoSequence;
    const auto fromBeat = beatOf (atX (left)), toBeat = beatOf (atX (right));
    const auto gridLines = t.partsOf ("arrangement/grid").gridLines;
    const auto x = [this] (double beat) { return xOf (placeOf (beat)); };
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
        if (at < left - 1.0f)   // the first bar can start before the view
            continue;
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

    // The stretch of the song selected, where this clip has it, and the Split tool's line.
    if (const auto range = selection.getRange(); range.has_value() && ! isCell (*c) && range->tracks.contains (c->getTrack()))
    {
        const auto edge = [&] (te::TimePosition time) { return juce::jlimit (x1, x2, x (tempo.toBeats (time).inBeats())); };
        const auto r1 = edge (range->time.getStart()), r2 = edge (range->time.getEnd());
        if (r2 > r1)
        {
            const auto area = juce::Rectangle<float>::leftTopRightBottom (r1, top, r2, bottom);
            g.setColour (t.roles.selectionBox);
            g.fillRect (area);
            const auto& edges = t.partsOf ("arrangement/range").selection;
            const auto width = std::max (lw, edges.width);
            g.setColour (edges.colour.value_or (t.roles.accent));
            g.fillRect (area.withWidth (width));
            g.fillRect (area.withLeft (r2 - width));
        }
    }
    if (cutAt.has_value())
    {
        g.setColour (t.partsOf ("arrangement/range").selection.colour.value_or (t.roles.accent));
        g.fillRect (xOf (*cutAt), top, lw, bottom - top);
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
    moved = removes = false;
    auto* c = clip();
    if (c == nullptr)
        return;
    marker = markerAt (e.getPosition());
    repaint();
    if (e.mods.isPopupMenu())
        return showMenu (e.getPosition());
    const auto onSound = handlesArea().getUnion (waveArea()).contains (e.getPosition());
    if (onSound && tools.get() == Tool::split)
    {
        marker = -1;
        cutAt = {};
        return cut (snapped (atX ((float) e.x), e.mods.isAltDown()));
    }
    if (onSound && tools.get() == Tool::marker)
    {
        if (e.getNumberOfClicks() > 1)   // a double-click's second half doesn't take off what the first put there
            return;
        removes = marker >= 0;
        if (! removes)
        {
            addMarkerAt (nearHit (soundAtPlace (warpMarks (*c), length(), atX ((float) e.x))));
            moved = marker >= 0;   // a drag on from here is the same step
        }
    }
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
    else if (onSound && tools.get() == Tool::pointer && ! isCell (*c))   // a cell has no place in the song to select
    {
        drag = Drag::range;
        grabbed = snapped (atX ((float) e.x), e.mods.isAltDown());
    }
}

void AudioView::mouseDrag (const juce::MouseEvent& e)
{
    auto* c = clip();
    if (c == nullptr || drag == Drag::none)
        return;
    const auto free = e.mods.isAltDown();
    if (drag == Drag::ruler)
    {
        if (onJump != nullptr && ! edit.getTransport().isRecording())
            onJump (edit.tempoSequence.toTime (te::BeatPosition::fromBeats (std::max (0.0, beatOf (snapped (atX ((float) e.x), free))))));
        return;
    }
    if (e.getDistanceFromDragStart() < dragSlop && (! moved || drag == Drag::marker))
        return;
    if (drag == Drag::range)
    {
        moved = true;
        const auto part = played();
        const auto from = part.clipValue (grabbed), to = part.clipValue (snapped (atX ((float) e.x), free));
        const auto whole = c->getEditTimeRange();
        const te::TimeRange time (timeOf (std::min (from, to)), timeOf (std::max (from, to)));
        if (whole.overlaps (time))
            selection.selectRange (whole.getIntersectionWith (time), { c->getTrack() }, { c });
        return;
    }
    if (const auto marks = warpMarks (*c); ! juce::isPositiveAndBelow (marker, (int) marks.size()) || std::abs (marks[(size_t) marker].at - leftAt) > 1.0e-6)
    {
        drag = Drag::none;
        return;
    }
    removes = false;
    if (! std::exchange (moved, true))
        edit.getUndoManager().beginNewTransaction();
    moveWarpMark (*c, marker, snapped (atX ((float) e.x) - grabbed, free));
    leftAt = warpMarks (*c)[(size_t) marker].at;
    repaint();
}

void AudioView::mouseUp (const juce::MouseEvent&)
{
    if (std::exchange (removes, false))
        removeMarker (marker);
    else if (auto* c = clip(); drag == Drag::range && ! moved && c != nullptr && selection.getRange().has_value())
        selection.selectClips ({ c });   // a click lets the stretch go
    drag = Drag::none;
}

bool AudioView::keyPressed (const juce::KeyPress& key)
{
    if (key != juce::KeyPress::escapeKey)
        return false;
    tools.stopBorrowing();
    return tools.putDown();
}

void AudioView::mouseMove (const juce::MouseEvent& e)
{
    const auto now = markerAt (e.getPosition());
    const auto onSound = clip() != nullptr && handlesArea().getUnion (waveArea()).contains (e.getPosition());
    const auto line = onSound && tools.get() == Tool::split ? std::optional (snapped (atX ((float) e.x), e.mods.isAltDown())) : std::nullopt;
    const auto cutting = line.has_value() && cuts (*line);
    if (const auto shownAt = cutting ? line : std::nullopt; std::exchange (cutAt, shownAt) != shownAt)
        repaint();
    setMouseCursor (onSound && tools.get() == Tool::split ? (cutting ? tools.pointer() : tools.refusal())
                    : onSound && tools.get() == Tool::marker ? tools.pointer()
                    : now >= 0 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
    if (std::exchange (hover, now) != now)
        repaint();
    updateTooltip (e.getPosition());
}

void AudioView::mouseExit (const juce::MouseEvent&)
{
    const auto line = std::exchange (cutAt, std::nullopt).has_value();
    if (std::exchange (hover, -1) >= 0 || line)
        repaint();
}

void AudioView::updateTooltip (juce::Point<int> p)
{
    if (clip() == nullptr)
        return setTooltip ({});
    if (hover >= 0)
        return setTooltip (tools.get() == Tool::marker ? "Click to remove this marker, or drag it to move this moment of the sound." : "Warp marker: drag it to move this moment of the sound (it lands on the grid; Alt for free). Double-click to remove it.");
    if (rulerArea().contains (p))
        return setTooltip ("Click to move the playhead.");
    if (tools.get() != Tool::pointer)
        return setTooltip (tools.item().does + ".");
    setTooltip ("Drag to select a stretch. Double-click to pin this moment of the sound with a warp marker; near a hit, it takes the hit. " + commandKey() + "+wheel zooms.");
}

void AudioView::mouseDoubleClick (const juce::MouseEvent& e)
{
    auto* c = clip();
    if (c == nullptr || tools.get() != Tool::pointer || ! handlesArea().getUnion (waveArea()).contains (e.getPosition()))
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
    for (const auto& offer : offers())
        menu.addItem ("Set its tempo: " + nameOf (offer), [this, offer] { take (offer); });
    addTimeAndPitch (menu, actions, this);
    if (! isCell (*c))
        addSlicing (menu, actions, this);
    menu.addSeparator();
    menu.addItem ("Zoom to the clip", [this] { zoomToFit(); });
    actions.addTo (menu, "view.properties", this);
    styleMenu::show (std::move (menu));
}

//==============================================================================
// Properties

PortalDescription AudioView::describe()
{
    using Audio = juce::ReferenceCountedObjectPtr<te::AudioClipBase>;
    const auto changed = [this] { refreshProperties(); };
    const SeveralRows<Audio> every { edit, [this]
    {
        const auto clips = targets();
        return std::vector<Audio> (clips.begin(), clips.end());
    }, changed };
    const ClipRows shared { "audio", { edit, [this]
    {
        juce::Array<te::Clip*> clips;
        for (auto* c : targets())
            clips.add (c);
        return clips;
    }, [this] { return gridStep(); }, changed } };
    const auto asSlider = [] (PortalRow row) { row.kind = PortalRow::Kind::slider; return row; };

    auto follow = every.toggle ("audio.follow", "Follow tempo", "The clip keeps to the song's tempo, at its own pitch. Off, it plays at its own speed. A Session cell always follows",
                                [] (const Audio& c) { return followsTempo (*c); }, [] (const Audio& c, bool on) { setFollowsTempo (*c, on); });
    follow.enabled = [this] { auto* c = clip(); return c != nullptr && ! isCell (*c); };
    auto tempo = every.number ("audio.tempo", "Its tempo", "The tempo the sound was made at, in beats a minute. Unknown: it's taken as the song's when it starts to follow",
                               soundTempos, 0.01, 120.0, [] (const Audio& c) { return soundTempo (*c) > 0.0 ? soundTempo (*c) : tempoNow (c->edit); },
                               [] (const Audio& c, double v) { setSoundTempo (*c, v); });   // unknown: a drag starts from the song's
    tempo.text = [this] (double v)
    {
        auto* c = clip();
        if (tapsShown > 0 && tapsShown < TapTempo::enough)
            return "tap " + juce::String (TapTempo::enough - tapsShown) + " more";
        return c == nullptr || soundTempo (*c) <= 0.0 ? juce::String ("unknown") : juce::String (v, 2).trimCharactersAtEnd ("0").trimCharactersAtEnd (".");
    };
    auto offered = rowOf (PortalRow::Kind::buttons, "audio.offerTempo", {}, "Its length as whole bars");
    for (size_t i = 0; i < 2; ++i)
        offered.buttons.push_back ({ {}, "Its length says this may be its tempo. Click to set it, and to have the clip follow the song's", [this, i] { if (const auto all = offers(); i < all.size()) take (all[i]); },
                                     {}, [this, i] { return i < offers().size(); }, {}, {},
                                     [this, i] { const auto all = offers(); return i < all.size() ? nameOf (all[i]) : juce::String(); } });
    auto scale = rowOf (PortalRow::Kind::buttons, "audio.scaleTempo", {}, "Its tempo was read at half or double what it is, or nobody knows it: tap it");
    for (const auto& [id, name] : { std::pair { "clip.halfTempo", "Half" }, { "clip.doubleTempo", "Double" } })
        scale.buttons.push_back (actionButton (actions, this, id, {}, name));
    scale.buttons.push_back (actionButton (actions, this, "clip.tapTempo", {}, "Tap"));
    auto cents = every.number ("audio.fine", "Fine", "Moves the pitch in cents, hundredths of a semitone", { -49.0, 49.0 }, 1.0, 0.0,
                               [] (const Audio& c) { return (transposeOf (*c) - std::round (transposeOf (*c))) * 100.0; },
                               [] (const Audio& c, double v) { setTranspose (*c, std::round (transposeOf (*c)) + juce::jlimit (-49.0, 49.0, v) / 100.0); });
    cents.text = [] (double v) { return (v > 0.0 ? "+" : "") + juce::String (juce::roundToInt (v)) + " ct"; };
    auto clear = rowOf (PortalRow::Kind::buttons, "audio.clearMarkers", {}, "Plays it backwards, or takes every warp marker off");
    clear.buttons = { actionButton (actions, this, "clip.reverse", {}), actionButton (actions, this, "clip.clearMarkers", {}, "Clear markers") };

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
    d.now = { block ("time", "Time", { follow, tempo, offered, scale, clear }), block ("pitch", "Pitch", { asSlider (shared.transpose()), asSlider (cents), shared.sound() }) };
    d.settings = { block ("clip", "Clip", { shared.name(), shared.colour(), shared.repeat(), shared.muted(), asSlider (shared.gain()) }) };
    return d;
}
} // namespace wwd
