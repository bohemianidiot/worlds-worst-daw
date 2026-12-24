#pragma once

#include "ColourMenu.h"
#include "PortalRows.h"
#include "theme/Material.h"
#include "theme/ThemeText.h"

namespace wwd
{
/** A colour in Properties: the one in use in a field like the other pickers', its list the theme's track colours. */
class PaletteField final : public juce::TextButton
{
public:
    struct Model
    {
        std::function<std::optional<int>()> own;           // the picked colour, -1: none of its own; nothing: several that differ
        std::function<juce::Colour (const Theme&)> shown;  // what it's drawn in now
        std::function<juce::String (const Theme&)> usual;  // what having none of its own is called ("The track's")
        std::function<void (int)> choose;                  // one undo step
    };

    explicit PaletteField (Model m) : model (std::move (m))
    {
        setWantsKeyboardFocus (false);
        onClick = [this]
        {
            const auto& t = ThemeLookAndFeel::theme (*this);
            const auto own = model.own();
            auto menu = colourMenu (t, own.value_or (-1), model.choose);
            menu.addSeparator();
            menu.addItem (model.usual (t), true, own == -1, [choose = model.choose] { choose (-1); });
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this));
        };
    }

    void paintButton (juce::Graphics& g, bool highlighted, bool) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        auto area = getLocalBounds().toFloat();
        paintMaterial (g, area, t.material (MaterialRole::inset, "arrangement/notes/portal/field"), { t, this, highlighted });
        const auto own = model.own();
        area = area.reduced ((float) t.space.s, (float) t.space.xs);
        const auto swatch = area.removeFromLeft ((float) t.space.l);
        if (own.has_value())
        {
            g.setColour (model.shown (t));
            g.fillRoundedRectangle (swatch, t.partsOf ("arrangement/clip").clip.radius);
        }
        g.setColour (t.roles.textPrimary);
        ThemeText::draw (g, t, TextStyle::body, ! own ? juce::String ("mixed") : *own < 0 ? model.usual (t) : juce::String ("Its own"),
                         area.withTrimmedLeft ((float) t.space.s), juce::Justification::centredLeft);
    }

private:
    Model model;
};

inline PortalRow colourRow (const juce::String& id, const juce::String& tip, PaletteField::Model model)
{
    auto row = rowOf (PortalRow::Kind::custom, id, "Colour", tip);
    row.beside = true;
    row.make = [model] { return std::make_unique<PaletteField> (model); };
    row.update = [] (juce::Component& c) { c.repaint(); };
    return row;
}
} // namespace wwd
