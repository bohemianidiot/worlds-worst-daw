#include "NoteTools.h"
#include "theme/Theme.h"

namespace wwd
{
juce::Path toolIcon (NoteTool tool)
{
    juce::Path p;
    switch (tool)
    {
        case NoteTool::pointer:   // an arrow
            p.startNewSubPath (0.25f, 0.1f); p.lineTo (0.25f, 0.85f); p.lineTo (0.45f, 0.65f); p.lineTo (0.6f, 0.95f);
            p.lineTo (0.7f, 0.9f); p.lineTo (0.55f, 0.6f); p.lineTo (0.8f, 0.6f); p.closeSubPath();
            break;
        case NoteTool::draw:      // a pencil
            p.startNewSubPath (0.15f, 0.85f); p.lineTo (0.2f, 0.65f); p.lineTo (0.7f, 0.15f); p.lineTo (0.85f, 0.3f);
            p.lineTo (0.35f, 0.8f); p.closeSubPath();
            break;
        case NoteTool::split:     // a razor blade (cut edge, slot) over the line it cuts along
            p.startNewSubPath (0.1f, 0.65f); p.lineTo (0.1f, 0.35f); p.lineTo (0.9f, 0.35f); p.lineTo (0.9f, 0.65f); p.closeSubPath();
            p.addRectangle (0.3f, 0.45f, 0.4f, 0.1f);
            p.startNewSubPath (0.5f, 0.05f); p.lineTo (0.5f, 0.25f);
            p.startNewSubPath (0.5f, 0.75f); p.lineTo (0.5f, 0.95f);
            break;
        case NoteTool::erase:     // an eraser
            p.startNewSubPath (0.1f, 0.6f); p.lineTo (0.5f, 0.2f); p.lineTo (0.9f, 0.6f); p.lineTo (0.65f, 0.85f);
            p.lineTo (0.35f, 0.85f); p.closeSubPath();
            p.startNewSubPath (0.3f, 0.4f); p.lineTo (0.7f, 0.8f);
            break;
        case NoteTool::line:      // a line rising between two points
            p.addRectangle (0.08f, 0.68f, 0.18f, 0.18f);
            p.startNewSubPath (0.26f, 0.77f); p.cubicTo (0.65f, 0.77f, 0.35f, 0.23f, 0.74f, 0.23f);
            p.addRectangle (0.74f, 0.14f, 0.18f, 0.18f);
            break;
    }
    return p;
}

ToolPointer toolPointer (const Theme& t, NoteTool tool, float scale)
{
    const auto logical = (float) (t.size.row + t.size.row / 4);
    const auto side = juce::roundToInt (logical * scale);
    const auto pad = (float) t.space.xs * scale;
    const auto span = (float) side - 2 * pad;
    juce::Image image (juce::Image::ARGB, side, side, true);
    {
        juce::Graphics g (image);
        auto icon = toolIcon (tool);
        icon.applyTransform (juce::AffineTransform::scale (span).translated (pad, pad));
        g.setColour (t.roles.surface);
        g.strokePath (icon, juce::PathStrokeType ((float) t.line * 3.0f * scale, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (t.roles.textPrimary);
        g.strokePath (icon, juce::PathStrokeType ((float) t.line * 1.5f * scale, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    // In points, not the picture's pixels: a hotspot outside its size in points is one macOS can't use.
    const auto at = [&] (float x, float y) { return (juce::Point<float> (pad + span * x, pad + span * y) / scale).roundToInt(); };
    const auto hot = tool == NoteTool::draw ? at (0.15f, 0.85f)    // the pencil's point
                   : tool == NoteTool::erase ? at (0.5f, 0.8f)     // the eraser's edge
                   : at (0.5f, 0.5f);                                  // the blade's cut
    return { juce::ScaledImage (image, scale), hot };
}
} // namespace wwd
