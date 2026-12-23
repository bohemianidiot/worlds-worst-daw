#pragma once

#include "engine/Controllers.h"
#include <juce_graphics/juce_graphics.h>

namespace wwd
{
/** A small drawing in a unit square: lines, stroked, and solid parts, filled, in one ink. */
struct Icon
{
    Icon() = default;
    Icon (juce::Path lines) : line (std::move (lines)) {}
    juce::Path line, solid;
    float weight = 1.0f;   // the lines' thickness, against the other icons'
};

/** Properties' small drawings (properties-portal.md "Rows").
    DRAFT, until the app's icon pass (M14). */
namespace portalIcons
{
juce::Path pen (PenShape);
/** Each by its chooser's index, in its list's order. */
Icon align (int);         // Grid, Notes' own edges
juce::Path spread (int);        // Even, Natural
juce::Path curve (int);         // Straight, Ease in, Ease out, S
Icon outside (int);       // Leave it, To the nearest, Move up, Move down
Icon backwards (int);     // Timing and pitch, Pitch only, Velocity only, Lengths only
juce::Path lineShape (int);     // Straight, Bend, S-curve, Step
juce::Path newLines (int);      // Straight, Stepped
/** A circle run anticlockwise, open at the top right where its arrowhead is. */
Icon reset();
/** An eye, open or with a line through it. */
Icon eye (bool open);
/** Two arrows chasing round: the song's loop, on the transport and Loop it. */
Icon loop();
}
} // namespace wwd
