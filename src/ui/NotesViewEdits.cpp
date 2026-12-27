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
void NotesView::saveWritten (const std::vector<Note>& written)
{
    if (auto* clip = shownClip(); clip != nullptr && ! written.empty())
        rewrite (*clip, written);
}

void NotesView::commit (const std::vector<Note>& changed)
{
    if (source == nullptr || changed.empty())
        return;
    const auto ids = source->change (changed);
    for (size_t i = 0; i < ids.size(); ++i)
        if (selected.erase (changed[i].id) > 0)
            selected.insert (ids[i]);
}

void NotesView::moveSelection (double beats, int semitones)
{
    if (source == nullptr)
        return;
    const auto before = snapshot();
    const auto pinned = pin.holds (selected, shownKey);
    if (selected.empty())
    {
        // A time selection with no notes: its points move by time, as a drag moves them (up and down have nothing to move).
        if (! pinned || beats == 0.0)
            return;
        begin();
        moveTimePoints (pin.span, beats);
        pinSpan (pin.span.movedBy (beats), &before);
        refresh();
        return;
    }
    begin();
    const auto now = selectedWritten();
    auto after = wwd::moved (now, beats, semitones, source->pitches());
    if (semitones != 0)   // an arrow goes on to the scale's next note that way
        after = onScale (std::move (after), std::abs (semitones) >= 12 ? 0 : semitones > 0 ? 1 : -1);
    saveWritten (after);
    if (pinned && ! now.empty())   // a pinned span goes with its notes (a time selection's points too)
    {
        const auto delta = after.front().start - now.front().start;
        moveTimePoints (pin.span, delta);
        pinSpan (pin.span.movedBy (delta), &before);
    }
    refresh();   // a second arrow before the song's next change must read these
    if (const auto some = selectedStages(); semitones != 0 && some.size() == 1 && tools.hearMoves)
        audition (some.front().playing.pitch, some.front().playing.velocity);
}

void NotesView::applyEdit (const NoteEdit& e)
{
    if (source == nullptr || e.empty())
        return;
    begin();
    wwd::apply (*source, e);
    refresh();
}

void NotesView::deleteSelection()
{
    if (! linePoints.isEmpty())
    {
        lines.deleteSelected (*laneOf (lineNote));
        refresh();
        return;
    }
    if (laneStack->hasSelection() || laneStack->isLaneSelected())   // points, or a lane by its header: hidden
    {
        laneStack->deleteSelected();
        return;
    }
    const auto s = span();
    if (source == nullptr || s.isEmpty())
        return;
    // The selected notes; a time selection also cuts notes running into it, and takes its points.
    begin();
    wwd::apply (*source, wwd::deleteSelection (notes, selectedNotes(), s));
    if (auto* clip = controllerClip(); clip != nullptr && s.wholeTime)
        deleteControllers (*clip, { s.start, s.end });
    selected.clear();
    clearSpan();
    refresh();
}

void NotesView::selectAll()
{
    if (laneStack->selectedCurve() != nullptr)   // the lane last clicked: all its points
    {
        laneStack->selectAll();
        return;
    }
    if (const auto* n = findNote (lineNote); n != nullptr && ! n->adjusted.line.empty())   // the line last pressed: all its points
    {
        lines.selectAll (*laneOf (lineNote));
        return;
    }
    for (const auto& n : notes)
        selected.insert (n.id);
    refresh();   // Properties says what's selected
}

void NotesView::selectSamePitch()
{
    laneStack->clearSelection();
    selected = wwd::samePitch (notes, selected);
    clearSpan();
    refresh();
}

void NotesView::invertSelection()
{
    laneStack->clearSelection();
    selected = wwd::inverted (notes, selected);
    clearSpan();
    refresh();
}

void NotesView::copy()
{
    if (laneStack->hasSelection())
    {
        laneStack->copySelected();
        lineCopied = false;
        return;
    }
    if (! linePoints.isEmpty())
    {
        lines.copySelected (*laneOf (lineNote));
        lineCopied = lines.canPaste();
        return;
    }
    const auto s = span();
    if (s.isEmpty())
        return;
    lineCopied = false;
    clipboard = copySpan (selectedNotes(), s);
    clipboardLength = s.length();
    controllerClipboard.clear();
    if (auto* clip = controllerClip(); clip != nullptr && s.wholeTime)
        controllerClipboard = copyControllers (*clip, { s.start, s.end });
}

void NotesView::paste()
{
    if (const auto* n = findNote (lineNote); n != nullptr && lineCopied && lines.canPaste())   // points into the line last pressed: at the playhead, or the note's start
    {
        const auto at = snap (playheadBeat()) - (n->playing.start - n->adjusted.start);   // the playhead is where the note plays, its points where it's kept
        lines.paste (*laneOf (lineNote), at >= n->adjusted.start && at < n->adjusted.start + n->adjusted.length ? at : n->adjusted.start);
        refresh();
        return;
    }
    const auto points = laneStack->canPaste();
    if (source == nullptr || (clipboard.empty() && controllerClipboard.empty() && ! points))
        return;
    const auto at = playheadBeat();
    if (points)   // the copied points into the lane last clicked, at the playhead
    {
        laneStack->pasteAt (std::max (0.0, snap (at)));
        return;
    }
    const auto before = snapshot();
    begin();
    selected.clear();
    const auto start = std::max (0.0, snap (at));
    for (auto n : clipboard)
    {
        n.start = std::max (0.0, n.start + start);
        selected.insert (source->add (n));
    }
    if (auto* clip = controllerClip(); clip != nullptr && ! controllerClipboard.empty())
        pasteControllers (*clip, controllerClipboard, start);
    selected.erase (0);   // a note that couldn't be added (as Duplicate does)
    // The pasted notes with the copied span, so Duplicate repeats it; a time selection's span stays one, with its points.
    if (! clipboard.empty() || ! controllerClipboard.empty())
        pinSpan ({ start, start + clipboardLength, ! controllerClipboard.empty() }, &before);
    refresh();
}

void NotesView::duplicate()
{
    if (laneStack->hasSelection())
    {
        laneStack->duplicateSelected();
        return;
    }
    if (! linePoints.isEmpty())
    {
        lines.duplicateSelected (*laneOf (lineNote));
        refresh();
        return;
    }
    // The span again right after itself, and the selection moves onto the copy (Live), so pressing again keeps building.
    const auto s = span();
    if (source == nullptr || s.isEmpty())
        return;
    const auto before = snapshot();
    begin();
    const auto added = wwd::apply (*source, duplicateSpan (selectedNotes(), s));
    selected = { added.begin(), added.end() };
    selected.erase (0);
    if (auto* clip = controllerClip(); clip != nullptr && s.wholeTime)
        pasteControllers (*clip, copyControllers (*clip, { s.start, s.end }), s.end);
    pinSpan (s.movedBy (s.length()), &before);
    refresh();
}

void NotesView::quantize()
{
    if (source == nullptr)
        return;
    begin();
    auto options = adjustments->quantizeOptions();
    options.starts = notesSettingsOf (edit).quantizeAmount;
    commit (quantized (targets(), notePlace(), options));
    if (auto* clip = shownClip(); clip != nullptr && options.takesGrooveOff() && ! notes.empty())
        setGroove (*clip, {});
    refresh();
}

void NotesView::glue()
{
    applyEdit (wwd::glue (selectedNotes()));
}

std::vector<Note> NotesView::targets() const
{
    return selected.empty() ? notes : selectedNotes();
}

void NotesView::operateNow (const std::function<std::vector<Note> (const std::vector<Note>&)>& op)
{
    if (source == nullptr || notes.empty())
        return;
    begin();
    commit (op (targets()));
    refresh();
}

void NotesView::fixedLengthOperation()
{
    const auto step = valueStep();
    operateNow ([step] (const std::vector<Note>& some) { return fixedLength (some, step); });
}

void NotesView::removeOverlapsOperation()
{
    operateNow ([] (const std::vector<Note>& some) { return removeOverlaps (some); });
}

void NotesView::quantizeEnds()
{
    auto options = adjustments->quantizeOptions();
    options.ends = notesSettingsOf (edit).quantizeAmount;
    operateNow ([this, options] (const std::vector<Note>& some) { return quantized (some, notePlace(), options); });
}

void NotesView::humanizeNow()
{
    auto options = adjustments->humanizeOptions();   // DRAFT amounts: a player's looseness, not a mistake
    options.timing = { 10.0, TimeUnit::milliseconds };
    options.velocity = 8;
    operateNow ([this, options] (const std::vector<Note>& some) { return humanized (some, notePlace(), options, juce::Random::getSystemRandom().nextInt64()); });
}

void NotesView::muteNotes()
{
    operateNow ([] (const std::vector<Note>& some) { return muteToggled (some); });
}

void NotesView::selectTime (NoteSpan s)
{
    selected.clear();
    laneStack->clearSelection();
    for (const auto& n : caught (notes, s))
        selected.insert (n.id);
    pinSpan (s);
}

NoteSpan NotesView::span() const
{
    if (pin.holds (selected, shownKey))
        return drag == Drag::move ? pin.span.movedBy (movedBeats) : pin.span;
    // The selected notes, as adjusted now, out to the grid: the line at or before the first start, at or after the last end.
    auto from = std::numeric_limits<double>::max(), to = std::numeric_limits<double>::lowest();
    for (const auto& s : stages)
        if (selected.contains (s.adjusted.id) && ! isErasing (s))
        {
            from = std::min (from, s.adjusted.start);
            to = std::max (to, s.adjusted.start + s.adjusted.length);
        }
    if (from > to)
        return {};
    // The zoom's grid, whatever the keys (Alt frees a drag, not the box); the Select tool's Align option can have the notes' own edges (9.11 e).
    const auto step = zoomStep();
    if (step <= 0.0 || alignToNotes())
        return { from, to, false };
    const auto offset = source->songOffset();
    const auto line = [&] (double beat) { return snapBeat (edit.tempoSequence, beat + offset, step, true) - offset; };
    return { line (from), line (to + step - 1.0e-9), false };
}

void NotesView::pinSpan (NoteSpan s, const SpanPin* before)
{
    const SpanPin after { s, selected, shownKey };
    if (before == nullptr)
    {
        restorePin (after);
        return;
    }
    juce::Component::SafePointer<NotesView> safe (this);
    edit.getUndoManager().perform (new SpanStep ([safe] (const SpanPin& p) { if (safe != nullptr) safe->restorePin (p); }, *before, after));
}

void NotesView::restorePin (const SpanPin& p)
{
    if (p.key != shownKey)   // the panel shows another clip now
        return;
    pin = p;
    selected = p.ids;
    repaint();
}

void NotesView::moveTimePoints (const NoteSpan& from, double beats)
{
    if (auto* clip = controllerClip(); clip != nullptr && from.wholeTime)
        moveControllers (*clip, { from.start, from.end }, beats);
}

juce::Rectangle<float> NotesView::spanZone() const
{
    const auto s = span();
    if (s.isEmpty() || ! (selected.size() > 1 || (s.wholeTime && pin.holds (selected, shownKey))))   // one note: no box
        return {};
    if (s.wholeTime)   // every row, and the lanes
        return juce::Rectangle<float>::leftTopRightBottom (beatToX (s.start), (float) rulerArea().getBottom(), beatToX (s.end), (float) timeArea().getBottom());
    juce::Rectangle<float> around;
    for (const auto& s : stages)
        if (selected.contains (s.adjusted.id) && ! isErasing (s))
            around = around.isEmpty() ? noteBounds (s.playing) : around.getUnion (noteBounds (s.playing));
    if (around.isEmpty())
        return {};
    return juce::Rectangle<float>::leftTopRightBottom (beatToX (s.start), around.getY(), beatToX (s.end), around.getBottom());
}

NotesView::Drag NotesView::spanEdgeAt (juce::Point<int> p) const
{
    const auto zone = spanZone();
    if (zone.isEmpty())
        return Drag::none;
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto y = (float) p.y;
    const auto inRuler = rulerArea().toFloat().contains (p.toFloat()) && (braceArea().isEmpty() || y < braceArea().getY());   // the brace keeps its own
    const auto inZone = span().wholeTime && y >= zone.getY() && y <= zone.getBottom() && (float) p.x >= (float) gridArea().getX();
    if (inRuler || inZone)
    {
        const auto grab = (float) t.size.edgeGrab;
        if (std::abs ((float) p.x - zone.getRight()) <= grab)
            return Drag::spanEnd;
        if (std::abs ((float) p.x - zone.getX()) <= grab)
            return Drag::spanStart;
        return Drag::none;
    }
    if (span().wholeTime)
        return Drag::none;
    const auto handles = spanHandles (t, zone);
    return handles[1].contains (p.toFloat()) ? Drag::spanEnd : handles[0].contains (p.toFloat()) ? Drag::spanStart : Drag::none;
}

void NotesView::cropToClip()
{
    if (source == nullptr)
        return;
    const auto played = source->loop().isEmpty() ? source->range() : source->loop();
    auto cropped = cropTo (notes, played);
    if (cropped.empty())
        return;
    // What it cuts away can't come back from under an adjustment, so they become permanent first.
    begin();
    if (auto* clip = shownClip(); clip != nullptr && ! layersOf (*clip).empty())
    {
        makeAllPermanent (*clip, pass);
        cropped = cropTo (source->notes(), played);   // sources may have moved them
    }
    wwd::apply (*source, cropped);
    refresh();
}
} // namespace wwd
