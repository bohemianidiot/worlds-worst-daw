#pragma once

#include "Actions.h"

namespace wwd
{
struct Theme;

/** Every window's tools (tools.md), with their icons and pointers. A tool two windows have is one tool: same icon, same key. */
enum class Tool { pointer, slip, stretch, range, draw, split, mute, erase, line, marker };

/** A tool's icon in a unit square (DRAFT shapes, until M14's icon pass): stroked in the button's text colour. */
juce::Path toolIcon (Tool);

/** A tool's pointer (9.10 f): its icon, drawn from the theme (ink with a halo so it reads on any fill) at the
    display's scale so it stays crisp, hotspot at the tool's working point, in points. */
struct ToolPointer
{
    juce::ScaledImage image;
    juce::Point<int> hotspot;
};
ToolPointer toolPointer (const Theme&, Tool, float scale);
/** What shows where the tool in hand does nothing: a barred circle, drawn the same way. */
ToolPointer refusingPointer (const Theme&, float scale);

/** A window's tools and the one in hand, for the session (tools.md "One tool row for every window"). The window makes one
    from its list, gives each action to `choose`, and passes on its key changes, a lost focus and Esc. */
class ToolSet
{
public:
    /** A tool, its action (every window's, so its key is one key), what it does in this window, and the actions its button opens
        when it's held. A tool among another's `variants` has no button of its own: it shows on that one while it's in hand. */
    struct Item { Tool tool; const char* action; juce::String does; std::vector<const char*> variants {}; };

    ToolSet (juce::Component& window, Actions& a, std::vector<Item> list) : items (std::move (list)), component (window), actions (a) {}

    /** The tool in hand changed: the row, Properties and what the window draws for it. */
    std::function<void()> onChange;

    Tool get() const { return tool; }
    void set (Tool);
    /** By its action: tapping its key changes tool; holding it borrows the tool until the key is let go. From a menu, a button
        or the palette nothing is held, and the tool simply changes. */
    void choose (const Item&);
    void keysChanged();
    void stopBorrowing() { borrow = {}; }
    /** Esc: back to the Pointer. False if it was in hand already. */
    bool putDown();

    /** A tool's pointer over the window. */
    juce::MouseCursor pointerOf (Tool) const;
    juce::MouseCursor pointer() const { return pointerOf (tool); }
    /** Where it does nothing. */
    juce::MouseCursor refusal() const { return drawnPointer ({}); }
    /** The tool in hand, as this window has it. */
    const Item& item() const;
    /** What its button says: name, key, what it does. */
    juce::String tipFor (const Item&) const;
    /** The tools with a button. */
    std::vector<const Item*> row() const;
    /** What holding a tool's button opens: it and its variants, each with its icon. */
    juce::PopupMenu variantsOf (const Item&) const;

    const std::vector<Item> items;

private:
    bool isKeyDown (const juce::String& actionId) const;

    juce::Component& component;
    Actions& actions;
    Tool tool = Tool::pointer;
    /** A tool key held down: let go after `holdMs`, it goes back to the tool before (Bitwig's borrow). */
    struct Borrow { juce::String id; Tool before = Tool::pointer; juce::uint32 since = 0; } borrow;
    static constexpr juce::uint32 holdMs = 250;   // DRAFT

    /** The last pointer drawn: again only when the tool, its colours or the display's scale change. */
    juce::MouseCursor drawnPointer (std::optional<Tool>) const;
    struct Drawn { std::optional<Tool> tool; juce::Colour ink, halo; float scale; juce::MouseCursor cursor; };
    mutable std::optional<Drawn> drawn;
};

/** A button for each of a window's tools, the one in hand lit: along a row (narrower where there's little room), or down a column. Clicks between the buttons go
    to what holds it. The tools' options are in Properties. */
class ToolRow final : public juce::Component
{
public:
    explicit ToolRow (ToolSet&);
    ~ToolRow() override;

    void refresh();
    void setColumn (bool);
    /** Where the buttons end. */
    int end() const;
    void resized() override;

private:
    class Button;
    ToolSet& tools;
    juce::OwnedArray<Button> buttons;
    bool column = false;
};
} // namespace wwd
