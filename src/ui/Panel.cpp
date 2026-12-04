#include "Panel.h"
#include "theme/ThemeText.h"

namespace wwd
{
Panel::Panel (Zone z, const juce::String& t, juce::Component& c) : zone (z), title (t), content (c)
{
    addAndMakeVisible (content);
    ThemeLookAndFeel::setZone (*this, zone);
}

void Panel::setDividers (std::vector<Side> sides)
{
    if (std::exchange (dividers, std::move (sides)) != dividers)
        repaint();
}

int Panel::insetsFor (const Theme& t, const Material& m)
{
    auto inset = (float) t.space.s;
    constexpr auto pill = 40.0f;   // fully round: cornerPadding's largest radius
    inset = std::max (inset, (float) cornerPadding (m.fullyRound ? pill : m.radius));
    if (m.stroke.has_value())
        inset = std::max (inset, m.stroke->width);
    if (m.inner.has_value())
        inset = std::max (inset, m.inner->size);
    if (m.decals.has_value())
        inset = std::max (inset, m.decals->size + m.decals->inset);
    return (int) std::ceil (inset);
}

int Panel::insets() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    return insetsFor (t, panelMaterial (t));
}

juce::Rectangle<int> Panel::headerArea() const
{
    if (title.isEmpty())
        return {};
    return getLocalBounds().reduced (insets()).removeFromTop (ThemeLookAndFeel::theme (*this).size.row);
}

int Panel::heightFor (int contentHeight) const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    return contentHeight + 2 * insets() + (title.isEmpty() ? 0 : t.size.row + t.space.xs);
}

int Panel::widthFor (int contentWidth) const
{
    return contentWidth + 2 * insets();
}

void Panel::paint (juce::Graphics& g)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto bounds = getLocalBounds().toFloat();
    paintPanel (g, *this, t, bounds);
    for (auto side : dividers)
        paintDivider (g, *this, t, bounds, side);

    if (const auto header = headerArea(); ! header.isEmpty())
    {
        g.setColour (t.roles.textPrimary);
        ThemeText::draw (g, t, TextStyle::title, title, header.toFloat(), juce::Justification::centredLeft);
    }
}

void Panel::resized()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto area = getLocalBounds().reduced (insets());
    if (title.isNotEmpty())
        area.removeFromTop (t.size.row + t.space.xs);
    content.setBounds (area);
}

std::vector<int> balancedRows (const std::vector<int>& widths, int available, int gap)
{
    const auto n = (int) widths.size();
    if (n == 0)
        return {};

    // The fewest rows greedy wrapping needs.
    int rows = 1;
    for (int i = 0, x = 0; i < n; ++i)
    {
        const auto w = widths[(size_t) i];
        if (x > 0 && x + gap + w > available)
        {
            ++rows;
            x = 0;
        }
        x += (x > 0 ? gap : 0) + w;
    }

    // As many items in each row as evenly as that many rows allow (earlier rows take the extra one), falling back to
    // one more row while a row is too wide.
    for (;; ++rows)
    {
        std::vector<int> counts;
        bool fits = true;
        for (int r = 0, i = 0; r < rows; ++r)
        {
            const auto count = n / rows + (r < n % rows ? 1 : 0);
            int width = 0;
            for (int k = 0; k < count; ++k)
                width += widths[(size_t) (i + k)] + (k > 0 ? gap : 0);
            fits = fits && (width <= available || count == 1);
            counts.push_back (count);
            i += count;
        }
        if (fits || rows >= n)
            return counts;
    }
}
} // namespace wwd
