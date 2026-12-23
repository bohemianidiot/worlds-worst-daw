#include "PortalIcons.h"

namespace wwd::portalIcons
{
namespace
{
using Points = std::initializer_list<juce::Point<float>>;

void line (juce::Path& p, Points points)
{
    auto first = true;
    for (const auto& at : points)
        if (std::exchange (first, false))
            p.startNewSubPath (at);
        else
            p.lineTo (at);
}

/** A solid arrowhead at `tip`, pointing along `direction` (a unit vector). */
void head (Icon& icon, juce::Point<float> tip, juce::Point<float> direction, float size)
{
    const juce::Point<float> across { -direction.y * 0.75f, direction.x * 0.75f };
    line (icon.solid, { tip - direction * size + across * size, tip, tip - direction * size - across * size });
    icon.solid.closeSubPath();
}

juce::Path straight()
{
    juce::Path p;
    line (p, { { 0.1f, 0.85f }, { 0.9f, 0.15f } });
    return p;
}

juce::Path bent (juce::Point<float> a, juce::Point<float> b)
{
    juce::Path p;
    p.startNewSubPath (0.1f, 0.85f);
    p.cubicTo (a, b, { 0.9f, 0.15f });
    return p;
}

juce::Path stepped()
{
    juce::Path p;
    line (p, { { 0.1f, 0.8f }, { 0.55f, 0.8f }, { 0.55f, 0.2f }, { 0.9f, 0.2f } });
    return p;
}
} // namespace

juce::Path pen (PenShape shape)
{
    juce::Path p;
    switch (shape)
    {
        case PenShape::free:
            p.startNewSubPath (0.05f, 0.7f);
            p.cubicTo (0.2f, 0.1f, 0.35f, 0.9f, 0.5f, 0.4f);
            p.cubicTo (0.6f, 0.1f, 0.8f, 0.8f, 0.95f, 0.3f);
            break;
        case PenShape::line:
            return straight();
        case PenShape::sine:
            p.startNewSubPath (0.05f, 0.5f);
            p.cubicTo (0.2f, 0.0f, 0.3f, 0.0f, 0.5f, 0.5f);
            p.cubicTo (0.7f, 1.0f, 0.8f, 1.0f, 0.95f, 0.5f);
            break;
        case PenShape::triangle:
            line (p, { { 0.05f, 0.8f }, { 0.275f, 0.2f }, { 0.5f, 0.8f }, { 0.725f, 0.2f }, { 0.95f, 0.8f } });
            break;
        case PenShape::square:
            line (p, { { 0.05f, 0.8f }, { 0.05f, 0.2f }, { 0.35f, 0.2f }, { 0.35f, 0.8f }, { 0.65f, 0.8f }, { 0.65f, 0.2f }, { 0.95f, 0.2f } });
            break;
        case PenShape::random:
            for (const auto& [x, top] : { std::pair { 0.15f, 0.6f }, std::pair { 0.35f, 0.2f }, std::pair { 0.55f, 0.75f }, std::pair { 0.75f, 0.4f } })
                line (p, { { x, 0.9f }, { x, top } });
            break;
    }
    return p;
}

Icon align (int i)
{
    Icon icon;
    if (i == 0)   // the grid
        for (const auto at : { 0.32f, 0.68f })
        {
            line (icon.line, { { at, 0.05f }, { at, 0.95f } });
            line (icon.line, { { 0.05f, at }, { 0.95f, at } });
        }
    else          // two notes, one after the other
    {
        icon.solid.addRoundedRectangle (0.0f, 0.2f, 0.68f, 0.26f, 0.06f);
        icon.solid.addRoundedRectangle (0.32f, 0.56f, 0.68f, 0.26f, 0.06f);
    }
    return icon;
}

juce::Path spread (int i)
{
    juce::Path p;
    if (i == 0)
        line (p, { { 0.08f, 0.85f }, { 0.08f, 0.35f }, { 0.92f, 0.35f }, { 0.92f, 0.85f } });
    else   // most in the middle, few at the ends
    {
        p.startNewSubPath (0.05f, 0.85f);
        p.cubicTo (0.4f, 0.85f, 0.32f, 0.15f, 0.5f, 0.15f);
        p.cubicTo (0.68f, 0.15f, 0.6f, 0.85f, 0.95f, 0.85f);
    }
    return p;
}

juce::Path curve (int i)
{
    switch (i)
    {
        case 1:  return bent ({ 0.6f, 0.85f }, { 0.85f, 0.6f });    // slow at first
        case 2:  return bent ({ 0.15f, 0.4f }, { 0.4f, 0.15f });    // slow at the end
        case 3:  return bent ({ 0.65f, 0.85f }, { 0.35f, 0.15f });
        default: return straight();
    }
}

Icon outside (int i)
{
    Icon icon;
    auto& p = icon.line;
    for (const auto y : { 0.12f, 0.88f })   // two of the scale's rows, and a note between them
        line (p, { { 0.05f, y }, { 0.95f, y } });
    const auto up = [&] (float x) { line (p, { { x, 0.72f }, { x, 0.45f } }); head (icon, { x, 0.22f }, { 0.0f, -1.0f }, 0.26f); };
    const auto down = [&] (float x) { line (p, { { x, 0.28f }, { x, 0.55f } }); head (icon, { x, 0.78f }, { 0.0f, 1.0f }, 0.26f); };
    switch (i)
    {
        case 1:  up (0.28f); down (0.72f); break;
        case 2:  up (0.5f); break;
        case 3:  down (0.5f); break;
        default: icon.solid.addRectangle (0.3f, 0.4f, 0.4f, 0.2f); break;
    }
    return icon;
}

Icon backwards (int i)
{
    Icon icon;
    auto& p = icon.line;
    line (p, { { 0.95f, 0.15f }, { 0.22f, 0.15f } });   // right to left, over what goes backwards
    head (icon, { 0.0f, 0.15f }, { -1.0f, 0.0f }, 0.24f);
    switch (i)
    {
        case 1:    // a melody: notes going down
            for (const auto& [x, y] : { std::pair { 0.05f, 0.45f }, std::pair { 0.38f, 0.68f }, std::pair { 0.7f, 0.9f } })
                line (p, { { x, y }, { x + 0.25f, y } });
            break;
        case 2:    // velocities: stalks
            for (const auto& [x, top] : { std::pair { 0.15f, 0.42f }, std::pair { 0.4f, 0.58f }, std::pair { 0.65f, 0.7f }, std::pair { 0.88f, 0.82f } })
                line (p, { { x, 0.95f }, { x, top } });
            break;
        case 3:    // lengths
            line (p, { { 0.05f, 0.45f }, { 0.9f, 0.45f } });
            line (p, { { 0.05f, 0.68f }, { 0.6f, 0.68f } });
            line (p, { { 0.05f, 0.9f }, { 0.3f, 0.9f } });
            break;
        default:   // whole notes
            icon.solid.addRectangle (0.05f, 0.42f, 0.4f, 0.2f);
            icon.solid.addRectangle (0.6f, 0.74f, 0.32f, 0.2f);
            break;
    }
    return icon;
}

juce::Path lineShape (int i)
{
    switch (i)
    {
        case 1:  return bent ({ 0.15f, 0.4f }, { 0.4f, 0.15f });
        case 2:  return bent ({ 0.65f, 0.85f }, { 0.35f, 0.15f });
        case 3:  return stepped();
        default: return straight();
    }
}

juce::Path newLines (int i) { return i == 0 ? straight() : stepped(); }

Icon reset()
{
    // From the upper left round by the left and the bottom to the upper right, where the head points back at the top.
    constexpr auto pi = juce::MathConstants<float>::pi;
    constexpr auto centre = 0.5f, radius = 0.38f, end = 0.42f * pi;
    Icon icon;
    icon.line.addCentredArc (centre, centre, radius, radius, 0.0f, end, 1.86f * pi, true);
    const juce::Point<float> at { centre + radius * std::sin (end), centre - radius * std::cos (end) }, back { -std::cos (end), -std::sin (end) };
    head (icon, at + back * 0.34f, back, 0.38f);
    icon.weight = 1.5f;
    return icon;
}

Icon loop()
{
    // A long track with rounded ends, broken at the top right and the bottom left by arrowheads.
    Icon icon;
    auto& p = icon.line;
    p.startNewSubPath (0.04f, 0.52f);
    p.quadraticTo (0.04f, 0.26f, 0.3f, 0.26f);
    p.lineTo (0.86f, 0.26f);
    p.startNewSubPath (0.7f, 0.1f);
    p.lineTo (0.86f, 0.26f);
    p.lineTo (0.7f, 0.42f);
    p.startNewSubPath (0.96f, 0.48f);
    p.quadraticTo (0.96f, 0.74f, 0.7f, 0.74f);
    p.lineTo (0.14f, 0.74f);
    p.startNewSubPath (0.3f, 0.58f);
    p.lineTo (0.14f, 0.74f);
    p.lineTo (0.3f, 0.9f);
    return icon;
}

Icon eye (bool open)
{
    Icon icon;
    icon.line.startNewSubPath (0.04f, 0.5f);
    icon.line.quadraticTo (0.5f, 0.02f, 0.96f, 0.5f);
    icon.line.quadraticTo (0.5f, 0.98f, 0.04f, 0.5f);
    icon.line.closeSubPath();
    if (open)
        icon.solid.addEllipse (0.36f, 0.36f, 0.28f, 0.28f);
    else
    {
        icon.line.startNewSubPath (0.14f, 0.9f);
        icon.line.lineTo (0.86f, 0.1f);
    }
    return icon;
}
} // namespace wwd::portalIcons
