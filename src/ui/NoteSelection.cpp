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
    // The box is a subtle fill with its two edge lines, as the ruler's mark is (9.9 g), not an outline.
    g.fillRect (mark);
    paintGlow (g, zone, 0.0f, colour, t.partsOf ("arrangement/notes/range").selection.glow);   // the part's Glow reaches the box
    g.setColour (t.roles.selectionBox);
    g.fillRect (zone);
    const auto edge = std::max (lw, t.partsOf ("arrangement/notes/range").selection.width);
    g.setColour (colour);
    for (const auto& r : { mark, zone })
    {
        g.fillRect (r.getX(), r.getY(), edge, r.getHeight());
        g.fillRect (r.getRight() - edge, r.getY(), edge, r.getHeight());
    }
    for (const auto& h : spanHandles (t, zone))
        g.fillRoundedRectangle (h, lw);
}
} // namespace wwd
