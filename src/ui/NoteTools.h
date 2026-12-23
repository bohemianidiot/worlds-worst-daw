#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace wwd
{
struct Theme;

/** The Notes panel's tools, with their icons and pointers. */
enum class NoteTool { pointer, draw, split, erase, line };

/** A tool's icon in a unit square (DRAFT shapes, until M14's icon pass): stroked in the button's text colour. */
juce::Path toolIcon (NoteTool);

/** A tool's pointer (9.10 f): its icon, drawn from the theme (ink with a halo so it reads on any fill) at the
    display's scale so it stays crisp, hotspot at the tool's working point, in points. */
struct ToolPointer
{
    juce::ScaledImage image;
    juce::Point<int> hotspot;
};
ToolPointer toolPointer (const Theme&, NoteTool, float scale);
} // namespace wwd
