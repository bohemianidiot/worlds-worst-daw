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

/** An arrowhead at `tip`, pointing along `direction` (a unit vector). */
void head (juce::Path& p, juce::Point<float> tip, juce::Point<float> direction, float size = 0.2f)
{
    const juce::Point<float> across { -direction.y, direction.x };
    line (p, { tip - direction * size + across * size, tip, tip - direction * size - across * size });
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

juce::Path align (int i)
{
    juce::Path p;
    p.addRectangle (0.3f, 0.35f, 0.4f, 0.3f);   // a note
    const auto edge = i == 0 ? 0.08f : 0.3f;    // the box's sides: out on the grid's lines, or at the note's own edges
    for (const auto x : { edge, 1.0f - edge })
        line (p, { { x, 0.08f }, { x, 0.92f } });
    return p;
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

juce::Path outside (int i)
{
    juce::Path p;
    for (const auto y : { 0.12f, 0.88f })   // two of the scale's rows, and a note between them
        line (p, { { 0.05f, y }, { 0.95f, y } });
    const auto up = [&p] (float x) { line (p, { { x, 0.72f }, { x, 0.28f } }); head (p, { x, 0.28f }, { 0.0f, -1.0f }, 0.16f); };
    const auto down = [&p] (float x) { line (p, { { x, 0.28f }, { x, 0.72f } }); head (p, { x, 0.72f }, { 0.0f, 1.0f }, 0.16f); };
    switch (i)
    {
        case 1:  up (0.28f); down (0.72f); break;
        case 2:  up (0.5f); break;
        case 3:  down (0.5f); break;
        default: p.addRectangle (0.3f, 0.4f, 0.4f, 0.2f); break;
    }
    return p;
}

juce::Path backwards (int i)
{
    juce::Path p;
    line (p, { { 0.95f, 0.15f }, { 0.1f, 0.15f } });   // right to left, over what goes backwards
    head (p, { 0.08f, 0.15f }, { -1.0f, 0.0f }, 0.13f);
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
            p.addRectangle (0.05f, 0.42f, 0.4f, 0.2f);
            p.addRectangle (0.6f, 0.74f, 0.32f, 0.2f);
            break;
    }
    return p;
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

juce::Path reset()
{
    // From the upper left round by the bottom and the right, up to the top, where the head points on round.
    constexpr auto pi = juce::MathConstants<float>::pi;
    constexpr auto x = 0.5f, y = 0.55f, radius = 0.38f;
    juce::Path p;
    p.addCentredArc (x, y, radius, radius, 0.0f, 1.7f * pi, 0.0f, true);
    head (p, { x - 0.04f, y - radius }, { -1.0f, 0.0f }, 0.19f);
    return p;
}
} // namespace wwd::portalIcons
