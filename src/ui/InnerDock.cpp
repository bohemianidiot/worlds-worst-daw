#include "InnerDock.h"
#include "DragFeel.h"
#include "theme/ThemeText.h"

namespace wwd
{
void paintLanding (juce::Graphics& g, const Theme& t, juce::Rectangle<int> zone, juce::Colour colour)
{
    const auto& look = t.partsOf ("window/drop").drop;
    g.setColour (colour.withAlpha (look.wash));
    g.fillRect (zone);
    g.setColour (colour);
    g.drawRect (zone.toFloat(), look.width * (float) std::max (1, t.line));
}

void paintDragWords (juce::Graphics& g, const Theme& t, const juce::String& text, juce::Point<float> at, juce::Rectangle<float> area, juce::Colour edge)
{
    const auto line = (float) std::max (1, t.line);
    const auto pill = juce::Rectangle<float> ((float) ThemeText::fitWidth (t, TextStyle::small, text), (float) t.size.row)
                          .withPosition (at + juce::Point<float> (0.0f, (float) t.size.row))
                          .constrainedWithin (area);
    g.setColour (t.roles.surfaceCard);
    g.fillRoundedRectangle (pill, pill.getHeight() / 2);
    g.setColour (edge);
    g.drawRoundedRectangle (pill.reduced (line / 2), pill.getHeight() / 2, line);
    g.setColour (t.roles.textPrimary);
    ThemeText::draw (g, t, TextStyle::small, text, pill, juce::Justification::centred);
}

InnerDock::InnerDock()
{
    setInterceptsMouseClicks (false, false);
    setVisible (false);
}

int InnerDock::placeAt (const std::vector<Place>& all, juce::Point<int> p, int reach)
{
    for (const auto grow : { 0, reach })
        for (int i = 0; i < (int) all.size(); ++i)
            if (all[(size_t) i].area.expanded (grow).contains (p))
                return i;
    return -1;
}

void InnerDock::drag (const juce::MouseEvent& e, const std::function<std::vector<Place>()>& find)
{
    if (cancelled == e.mouseDownTime || (! isDragging() && e.getDistanceFromDragStart() < dragSlop))
        return;
    pressed = e.mouseDownTime;
    if (! isDragging())
    {
        places = find();
        setVisible (isDragging());
        toFront (false);
    }
    pointer = e.getEventRelativeTo (this).getPosition();
    over = placeAt (places, pointer, ThemeLookAndFeel::theme (*this).size.row);
    repaint();
}

std::optional<DockSide> InnerDock::drop()
{
    const auto side = juce::isPositiveAndBelow (over, (int) places.size()) ? std::optional (places[(size_t) over].side) : std::nullopt;
    places.clear();
    over = -1;
    setVisible (false);
    return side;
}

void InnerDock::cancel()
{
    cancelled = pressed;
    drop();
}

void InnerDock::paint (juce::Graphics& g)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto& look = t.partsOf ("window/drop").drop;
    const auto colour = look.colour.value_or (t.roles.accent);
    for (int i = 0; i < (int) places.size(); ++i)
    {
        const auto& place = places[(size_t) i];
        if (i == over)
            paintLanding (g, t, place.area, colour);
        else
        {
            g.setColour (colour.withAlpha (look.faint));
            g.drawRect (place.area.toFloat(), (float) std::max (1, t.line));
        }
    }
    if (isDragging())
        paintDragWords (g, t, over >= 0 ? places[(size_t) over].words : juce::String ("Drop it on an outlined place"), pointer.toFloat(),
                        getLocalBounds().toFloat(), colour);
}
} // namespace wwd
