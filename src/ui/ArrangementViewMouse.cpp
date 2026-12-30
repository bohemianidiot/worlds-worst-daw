#include "ArrangementView.h"
#include "ArrangementViewHeaders.h"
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
void ArrangementView::mouseDown (const juce::MouseEvent& e)
{
    drag = Drag::none;
    narrowsTo = {};
    selection.dropTrackPick();
    auto& transport = edit.getTransport();

    // Right-click on the ruler or empty lane space: the grid menu, where the grid is (editing.md, 9.0).
    const auto showGridHere = [this, &e]
    {
        juce::PopupMenu menu;
        if (rulerArea().contains (e.getPosition()))   // an empty row is folded into the bar numbers: this adds its first
        {
            timeline.addRowItems (menu, te::TimePosition::fromSeconds (std::max (0.0, xToTime ((float) e.x))));
            menu.addSeparator();
            menu.addSubMenu ("Grid", gridMenu (edit));
        }
        else
            menu = gridMenu (edit);
        menu.addSeparator();
        for (const auto* id : { "time.insert", "time.delete" })
            actions.addTo (menu, id, this);
        styleMenu::show (std::move (menu));
    };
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
        curves.mouseDown (e, std::make_shared<ParameterLane> (*lane->lane), geometryOf (*lane), tools.get());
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
    if (tools.get() != Tool::pointer && ! e.mods.isPopupMenu() && tracksArea().contains (e.getPosition()))
        return pressTool (e);

    Drag mode = Drag::none;
    auto* pressed = clipAt (e.getPosition(), mode);
    if (mode == Drag::range && (e.mods.isPopupMenu() || addsToSelection (e.mods)))
        mode = Drag::move;
    if (pressed != nullptr && ! e.mods.isPopupMenu() && e.mods.isCommandDown() && e.mods.isAltDown())
    {
        edit.getUndoManager().beginNewTransaction();
        dragMouseFrom = xToTime ((float) e.x);
        return isFrozen (*pressed->getTrack()) ? sayFrozen() : beginSlip (*pressed);
    }
    if (pressed != nullptr && mode == Drag::range)   // its upper half, as the Range tool; a click still picks the clip (mouseUp)
    {
        dragClip = pressed->itemID;
        drag = Drag::range;
        dragMouseFrom = xToTime ((float) e.x);
        rangeFromY = e.y;
        selection.selectTrack (pressed->getTrack());
        return selectRangeTo (e.getPosition());
    }
    if (auto* clip = pressed)
    {
        selection.setHoldingClip (! e.mods.isPopupMenu());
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
        const auto kept = addsToSelection (e.mods) ? timelineClips() : juce::Array<te::Clip*>();
        boxKeeps.clear();
        for (auto* clip : kept)
            boxKeeps.add (clip->itemID);
        selection.selectClips (kept);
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

void ArrangementView::pressTool (const juce::MouseEvent& e)
{
    dragMouseFrom = xToTime ((float) e.x);
    dragClip = {};
    auto* track = trackAt (e.y);
    if (tools.get() == Tool::range)
    {
        drag = Drag::range;
        rangeFromY = e.y;
        if (track != nullptr)
            selection.selectTrack (track);
        return selectRangeTo (e.getPosition());
    }
    edit.getUndoManager().beginNewTransaction();
    if (tools.get() == Tool::draw)
    {
        if (track == nullptr || onClip (e.getPosition()))
            return;
        if (isFrozen (*track))
            return sayFrozen();
        if (! takesNewClips (*track))
            return say ("Draw makes empty clips on MIDI and beat tracks. Sounds come from recording, or drag them in.");
        drawnOn = track->itemID;
        drawnIn = spaceAt (*track, te::TimePosition::fromSeconds (std::max (0.0, dragMouseFrom)));
        drag = Drag::draw;   // the clip comes with the drag, or on release
        selection.selectClips ({});
        selection.selectTrack (track);
    }
    else if (tools.get() == Tool::slip || tools.get() == Tool::stretch)
    {
        const auto under = clipsAlong (e.getPosition(), e.getPosition());
        if (under.isEmpty())
            return;
        auto& hit = *under.getFirst();
        if (tools.get() == Tool::slip)
            return beginSlip (hit);
        if (isAnythingRecording (edit))   // notes played in meanwhile would share its undo step, and go when it's dragged back
            return say ("Stretch waits until the recording stops.");
        selection.selectClips ({ &hit });
        dragClip = hit.itemID;
        dragFrom = hit.getPosition();
        const auto middle = (dragFrom.getStart().inSeconds() + dragFrom.getEnd().inSeconds()) / 2.0;
        drag = dragMouseFrom < middle ? Drag::stretchStart : Drag::stretchEnd;   // the end it's nearer
    }
    else if (tools.get() == Tool::mute)
    {
        drag = Drag::mute;
        muting.reset();
        strokeTo = e.getPosition();
        muteAlong (strokeTo, strokeTo);
    }
    else if (tools.get() == Tool::erase)
    {
        drag = Drag::erase;
        strokeTo = e.getPosition();
        eraseAlong (strokeTo, strokeTo);
    }
    else if (tools.get() == Tool::split)
    {
        const auto time = snapped (te::TimePosition::fromSeconds (std::max (0.0, dragMouseFrom)));
        for (auto* clip : splitTargets (e.getPosition(), time, e.mods))
        {
            if (isFrozen (*clip->getTrack()))
            {
                sayFrozen();
                continue;
            }
            const auto both = selection.isSelected (*clip) && ! selectedTime().has_value();   // the edit cursor alone doesn't count
            for (auto* half : splitClips (juce::Array<te::Clip*> { clip }, time))
                if (both)   // a selected clip's halves are both selected
                    selection.toggleClip (*half);
        }
        repaint();
    }
}

juce::Array<te::Clip*> ArrangementView::splitTargets (juce::Point<int> p, te::TimePosition time, juce::ModifierKeys keys) const
{
    juce::Array<te::Clip*> found;
    const auto every = keys.isShiftDown() || storage.get (settings::splitEveryTrack);
    auto* under = trackAt (p.y);
    if (under == nullptr)
        return found;
    const auto all = te::getAudioTracks (edit);
    for (int i = 0; i < all.size(); ++i)
        if (trackPixels (i) > 0 && (every || all[i] == under))   // not what a folded group hides
            for (auto* clip : all[i]->getClips())
                if (const auto range = clip->getEditTimeRange(); time > range.getStart() && time < range.getEnd()
                    && (every || clipBounds (*clip, i).contains (p)))
                    found.add (clip);
    return found;
}

void ArrangementView::updateSplitHover()
{
    std::vector<juce::Rectangle<float>> lines;
    if (const auto p = getMouseXYRelative(); tools.get() == Tool::split && drag == Drag::none && isMouseOver() && tracksArea().contains (p))
    {
        const auto time = snapped (te::TimePosition::fromSeconds (std::max (0.0, xToTime ((float) p.x))));
        const auto all = te::getAudioTracks (edit);
        for (auto* clip : splitTargets (p, time, juce::ModifierKeys::getCurrentModifiersRealtime()))
        {
            if (isFrozen (*clip->getTrack()))
                continue;
            const auto r = clipBounds (*clip, all.indexOf (dynamic_cast<te::AudioTrack*> (clip->getTrack()))).getIntersection (tracksArea()).toFloat();
            lines.push_back (r.withX (timeToX (time.inSeconds())).withWidth ((float) ThemeLookAndFeel::theme (*this).line));
        }
    }
    if (std::exchange (splitLines, lines) != lines)
        repaint();
}

juce::ReferenceCountedArray<te::Clip> ArrangementView::clipsAlong (juce::Point<int> from, juce::Point<int> to)
{
    juce::ReferenceCountedArray<te::Clip> found;
    const auto all = te::getAudioTracks (edit);
    const auto seen = tracksArea();
    const juce::Line<float> way (from.toFloat(), to.toFloat());
    for (int i = 0; i < all.size(); ++i)
        for (auto* clip : all[i]->getClips())
            if (const auto r = clipBounds (*clip, i).getIntersection (seen); ! r.isEmpty() && (r.contains (to) || r.toFloat().intersects (way)))
                isFrozen (*all[i]) ? sayFrozen() : (void) found.add (clip);
    return found;
}

void ArrangementView::muteAlong (juce::Point<int> from, juce::Point<int> to)
{
    for (auto* clip : clipsAlong (from, to))
    {
        if (! muting.has_value())
            muting = ! clip->isMuted();
        clip->setMuted (*muting);
    }
    repaint();
}

void ArrangementView::beginSlip (te::Clip& clip)
{
    if (! selection.isSelected (clip) || selection.getRange().has_value())
        selection.selectClips ({ &clip });
    drag = Drag::slip;
    dragClip = clip.itemID;
    dragFrom = clip.getPosition();
    slipped = {};
    slipping.clear();
    for (auto* one : timelineClips())
        if (! isFrozen (*one->getTrack()))
            slipping.add (one);
}

void ArrangementView::slipTo (double delta)
{
    // By whole steps of the grid, counted from the clip's start.
    const auto from = snapped (dragFrom.getStart());
    const auto by = snapped (dragFrom.getStart() + te::TimeDuration::fromSeconds (std::abs (delta))) - from;
    juce::Array<te::Clip*> clips;
    for (auto* one : slipping)
        if (one->getTrack() != nullptr)   // not deleted meanwhile
            clips.add (one);
    slipped = slipped + slipClips (clips, (delta < 0.0 ? -by : by) - slipped);
}

void ArrangementView::showReadout (const juce::String& text, juce::Point<int> mouse)
{
    readout = text;
    readoutAt = mouse;
}

bool ArrangementView::onClip (juce::Point<int> p) const
{
    Drag mode = Drag::none;
    return clipAt (p, mode) != nullptr;
}

te::TimeRange ArrangementView::spaceAt (te::AudioTrack& track, te::TimePosition time) const
{
    te::TimeRange space (te::TimePosition(), te::Edit::getMaximumEditEnd());
    for (auto* clip : track.getClips())
    {
        const auto taken = clip->getEditTimeRange();
        if (taken.getEnd() <= time)
            space = { std::max (space.getStart(), taken.getEnd()), space.getEnd() };
        else if (taken.getStart() > time)
            space = { space.getStart(), std::min (space.getEnd(), taken.getStart()) };
    }
    return space;
}

void ArrangementView::drawClipTo (const juce::MouseEvent& e)
{
    const auto at = [this] (double seconds) { return snapped (te::TimePosition::fromSeconds (std::max (0.0, seconds))); };
    const auto from = at (dragMouseFrom), here = at (xToTime ((float) e.x));
    // Over what comes after, as any clip; never into the clip before, however the grid rounds.
    const te::TimeRange range (std::max (drawnIn.getStart(), std::min (from, here)), std::max (drawnIn.getStart(), std::max (from, here)));
    if (range.isEmpty() || ! e.mouseWasDraggedSinceMouseDown())
        return;
    if (auto* clip = te::findClipForID (edit, dragClip))
    {
        clip->setPosition ({ range, {} });
    }
    else if (auto* track = te::findAudioTrackForID (edit, drawnOn))
    {
        if (auto* made = addClip (*track, range))
        {
            dragClip = made->itemID;
            selection.selectClips ({ made });
        }
    }
    repaint();
}

void ArrangementView::eraseAlong (juce::Point<int> from, juce::Point<int> to)
{
    const auto gone = clipsAlong (from, to);
    for (auto* clip : gone)
        clip->removeFromParent();
    if (! gone.isEmpty())
        repaint();
}

bool ArrangementView::keyPressed (const juce::KeyPress& key)
{
    if (key != juce::KeyPress::escapeKey)
        return false;
    if (auto* learn = ControlLearn::of (edit); learn != nullptr && learn->cancelMapping())
        return true;
    tools.stopBorrowing();
    return tools.putDown();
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

void ArrangementView::selectInBox()
{
    juce::Array<te::Clip*> clips;
    const auto seen = box.getIntersection (tracksArea());   // not what's under Main's strip
    const auto tracks = te::getAudioTracks (edit);
    for (int i = 0; i < tracks.size(); ++i)
        for (auto* clip : tracks[i]->getClips())
            if (boxKeeps.contains (clip->itemID) || clipBounds (*clip, i).intersects (seen))
                clips.add (clip);
    selection.selectClips (clips);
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
    if (tools.get() != Tool::pointer && tracksArea().contains (e.getPosition()))
    {
        // Range: exactly the clip's length. The rest act on the press.
        if (auto* clip = tools.get() == Tool::range && trackAt (e.y) != nullptr ? clipAt (e.getPosition(), mode) : nullptr)
        {
            drag = Drag::none;
            selectTime (clip->getEditTimeRange(), { clip->getTrack() });
        }
        return;
    }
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

    if (drag == Drag::erase)
        return eraseAlong (std::exchange (strokeTo, e.getPosition()), e.getPosition());
    if (drag == Drag::draw)
        return drawClipTo (e);
    if (drag == Drag::mute)
        return muteAlong (std::exchange (strokeTo, e.getPosition()), e.getPosition());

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
        case Drag::slip:
        {
            if (slipped == te::TimeDuration() && e.getDistanceFromDragStart() < dragSlop)
                break;
            slipTo (delta);
            const auto beats = edit.tempoSequence.toBeats (te::TimeRange (dragFrom.getStart(), te::TimeDuration::fromSeconds (std::abs (slipped.inSeconds())))).getLength().inBeats();
            const auto amount = lengthText (edit, clip->getStartBeat().inBeats(), beats);
            showReadout (beats < 0.0005 ? amount : amount + (slipped < te::TimeDuration() ? " earlier" : " later"), e.getPosition());
            break;
        }
        case Drag::stretchStart:
        case Drag::stretchEnd:
        {
            const auto isEnd = drag == Drag::stretchEnd;
            const auto to = isEnd ? at (std::max (snap (at (end + delta)).inSeconds(), start + minLength)) : at (std::min (snap (at (start + delta)).inSeconds(), end - minLength));
            if (to == (isEnd ? dragFrom.getEnd() : dragFrom.getStart()) || std::abs (delta) * pixelsPerSecond < dragSlop)
                edit.getUndoManager().undoCurrentTransactionOnly();   // back where it was: untouched, not "stretched to the same length"
            else
                stretchClip (*clip, isEnd, to);
            auto text = lengthText (edit, clip->getStartBeat().inBeats(), clip->getLengthInBeats().inBeats());
            if (const auto* audio = dynamic_cast<te::AudioClipBase*> (clip))
                text << "  " << juce::roundToInt (playSpeed (*audio) * 100.0) << "% speed";
            showReadout (text, e.getPosition());
            break;
        }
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
        case Drag::erase:
        case Drag::draw:
        case Drag::mute:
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
    const juce::ScopeGuard letGo { [this] { selection.setHoldingClip (false); } };   // last: what it was dropped on still shows
    if (curves.mouseUp (e))
        return;
    if (const auto id = std::exchange (takesOut, {}); id.isValid() && ! e.mouseWasDraggedSinceMouseDown())
        if (auto* clip = te::findClipForID (edit, id))
            selection.toggleClip (*clip);
    if (const auto id = std::exchange (narrowsTo, {}); id.isValid() && ! e.mouseWasDraggedSinceMouseDown())
        if (auto* clip = te::findClipForID (edit, id))
            selection.selectClips ({ clip });
    if ((drag == Drag::move || (drag == Drag::range && dragClip.isValid())) && ! e.mouseWasDraggedSinceMouseDown() && ! addsToSelection (e.mods))
        if (auto* clip = te::findClipForID (edit, dragClip))   // a plain click puts the edit cursor there too
            selection.selectRange (te::TimeRange::emptyRange (snapped (te::TimePosition::fromSeconds (std::max (0.0, dragMouseFrom)))), { clip->getTrack() }, { clip });
    if (drag == Drag::move && outside.drop (timelineClips()))
        drag = Drag::none;
    // A clip dropped onto others replaces what it covers, as a new take does (same undo step as the drag).
    if (e.mouseWasDraggedSinceMouseDown() && drag == Drag::move)
    {
        if (storage.get (settings::automationFollowsClips))
            bringAutomation (movedFrom);
        for (const auto& moved : movedFrom)
        {
            if (moved.clip->getTrack() == nullptr)   // deleted meanwhile
                continue;
            overwriteUnder (*moved.clip);
            if (isBeatTrack (*moved.clip->getTrack()))
                addRowsForNotes (*moved.clip->getTrack());   // as a paste does (SongPiece.cpp)
        }
    }
    if (e.mouseWasDraggedSinceMouseDown() && (drag == Drag::trimStart || drag == Drag::trimEnd || drag == Drag::newClip || drag == Drag::draw
                                               || drag == Drag::stretchStart || drag == Drag::stretchEnd))
        if (auto* clip = te::findClipForID (edit, dragClip))
            overwriteUnder (*clip);

    if (auto* track = drag == Drag::draw && ! dragClip.isValid() ? te::findAudioTrackForID (edit, drawnOn) : nullptr)   // a click: a bar, or the space there
        if (auto* clip = addClip (*track, newClipRange (edit, te::TimePosition::fromSeconds (std::max (0.0, dragMouseFrom))).getIntersectionWith (drawnIn)))
            selection.selectClips ({ clip });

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
    slipping.clear();
    boxKeeps.clear();
    if (std::exchange (readout, {}).isNotEmpty())
        repaint();
}

void ArrangementView::mouseMove (const juce::MouseEvent& e)
{
    if (const auto* lane = rulerArea().contains (e.getPosition()) ? nullptr : laneAt (e.y))
    {
        const ParameterLane curve (*lane->lane);
        const auto geo = geometryOf (*lane);
        const auto draws = tools.get() == Tool::draw || tools.get() == Tool::erase;   // the others are the Pointer here
        setTooltip (curves.mouseMove (e, curve, geo, tools.get()));
        setMouseCursor (draws ? tools.pointer() : curves.cursorAt (curve, geo, e.getPosition()));
        return;
    }
    curves.mouseExit();
    if (! rulerArea().contains (e.getPosition()) && takeAt (e.y) != nullptr)
    {
        setMouseCursor (juce::MouseCursor::IBeamCursor);
        setTooltip ("Drag across the part to play from this take; double-click for all of it. Snaps to the grid; hold Alt for free.");
        return;
    }

    if (tools.get() != Tool::pointer && tracksArea().contains (e.getPosition()) && backAt (e.getPosition()) == nullptr)
    {
        if (std::exchange (hovered, te::EditItemID()).isValid())   // no fade handles: this tool doesn't take them
            repaint();
        auto* track = tools.get() == Tool::draw ? trackAt (e.y) : nullptr;
        const auto needsClip = tools.get() == Tool::slip || tools.get() == Tool::stretch;
        const auto refuses = needsClip ? ! onClip (e.getPosition()) : tools.get() == Tool::draw && (track == nullptr || ! takesNewClips (*track) || onClip (e.getPosition()));
        setMouseCursor (refuses ? tools.refusal() : tools.pointer());
        setTooltip (tools.item().does + ". Esc goes back to the Pointer.");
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
    setMouseCursor (clip != nullptr && e.mods.isCommandDown() && e.mods.isAltDown() ? tools.pointerOf (Tool::slip)
                    : mode == Drag::range ? tools.pointerOf (Tool::range)
                    : mode == Drag::trimStart || mode == Drag::trimEnd || mode == Drag::loopStart || mode == Drag::loopEnd
                    || mode == Drag::fadeIn || mode == Drag::fadeOut || mode == Drag::crossfade
                        ? juce::MouseCursor::LeftRightResizeCursor
                        : mode == Drag::gain ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
    setTooltip (inRuler ? "Click or drag to move the playhead. Shift-drag to set the loop; drag its ends to change it. Snaps to the grid; hold Alt for free."
              : mode == Drag::gain ? "Clip gain: drag up or down (" + commandKey() + " for fine), double-click for 0 dB."
              : mode == Drag::fadeIn || mode == Drag::fadeOut ? "Fade: drag in or out for its length, up or down for its shape. Double-click to remove it."
              : mode == Drag::crossfade ? "Crossfade: drag sideways to set its length. Double-click to remove it."
              : mode == Drag::range ? "Drag to select a stretch of time. The clip's name and its lower half move it."
              : mode == Drag::move ? "Click to select, Shift-click to add or remove, drag to move every selected clip; " + commandKey() + "+Alt-drag slips what it plays. Drag on empty space to select a stretch of time, Shift-drag to box whole clips."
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
    if (curves.isDrawing())
        return curves.wheelPen (delta, e.mods.isAltDown());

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
} // namespace wwd
