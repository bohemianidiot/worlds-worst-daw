#pragma once

#include "theme/ThemeLookAndFeel.h"

namespace wwd
{
/** Every box that holds something follows one rule (graphics.md "Containers"): what it holds starts containerInset() in
    (boxes on that line, words a card's inset further: wordInset), a box in its corner takes nest() of its corner, its
    shadow has room to fade (Material.cpp, roomRound), and what runs to its edge is cut to its shape (runToEdge). */

/** How far in words start: a panel's title, a card's name and a status line share this line, however deep the box. */
int wordInset (const Theme&, const Material& holder);

/** `child`, and everything in it, runs to the edge of the box that holds it (a scrolled list, lanes, a picture), so it's
    cut to that box's inner shape. Only a repaint that reaches a corner pays for it. */
void runToEdge (juce::Component& child);
} // namespace wwd
