#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace wwd
{
/** Ctrl while dragging a value (lane points, velocity stalks, Properties' numbers): a tenth of the move. */
constexpr float fineDrag = 0.1f;
/** How far a press moves, in pixels, before it's a drag and not a click (parts, lane headers, Properties' titles and numbers). */
constexpr int dragSlop = 4;

/** What to call the key tooltips name for finer, wider or "one more" (juce's command modifier): Ctrl, or Cmd on a Mac. */
inline juce::String commandKey() { return juce::ModifierKeys::commandModifier == juce::ModifierKeys::ctrlModifier ? "Ctrl" : "Cmd"; }

/** What a held key means to a click or drag, the same wherever a panel adds to a selection or copies by dragging
    (decisions.md 2026-12-17): Shift adds to what's selected, Alt copies what's dragged. Ctrl (Cmd on a Mac) does either too, as in other programs. In a list, such as the
    track headers, Shift selects everything up to the click instead (clickTrack).
    A press that adds something can go straight on to drag it; one on something already selected takes it out again, but
    only if it's let go without a drag. */
inline bool addsToSelection (const juce::ModifierKeys& mods) { return mods.isShiftDown() || mods.isCommandDown(); }
inline bool copiesDrag (const juce::ModifierKeys& mods)      { return mods.isAltDown() || mods.isCommandDown(); }

/** Which way a wheel or two-finger swipe scrolls: one way for a whole swipe, the way most of it goes, so a trackpad's small
    drift to the side doesn't pull the view off a straight scroll. A pause starts a new swipe. */
class ScrollDirection
{
public:
    bool isSideways (juce::int64 milliseconds, float deltaX, float deltaY)
    {
        if (milliseconds - last > 150)
            across = along = 0.0f;
        last = milliseconds;
        across += std::abs (deltaX);
        along += std::abs (deltaY);
        return across > 1.5f * along;
    }

private:
    juce::int64 last = 0;
    float across = 0.0f, along = 0.0f;   // so far in this swipe
};
} // namespace wwd
