#pragma once

#include "theme/ThemeLookAndFeel.h"

namespace wwd
{
/** The container for a zone (theme-adoption.md "Panels and layout"): it is the zone's root, paints the zone's panel
    material, keeps its content clear of corners, outlines, bevels and decals, and has a slim header with its name.
    The header is where dragging, docking, tab groups and collapsing attach in 11.3. The content never paints the panel. */
class Panel final : public juce::Component
{
public:
    /** `title` empty: no header (the menu bar, the transport and the status strip). */
    Panel (Zone, const juce::String& title, juce::Component& content);

    /** The panel borders another panel on these sides (set by the layout): a divider shows there while docked. */
    void setDividers (std::vector<Side>);

    /** Space to keep clear inside a material: the largest of its corner padding, outline width, inner bevel or inset
        size, decal reach (size + inset), and space.s. Cards use the same rule. */
    static int insetsFor (const Theme&, const Material&);

    /** The panel's height for content of `contentHeight`: insets and header included. */
    int heightFor (int contentHeight) const;
    /** The panel's width for content of `contentWidth`. */
    int widthFor (int contentWidth) const;

    void paint (juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override { resized(); repaint(); }

private:
    Zone zone;
    juce::String title;
    juce::Component& content;
    std::vector<Side> dividers;

    int insets() const;
    juce::Rectangle<int> headerArea() const;
};

/** Rows of items `widths` wide (with `gap` between them) wrapped into `available`: as few rows as fit, balanced so no
    row is left with one orphan (7 that fit 6 a row make 4 + 3). Returns how many items each row takes. */
std::vector<int> balancedRows (const std::vector<int>& widths, int available, int gap);
} // namespace wwd
