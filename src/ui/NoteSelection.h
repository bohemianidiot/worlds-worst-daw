#pragma once

#include "engine/Notes.h"
#include "theme/Theme.h"

namespace wwd
{
/** The Notes panel's one selection (midi-tools.md "One selection", 9.6): the selected notes and the span they cover.
    The span is worked out from the notes (out to the grid) unless it's pinned: a time selection dragged in the ruler,
    or a span set by a stretch, a move, Duplicate or Paste. A pin holds for the notes it was made with; once the
    selection is other notes, the span is theirs again. */
struct SpanPin
{
    NoteSpan span;
    std::set<NoteId> ids;   // the selection the span belongs to
    juce::String key;       // what the panel showed (a clip), so an undo in another clip leaves this one alone

    bool holds (const std::set<NoteId>& selected, const juce::String& shown) const
    {
        return ! span.isEmpty() && key == shown && ids == selected;
    }
};

/** A pin's change as part of an edit's undo step, so Ctrl+Z gives back the span's size and place (and the selection it
    belonged to) with the notes. `apply` puts a pin back on the panel, if it's still there. */
class SpanStep final : public juce::UndoableAction
{
public:
    SpanStep (std::function<void (const SpanPin&)> a, SpanPin b, SpanPin f) : apply (std::move (a)), before (std::move (b)), after (std::move (f)) {}
    bool perform() override { apply (after); return true; }
    bool undo() override    { apply (before); return true; }
    int getSizeInUnits() override { return (int) (before.ids.size() + after.ids.size()) + 1; }

private:
    std::function<void (const SpanPin&)> apply;
    SpanPin before, after;
};

/** The span's look (the `arrangement/notes/range` element, *Selection span*): over a time selection a shaded zone up
    through the ruler; round several notes a box with a stretch handle standing above each top corner; the ruler
    marked across the span either way. */
void paintSpan (juce::Graphics&, const Theme&, juce::Rectangle<float> zone, juce::Rectangle<float> ruler, bool wholeTime);
/** The stretch handles of a note box: a tab above each top corner, left then right. */
std::array<juce::Rectangle<float>, 2> spanHandles (const Theme&, juce::Rectangle<float> zone);
} // namespace wwd
