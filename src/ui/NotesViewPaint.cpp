#include "NotesView.h"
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
std::vector<const NoteStages*> NotesView::marks (bool inLane) const
{
    constexpr auto shows = 2.0;   // pixels: less than this isn't seen as moved
    const auto wanted = setting (settings::notesWritten);
    if (wanted == WrittenNotes::off)
        return {};
    const auto laneHeight = (float) laneStack->areaOf (lanes::velocity).getHeight();
    const auto view = gridArea().toFloat();
    std::vector<const NoteStages*> all, near;
    for (const auto& s : stages)
    {
        const auto& w = s.written;
        const auto& p = s.playing;
        const auto moved = inLane ? (float) std::abs (w.velocity - p.velocity) * laneHeight / 127.0f >= shows
                                  : w.pitch != p.pitch || std::abs (w.start - p.start) * pixelsPerBeat >= shows
                                        || std::abs (w.start + w.length - p.start - p.length) * pixelsPerBeat >= shows;
        if (! moved || isErasing (s))
            continue;
        const auto at = noteBounds (inLane ? p : w);
        if (inLane ? at.getX() < view.getX() || at.getX() > view.getRight() : ! at.intersects (view))
            continue;
        all.push_back (&s);
        if (selected.contains (w.id) || litNotes.contains (w.id))
            near.push_back (&s);
    }
    return wanted == WrittenNotes::selected || all.size() > mostMarks ? near : all;
}

const char* NotesView::elementAt (juce::Point<int> p) const
{
    if (const auto* lanes = laneStack->elementAt (p))
        return lanes;
    if (keysArea().contains (p))
        return "arrangement/notes/keys";
    if (rulerArea().contains (p))
        return "arrangement/ruler";
    if (spanEdgeAt (p) != Drag::none)   // the selection box's outline and stretch tabs
        return "arrangement/notes/range";
    Drag mode = Drag::none;
    if (auto onLine = false; toolSet.get() == Tool::line && gridArea().contains (p) && lineTarget (p, onLine) != nullptr && onLine)
        return "arrangement/notes/pitchLine";
    if (gridArea().contains (p))
        return noteAt (p, mode) != nullptr ? "arrangement/notes/note" : "arrangement/grid";
    return nullptr;
}

void NotesView::paint (juce::Graphics& g)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto lw = (float) t.line;
    if (source == nullptr)
        return;

    g.excludeClipRegion (laneStack->addRowArea());   // the grid lines and playhead run through the lanes, not their last row
    const auto grid = gridArea();
    const auto ruler = rulerArea();
    const auto keys = keysArea();
    const auto time = timeArea();
    const auto offset = source->songOffset();
    auto& tempo = edit.tempoSequence;

    // Rows: the lane, black keys shaded, a stronger line under every B (between octaves).
    g.setColour (t.roles.trackLane);
    g.fillRect (grid);
    laneStack->paintWells (g);   // under the grid lines, which run down through every lane
    const auto top = (float) ruler.getBottom(), bottom = (float) time.getBottom();   // the notes and the lanes, whichever is above
    const auto rowH = rowHeight();
    const auto settings = notesSettingsOf (edit);
    const auto lanes = namedLanes();
    {
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (grid);
        for (int pitch = yToPitch (grid.getBottom()); pitch <= yToPitch (grid.getY()); ++pitch)
        {
            if (! hasRow (pitch))   // folded to the scale
                continue;
            const auto y = pitchToY (pitch);
            const auto row = juce::Rectangle<float> ((float) grid.getX(), y, (float) grid.getWidth(), (float) rowH);
            if (lanes ? (highestPitch() - pitch) % 2 == 1 : isBlackKey (pitch))   // a beat clip's lanes: every other one shaded
            {
                g.setColour (t.roles.notesRowBlack);
                g.fillRect (row);
            }
            if (! lanes && settings.highlightScale && inScale (pitch, settings.scaleRoot, settings.scale))   // the song's scale, its root stronger (8.2)
            {
                g.setColour ((pitch - settings.scaleRoot) % 12 == 0 ? t.roles.notesRowRoot : t.roles.notesRowScale);
                g.fillRect (row);
            }
            g.setColour (! lanes && pitch % 12 == 0 ? t.roles.gridBar : t.roles.grid);
            g.fillRect ((float) grid.getX(), y + (float) rowH - lw, (float) grid.getWidth(), lw);
        }
    }

    // Grid lines and bar lines, counted in the song's beats; bar numbers in the ruler.
    paintRuler (g, *this, t, ruler.toFloat(), "arrangement/ruler");
    const auto gridLines = t.partsOf ("arrangement/grid").gridLines;
    const auto fromBeat = viewStart, toBeat = xToBeat ((float) time.getRight());
    if (const auto step = gridStep(); gridLines >= 2 && step > 0.0 && step * pixelsPerBeat >= t.size.gridStep)
    {
        g.setColour (t.roles.grid);   // counted from each bar's start, as snapping is
        for (auto b : gridLinesInBars (tempo, fromBeat + offset, toBeat + offset, step))
            g.fillRect (beatToX (b - offset), top, lw, bottom - top);
    }
    {
        const auto barOf = [&] (double beat) { return tempo.toBarsAndBeats (tempo.toTime (te::BeatPosition::fromBeats (beat + offset))).bars; };
        const auto beatOfBar = [&] (int bar)
        {
            te::tempo::BarsAndBeats bb;
            bb.bars = bar;
            return tempo.toBeats (tempo.toTime (bb)).inBeats() - offset;
        };
        int every = 1;
        while (every * (beatOfBar (barOf (fromBeat) + 1) - beatOfBar (barOf (fromBeat))) * pixelsPerBeat < t.size.rulerStep)
            every *= 2;
        for (int bar = barOf (fromBeat); beatOfBar (bar) < toBeat; ++bar)
        {
            const auto x = beatToX (beatOfBar (bar));
            if (x < (float) ruler.getX())   // the first bar can start before the view
                continue;
            if (gridLines >= 1)
            {
                g.setColour (t.roles.gridBar);
                g.fillRect (x, top, lw, bottom - top);
            }
            if (bar % every == 0)
            {
                g.setColour (t.roles.textMuted);
                ThemeText::draw (g, t, TextStyle::readout, juce::String (bar + 1),
                                 juce::Rectangle<float> (x + (float) t.space.xs, (float) ruler.getY(), (float) t.size.rulerStep, (float) ruler.getHeight()),
                                 juce::Justification::centredLeft);
            }
        }
    }

    // The song's loop: a thin line along the ruler's top, brighter while Loop is on; the clip's own repeat is the brace.
    auto* editedNotes = dynamic_cast<ClipNotes*> (source.get());
    if (const auto loop = edit.getTransport().getLoopRange(); ! loop.isEmpty() && (editedNotes == nullptr || ! isCell (editedNotes->getClip())))
    {
        const auto xOf = [this] (te::TimePosition time) { return beatToX (edit.tempoSequence.toBeats (time).inBeats() - source->songOffset()); };
        const auto band = juce::Rectangle<float>::leftTopRightBottom (xOf (loop.getStart()), (float) ruler.getY(), xOf (loop.getEnd()), (float) (ruler.getY() + t.space.xs));
        g.setColour (edit.getTransport().looping.get() ? t.roles.rulerLoop : t.roles.rulerLoopOff);
        g.fillRect (band.getIntersection (ruler.toFloat()));
    }

    // The clip's loop brace: the ruler's loop band, in its lower half (the upper half moves the playhead).
    if (const auto brace = braceArea(); ! brace.isEmpty())
    {
        g.setColour (t.roles.rulerLoop);
        g.fillRect (brace);
    }

    // Notes: the track's colour (or the theme's MIDI clip colour), solid as they're loud; the selected outlined.
    const auto& part = t.partsOf ("arrangement/notes/note").clip;
    auto* track = source->track();
    auto* clipShown = shownClip();
    const auto noteColour = clipShown != nullptr                  ? clipColour (t, part, *clipShown)
                          : track != nullptr && usesTrackColour (part, track) ? t.trackColour (colourIndex (*track)) : t.roles.clipMidiFill;
    const auto strength = [byVelocity = setting (settings::notesVelocityStrength)] (int velocity) { return ! byVelocity ? 1.0f : juce::jmap ((float) velocity, 1.0f, 127.0f, 0.35f, 1.0f); };   // DRAFT
    const auto isSelected = [this] (const Note& n) { return selected.contains (n.id); };
    {
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (grid);
        // Other clips' notes first, faint (the ghost element's fill), behind these.
        const auto& ghostPart = t.partsOf ("arrangement/notes/ghost").clip;
        const auto ownStrength = setting (settings::notesOtherStrength);
        const auto ghostFill = ownStrength > 0 ? (float) ownStrength / 100.0f : ghostPart.fill;
        for (const auto& ghost : ghosts)
        {
            const auto r = noteBounds (ghost.note).reduced (0.0f, lw);
            if (! r.intersects (grid.toFloat()))
                continue;
            const auto colour = ghostPart.trackColour || ghost.picked ? t.trackColour (ghost.colourIndex) : t.roles.clipMidiFill;
            paintGlow (g, r, ghostPart.radius, colour, ghostPart.glow);
            g.setColour (colour.withMultipliedAlpha (ghostFill));
            g.fillRoundedRectangle (r, ghostPart.radius);
            if (ghostPart.outline > 0.0f)
            {
                g.setColour (colour);
                g.drawRoundedRectangle (r.reduced (ghostPart.outline / 2), ghostPart.radius, ghostPart.outline);
            }
        }
        // A loop's repeats after it, out to the clip's end, as faint as ghosts (clips.md): what plays, not editable.
        if (const auto loop = source->loop(); ! loop.isEmpty())
        {
            const auto end = source->range().getEnd();
            g.setColour (noteColour.withMultipliedAlpha (ghostPart.fill));
            for (auto k = 1; loop.getStart() + k * loop.getLength() < end; ++k)
            {
                const auto by = k * loop.getLength();
                if (beatToX (loop.getStart() + by) > (float) grid.getRight())
                    break;
                if (beatToX (loop.getEnd() + by + loop.getLength()) < (float) grid.getX())   // even its longest notes
                    continue;
                for (const auto& s : stagesIn (k))
                    if (loop.contains (s.adjusted.start) && ! isErasing (s) && s.playing.start + by < end)
                    {
                        auto copy = s.playing;
                        copy.start += by;
                        copy.length = std::min (copy.length, end - copy.start);
                        if (const auto r = noteBounds (copy).reduced (0.0f, lw); r.intersects (grid.toFloat()))
                            g.fillRoundedRectangle (r, ghostPart.radius);
                    }
            }
        }
        // Where a note was written, when it plays elsewhere: hollow and faint, behind every solid one.
        const auto& writtenPart = t.partsOf ("arrangement/notes/written").clip;
        const auto writtenLine = std::max (writtenPart.outline, lw);
        const auto writtenColour = lineColour (part.wave, over (noteColour, t.roles.trackLane)).withMultipliedAlpha (writtenPart.fill);
        for (const auto* s : marks (false))
        {
            const auto r = noteBounds (s->written).reduced (0.0f, lw);
            paintGlow (g, r, writtenPart.radius, writtenColour, writtenPart.glow);
            g.setColour (writtenColour);
            g.drawRoundedRectangle (r.reduced (writtenLine / 2), writtenPart.radius, writtenLine);
        }
        // A name is capitals and digits, so a row needs the letters' height only, not the whole line's.
        constexpr auto capitals = 0.75f;   // of the em, in any font
        const auto names = settings.noteNames && ! lanes && (float) rowH - 2.0f * lw >= t.font (TextStyle::small).getHeightInPoints() * capitals;
        const auto outlineNote = [&] (const Note& n, juce::Rectangle<float> r)
        {
            if (isSelected (n))
                paintSelection (g, t, r, part.radius, "arrangement/notes/note");
            if (litNotes.contains (n.id))   // the notes of the adjustment the mouse is on, over the selection's
                paintSelection (g, t, r, part.radius, "arrangement/notes/adjusted", t.roles.textPrimary);
        };
        for (const auto& s : stages)
        {
            const auto& n = s.playing;
            const auto r = noteBounds (n).reduced (0.0f, lw);
            if (isErasing (s) || ! r.intersects (grid.toFloat()))
                continue;
            // A muted note: hollow, its outline only (at least a line wide, so it shows in a theme with no outline).
            if (n.muted)
            {
                const auto outline = std::max (part.outline, lw);
                g.setColour (noteColour);
                g.drawRoundedRectangle (r.reduced (outline / 2), part.radius, outline);
                outlineNote (n, r);
                continue;
            }
            paintGlow (g, r, part.radius, noteColour, part.glow);
            g.setColour (noteColour.withMultipliedAlpha (strength (n.velocity)));
            g.fillRoundedRectangle (r, part.radius);
            if (part.start > 0.0f && r.getWidth() > 3.0f * part.start)   // where it begins: two halves of a cut note are two notes
            {
                g.setColour (lineColour (part.wave, over (noteColour.withMultipliedAlpha (strength (n.velocity)), t.roles.trackLane)));
                g.fillRect (r.withWidth (part.start).reduced (0.0f, std::min (part.radius / 2.0f, r.getHeight() / 4.0f)));
            }
            if (part.outline > 0.0f)
            {
                g.setColour (noteColour);
                g.drawRoundedRectangle (r.reduced (part.outline / 2), part.radius, part.outline);
            }
            if (const auto name = names ? pitchName (n.pitch) : juce::String();
                name.isNotEmpty() && ThemeText::width (t, TextStyle::small, name) + 2.0f * (float) t.space.xs <= r.getWidth())
            {
                g.setColour (textOn (t.roles.clipName, over (noteColour.withMultipliedAlpha (strength (n.velocity)), t.roles.trackLane)));
                ThemeText::draw (g, t, TextStyle::small, name, r.reduced ((float) t.space.xs, 0.0f), juce::Justification::centredLeft);
            }
            outlineNote (n, r);
        }
        paintLines (g);
    }

    // The controller lanes' curves and points, under the dimming, the selection's span and the playhead as the notes are.
    laneStack->paintCurves (g);

    // Velocity and Release: a stalk per note, as tall as its value.
    for (const auto kind : laneStack->kinds())
    {
        if (! isStalkLane (kind))
            continue;
        const auto lane = laneStack->areaOf (kind);
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (lane.getIntersection (laneStack->area()));
        const auto inner = lane.toFloat().reduced (0.0f, (float) t.space.xs);
        const auto dot = (float) t.space.xs + lw;
        const auto selectionColour = t.partsOf ("arrangement/notes/note").selection.colour.value_or (t.roles.accent);
        const auto tipOf = [&] (const Note& n) { return inner.getBottom() - inner.getHeight() * (float) laneValueOf (n, kind) / 127.0f; };
        if (kind == lanes::velocity)   // the velocity written, on the stalk of the one played
        {
            const auto& writtenPart = t.partsOf ("arrangement/notes/written").clip;
            const auto line = std::max (writtenPart.outline, lw);
            g.setColour (lineColour (part.wave, over (noteColour, t.roles.trackLane)).withMultipliedAlpha (writtenPart.fill));
            for (const auto* s : marks (true))
                g.drawEllipse (juce::Rectangle<float> (2 * dot, 2 * dot).withCentre ({ beatToX (s->playing.start) + lw, tipOf (s->written) }).reduced (line / 2), line);
        }
        for (const auto& s : stages)
        {
            const auto& n = s.playing;
            const auto x = beatToX (n.start);
            if (isErasing (s) || x < (float) lane.getX() - dot || x > (float) lane.getRight() + dot)
                continue;
            const auto tip = tipOf (n);
            g.setColour (isSelected (n) ? selectionColour : noteColour);
            if (n.muted)   // hollow, as its note is
            {
                g.fillRect (x + lw / 2, tip, lw, inner.getBottom() - tip);
                g.drawEllipse (x + lw - dot + lw / 2, tip - dot + lw / 2, 2 * dot - lw, 2 * dot - lw, lw);
                continue;
            }
            g.fillRect (x, tip, lw * 2, inner.getBottom() - tip);
            g.fillEllipse (x + lw - dot, tip - dot, 2 * dot, 2 * dot);
        }
    }

    // Outside the clip (or, when it loops, outside the loop: the repeats are drawn faint): dimmed, notes there included.
    // The ruler is dimmed outside the clip itself, so its start and end show where they drag.
    const auto dimOutside = [&] (juce::Range<double> inside, float from, float to)
    {
        const auto x0 = juce::jlimit ((float) grid.getX(), (float) grid.getRight(), beatToX (inside.getStart()));
        const auto x1 = juce::jlimit ((float) grid.getX(), (float) grid.getRight(), beatToX (inside.getEnd()));
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom ((float) grid.getX(), from, x0, to));
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (x1, from, (float) grid.getRight(), to));
    };
    const auto played = source->loop().isEmpty() ? source->range() : source->loop();
    g.setColour (t.roles.notesOutside);
    dimOutside (played, top, bottom);
    dimOutside (source->range(), (float) ruler.getY(), (float) ruler.getBottom());

    // The selection's span: a box with stretch handles round several notes, or a time selection's zone.
    if (const auto zone = spanZone(); ! zone.isEmpty())
    {
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (time);
        paintSpan (g, t, zone, ruler.toFloat(), span().wholeTime);
    }

    // Split's hover lines: where a click would cut.
    g.setColour (t.partsOf ("arrangement/notes/range").selection.colour.value_or (t.roles.accent));
    for (const auto& line : splitHover.lines)
        g.fillRect (beatToX (line.beat), line.top, lw, line.bottom - line.top);

    // The selection boxes: a pitch line's points', and the notes'.
    {
        const juce::Graphics::ScopedSaveState saved (g);
        g.reduceClipRegion (grid);
        lines.paintOver (g);
    }
    if (drag == Drag::box && ! box.isEmpty())
    {
        g.setColour (t.roles.selectionBox);
        g.fillRect (box);
        g.setColour (t.roles.accent);
        g.drawRect (box.toFloat(), lw);
    }

    // The keyboard strip: white and black keys, each C named; or, for a beat clip, its rows' names.
    paintHeader (g, *this, t, keys.toFloat(), "arrangement/notes/keys", Side::right);
    if (lanes)
    {
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (keys);
        for (int pitch = yToPitch (keys.getBottom()); pitch <= yToPitch (keys.getY()); ++pitch)
        {
            const auto row = juce::Rectangle<float> ((float) keys.getX(), pitchToY (pitch), (float) keys.getWidth() - lw, (float) rowH);
            g.setColour (t.roles.divider);
            g.fillRect (row.getX(), row.getBottom() - lw, row.getWidth(), lw);
            g.setColour (t.roles.textMuted);
            ThemeText::draw (g, t, TextStyle::small, source->laneName (pitch), row.reduced ((float) t.space.s, 0.0f), juce::Justification::centredLeft);
        }
    }
    else
    {
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (keys);
        const auto inner = keys.toFloat().withTrimmedRight (lw);
        const auto root = rootKey();
        const auto lit = litPitch();
        for (int pitch = yToPitch (keys.getBottom()); pitch <= yToPitch (keys.getY()); ++pitch)
        {
            if (! hasRow (pitch))   // folded to the scale
                continue;
            const auto y = pitchToY (pitch);
            const auto row = juce::Rectangle<float> (inner.getX(), y, inner.getWidth(), (float) rowH);
            // A black key lies over the white ones, 60% of the strip wide (DRAFT); lines only where two white keys meet.
            g.setColour (t.roles.notesKey);
            g.fillRect (row);
            if (isBlackKey (pitch))
            {
                g.setColour (t.roles.notesKeyBlack);
                g.fillRect (row.withWidth (inner.getWidth() * 0.6f));
            }
            else if (! isBlackKey (pitch + 1))
            {
                g.setColour (t.roles.divider);
                g.fillRect (row.getX(), row.getY(), row.getWidth(), lw);
            }
            if (pitch == lit)   // the pitch being drawn, clicked or dragged: the key takes the accent
            {
                g.setColour (t.roles.accent);
                g.fillRect (isBlackKey (pitch) ? row.withWidth (inner.getWidth() * 0.6f) : row);
            }
            if (pitch == root)   // the Sampler's Root key: a strip of `notes.root` at the key's end
            {
                g.setColour (t.roles.notesRoot);
                g.fillRect (row.withLeft (row.getRight() - (float) t.space.xs));
            }
            if (pitch % 12 == 0 && rowH >= 8)
            {
                g.setColour (textOn (t.roles.textMuted, t.roles.notesKey));
                ThemeText::draw (g, t, TextStyle::small, pitchName (pitch), row.reduced ((float) t.space.xs, 0.0f), juce::Justification::centredRight);
            }
        }
    }
    paintHeader (g, *this, t, areas.corner.toFloat(), "arrangement/header", Side::right);

    // The value being dragged, by the anchor's stalk.
    if (const auto* n = drag == Drag::velocity && ! preview.empty() ? findNote (anchor.id) : nullptr)
    {
        g.setColour (t.roles.textPrimary);
        ThemeText::draw (g, t, TextStyle::readout, juce::String (laneValueOf (n->playing, stalkKind)),
                         juce::Rectangle<float> (beatToX (n->playing.start) + (float) t.space.s, (float) stalkArea().getY(), (float) t.size.rulerStep, (float) t.size.row),
                         juce::Justification::centredLeft);
    }

    // A Draw drag in the velocity lane: the pen's step, by the mouse (as in the controller lanes).
    if (drag == Drag::velocityDraw && penUsesStep (tools.pen))
    {
        const auto at = getMouseXYRelative();
        g.setColour (t.roles.textPrimary);
        ThemeText::draw (g, t, TextStyle::readout, tools.penName (zoomStep()),
                         juce::Rectangle<float> ((float) at.x + (float) t.space.m, (float) at.y - (float) t.size.row, (float) t.size.rulerStep * 3, (float) t.size.row),
                         juce::Justification::centredLeft);
    }

    // The playhead.
    if (playheadX >= (float) grid.getX())
    {
        const auto& ph = t.partsOf ("arrangement/playhead").playhead;
        g.setColour (t.roles.playhead);
        g.fillRect (playheadX, (float) ruler.getY(), ph.width, bottom - (float) ruler.getY());
        // Its handle in the ruler: a small flag to grab it by.
        const auto half = (float) t.space.s, mid = playheadX + ph.width / 2;
        juce::Path flag;
        flag.addTriangle (mid - half, (float) ruler.getY(), mid + half, (float) ruler.getY(), mid, (float) ruler.getY() + (float) t.space.m);
        g.fillPath (flag);
    }
}

void NotesView::paintLines (juce::Graphics& g) const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto editing = toolSet.get() == Tool::line && shownClip() != nullptr;
    const auto colour = t.partsOf (lines.element).selection.colour.value_or (t.roles.automationLine);
    for (const auto& s : stages)
    {
        const auto& n = s.playing;
        if (n.line.empty() || isErasing (s))
            continue;
        const auto geo = lineGeometry (s);
        if (geo.right < (float) gridArea().getX() || geo.left > (float) gridArea().getRight())
            continue;
        if (editing)
        {
            lines.paint (g, *laneOf (n.id), geo);
            continue;
        }
        juce::Path path;
        const auto steps = juce::jlimit (1, 512, juce::roundToInt ((geo.right - geo.left) / 2.0f));
        for (int i = 0; i <= steps; ++i)
        {
            const auto at = n.length * i / steps;
            const juce::Point<float> p (beatToX (n.start + at), geo.y (NoteLane::toLane (wwd::valueAt (n.line, at))));
            i == 0 ? path.startNewSubPath (p) : path.lineTo (p);
        }
        g.setColour (n.muted ? t.roles.automationOff : colour);
        g.strokePath (path, juce::PathStrokeType ((float) t.line * 1.5f));
    }
}
} // namespace wwd
