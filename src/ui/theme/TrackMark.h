#pragma once

#include "Material.h"

namespace wwd
{
/** A track's colour on its header, session column or mixer strip (the `track` part's mark): a bar down the edge, a dot
    beside the name, or the colour washing in from the edge (theme-engine.md "Parts"). `edge`: the side it sits on, left
    or, on a mixer strip, top. `name`: where the name is, for the dot; on a strip the dot is a short bar in the middle. */
void paintTrackMark (juce::Graphics&, const juce::Component&, const Theme&, const Parts::Track::Mark&, juce::Rectangle<float> bounds,
                     float cornerRadius, juce::Rectangle<float> name, juce::Colour, Side edge = Side::left);

/** How far a dot moves the name along; 0 for the others, and when hidden. */
int trackMarkRoom (const Theme&, const Parts::Track::Mark&);
} // namespace wwd
