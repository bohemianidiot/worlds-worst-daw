#include "Icons.h"
#include "ThemeLookAndFeel.h"

namespace wwd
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

/** A loudspeaker, silenced: a cross where its sound would be. */
Icon mute()
{
    Icon icon;
    line (icon.solid, { { 0.04f, 0.36f }, { 0.22f, 0.36f }, { 0.48f, 0.12f }, { 0.48f, 0.88f }, { 0.22f, 0.64f }, { 0.04f, 0.64f } });
    icon.solid.closeSubPath();
    line (icon.line, { { 0.66f, 0.36f }, { 0.94f, 0.64f } });
    line (icon.line, { { 0.94f, 0.36f }, { 0.66f, 0.64f } });
    return icon;
}

/** Headphones: hear this one alone. */
Icon solo()
{
    Icon icon;
    icon.line.startNewSubPath (0.12f, 0.66f);
    icon.line.lineTo (0.12f, 0.5f);
    icon.line.cubicTo ({ 0.12f, 0.0f }, { 0.88f, 0.0f }, { 0.88f, 0.5f });
    icon.line.lineTo (0.88f, 0.66f);
    icon.solid.addRoundedRectangle (0.05f, 0.54f, 0.23f, 0.38f, 0.08f);
    icon.solid.addRoundedRectangle (0.72f, 0.54f, 0.23f, 0.38f, 0.08f);
    return icon;
}

Icon record()
{
    Icon icon;
    icon.solid.addEllipse (0.16f, 0.16f, 0.68f, 0.68f);
    return icon;
}

/** A microphone: its input, heard. */
Icon input()
{
    Icon icon;
    icon.solid.addRoundedRectangle (0.36f, 0.03f, 0.28f, 0.54f, 0.14f);
    icon.line.startNewSubPath (0.18f, 0.42f);
    icon.line.cubicTo ({ 0.18f, 0.86f }, { 0.82f, 0.86f }, { 0.82f, 0.42f });
    line (icon.line, { { 0.5f, 0.76f }, { 0.5f, 0.95f } });
    line (icon.line, { { 0.32f, 0.95f }, { 0.68f, 0.95f } });
    return icon;
}

/** A line between points, as its lanes draw it. */
Icon automation()
{
    Icon icon;
    line (icon.line, { { 0.1f, 0.76f }, { 0.38f, 0.26f }, { 0.64f, 0.6f }, { 0.9f, 0.18f } });
    for (const auto& at : Points { { 0.1f, 0.76f }, { 0.38f, 0.26f }, { 0.64f, 0.6f }, { 0.9f, 0.18f } })
        icon.solid.addEllipse (juce::Rectangle<float> (0.2f, 0.2f).withCentre (at));
    return icon;
}

/** Sheets in a pile. */
Icon takes()
{
    Icon icon;
    line (icon.line, { { 0.5f, 0.08f }, { 0.94f, 0.32f }, { 0.5f, 0.56f }, { 0.06f, 0.32f } });
    icon.line.closeSubPath();
    line (icon.line, { { 0.06f, 0.52f }, { 0.5f, 0.76f }, { 0.94f, 0.52f } });
    line (icon.line, { { 0.06f, 0.72f }, { 0.5f, 0.96f }, { 0.94f, 0.72f } });
    return icon;
}

/** Several lines run into one. */
Icon bus()
{
    Icon icon;
    line (icon.line, { { 0.06f, 0.18f }, { 0.28f, 0.18f }, { 0.54f, 0.5f }, { 0.94f, 0.5f } });
    line (icon.line, { { 0.06f, 0.82f }, { 0.28f, 0.82f }, { 0.54f, 0.5f } });
    line (icon.line, { { 0.06f, 0.5f }, { 0.54f, 0.5f } });
    line (icon.line, { { 0.76f, 0.32f }, { 0.94f, 0.5f }, { 0.76f, 0.68f } });
    return icon;
}

/** A long track with rounded ends, broken at the top right and the bottom left by arrowheads. */
Icon loop()
{
    Icon icon;
    auto& p = icon.line;
    p.startNewSubPath (0.04f, 0.52f);
    p.quadraticTo (0.04f, 0.26f, 0.3f, 0.26f);
    p.lineTo (0.86f, 0.26f);
    line (p, { { 0.7f, 0.1f }, { 0.86f, 0.26f }, { 0.7f, 0.42f } });
    p.startNewSubPath (0.96f, 0.48f);
    p.quadraticTo (0.96f, 0.74f, 0.7f, 0.74f);
    p.lineTo (0.14f, 0.74f);
    line (p, { { 0.3f, 0.58f }, { 0.14f, 0.74f }, { 0.3f, 0.9f } });
    return icon;
}

/** Five points: kept. Outlined; the browser fills it for a kept one. */
Icon star()
{
    Icon icon;
    for (int i = 0; i < 10; ++i)
    {
        const auto angle = juce::MathConstants<float>::pi * (float) i / 5.0f;
        const auto r = i % 2 == 0 ? 0.48f : 0.21f;
        const juce::Point<float> at (0.5f + r * std::sin (angle), 0.53f - r * std::cos (angle));
        if (i == 0)
            icon.line.startNewSubPath (at);
        else
            icon.line.lineTo (at);
    }
    icon.line.closeSubPath();
    return icon;
}

Icon play()
{
    Icon icon;
    line (icon.solid, { { 0.22f, 0.12f }, { 0.88f, 0.5f }, { 0.22f, 0.88f } });
    icon.solid.closeSubPath();
    return icon;
}

Icon stop()
{
    Icon icon;
    icon.solid.addRoundedRectangle (0.2f, 0.2f, 0.6f, 0.6f, 0.06f);
    return icon;
}

/** A dot between brackets: record, but only inside them. */
Icon punch()
{
    Icon icon;
    line (icon.line, { { 0.24f, 0.14f }, { 0.08f, 0.14f }, { 0.08f, 0.86f }, { 0.24f, 0.86f } });
    line (icon.line, { { 0.76f, 0.14f }, { 0.92f, 0.14f }, { 0.92f, 0.86f }, { 0.76f, 0.86f } });
    icon.solid.addEllipse (0.3f, 0.3f, 0.4f, 0.4f);
    return icon;
}

/** A dot with a plus: more into what's there. */
Icon overdub()
{
    Icon icon;
    icon.solid.addEllipse (0.04f, 0.3f, 0.5f, 0.5f);
    line (icon.line, { { 0.6f, 0.28f }, { 0.96f, 0.28f } });
    line (icon.line, { { 0.78f, 0.1f }, { 0.78f, 0.46f } });
    return icon;
}

/** Four corners round a dot: take what was just there. */
Icon capture()
{
    Icon icon;
    line (icon.line, { { 0.08f, 0.32f }, { 0.08f, 0.08f }, { 0.32f, 0.08f } });
    line (icon.line, { { 0.68f, 0.08f }, { 0.92f, 0.08f }, { 0.92f, 0.32f } });
    line (icon.line, { { 0.92f, 0.68f }, { 0.92f, 0.92f }, { 0.68f, 0.92f } });
    line (icon.line, { { 0.32f, 0.92f }, { 0.08f, 0.92f }, { 0.08f, 0.68f } });
    icon.solid.addEllipse (0.34f, 0.34f, 0.32f, 0.32f);
    return icon;
}

/** A metronome: its case and its swinging arm. */
Icon metronome()
{
    Icon icon;
    line (icon.line, { { 0.34f, 0.06f }, { 0.66f, 0.06f }, { 0.84f, 0.94f }, { 0.16f, 0.94f } });
    icon.line.closeSubPath();
    line (icon.line, { { 0.5f, 0.68f }, { 0.82f, 0.22f } });
    line (icon.line, { { 0.22f, 0.68f }, { 0.78f, 0.68f } });
    return icon;
}

// Waves, one turn each; and what a filter or an EQ band does, low sounds at the left.
Icon sine()
{
    Icon icon;
    icon.line.startNewSubPath (0.04f, 0.5f);
    icon.line.cubicTo (0.2f, 0.0f, 0.34f, 0.0f, 0.5f, 0.5f);
    icon.line.cubicTo (0.66f, 1.0f, 0.8f, 1.0f, 0.96f, 0.5f);
    return icon;
}

Icon drawn (Points points)
{
    Icon icon;
    line (icon.line, points);
    return icon;
}

Icon triangle()     { return drawn ({ { 0.04f, 0.5f }, { 0.27f, 0.14f }, { 0.73f, 0.86f }, { 0.96f, 0.5f } }); }
Icon saw()          { return drawn ({ { 0.04f, 0.84f }, { 0.5f, 0.16f }, { 0.5f, 0.84f }, { 0.96f, 0.16f }, { 0.96f, 0.84f } }); }
Icon square()       { return drawn ({ { 0.04f, 0.84f }, { 0.04f, 0.16f }, { 0.5f, 0.16f }, { 0.5f, 0.84f }, { 0.96f, 0.84f }, { 0.96f, 0.16f } }); }
Icon randomSteps()  { return drawn ({ { 0.04f, 0.6f }, { 0.27f, 0.6f }, { 0.27f, 0.2f }, { 0.5f, 0.2f }, { 0.5f, 0.84f }, { 0.73f, 0.84f }, { 0.73f, 0.4f }, { 0.96f, 0.4f } }); }
Icon flat()         // nothing done: a level line between two ends
{
    auto icon = drawn ({ { 0.04f, 0.5f }, { 0.96f, 0.5f } });
    line (icon.line, { { 0.04f, 0.36f }, { 0.04f, 0.64f } });
    line (icon.line, { { 0.96f, 0.36f }, { 0.96f, 0.64f } });
    return icon;
}

/** Level until it bends down at `from`, reaching the bottom at `to`. */
Icon falling (float from, float to)
{
    Icon icon;
    const auto left = from < to ? 0.04f : 0.96f;
    icon.line.startNewSubPath (left, 0.3f);
    icon.line.lineTo (from, 0.3f);
    icon.line.quadraticTo (from + (to - from) * 0.55f, 0.3f, to, 0.88f);
    return icon;
}
Icon lowPass()      { return falling (0.4f, 0.92f); }
Icon lowPassSteep() { return falling (0.5f, 0.74f); }
Icon highPass()     { return falling (0.6f, 0.08f); }

/** Up (or down) to the middle and back. */
Icon hump (float foot, float top)
{
    Icon icon;
    icon.line.startNewSubPath (0.04f, foot);
    icon.line.cubicTo (0.38f, foot, 0.36f, top, 0.5f, top);
    icon.line.cubicTo (0.64f, top, 0.62f, foot, 0.96f, foot);
    return icon;
}
Icon bandPass()     { return hump (0.86f, 0.2f); }
Icon bell()         { return hump (0.66f, 0.2f); }
Icon notch()        { return hump (0.24f, 0.86f); }

/** The keyboards Keys can be: a grand from above, an electric piano on its legs, an organ's pipes, a clav's string and
    the hammer that strikes it, and a mallet over its bars. */
Icon piano()
{
    Icon icon;
    line (icon.line, { { 0.12f, 0.9f }, { 0.12f, 0.1f }, { 0.36f, 0.1f } });
    icon.line.cubicTo (0.62f, 0.1f, 0.5f, 0.46f, 0.72f, 0.5f);
    icon.line.cubicTo (0.88f, 0.54f, 0.88f, 0.64f, 0.88f, 0.9f);
    icon.line.closeSubPath();
    line (icon.line, { { 0.12f, 0.7f }, { 0.88f, 0.7f } });
    return icon;
}
Icon electricPiano()
{
    auto icon = drawn ({ { 0.04f, 0.24f }, { 0.96f, 0.24f }, { 0.96f, 0.54f }, { 0.04f, 0.54f } });
    icon.line.closeSubPath();
    line (icon.line, { { 0.24f, 0.54f }, { 0.14f, 0.92f } });
    line (icon.line, { { 0.76f, 0.54f }, { 0.86f, 0.92f } });
    return icon;
}
Icon organPipes()
{
    Icon icon;
    for (const auto& [x, top] : { std::pair (0.1f, 0.4f), std::pair (0.32f, 0.22f), std::pair (0.54f, 0.08f), std::pair (0.76f, 0.3f) })
        icon.solid.addRectangle (x, top, 0.14f, 0.92f - top);
    return icon;
}
Icon clav()
{
    auto icon = drawn ({ { 0.04f, 0.26f }, { 0.96f, 0.26f } });
    line (icon.line, { { 0.5f, 0.42f }, { 0.5f, 0.88f } });
    line (icon.line, { { 0.24f, 0.88f }, { 0.76f, 0.88f } });
    icon.solid.addRectangle (0.38f, 0.38f, 0.24f, 0.16f);
    return icon;
}
Icon mallets()
{
    auto icon = drawn ({ { 0.5f, 0.3f }, { 0.94f, 0.08f } });
    icon.solid.addEllipse (0.28f, 0.22f, 0.24f, 0.24f);
    for (const auto& [x, top] : { std::pair (0.06f, 0.6f), std::pair (0.3f, 0.64f), std::pair (0.54f, 0.68f), std::pair (0.78f, 0.72f) })
        icon.solid.addRectangle (x, top, 0.15f, 0.92f - top);
    return icon;
}

/** One level, then another. */
Icon shelf (float left, float right)
{
    Icon icon;
    icon.line.startNewSubPath (0.04f, left);
    icon.line.lineTo (0.24f, left);
    icon.line.cubicTo (0.54f, left, 0.46f, right, 0.76f, right);
    icon.line.lineTo (0.96f, right);
    return icon;
}
Icon lowShelf()     { return shelf (0.24f, 0.7f); }
Icon highShelf()    { return shelf (0.7f, 0.24f); }

const std::pair<const char*, Icon (*)()> stock[] = { { "record", record }, { "mute", mute }, { "solo", solo }, { "input", input },
                                                     { "automation", automation }, { "takes", takes }, { "bus", bus }, { "loop", loop },
                                                     { "star", star },
                                                     { "play", play }, { "stop", stop }, { "punch", punch }, { "overdub", overdub },
                                                     { "capture", capture }, { "metronome", metronome },
                                                     { "sine", sine }, { "triangle", triangle }, { "saw", saw }, { "square", square }, { "random", randomSteps },
                                                     { "lowPass", lowPass }, { "lowPassSteep", lowPassSteep }, { "highPass", highPass }, { "bandPass", bandPass },
                                                     { "notch", notch }, { "flat", flat }, { "bell", bell }, { "lowShelf", lowShelf }, { "highShelf", highShelf },
                                                     { "piano", piano }, { "electricPiano", electricPiano }, { "organ", organPipes }, { "clav", clav }, { "mallets", mallets } };
} // namespace

const juce::StringArray& iconNames()
{
    static const auto names = [] { juce::StringArray all; for (const auto& [name, draw] : stock) all.add (name); return all; }();
    return names;
}

Icon iconNamed (const Theme& t, const juce::String& name)
{
    if (const auto own = t.icons.find (name); own != t.icons.end())
        return own->second;
    for (const auto& [key, draw] : stock)
        if (name == key)
            return draw();
    jassertfalse;
    return {};
}

void paintIcon (juce::Graphics& g, const Theme& t, const Icon& icon, juce::Rectangle<float> area)
{
    const auto side = std::min (area.getWidth(), area.getHeight());
    const auto place = juce::AffineTransform::scale (side).translated (area.getCentreX() - side / 2, area.getCentreY() - side / 2);
    g.fillPath (icon.solid, place);
    auto lines = icon.line;
    lines.applyTransform (place);
    g.strokePath (lines, juce::PathStrokeType ((float) t.line * t.partsOf ("window/icon").icon.weight * icon.weight,
                                               juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

std::unique_ptr<juce::Drawable> iconImage (const Theme& t, const Icon& icon, juce::Colour colour)
{
    const auto side = (float) t.size.portalIcon;
    auto shape = icon.line;
    juce::Path stroked;
    shape.applyTransform (juce::AffineTransform::scale (side));
    juce::PathStrokeType ((float) t.line * t.partsOf ("window/icon").icon.weight * icon.weight, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)
        .createStrokedPath (stroked, shape);
    auto solid = icon.solid;
    solid.applyTransform (juce::AffineTransform::scale (side));
    stroked.addPath (solid);
    auto image = std::make_unique<juce::DrawablePath>();
    image->setPath (stroked);
    image->setFill (colour);
    return image;
}

IconButton::IconButton (const char* iconName, const juce::String& letter) : juce::TextButton (letter), icon (iconName) {}

void IconButton::setIcon (const char* iconName)
{
    if (icon == iconName)
        return;
    icon = iconName;
    repaint();
}

void IconButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    if (t.partsOf ("window/icon").icon.letters)
        return juce::TextButton::paintButton (g, highlighted, down);
    getLookAndFeel().drawButtonBackground (g, *this, findColour (getToggleState() ? buttonOnColourId : buttonColourId), highlighted, down);
    g.setColour (ThemeLookAndFeel::buttonInk (*this, down).withMultipliedAlpha (isEnabled() ? 1.0f : 0.5f));
    paintIcon (g, t, iconNamed (t, icon), getLocalBounds().toFloat().withSizeKeepingCentre ((float) t.size.portalIcon, (float) t.size.portalIcon));
}
} // namespace wwd
