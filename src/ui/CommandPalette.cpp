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
    results.clear();
    const auto found = searchActions (search.getText(), actions.recent);
    if (search.getText().trim().isEmpty())   // the recently used, then every action under its category, as menus group them
    {
        juce::String heading;
        const auto add = [&] (const juce::String& under, const ActionInfo* a)
        {
            if (under != heading)
                results.push_back ({ nullptr, under });
            heading = under;
            results.push_back ({ a, {} });
        };
        juce::StringArray categories;
        for (const auto& a : allActions())
            categories.addIfNotAlreadyThere (a.category);
        for (const auto* a : found)
            if (actions.recent.contains (a->id))
                add ("Recently used", a);
        for (const auto& category : categories)
            for (const auto& a : allActions())
                if (a.category == category)
                    add (category, &a);
    }
    else
    {
        // Those that can run first, each part keeping the search's order (actions.md: disabled ones show greyed below).
        for (const auto runs : { true, false })
            for (const auto* a : found)
                if (actions.isEnabled (a->id, target) == runs)
                    results.push_back ({ a, {} });
    }
    highlighted = juce::jlimit (0, std::max (0, (int) results.size() - 1), highlighted);
    if (! results.empty() && results[(size_t) highlighted].action == nullptr)
        ++highlighted;   // a heading always has an action under it
    repaint();
}

bool CommandPalette::underCategory (int row) const
{
    for (; row >= 0; --row)
        if (results[(size_t) row].action == nullptr)
            return results[(size_t) row].heading == results[(size_t) row + 1].action->category;
    return false;
}

void CommandPalette::move (int by)
{
    if (results.empty())
        return;
    const auto last = (int) results.size() - 1;
    auto to = juce::jlimit (0, last, highlighted + by);
    if (results[(size_t) to].action == nullptr)
        to = by < 0 && to > 0 ? to - 1 : to + 1;
    highlighted = to;
    const auto top = highlighted > 0 && results[(size_t) highlighted - 1].action == nullptr ? highlighted - 1 : highlighted;   // its heading too
    first = juce::jlimit (highlighted - shown + 1, top, first);
    repaint();
}

void CommandPalette::runHighlighted()
{
    if (highlighted >= (int) results.size() || results[(size_t) highlighted].action == nullptr)
        return;
    const auto id = results[(size_t) highlighted].action->id;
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
        const auto& result = results[(size_t) (first + row)];
        if (result.action == nullptr)
        {
            lf.drawPopupMenuSectionHeader (g, rowArea (row), result.heading);
            continue;
        }
        const auto& a = *result.action;
        const auto label = underCategory (first + row) ? actions.nameOf (a.id, target) : labelOf (a, actions, target);
        const auto shortcut = actions.shortcutOf != nullptr ? actions.shortcutOf (a.id) : juce::String();
        lf.drawPopupMenuItem (g, rowArea (row), false, actions.isEnabled (a.id, target), first + row == highlighted,
                              actions.isTicked (a.id, target), false, label, shortcut, nullptr, nullptr);
    }
}

void CommandPalette::mouseMove (const juce::MouseEvent& e)
{
    for (int row = 0; row < shown && first + row < (int) results.size(); ++row)
        if (rowArea (row).contains (e.getPosition()) && highlighted != first + row && results[(size_t) (first + row)].action != nullptr)
        {
            highlighted = first + row;
            repaint();
        }
}

void CommandPalette::mouseDown (const juce::MouseEvent& e)
{
    for (int row = 0; row < shown && first + row < (int) results.size(); ++row)
        if (rowArea (row).contains (e.getPosition()) && results[(size_t) (first + row)].action != nullptr)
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
