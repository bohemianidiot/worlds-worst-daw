#include "NoteSelection.h"
#include "theme/Material.h"

namespace wwd
{
std::array<juce::Rectangle<float>, 2> spanHandles (const Theme& t, juce::Rectangle<float> zone)
{
    // Each tab straddles its edge, a grab wide and three tall, standing on the box's top.
    const auto w = (float) t.size.edgeGrab, h = 3.0f * w;
    return { juce::Rectangle<float> (zone.getX() - w / 2, zone.getY() - h, w, h),
             juce::Rectangle<float> (zone.getRight() - w / 2, zone.getY() - h, w, h) };
}

void paintSpan (juce::Graphics& g, const Theme& t, juce::Rectangle<float> zone, juce::Rectangle<float> ruler, bool wholeTime)
{
    const auto lw = (float) t.line;
    const auto colour = t.partsOf ("arrangement/notes/range").selection.colour.value_or (t.roles.accent);
    const auto mark = ruler.withX (zone.getX()).withRight (zone.getRight());
    g.setColour (t.roles.selectionBox);
    if (wholeTime)   // over every row it runs up through the ruler as one piece
    {
        const auto shaded = zone.withTop (ruler.getY());
        g.fillRect (shaded);
        paintSelection (g, t, shaded, 0.0f, "arrangement/notes/range");
        return;
    }
    g.fillRect (mark);
    g.setColour (colour);
    g.fillRect (mark.getX(), mark.getY(), lw, mark.getHeight());
    g.fillRect (mark.getRight() - lw, mark.getY(), lw, mark.getHeight());
    paintSelection (g, t, zone, 0.0f, "arrangement/notes/range");
    for (const auto& h : spanHandles (t, zone))
        g.fillRoundedRectangle (h, lw);
}
} // namespace wwd
