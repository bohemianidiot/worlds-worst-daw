#include "NotesView.h"
#include "NotesViewToolRow.h"
#include "DragFeel.h"
#include "GrooveShape.h"
#include "ColourMenu.h"
#include "theme/Material.h"
#include "theme/ThemeText.h"
#include "engine/AudioEngine.h"
#include "engine/Beat.h"
#include "engine/Groove.h"
#include "engine/Mixer.h"
#include "engine/Session.h"
#include "engine/Song.h"
#include "engine/Transport.h"
#include "engine/Timeline.h"
#include "theme/Elements.h"
#include <numeric>

namespace wwd
{
//==============================================================================
// Mouse and keys

void NotesView::mouseExit (const juce::MouseEvent&)
{
    laneStack->mouseExit();
    updateSplitHover();
}

double NotesView::splitBeatAt (juce::Point<int> p) const
{
    const auto flipped = juce::ModifierKeys::getCurrentModifiersRealtime().isAltDown();
    return std::max (0.0, snapTo (xToBeat ((float) p.x), tools.offGrid != flipped ? 0.0 : zoomStep()));
}

std::vector<NoteStages> NotesView::splitTargets (juce::Point<int> p, double beat, bool all) const
{
    auto from = stages;
    if (! all && tools.cuts == NoteToolOptions::Cuts::selected)
    {
        from = selectedStages();
    }
    else if (! all)   // the razor needs no aim: the note sounding there whose row is nearest (9.11 f)
    {
        std::vector<Note> playing;
        for (const auto& s : stages)
            playing.push_back (s.playing);
        const auto* nearest = soundingNearest (playing, beat, yToPitch (p.y));
        if (nearest == nullptr)
            return {};
        from = selected.contains (nearest->id) ? selectedStages() : std::vector<NoteStages> { *findNote (nearest->id) };
    }
    std::erase_if (from, [beat] (const NoteStages& s) { return beat <= s.playing.start + 1.0e-6 || beat >= s.playing.start + s.playing.length - 1.0e-6; });
    return from;
}

NoteEdit NotesView::splitEdit (const std::vector<NoteStages>& cut, double beat) const
{
    NoteEdit out;
    for (const auto& s : cut)
    {
        const auto along = (beat - s.playing.start) / s.playing.length;
        auto one = tools.pieces ? chop ({ s.adjusted }, tools.pieceLength.toBeats (timeScaleAt (beat))) : split ({ s.adjusted }, s.adjusted.start + along * s.adjusted.length);
        for (const auto& first : one.changed)
        {
            out.changed.push_back (s.written);
            out.changed.back().length *= first.length / s.adjusted.length;
        }
        out.added.insert (out.added.end(), one.added.begin(), one.added.end());
    }
    if (! tools.keepVelocity)
        for (auto& n : out.added)
            n.velocity = tools.secondVelocity;
    return out;
}

void NotesView::updateSplitHover()
{
    SplitHover now;
    const auto p = getMouseXYRelative();
    if (tool == Tool::split && source != nullptr && drag == Drag::none && isMouseOver() && gridArea().contains (p))
    {
        const auto all = cutsEvery (juce::ModifierKeys::getCurrentModifiersRealtime().isShiftDown());
        const auto beat = splitBeatAt (p);
        const auto past = (float) ThemeLookAndFeel::theme (*this).space.xs;   // a line runs a little past the notes it cuts
        const auto cut = splitTargets (p, beat, all);
        if (tools.pieces)   // a line where each piece starts, over its note
        {
            for (const auto& s : cut)
                for (const auto& n : splitEdit ({ s }, beat).added)
                    now.lines.push_back ({ s.playing.start + (n.start - s.adjusted.start) * s.playing.length / s.adjusted.length,
                                           noteBounds (s.playing).getY() - past, noteBounds (s.playing).getBottom() + past });
        }
        else if (! cut.empty())
        {
            auto top = (float) gridArea().getY(), bottom = (float) gridArea().getBottom();
            if (! all)
            {
                auto around = noteBounds (cut.front().playing);
                for (const auto& s : cut)
                    around = around.getUnion (noteBounds (s.playing));
                top = around.getY() - past;
                bottom = around.getBottom() + past;
            }
            now.lines.push_back ({ beat, top, bottom });
        }
    }
    if (! (now == splitHover))
    {
        splitHover = std::move (now);
        repaint (gridArea());
    }
}

void NotesView::mouseMove (const juce::MouseEvent& e)
{
    updateSplitHover();
    Drag mode = Drag::none;
    if (juce::String tip; laneStack->hoverEdge (e.getPosition(), tip))
    {
        setTooltip (tip);
        return;
    }
    const auto overLanes = laneStack->area().contains (e.getPosition());
    const auto stalks = laneStack->stalkLaneAt (e.getPosition());
    if (source != nullptr && tool == Tool::erase && (overLanes ? ! erasesLanes() : gridArea().contains (e.getPosition()) && ! erasesNotes()))
    {
        laneStack->mouseExit();
        setMouseCursor (juce::MouseCursor::NormalCursor);
        setTooltip (overLanes ? "Erase takes notes only (Properties, Erase tool)." : "Erase takes the lanes only (Properties, Erase tool).");
        return;
    }
    if (source != nullptr && overLanes && ! stalks.has_value() && spanEdgeAt (e.getPosition()) == Drag::none)
    {
        setTooltip (laneStack->mouseMove (e, lanePress()));
        return;
    }
    laneStack->mouseExit();
    if (playheadAt (e.getPosition()))
    {
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
        setTooltip ("The playhead's handle: drag it along the ruler, it snaps to the grid, the clip's start and bar 1 (Alt for free). A click in the ruler moves it too.");
        return;
    }
    if (spanEdgeAt (e.getPosition()) != Drag::none)
    {
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
        setTooltip ("Drag to stretch the selected notes in time; the other side holds still. Snaps to the grid; hold Alt for free.");
        return;
    }
    if (auto onLine = false; tool == Tool::line && gridArea().contains (e.getPosition()))
    {
        if (const auto* n = lineTarget (e.getPosition(), onLine); n != nullptr && (onLine || ! n->adjusted.line.empty()))
        {
            const auto lane = laneOf (n->adjusted.id);
            const auto geo = lineGeometry (*n);
            const auto tip = lines.mouseMove (e, *lane, geo);
            setMouseCursor (onLine ? lines.cursorAt (*lane, geo, e.getPosition()) : pointerFor (tool));
            setTooltip (onLine ? tip : "Press and drag to add a point to this note's line.");
            return;
        }
        lines.mouseExit();
    }
    if (gridArea().contains (e.getPosition()) && tool != Tool::pointer && ! (tool == Tool::draw && noteAt (e.getPosition(), mode) != nullptr))
    {
        // Each tool's own pointer, drawn from the theme (9.10 f).
        setMouseCursor (pointerFor (tool));
        for (const auto& info : toolList)
            if (info.tool == tool)
                setTooltip (findAction (info.action)->description + (tool == Tool::draw ? " (drag to set its length)" : "")
                            + ". Esc goes back to the Pointer.");
        return;
    }
    if (const auto* n = gridArea().contains (e.getPosition()) ? noteAt (e.getPosition(), mode) : nullptr)
    {
        setMouseCursor (mode == Drag::move ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::LeftRightResizeCursor);
        const auto plays = playsText (*n);
        setTooltip (rowName (n->written.pitch) + "  velocity " + juce::String (n->written.velocity) + (plays.isNotEmpty() ? ", " + plays : juce::String()) + (n->written.muted ? "  (muted)" : "")
                    + ". Drag to move, drag an end to resize; Delete removes the selected.");
        return;
    }
    if (const auto edge = clipEdgeAt (e.getPosition()); edge != Drag::none)
    {
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
        setTooltip (juce::String ("The clip's ") + (edge == Drag::clipStart ? "start" : "end")
                    + ": drag to trim or extend it, as in the arrangement (its notes stay put). Notes outside it don't play; Crop to clip deletes them.");
        return;
    }
    if (const auto brace = braceDragAt (e.getPosition()); brace != Drag::none)
    {
        setMouseCursor (brace == Drag::loopMove ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::LeftRightResizeCursor);
        setTooltip ("The clip's loop: it repeats to the clip's end. Drag it to move it, drag an end to change it.");
        return;
    }
    setMouseCursor (juce::MouseCursor::NormalCursor);
    if (gridArea().contains (e.getPosition()))
        setTooltip (rowName (yToPitch (e.y)) + ". Double-click to draw a note; drag to select (Shift adds); right-click for what you can do with the selection.");
    else if (keysArea().contains (e.getPosition()))
        setTooltip (rowName (yToPitch (e.y)) + ". Click to hear it.");
    else if (stalks.has_value())
    {
        if (tool == Tool::draw || tool == Tool::erase)
            setMouseCursor (pointerFor (tool));
        setTooltip (juce::String (*stalks == lanes::velocity ? "Velocity" : "Release: how fast each note is let go (most instruments ignore it)")
                    + ": drag a note's stalk up or down, or drag across to draw a line. Right-click to reset it.");
    }
    else if (rulerArea().contains (e.getPosition()))
        setTooltip ("Click to move the playhead; drag to select bars, with notes played a little early (its edges stretch, Duplicate repeats it).");
    else
        setTooltip ({});
}

void NotesView::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    drag = Drag::none;
    preview.clear();
    adding.clear();
    erasing.clear();
    box = {};
    movedBeats = 0.0;
    dragFrom = e.getPosition();
    const auto p = e.getPosition();
    if (! e.mods.isPopupMenu() && laneStack->pressEdge (e))
        return;
    if (! gridArea().contains (p))   // a line's points are one selection, anything outside the notes another
        clearLine();
    const auto stalks = laneStack->stalkLaneAt (p);
    if (e.mods.isPopupMenu() && rulerArea().contains (p))
    {
        styleMenu::show (gridMenu (edit));
        return;
    }
    if (source == nullptr)
        return;
    if (e.mods.isPopupMenu() && stalks.has_value())
        return laneStack->showStalkMenu (*stalks);
    if (e.mods.isPopupMenu() && ! gridArea().contains (p) && ! laneStack->area().contains (p))
        return;
    if (keysArea().contains (p))
    {
        drag = Drag::keys;
        hearKey (yToPitch (e.y));
        return;
    }
    if (! e.mods.isPopupMenu() && playheadAt (p))
    {
        drag = Drag::playhead;
        dragPlayheadTo (xToBeat ((float) p.x), e.mods.isAltDown());
        return;
    }
    if (const auto brace = braceDragAt (p); brace != Drag::none)
    {
        begin();   // the whole drag is one undo step
        drag = brace;
        loopFrom = source->loop();
        return;
    }
    if (const auto edge = clipEdgeAt (p); edge != Drag::none && spanEdgeAt (p) == Drag::none)
    {
        begin();   // the whole drag is one undo step
        drag = edge;
        if (auto* edited = dynamic_cast<ClipNotes*> (source.get()))
            clipFrom = edited->getClip().getPosition();
        return;
    }
    if (const auto edge = e.mods.isPopupMenu() ? Drag::none : spanEdgeAt (p); edge != Drag::none)
    {
        // A stretch handle scales the selected notes in time, holding the other side.
        drag = edge;
        stretchPinned = pin.holds (selected, shownKey);
        pinFrom = snapshot();
        dragged = selectedStages();
        return;
    }

    Drag mode = Drag::none;
    const auto* hit = gridArea().contains (p) ? noteAt (p, mode) : nullptr;
    const auto inTime = span().wholeTime && spanZone().contains (p.toFloat());
    if (span().wholeTime && ! inTime && ! (e.mods.isPopupMenu() && hit == nullptr))   // a press outside a time selection clears it
    {
        selected.clear();
        clearSpan();
    }

    if (laneStack->area().contains (p) && ! stalks.has_value())   // a controller lane: the tool decides (curve gestures, Draw's pen, Erase)
    {
        if (tool == Tool::erase && ! erasesLanes() && ! e.mods.isPopupMenu())
            return;
        selected.clear();   // points are one selection, notes another
        clearSpan();
        laneStack->mouseDown (e, lanePress());
        repaint();
        return;
    }
    laneStack->clearSelection();   // anywhere else: points are one selection, notes another
    if (rulerArea().contains (p))
    {
        drag = Drag::ruler;   // a click moves the playhead; a drag makes a time selection
        return;
    }
    if (stalks.has_value())
    {
        stalkKind = *stalks;
        if (tool == Tool::draw)   // the pen's shape sets the stalks it crosses
        {
            const auto inner = stalkArea().toFloat();
            const auto beat = std::max (0.0, xToBeat ((float) e.x));
            dragged = stages;
            penSeed = juce::Time::currentTimeMillis();
            velocityPath = { { e.mods.isAltDown() ? beat : snap (beat), juce::jlimit (0.0f, 1.0f, (inner.getBottom() - (float) e.y) / inner.getHeight()), 0.0f, false } };
            drag = Drag::velocityDraw;
            return;
        }
        if (tool == Tool::erase)
        {
            if (! erasesLanes())
                return;
            dragged = stages;
            drag = Drag::velocityErase;
            return;
        }
        // The stalk nearest the mouse, if one is close: drag it (and the selection, if it's selected).
        const NoteStages* nearest = nullptr;
        const auto away = [&] (const NoteStages& s) { return std::abs (beatToX (s.playing.start) - (float) e.x); };
        for (const auto& s : stages)
            if (away (s) <= (float) ThemeLookAndFeel::theme (*this).size.edgeGrab && (nearest == nullptr || away (s) < away (*nearest)))
                nearest = &s;
        if (nearest != nullptr)
        {
            // A press on a stalk selects its note, as a press on the note does; a selected one drags with the selection.
            anchor = nearest->written;
            pressNote (anchor.id, e.mods);
            dragged = selectedStages();
            drag = Drag::velocity;
            repaint();
        }
        else
        {
            dragged = stages;
            drag = Drag::velocityLine;
        }
        return;
    }
    if (! gridArea().contains (p))
        return;
    if (tool == Tool::line && pressLine (e))
        return;

    if (e.mods.isPopupMenu())
    {
        // Right-click: the panel menu, about the note under the mouse (it joins nothing: it becomes the selection).
        if (hit != nullptr && ! selected.contains (hit->adjusted.id))
            selected = { hit->adjusted.id };
        repaint();
        showMenu();
        return;
    }

    switch (tool)
    {
        case Tool::split:
            drag = Drag::split;
            splitBeat = splitBeatAt (p);
            return;
        case Tool::erase:
            if (! erasesNotes())
                return;
            drag = Drag::erase;
            if (hit != nullptr)
                erasing.insert (hit->adjusted.id);
            repaint();
            return;
        case Tool::draw:
            if (hit != nullptr && ! e.mods.isCommandDown())
                break;   // over a note the Pencil still grabs it (Pro Tools)
            if (hit == nullptr)
            {
                if (e.mods.isCommandDown() && tools.paintRuns)
                {
                    penSeed = juce::Time::currentTimeMillis();
                    drag = Drag::paint;   // a run, one note per grid step (FL's Paint)
                    mouseDrag (e);
                }
                else
                {
                    drawNote (e);
                }
                return;
            }
            break;
        case Tool::line:   // empty grid: a box over notes
        case Tool::pointer:
            break;
    }

    if (e.getNumberOfClicks() == 2 && hit == nullptr && tool == Tool::pointer)
    {
        drawNote (e);   // ghosts included: they're behind the grid, not in its way (playtest 2026-12-11)
        return;
    }

    if (hit == nullptr)
    {
        if (inTime)
        {
            // Inside a time selection: drag its notes, and the span (and its points) go with them.
            anchor = { 0, span().start, 0.0, yToPitch (e.y), defaultVelocity };
            pinFrom = snapshot();
            dragged = selectedStages();
            drag = Drag::move;
            return;
        }
        // Empty grid: a drag boxes notes (Shift adds to the selection); a click without a drag selects none.
        drag = Drag::box;
        boxKeeps = addsToSelection (e.mods) ? selected : std::set<NoteId>();
        selected = boxKeeps;
        repaint();
        return;
    }

    anchor = hit->written;
    pressNote (anchor.id, e.mods);
    dragged = selectedStages();
    pinFrom = snapshot();
    drag = mode;
    lastVelocity = anchor.velocity;
    if (mode == Drag::move && tools.hearMoves)
        audition (hit->playing.pitch, hit->playing.velocity);
    repaint();
}

void NotesView::pressNote (NoteId id, const juce::ModifierKeys& mods)
{
    const auto adds = addsToSelection (mods);
    takesOut = adds && selected.contains (id) ? id : 0;
    if (adds)
        selected.insert (id);
    else if (! selected.contains (id))   // a note outside the selection becomes it
        selected = { id };
}

void NotesView::drawNote (const juce::MouseEvent& e)
{
    // Draw a note there, its length and velocity by the Draw tool's options; keep dragging to stretch it.
    penSeed = juce::Time::currentTimeMillis();
    const auto start = std::max (0.0, snap (xToBeat ((float) e.x), true));
    Note n { 0, start, newNoteLength (start), drawnPitch (e.y), newNoteVelocity() };
    if (! source->pitches().contains (n.pitch))
        return;
    begin();
    n.id = source->add (n);
    refresh();   // the new note is in `stages` before the drag stretches it
    selected = { n.id };
    anchor = n;
    dragged = selectedStages();
    drawnLength = n.length;
    drag = Drag::draw;
    lastVelocity = n.velocity;
    audition (n.pitch, n.velocity);
}

void NotesView::mouseDrag (const juce::MouseEvent& e)
{
    if (source == nullptr || laneStack->mouseDrag (e) || lines.mouseDrag (e))
        return;
    const auto dx = xToBeat ((float) e.x) - xToBeat ((float) dragFrom.x);

    switch (drag)
    {
        case Drag::keys:
            if (const auto pitch = yToPitch (e.y); pitch != lastAuditioned)
                hearKey (pitch);
            return;

        case Drag::playhead:
            dragPlayheadTo (xToBeat ((float) e.x), e.mods.isAltDown());
            return;

        case Drag::ruler:
            if (e.getDistanceFromDragStart() > clickSlop)   // a time selection: every row, and the lanes' points
            {
                const auto a = std::max (0.0, snap (xToBeat ((float) dragFrom.x))), b = std::max (0.0, snap (xToBeat ((float) e.x)));
                selectTime ({ std::min (a, b), std::max (a, b), true });
            }
            return;

        case Drag::loopMove:
        case Drag::loopStart:
        case Drag::loopEnd:
        {
            // Snapped, at least a grid step (or a 64th) long.
            const auto shortest = minLength();
            auto loop = loopFrom;
            if (drag == Drag::loopMove)
                loop = loop.movedToStartAt (std::max (0.0, snap (loopFrom.getStart() + dx)));
            else if (drag == Drag::loopStart)
                loop = loop.withStart (juce::jlimit (0.0, loopFrom.getEnd() - shortest, snap (loopFrom.getStart() + dx)));
            else
                loop = loop.withEnd (std::max (loopFrom.getStart() + shortest, snap (loopFrom.getEnd() + dx)));
            if (loop != source->loop())
                source->setLoop (loop);
            return;
        }

        case Drag::clipStart:
        case Drag::clipEnd:
        {
            // The clip's start or end, as the arrangement trims it: its notes stay where they are in the song.
            auto* edited = dynamic_cast<ClipNotes*> (source.get());
            if (edited == nullptr)
                return;
            auto& clip = edited->getClip();
            const auto offset = source->songOffset();
            auto& tempo = edit.tempoSequence;
            const auto at = [&] (double beat) { return tempo.toTime (te::BeatPosition::fromBeats (beat + offset)); };
            const auto was = drag == Drag::clipEnd ? clipFrom.getEnd() : clipFrom.getStart();
            const auto to = at (snap (tempo.toBeats (was).inBeats() - offset + dx));
            const auto shortest = at (minLength()) - at (0.0);
            if (drag == Drag::clipEnd)
                moveEnd (clip, to, shortest);
            else
                clip.setStart (te::TimePosition::fromSeconds (trimmedStart (to.inSeconds(), clipFrom, shortest.inSeconds())), true, false);
            return;
        }

        case Drag::move:
        {
            auto beats = snap (anchor.start + dx) - anchor.start;
            auto semitones = yToPitch (e.y) - yToPitch (dragFrom.y);
            if (e.mods.isShiftDown())   // locks whichever way the drag has gone less (automation points' rule)
            {
                if (std::abs (e.x - dragFrom.x) >= std::abs (e.y - dragFrom.y))
                    semitones = 0;
                else
                    beats = 0.0;
            }
            preview = wwd::moved (writtenOf (dragged), beats, semitones, source->pitches());
            if (semitones != 0)
                preview = onScale (std::move (preview), 0);
            if (preview.empty())   // a time selection with no notes: it moves alone
            {
                movedBeats = std::max (beats, -pinFrom.span.start);
                break;
            }
            movedBeats = preview.front().start - dragged.front().written.start;
            break;
        }

        case Drag::paint:
        {
            const auto from = std::max (0.0, snap (xToBeat ((float) dragFrom.x), true));
            const auto step = tools.penStepBeats (valueStep());
            const auto length = tools.newLength == NoteToolOptions::Length::lastDrawn && lastLength <= 0.0 ? step : newNoteLength (from);
            adding = wwd::paint (from, std::max (from, xToBeat ((float) e.x)), step, length, drawnPitch (dragFrom.y), defaultVelocity);
            for (size_t i = 0; i < adding.size(); ++i)
                adding[i].velocity = newNoteVelocity ((int) i);
            if (adding.front().pitch != lastAuditioned)
                audition (adding.front().pitch);
            break;
        }

        case Drag::line:   // the note's line gets a point where it was pressed, which goes with the mouse
            if (const auto* n = findNote (lineNote); n != nullptr && e.getDistanceFromDragStart() > clickSlop)
            {
                drag = Drag::none;
                lines.drawPoint (e.withNewPosition (dragFrom), laneOf (lineNote), lineGeometry (*n));
                refresh();
                lines.mouseDrag (e);
            }
            return;

        case Drag::split:   // one way to cut: a click (9.11 f, playtest 3)
            break;

        case Drag::erase:
        {
            Drag mode = Drag::none;
            if (const auto* n = noteAt (e.getPosition(), mode); n != nullptr && (! tools.onePitch || n->playing.pitch == yToPitch (dragFrom.y)))
                erasing.insert (n->adjusted.id);
            break;
        }

        case Drag::spanStart:
        case Drag::spanEnd:
        {
            // Stretch: the selected notes scale in time, holding the other side (Logic's time handles).
            const auto from = pinFrom.span;
            auto to = from;
            if (drag == Drag::spanEnd)
                to.end = std::max (to.start + minLength(), snap (from.end + dx));
            else
                to.start = juce::jlimit (0.0, to.end - minLength(), snap (from.start + dx));
            pin = { to, selected, shownKey };
            preview = stretchSpan (writtenOf (dragged), from, to).changed;
            break;
        }

        case Drag::draw:
            // A note being drawn: once the mouse moves, its end follows it, longer or shorter (the wheel steps it too).
            if (std::abs (e.getDistanceFromDragStartX()) > clickSlop)
                drawnLength = std::max (minLength(), snap (xToBeat ((float) e.x)) - anchor.start);
            preview = writtenOf (dragged);
            for (auto& n : preview)
                n.length = drawnLength;
            break;

        case Drag::resizeEnd:
        {
            const auto minLen = minLength();
            const auto end = snap (anchor.start + anchor.length + dx);
            const auto delta = std::max (end, anchor.start + minLen) - (anchor.start + anchor.length);
            preview = writtenOf (dragged);
            for (auto& n : preview)
                n.length = std::max (minLen, n.length + delta);
            break;
        }

        case Drag::resizeStart:
        {
            const auto minLen = minLength();
            const auto delta = std::min (snap (anchor.start + dx), anchor.start + anchor.length - minLen) - anchor.start;
            preview = writtenOf (dragged);
            for (auto& n : preview)
            {
                const auto end = n.start + n.length;
                n.start = std::clamp (n.start + delta, 0.0, end - minLen);
                n.length = end - n.start;
            }
            break;
        }

        case Drag::box:
        {
            box = juce::Rectangle<int> (dragFrom, e.getPosition()).getIntersection (gridArea());
            selected = boxKeeps;
            for (const auto& s : stages)
                if (noteBounds (s.playing).intersects (box.toFloat()))
                    selected.insert (s.adjusted.id);
            break;
        }

        case Drag::velocity:
        {
            const auto inner = stalkArea().toFloat();
            const auto fine = e.mods.isCommandDown() ? fineDrag : 1.0f;
            const auto delta = juce::roundToInt ((float) (dragFrom.y - e.y) * fine * 127.0f / inner.getHeight());
            preview.clear();
            for (const auto& s : dragged)
                preview.push_back (playingAt (s, stalkKind, laneValueOf (s.playing, stalkKind) + delta));
            break;
        }

        case Drag::velocityDraw:
        {
            // The pen's points from the press to here (the shapes end on the grid); each note they span takes their
            // value at its start.
            const auto inner = stalkArea().toFloat();
            velocityPath.push_back ({ std::max (0.0, xToBeat ((float) e.x)), juce::jlimit (0.0f, 1.0f, (inner.getBottom() - (float) e.y) / inner.getHeight()), 0.0f, false });
            auto path = velocityPath;
            if (tools.pen != PenShape::free && ! e.mods.isAltDown())
                path.back().time = std::max (0.0, snap (path.back().time));
            const auto drawn = penPoints (tools.pen, path, tools.penStepBeats (valueStep()), penSeed);
            preview.clear();
            if (drawn.empty())
                break;
            for (const auto& s : dragged)
                if (const auto at = s.playing.start; at >= drawn.front().time - 1.0e-9 && at <= drawn.back().time + 1.0e-9)
                    preview.push_back (playingAt (s, stalkKind, juce::jlimit (1, 127, juce::roundToInt (wwd::valueAt (drawn, at) * 127.0f))));
            break;
        }

        case Drag::velocityErase:   // Erase: stalks under the drag go back to the default velocity
        case Drag::velocityLine:
        {
            // Every note whose stalk the line crosses takes the line's value there.
            const auto inner = stalkArea().toFloat();
            const auto valueAt = [&] (float y) { return juce::jlimit (1, 127, juce::roundToInt ((inner.getBottom() - y) / inner.getHeight() * 127.0f)); };
            const auto x1 = (float) std::min (dragFrom.x, e.x), x2 = (float) std::max (dragFrom.x, e.x);
            preview.clear();
            for (const auto& s : dragged)
            {
                const auto x = beatToX (s.playing.start);
                if (x < x1 || x > x2)
                    continue;
                const auto t = x2 > x1 ? (x - (float) dragFrom.x) / (float) (e.x - dragFrom.x) : 0.0f;
                preview.push_back (playingAt (s, stalkKind, drag == Drag::velocityErase ? stalkDefault (stalkKind) : valueAt ((float) dragFrom.y + t * (float) (e.y - dragFrom.y))));
            }
            break;
        }

        case Drag::none:
            return;
    }
    stage();
    if (const auto* n = drag == Drag::move ? findNote (anchor.id) : nullptr; n != nullptr && n->playing.pitch != lastAuditioned && tools.hearMoves)
        audition (n->playing.pitch, n->playing.velocity);
    portal->refresh();   // its fields follow
    repaint();
}

void NotesView::mouseUp (const juce::MouseEvent& e)
{
    if (lines.mouseUp (e))
    {
        refresh();
        return;
    }
    if (laneStack->mouseUp (e))
    {
        repaint();
        return;
    }
    const auto out = std::exchange (takesOut, 0);
    if (out != 0 && ! e.mouseWasDraggedSinceMouseDown())
    {
        selected.erase (out);
    }
    else if (source != nullptr)
    {
        const auto clicked = e.getDistanceFromDragStart() <= clickSlop;
        if ((drag == Drag::ruler || drag == Drag::clipStart || drag == Drag::clipEnd) && clicked)
            dragPlayheadTo (xToBeat ((float) dragFrom.x), e.mods.isAltDown());   // a click in the ruler moves the playhead; one on the grid never does
        else if (drag == Drag::paint && ! adding.empty())
        {
            begin();
            selected.clear();
            for (const auto& n : adding)
                selected.insert (source->add (n));
        }
        else if (drag == Drag::erase && ! erasing.empty())
        {
            begin();
            source->remove ({ erasing.begin(), erasing.end() });
        }
        else if (drag == Drag::spanStart || drag == Drag::spanEnd)
        {
            // Stretch: the notes, and a time selection's points, scale in time as one undo step with the span.
            const auto to = pin.span, from = pinFrom.span;
            pin = stretchPinned ? pinFrom : SpanPin {};   // as it was: a derived span stays derived
            if (! (to == from))
            {
                begin();
                saveWritten (preview);
                if (auto* clip = controllerClip(); clip != nullptr && to.wholeTime)
                    stretchControllers (*clip, { from.start, from.end }, { to.start, to.end });
                pinSpan (to, &pinFrom);
            }
        }
        else if (drag == Drag::move && dragged.empty() && movedBeats != 0.0 && pin.holds (selected, shownKey))
        {
            // A time selection with no notes, moved: its points go with it.
            begin();
            moveTimePoints (pin.span, movedBeats);
            pinSpan (pin.span.movedBy (movedBeats), &pinFrom);
        }
        else if ((drag == Drag::clipStart || drag == Drag::clipEnd) && ! clicked)
        {
            // A trim that reaches a neighbour cuts it back, as the arrangement's trims do (same undo step).
            if (auto* edited = dynamic_cast<ClipNotes*> (source.get()))
                overwriteUnder (edited->getClip());
        }
        else if (drag == Drag::split)
        {
            // A click cuts the note nearest the pointer's row that sounds there (and, if it's selected, every selected
            // note under that time); Shift cuts every note at that point (9.11 f). A drag cuts nothing.
            if (clicked)
            {
                if (const auto cut = splitEdit (splitTargets (dragFrom, splitBeat, cutsEvery (e.mods.isShiftDown())), splitBeat); ! cut.empty())
                {
                    begin();
                    saveWritten (cut.changed);
                    wwd::apply (*source, { {}, cut.added, {} });
                }
            }
        }
        else if (! preview.empty() && preview != writtenOf (dragged))
        {
            if (drag != Drag::draw)   // a drawn note's stretch joins the step that drew it
                begin();
            const auto pinned = drag == Drag::move && pin.holds (selected, shownKey);
            saveWritten (preview);
            if (drag == Drag::draw || drag == Drag::resizeEnd || drag == Drag::resizeStart)
                for (const auto& n : preview)
                    if (n.id == anchor.id)
                        lastLength = n.length;
            for (const auto& n : preview)
                if (n.id == anchor.id)
                    lastVelocity = n.velocity;
            if (pinned)   // a pinned span goes with its notes (a time selection's points too)
            {
                moveTimePoints (pin.span, movedBeats);
                pinSpan (pin.span.movedBy (movedBeats), &pinFrom);
            }
        }
        else if (drag == Drag::draw)
        {
            lastLength = anchor.length;
        }
        else if (drag == Drag::move && preview.empty() && anchor.id != 0 && ! addsToSelection (e.mods))   // a click on one of several selected: it alone
        {
            selected = { anchor.id };
        }
    }
    drag = Drag::none;
    preview.clear();
    adding.clear();
    erasing.clear();
    box = {};
    refresh();
}

void NotesView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (source == nullptr)
        return;
    const auto delta = wheel.deltaY != 0.0f ? wheel.deltaY : wheel.deltaX;
    // While drawing in a lane, the wheel shapes the pen's step (a drawn note's length follows the mouse only).
    if (drag == Drag::velocityDraw || laneStack->isDrawing())
    {
        laneStack->wheelPen (delta, e.mods.isAltDown());
        toolsChanged();
        if (drag == Drag::velocityDraw)
            mouseDrag (e.withNewPosition (e.getPosition()));
        return;
    }
    // Over a lane's header while something is dragged: nothing (a lane resizing under a drag would move what's dragged).
    if (laneStack->headerArea().contains (e.getPosition()) && (drag != Drag::none || laneStack->isDragging()))
        return;
    const auto sideways = scrollDirection.isSideways (e.eventTime.toMilliseconds(), wheel.deltaX, wheel.deltaY) || e.mods.isShiftDown();
    if ((! sideways || e.mods.isAltDown()) && laneStack->mouseWheelMove (e, wheel))
        return;
    if ((e.mods.isCommandDown() && e.mods.isShiftDown()) || e.mods.isAltDown())
    {
        // Row height around the pitch under the mouse (Ctrl+Shift or Alt).
        const auto pitch = yToPitch (e.y);
        const auto before = pitchToY (pitch);
        rowZoom = juce::jlimit (0.5, 4.0, rowZoom * std::pow (1.5, delta));
        scrollY += (int) (pitchToY (pitch) - before);
    }
    else if (e.mods.isCommandDown())
    {
        // Time around the mouse.
        const auto beat = xToBeat ((float) e.x);
        pixelsPerBeat = juce::jlimit (4.0, 2000.0, pixelsPerBeat * std::pow (1.5, delta));
        viewStart = beat - (e.x - gridArea().getX()) / pixelsPerBeat;
        followHeld = true;
    }
    else if (sideways)
    {
        const auto along = std::abs (wheel.deltaX) > std::abs (wheel.deltaY) ? wheel.deltaX : wheel.deltaY;   // Shift turns some wheels sideways
        viewStart = std::max (source->range().getStart() - 4.0, viewStart - along * 200.0 / pixelsPerBeat);
        followHeld = true;
    }
    else
    {
        scrollY -= juce::roundToInt (wheel.deltaY * 10.0f * (float) rowHeight());
    }
    clampScroll();
    repaint();
}

bool NotesView::keyPressed (const juce::KeyPress& key)
{
    if (dock.isDragging() && key == juce::KeyPress::escapeKey)   // a part stays where it was
    {
        dock.cancel();
        return true;
    }
    if (key == juce::KeyPress::escapeKey && laneStack->cancelMove())
    {
        return true;
    }
    if (auto* learn = key == juce::KeyPress::escapeKey ? ControlLearn::of (edit) : nullptr; learn != nullptr && learn->cancelMapping())
        return true;
    if (key == juce::KeyPress::escapeKey && source != nullptr)
    {
        // Esc: clears the selection, else goes back to the Pointer.
        borrow = {};
        if (! linePoints.isEmpty())
        {
            clearLine();
            repaint();
            return true;
        }
        if (! span().isEmpty())
        {
            clearSpan();
            selected.clear();
            refresh();   // Properties says what's selected
            return true;
        }
        if (tool != Tool::pointer)
        {
            setTool (Tool::pointer);
            return true;
        }
        return false;
    }
    if (source == nullptr || selected.empty())
        return false;
    const auto octave = key.getModifiers().isShiftDown() ? 12 : 1;
    const auto step = std::max (gridStep(), minLength());
    if (key.getKeyCode() == juce::KeyPress::upKey)    { moveSelection (0.0, octave); return true; }
    if (key.getKeyCode() == juce::KeyPress::downKey)  { moveSelection (0.0, -octave); return true; }
    if (key.getKeyCode() == juce::KeyPress::rightKey) { moveSelection (step, 0); return true; }
    if (key.getKeyCode() == juce::KeyPress::leftKey)  { moveSelection (-step, 0); return true; }
    return false;
}
} // namespace wwd
