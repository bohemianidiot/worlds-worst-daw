#pragma once

#include "engine/Controllers.h"
#include <juce_graphics/juce_graphics.h>

namespace wwd
{
/** Properties' small drawings (properties-portal.md "Rows"), each a line in a unit square, stroked in the row's ink.
    DRAFT, until the app's icon pass (M14). */
namespace portalIcons
{
juce::Path pen (PenShape);
/** Each by its chooser's index, in its list's order. */
juce::Path align (int);         // Grid, Notes' own edges
juce::Path spread (int);        // Even, Natural
juce::Path curve (int);         // Straight, Ease in, Ease out, S
juce::Path outside (int);       // Leave it, To the nearest, Move up, Move down
juce::Path backwards (int);     // Timing and pitch, Pitch only, Velocity only, Lengths only
juce::Path lineShape (int);     // Straight, Bend, S-curve, Step
juce::Path newLines (int);      // Straight, Stepped
/** A circle run anticlockwise, open at the top where its arrowhead is. */
juce::Path reset();
}
} // namespace wwd
