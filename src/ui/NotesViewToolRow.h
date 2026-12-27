#pragma once

#include "NotesView.h"
#include "theme/Material.h"
#include "theme/ThemeText.h"
#include "theme/Elements.h"

namespace wwd
{
struct ToolInfo { NotesView::Tool tool; const char* action; };
inline const ToolInfo toolList[] = {
    { NotesView::Tool::pointer, "notes.pointerTool" }, { NotesView::Tool::draw, "notes.drawTool" },
    { NotesView::Tool::split, "notes.splitTool" },     { NotesView::Tool::erase, "notes.eraseTool" },
    { NotesView::Tool::line, "notes.lineTool" },
};

/** A tool's button. A tool with variants opens them on a press held 400 ms (Adobe's tool groups; DRAFT time) and shows
    a small mark in its corner that says so; one without has no mark. A right-click never opens variants. */
class ToolButton final : public juce::TextButton, private juce::Timer
{
public:
    explicit ToolButton (NotesView::Tool t) : tool (t) { setWantsKeyboardFocus (false); }

    std::function<void()> onVariants;
    /** True once, after a held press opened the menu: the click that ends it changes nothing. */
    bool takeHeld() { return std::exchange (held, false); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        held = false;
        if (e.mods.isPopupMenu())   // a right-click never switches the tool or opens variants
            return;
        if (onVariants != nullptr)
            startTimer (400);
        juce::TextButton::mouseDown (e);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        stopTimer();
        if (e.mods.isPopupMenu())
            return;
        juce::TextButton::mouseUp (e);
    }

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto on = getToggleState();
        getLookAndFeel().drawButtonBackground (g, *this, findColour (on ? buttonOnColourId : buttonColourId), highlighted, down);
        const auto area = getLocalBounds().toFloat().reduced ((float) t.space.xs);
        const auto side = std::min (area.getWidth(), area.getHeight());
        auto icon = toolIcon (tool);
        icon.applyTransform (juce::AffineTransform::scale (side).translated (area.getCentreX() - side / 2, area.getCentreY() - side / 2));
        g.setColour (ThemeLookAndFeel::buttonInk (*this, down));
        g.strokePath (icon, juce::PathStrokeType ((float) t.line * 1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        if (onVariants != nullptr)   // the variants mark: a small triangle in the bottom-right corner, in the icon's colour
        {
            const auto r = getLocalBounds().toFloat().reduced ((float) t.space.xxs);
            const auto m = (float) t.space.xs + (float) t.line;
            juce::Path mark;
            mark.addTriangle (r.getRight(), r.getBottom() - m, r.getRight(), r.getBottom(), r.getRight() - m, r.getBottom());
            g.fillPath (mark);
        }
    }

    const NotesView::Tool tool;

private:
    bool held = false;

    void timerCallback() override
    {
        stopTimer();
        if (isDown() && onVariants != nullptr)
        {
            held = true;
            onVariants();
        }
    }
};

/** The tool row (midi-tools.md, properties-portal.md "The Notes panel's inner layout"): its grip, a button per tool, the
    current one lit, and what's open. Along the top, or stood on its side as a column. Drag it to dock it elsewhere in the
    panel; double-click folds it to its grip. The tools' options are in Properties. */
class NotesView::ToolRow final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit ToolRow (NotesView& v) : view (v)
    {
        tagElement (*this, "arrangement/notes/tools");
        for (const auto& info : toolList)
        {
            auto* b = buttons.add (new ToolButton (info.tool));
            b->onClick = [this, b, t = info.tool] { if (! b->takeHeld()) view.setTool (t); };
            addAndMakeVisible (b);
        }
        refresh();
    }

    void refresh()
    {
        for (int i = 0; i < buttons.size(); ++i)
        {
            const auto* info = findAction (toolList[i].action);
            const auto key = view.actions.shortcutOf != nullptr ? view.actions.shortcutOf (info->id) : juce::String();
            buttons[i]->setToggleState (view.tool == toolList[i].tool, juce::dontSendNotification);
            buttons[i]->setTooltip (info->name + (key.isNotEmpty() ? "  (" + key + "; hold the key to borrow)" : juce::String()) + ". " + info->description
                                    + ". Its options are in Properties." + (buttons[i]->onVariants != nullptr ? " Hold for more tools." : juce::String()));
        }
        repaint();
    }

    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto folded = view.layout.toolsFolded, column = isColumn();
        setTooltip (folded ? "The tools, folded: click to open them, or drag them to another side."
                           : "Drag to put the tools along the top or down a side; double-click folds them to this grip.");
        auto area = getLocalBounds().reduced (column ? t.space.xxs : t.space.xs, column ? t.space.xs : t.space.xxs);
        grip = folded ? getLocalBounds() : column ? area.removeFromTop (t.space.m) : area.removeFromLeft (t.space.m);
        for (auto* b : buttons)
        {
            b->setVisible (! folded);
            if (column)
            {
                b->setBounds (area.removeFromTop (area.getWidth()));
                area.removeFromTop (t.space.xxs);
            }
            else
            {
                b->setBounds (area.removeFromLeft (area.getHeight() + t.space.s));
                area.removeFromLeft (t.space.xxs);
            }
        }
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto side = view.layout.tools;
        paintHeader (g, *this, t, getLocalBounds().toFloat(), "arrangement/notes/tools",
                     side == DockSide::left ? Side::right : side == DockSide::right ? Side::left : Side::bottom);
        paintGrip (g, t, grip.toFloat(), t.roles.textFaint);
        if (view.source != nullptr && ! isColumn() && ! view.layout.toolsFolded)   // what's open, named at the right
        {
            const auto free = getLocalBounds().withLeft (buttons.getLast()->getRight()).reduced (t.space.s, 0);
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
        if (e.mouseWasClicked() && view.layout.toolsFolded)
        {
            justOpened = true;   // a double-click's second half doesn't fold it again
            view.changeLayout ([] (NotesLayout& l) { l.toolsFolded = false; });
        }
    }
    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        if (! justOpened)
            view.changeLayout ([] (NotesLayout& l) { l.toolsFolded = true; });
    }

private:
    NotesView& view;
    juce::OwnedArray<ToolButton> buttons;
    juce::Rectangle<int> grip;
    bool justOpened = false;

    bool isColumn() const { return view.layout.tools != DockSide::top; }
};
} // namespace wwd
