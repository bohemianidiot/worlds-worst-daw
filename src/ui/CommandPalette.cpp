#include "CommandPalette.h"
#include "theme/ThemeLookAndFeel.h"

namespace wwd
{
namespace
{
juce::String labelOf (const ActionInfo& a, const Actions& actions, ActionScope* target) { return a.category + ": " + actions.nameOf (a.id, target); }
} // namespace

CommandPalette::CommandPalette (Actions& a) : actions (a)
{
    setWantsKeyboardFocus (false);
    setMouseClickGrabsKeyboardFocus (false);   // a click on a row leaves the keys in the field
    addAndMakeVisible (search);
    search.addKeyListener (this);
    search.onTextChange = [this] { highlighted = first = 0; refresh(); };
    search.onReturnKey = [this] { runHighlighted(); };
    search.onEscapeKey = [this] { close(); };
    search.onFocusLost = [this] { close(); };   // a click anywhere else
    setVisible (false);
}

void CommandPalette::open (juce::Rectangle<int> area, ActionScope* scope)
{
    target = scope;
    const auto& t = ThemeLookAndFeel::theme (*this);
    search.clear();
    highlighted = first = 0;

    // As wide as the widest row needs (its label and shortcut, as a menu measures them), within the area.
    auto& lf = getLookAndFeel();
    int width = 0;
    for (const auto& a : allActions())
    {
        int w = 0, h = 0;
        const auto shortcut = actions.shortcutOf != nullptr ? actions.shortcutOf (a.id) : juce::String();
        lf.getIdealPopupMenuItemSize (labelOf (a, actions, target) + shortcut, false, -1, w, h);
        width = std::max (width, w);
    }
    width = std::min (width + t.space.xxl + 2 * t.space.s, area.getWidth());   // a gap between label and shortcut
    const auto rows = std::max (1, (area.getHeight() / 2 - t.size.row) / rowHeight());   // DRAFT: up to half the area tall
    setBounds (area.getCentreX() - width / 2, area.getY(), width, t.size.row + 2 * t.space.xs + rows * rowHeight());
    shown = rows;
    refresh();
    setVisible (true);
    toFront (false);
    search.grabKeyboardFocus();
    juce::Desktop::getInstance().addGlobalMouseListener (&outsideClick);
}

void CommandPalette::close()
{
    if (! isVisible())
        return;
    juce::Desktop::getInstance().removeGlobalMouseListener (&outsideClick);
    setVisible (false);
    target = nullptr;
}

void CommandPalette::OutsideClick::mouseDown (const juce::MouseEvent& e)
{
    if (! palette.getScreenBounds().contains (e.getScreenPosition()))
        palette.close();
}

int CommandPalette::rowHeight()
{
    int w = 0, h = 0;
    getLookAndFeel().getIdealPopupMenuItemSize ("Ag", false, -1, w, h);
    return std::max (1, h);
}

void CommandPalette::resized()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    search.setBounds (getLocalBounds().reduced (t.space.xs).removeFromTop (t.size.row));
}

juce::Rectangle<int> CommandPalette::rowArea (int row)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    return { 0, search.getBottom() + t.space.xs + row * rowHeight(), getWidth(), rowHeight() };
}

void CommandPalette::refresh()
{
    // Those that can run first, each part keeping the search's order (actions.md: disabled ones show greyed below).
    results = searchActions (search.getText(), actions.recent);
    std::stable_partition (results.begin(), results.end(), [this] (const ActionInfo* a) { return actions.isEnabled (a->id, target); });
    highlighted = juce::jlimit (0, std::max (0, (int) results.size() - 1), highlighted);
    repaint();
}

void CommandPalette::move (int by)
{
    if (results.empty())
        return;
    highlighted = juce::jlimit (0, (int) results.size() - 1, highlighted + by);
    first = juce::jlimit (highlighted - shown + 1, highlighted, first);
    repaint();
}

void CommandPalette::runHighlighted()
{
    if (highlighted >= (int) results.size())
        return;
    const auto id = results[(size_t) highlighted]->id;
    auto* scope = target;
    if (! actions.isEnabled (id, scope))
        return;
    close();
    actions.run (id, scope);
}

bool CommandPalette::keyPressed (const juce::KeyPress& key, juce::Component*)
{
    if (key == juce::KeyPress::upKey)       { move (-1); return true; }
    if (key == juce::KeyPress::downKey)     { move (1); return true; }
    if (key == juce::KeyPress::pageUpKey)   { move (-shown); return true; }
    if (key == juce::KeyPress::pageDownKey) { move (shown); return true; }
    return false;
}

void CommandPalette::paint (juce::Graphics& g)
{
    auto& lf = getLookAndFeel();
    lf.drawPopupMenuBackground (g, getWidth(), getHeight());
    if (results.empty())
    {
        lf.drawPopupMenuItem (g, rowArea (0), false, false, false, false, false, "No action has that name", {}, nullptr, nullptr);
        return;
    }
    for (int row = 0; row < shown && first + row < (int) results.size(); ++row)
    {
        const auto& a = *results[(size_t) (first + row)];
        const auto shortcut = actions.shortcutOf != nullptr ? actions.shortcutOf (a.id) : juce::String();
        lf.drawPopupMenuItem (g, rowArea (row), false, actions.isEnabled (a.id, target), first + row == highlighted,
                              actions.isTicked (a.id, target), false, labelOf (a, actions, target), shortcut, nullptr, nullptr);
    }
}

void CommandPalette::mouseMove (const juce::MouseEvent& e)
{
    for (int row = 0; row < shown && first + row < (int) results.size(); ++row)
        if (rowArea (row).contains (e.getPosition()) && highlighted != first + row)
        {
            highlighted = first + row;
            repaint();
        }
}

void CommandPalette::mouseDown (const juce::MouseEvent& e)
{
    for (int row = 0; row < shown && first + row < (int) results.size(); ++row)
        if (rowArea (row).contains (e.getPosition()))
        {
            highlighted = first + row;
            runHighlighted();
            return;
        }
}

void CommandPalette::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    const auto most = std::max (0, (int) results.size() - shown);
    first = juce::jlimit (0, most, first + (wheel.deltaY < 0 ? 1 : -1));
    repaint();
}
} // namespace wwd
