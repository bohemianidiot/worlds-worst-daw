#pragma once

#include "NotesView.h"
#include "theme/Material.h"
#include "theme/ThemeText.h"
#include "theme/Elements.h"

namespace wwd
{
/** What the Notes panel's tool row sits in (properties-portal.md "The Notes panel's inner layout"): its grip, the row, and
    what's open. Along the top, or stood on its side as a column. Drag it to dock it elsewhere in the
    panel; double-click folds it to its grip. */
class NotesView::ToolStrip final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit ToolStrip (NotesView& v) : view (v)
    {
        tagElement (*this, "arrangement/notes/tools");
        addAndMakeVisible (row);
    }

    void refresh() { row.refresh(); }

    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto folded = view.now.toolsFolded, column = isColumn();
        setTooltip (folded ? "The tools, folded: click to open them, or drag them to another side."
                           : "Drag to put the tools along the top or down a side; double-click folds them to this grip.");
        auto area = getLocalBounds().reduced (column ? t.space.xxs : t.space.xs, column ? t.space.xs : t.space.xxs);
        grip = folded ? getLocalBounds() : column ? area.removeFromTop (t.space.m) : area.removeFromLeft (t.space.m);
        row.setVisible (! folded);
        row.setBounds (area);
        row.setColumn (column);
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto side = view.layout.tools;
        paintHeader (g, *this, t, getLocalBounds().toFloat(), "arrangement/notes/tools",
                     side == DockSide::left ? Side::right : side == DockSide::right ? Side::left : Side::bottom);
        paintGrip (g, t, grip.toFloat(), t.roles.textFaint);
        if (view.source != nullptr && ! isColumn() && ! view.now.toolsFolded)   // what's open, named at the right
        {
            const auto free = getLocalBounds().withLeft (row.getX() + row.end()).reduced (t.space.s, 0);
            g.setColour (t.roles.textMuted);
            ThemeText::draw (g, t, TextStyle::small, view.source->name(), free.toFloat(), juce::Justification::centredRight);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.getNumberOfClicks() == 1)
            justOpened = false;
    }
    void mouseDrag (const juce::MouseEvent& e) override { view.dragPart (NotesLayout::Part::tools, e); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        view.dropPart (NotesLayout::Part::tools);
        if (e.mouseWasClicked() && view.now.toolsFolded)
        {
            justOpened = true;   // a double-click's second half doesn't fold it again
            view.changeLayout ([] (NotesLayout& l) { l.fold (NotesLayout::Part::tools, false); });
        }
    }
    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        if (! justOpened)
            view.changeLayout ([] (NotesLayout& l) { l.fold (NotesLayout::Part::tools, true); });
    }

private:
    NotesView& view;
    wwd::ToolRow row { view.toolSet };
    juce::Rectangle<int> grip;
    bool justOpened = false;

    bool isColumn() const { return view.layout.tools != DockSide::top; }
};
} // namespace wwd
