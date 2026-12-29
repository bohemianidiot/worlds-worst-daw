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
//==============================================================================
void ArrangementView::paint (juce::Graphics& g)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto lanes = lanesArea();
    const auto trackLanes = tracksArea();   // above Main's strip
    const auto ruler = rulerArea();
    const auto lw = (float) t.line;

    // Corner above the headers, and the ruler.
    const auto corner = ruler.withX (0).withWidth (t.size.trackHeader);
    paintHeader (g, *this, t, corner.toFloat(), "arrangement/header", Side::right);
    paintRuler (g, *this, t, ruler.toFloat(), "arrangement/ruler");
    paintDivider (g, *this, t, ruler.withX (0).withWidth (getWidth()).toFloat(), Side::bottom);

    // Track lanes, their automation lanes, and Main's.
    const auto tracks = te::getAudioTracks (edit);
    for (const auto& r : rows)
    {
        const juce::Graphics::ScopedSaveState keep (g);
        g.reduceClipRegion (areaOf (r).expanded (0, t.line));
        const juce::Rectangle<int> lane (lanes.getX(), rowTop (r), lanes.getWidth(), r.height);
        g.setColour (t.roles.trackLane);
        g.fillRect (lane.getIntersection (lanes));
        if (const auto tint = t.partsOf ("arrangement/track").track.lane; tint > 0.0f && ! r.track->isMasterTrack())
        {
            g.setColour (t.trackColour (colourIndex (*r.track)).withAlpha (tint));
            g.fillRect (lane.getIntersection (lanes));
        }
        if (r.lane != nullptr && r.lane.get() == selection.getLane())   // the lane you're working in
        {
            g.setColour (t.roles.selectionBox);
            g.fillRect (lane.getIntersection (lanes));
        }
        g.setColour (t.roles.divider);
        g.fillRect ((float) lane.getX(), (float) lane.getBottom() - lw, (float) lane.getWidth(), lw);
        if (isPinned (r) && r.isTrack())   // over the last track, wherever the scroll cut it
            g.fillRect ((float) lane.getX(), (float) lane.getY(), (float) lane.getWidth(), lw);
    }

    // One header down the corner: the ruler rows' names and the grid button under them read as a single column.
    paintHeader (g, *this, t, juce::Rectangle<float> (0.0f, 0.0f, (float) t.size.trackHeader, (float) (timeline.getHeight() + t.size.ruler)), "arrangement/header", Side::right);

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

    // Sections washed down the tracks, if asked for (timeline.md "Sections").
    if (const auto shading = storage.get (settings::sectionShading); shading != SectionShading::off)
    {
        const auto alpha = t.partsOf ("arrangement/sectionShade").clip.fill;
        const auto all = sections (edit);
        for (int i = 0; i < (int) all.size(); ++i)
        {
            if (shading == SectionShading::bands && i % 2 == 0)
                continue;
            const auto x1 = std::max ((float) lanes.getX(), timeToX (all[(size_t) i]->getPosition().getStart().inSeconds()));
            const auto x2 = std::min ((float) getWidth(), timeToX (all[(size_t) i]->getPosition().getEnd().inSeconds()));
            if (x2 <= x1)
                continue;
            const auto colour = shading == SectionShading::bands ? t.roles.textPrimary : t.trackColour (sectionColourIndex (*all[(size_t) i]));
            g.setColour (colour.withAlpha (alpha));
            g.fillRect (juce::Rectangle<float> (x1, (float) lanes.getY(), x2 - x1, (float) lanes.getHeight()));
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
        // Counted from each bar's start, as snapping is, so a bar of 3/4 doesn't shift the lines after it.
        g.setColour (t.roles.grid);
        const auto beatAtX = [&] (float x) { return tempo.toBeats (te::TimePosition::fromSeconds (std::max (0.0, xToTime (x)))).inBeats(); };
        for (auto beat : gridLinesInBars (tempo, beatAtX ((float) lanes.getX()), beatAtX ((float) getWidth()), lineBeats))
            g.fillRect (timeToX (tempo.toTime (te::BeatPosition::fromBeats (beat)).inSeconds()), (float) lanes.getY(), lw,
                        (float) lanes.getHeight());
    }

    const auto ticks = t.partsOf ("arrangement/ruler").ruler.ticks;
    g.saveState();
    g.reduceClipRegion (getLocalBounds().withTrimmedLeft (lanes.getX()));   // the first bar starts before the view, under the headers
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
    g.restoreState();

    // Clips. A track-coloured fill is translucent, as drawn; its lines contrast with it over what's really under it: the
    // track's lane over the panel over the window's background (a near-clear layer is never read as solid).
    const auto panel = shownOver (panelMaterial (t), Backdrop::behind (*this, lanes.getCentre().toFloat(), t));
    const auto laneTint = t.partsOf ("arrangement/track").track.lane;
    g.saveState();
    g.reduceClipRegion (trackLanes);
    for (int i = 0; i < tracks.size(); ++i)
    {
        for (auto* clip : tracks[i]->getClips())
        {
            const auto r = clipBounds (*clip, i);
            if (! r.intersects (lanes))
                continue;

            const auto& part = t.partsOf ("arrangement/clip").clip;
            const auto trackColour = t.trackColour (colourIndex (*clip));   // its own, else the track's
            const auto fill = usesTrackColour (part, *clip) ? trackColour.withAlpha (part.fill) : clipColour (t, part, *clip);
            const auto under = over (t.trackColour (colourIndex (*tracks[i])).withAlpha (laneTint), over (t.roles.trackLane, panel));
            const auto drawn = over (fill, under);
            const auto lines = lineColour (part.wave, drawn);
            auto inner = r.reduced (t.space.xs, t.space.xxs);
            const auto title = inner.removeFromTop (t.size.row - t.space.s);
            auto* beats = isBeatTrack (*tracks[i]) ? dynamic_cast<te::MidiClip*> (clip) : nullptr;
            const auto* audio = dynamic_cast<te::AudioClipBase*> (clip);
            const auto gain = audio != nullptr ? audio->getGainDB() : 0.0f;

            if (clip->isMuted())
                g.beginTransparencyLayer (part.muted);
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

                if (beats != nullptr)
                {
                    drawBeats (art, *beats, inner, drawn);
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
                            drawSound (art, *thumbnailFor (*wave), *wave, area, { from, from + (end - segmentStart) });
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
                        art.setColour (note.repeat > 0 ? lines.withMultipliedAlpha (part.repeat) : lines);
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
            ThemeText::draw (g, t, TextStyle::small, clip->getName() + variationName (*clip) + (std::abs (gain) >= 0.05f ? "  " + formatDb (gain) + " dB" : juce::String()),
                             title.toFloat(), juce::Justification::centredLeft);
            if (auto* wave = dynamic_cast<te::WaveAudioClip*> (clip))
            {
                g.setColour (t.roles.clipGain);
                g.fillRect ((float) r.getX(), gainY (r, gain), (float) r.getWidth(), lw);
                drawFades (g, *wave, r);
            }
            if (clip->isMuted())
                g.endTransparencyLayer();

            if (selection.isSelected (*clip))
                paintSelection (g, t, r.toFloat(), part.radius, "arrangement/clip");
        }
    }

    // A track playing its cells: its arrangement isn't heard, so it's dimmed, with the way back on it (session.md).
    for (int i = 0; i < tracks.size(); ++i)
        if (const auto back = backArea (i); ! back.isEmpty())
        {
            g.setColour (t.roles.notesOutside);
            g.fillRect (lanes.withY (trackTop (i)).withHeight (trackPixels (i)));
            const auto& material = t.material (MaterialRole::raised, "arrangement/back");
            paintMaterial (g, back.toFloat(), material, { t, this });
            g.setColour (textColour (t, material, t.roles.accent));
            ThemeText::draw (g, t, TextStyle::button, backText, back.toFloat(), juce::Justification::centred);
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

    g.restoreState();
    for (const auto& r : rows)
    {
        if (r.isTrack() || ! laneArea (r).intersects (areaOf (r)))
            continue;
        const juce::Graphics::ScopedSaveState keep (g);
        g.reduceClipRegion (areaOf (r));
        r.lane != nullptr ? curves.paint (g, ParameterLane (*r.lane), geometryOf (r)) : drawTake (g, r);
    }
    g.saveState();
    g.reduceClipRegion (lanes);

    // Split's hover lines: where a click would cut.
    g.setColour (t.partsOf ("arrangement/range").selection.colour.value_or (t.roles.accent));
    for (const auto& line : splitLines)
        g.fillRect (line);

    curves.paintOver (g);
    if (drag == Drag::box && ! box.isEmpty())
    {
        g.setColour (t.roles.selectionBox);
        g.fillRect (box);
        g.setColour (t.roles.accent);
        g.drawRect (box, t.line);
    }
    if (readout.isNotEmpty())
        ThemeLookAndFeel::drawReadout (g, t, readout, readoutAt, lanes);
    g.restoreState();

    // Sounds dragged over: a ghost of their length where they'd land, and a line where a new track would go.
    if (soundsHover.track >= 0)
    {
        g.saveState();
        g.reduceClipRegion (trackLanes);
        g.setColour (t.roles.accent);
        const auto isNew = soundsHover.track == te::getAudioTracks (edit).size();
        const auto top = isNew ? std::min (trackTop (soundsHover.track), trackLanes.getBottom() - 2 * t.line) : trackTop (soundsHover.track);   // scrolled out of sight: along the bottom
        if (isNew)
            g.fillRect ((float) lanes.getX(), (float) top - lw, (float) lanes.getWidth(), 2.0f * lw);
        const auto x1 = timeToX (soundsHover.start.inSeconds());
        const auto x2 = timeToX (soundsHover.start.inSeconds() + soundsHover.length);
        g.drawRoundedRectangle (juce::Rectangle<float> (x1, (float) (top + t.space.xxs), std::max (lw, x2 - x1),
                                                        (float) ((trackPixels (soundsHover.track) > 0 ? trackPixels (soundsHover.track) : t.size.track) - 2 * t.space.xxs)).reduced (lw / 2),
                                (float) t.radius.s, 2.0f * lw);
        g.restoreState();
    }

    // The time range, or the edit cursor.
    if (const auto range = selection.getRange())
    {
        const juce::Graphics::ScopedSaveState keep (g);
        g.reduceClipRegion (trackLanes);
        const auto x1 = timeToX (range->time.getStart().inSeconds()), x2 = timeToX (range->time.getEnd().inSeconds());
        const auto all = te::getAudioTracks (edit);
        for (auto* track : range->tracks)
        {
            const auto i = all.indexOf (dynamic_cast<te::AudioTrack*> (track));
            const auto area = juce::Rectangle<float>::leftTopRightBottom (x1, (float) trackTop (i), x2, (float) (trackTop (i) + trackPixels (i)));
            g.setColour (t.roles.selectionBox);
            g.fillRect (area);
            const auto& look = t.partsOf ("arrangement/range").selection;
            const auto colour = look.colour.value_or (t.roles.accent);
            const auto edge = std::max (lw, look.width);
            g.setColour (colour);
            g.fillRect (area.withWidth (edge));
            if (! range->isCursor())
                g.fillRect (area.withLeft (x2 - edge));
        }
    }

    // A guide down the tracks at every marker, in its colour.
    if (storage.get (settings::markerLines))
    {
        const auto& part = t.partsOf ("arrangement/markerLine").clip;
        for (auto* marker : markers (edit))
        {
            const auto x = timeToX (marker->getPosition().getStart().inSeconds());
            if (x < (float) lanes.getX() || x > (float) getWidth())
                continue;
            const auto index = paletteColour (*marker);
            const auto colour = index.has_value() ? t.trackColour (*index) : t.roles.accent;
            const auto line = juce::Rectangle<float> (x, (float) lanes.getY(), lw, (float) lanes.getHeight());
            paintGlow (g, line, 0.0f, colour, part.glow);
            g.setColour (colour.withAlpha (part.fill));
            g.fillRect (line);
        }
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

//==============================================================================
const char* ArrangementView::elementAt (juce::Point<int> p) const
{
    if (! lanesArea().contains (p))
        return nullptr;
    if (backAt (p) != nullptr)
        return "arrangement/back";
    if (const auto* lane = laneAt (p.y))   // the bend handle under the mouse, else the lane
    {
        const auto* under = curves.elementAt (ParameterLane (*lane->lane), geometryOf (*lane), p);
        return under != nullptr ? under : "arrangement/automation";
    }
    if (takeAt (p.y) != nullptr)
        return "arrangement/take";
    Drag mode = Drag::none;
    if (clipAt (p, mode) != nullptr)
        return "arrangement/clip";
    const auto& t = ThemeLookAndFeel::theme (*this);
    if (std::abs ((float) p.x - timeToX (edit.getTransport().getPosition().inSeconds())) <= (float) t.space.s)
        return "arrangement/playhead";
    return "arrangement/track";
}

void ArrangementView::drawFades (juce::Graphics& g, te::AudioClipBase& clip, juce::Rectangle<int> r)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto area = r.toFloat();
    const auto shade = [&] (float x0, float x1, bool in)
    {
        // Its shape: silence at the clip's edge, full level where the fade ends; shaded above it.
        juce::Path p;
        p.startNewSubPath (in ? x0 : x1, area.getY());
        for (int i = 0; i <= 16; ++i)
        {
            const auto f = (float) i / 16.0f;
            const auto level = te::AudioFadeCurve::alphaToGainForType (in ? clip.getFadeInType() : clip.getFadeOutType(), f);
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

void ArrangementView::drawBeats (juce::Graphics& g, te::MidiClip& clip, juce::Rectangle<int> area, juce::Colour on)
{
    // A dot per note, one dot row per sound row (the lowest at the bottom, as in any MIDI clip), repeats included.
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto soundRows = rowsOf (*clip.getTrack());
    if (soundRows.isEmpty() || area.isEmpty())
        return;

    auto& tempo = edit.tempoSequence;
    const auto xOf = [&] (double beat) { return timeToX (tempo.toTime (te::BeatPosition::fromBeats (beat)).inSeconds()); };
    const auto rowHeight = (float) area.getHeight() / (float) soundRows.size();
    const auto stepWidth = xOf (clip.getStartBeat().inBeats() + stepBeats (clip)) - xOf (clip.getStartBeat().inBeats());
    const auto dot = std::min (stepWidth, rowHeight) * 0.6f;   // DRAFT look
    if (dot < (float) t.line)
        return;
    const juce::Graphics::ScopedSaveState keep (g);
    g.reduceClipRegion (area);
    // The theme's dot, unless it would vanish into this clip's colour.
    g.setColour (contrastRatio (over (t.roles.beatClipDot, on), on) >= 2.5 ? t.roles.beatClipDot : lineColour ({}, on));
    std::array<int, 128> rowOfNote;
    rowOfNote.fill (-1);
    for (int r = 0; r < soundRows.size(); ++r)
        rowOfNote[(size_t) soundRows[r]->getRowNote()] = r;
    for (const auto& n : playedNotes (clip))
    {
        const auto r = rowOfNote[(size_t) juce::jlimit (0, 127, n.pitch)];
        if (r < 0)
            continue;
        const auto y = (float) area.getBottom() - ((float) r + 0.5f) * rowHeight;
        g.fillEllipse (xOf (n.start) + (stepWidth - dot) / 2.0f, y - dot / 2.0f, dot, dot);
    }
}
} // namespace wwd
