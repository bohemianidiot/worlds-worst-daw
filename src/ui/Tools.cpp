#include "Tools.h"
#include "theme/ThemeLookAndFeel.h"

namespace wwd
{
juce::Path toolIcon (Tool tool)
{
    juce::Path p;
    switch (tool)
    {
        case Tool::pointer:   // an arrow
            p.startNewSubPath (0.25f, 0.1f); p.lineTo (0.25f, 0.85f); p.lineTo (0.45f, 0.65f); p.lineTo (0.6f, 0.95f);
            p.lineTo (0.7f, 0.9f); p.lineTo (0.55f, 0.6f); p.lineTo (0.8f, 0.6f); p.closeSubPath();
            break;
        case Tool::slip:      // arrows both ways, inside edges that stay
            p.startNewSubPath (0.08f, 0.15f); p.lineTo (0.08f, 0.85f);
            p.startNewSubPath (0.92f, 0.15f); p.lineTo (0.92f, 0.85f);
            p.startNewSubPath (0.24f, 0.5f); p.lineTo (0.76f, 0.5f);
            p.startNewSubPath (0.38f, 0.34f); p.lineTo (0.24f, 0.5f); p.lineTo (0.38f, 0.66f);
            p.startNewSubPath (0.62f, 0.34f); p.lineTo (0.76f, 0.5f); p.lineTo (0.62f, 0.66f);
            break;
        case Tool::stretch:   // lines drawing apart, over an arrow the way they go
            for (const auto x : { 0.1f, 0.24f, 0.46f, 0.78f })
            {
                p.startNewSubPath (x, 0.12f); p.lineTo (x, 0.56f);
            }
            p.startNewSubPath (0.1f, 0.78f); p.lineTo (0.9f, 0.78f);
            p.startNewSubPath (0.75f, 0.64f); p.lineTo (0.9f, 0.78f); p.lineTo (0.75f, 0.92f);
            break;
        case Tool::range:     // the text cursor's bar between two ends
            p.startNewSubPath (0.3f, 0.15f); p.lineTo (0.1f, 0.15f); p.lineTo (0.1f, 0.85f); p.lineTo (0.3f, 0.85f);
            p.startNewSubPath (0.7f, 0.15f); p.lineTo (0.9f, 0.15f); p.lineTo (0.9f, 0.85f); p.lineTo (0.7f, 0.85f);
            p.startNewSubPath (0.5f, 0.3f); p.lineTo (0.5f, 0.7f);
            break;
        case Tool::draw:      // a pencil
            p.startNewSubPath (0.15f, 0.85f); p.lineTo (0.2f, 0.65f); p.lineTo (0.7f, 0.15f); p.lineTo (0.85f, 0.3f);
            p.lineTo (0.35f, 0.8f); p.closeSubPath();
            break;
        case Tool::split:     // a razor blade (cut edge, slot) over the line it cuts along
            p.startNewSubPath (0.1f, 0.65f); p.lineTo (0.1f, 0.35f); p.lineTo (0.9f, 0.35f); p.lineTo (0.9f, 0.65f); p.closeSubPath();
            p.addRectangle (0.3f, 0.45f, 0.4f, 0.1f);
            p.startNewSubPath (0.5f, 0.05f); p.lineTo (0.5f, 0.25f);
            p.startNewSubPath (0.5f, 0.75f); p.lineTo (0.5f, 0.95f);
            break;
        case Tool::mute:      // a speaker, crossed out
            p.startNewSubPath (0.1f, 0.38f); p.lineTo (0.28f, 0.38f); p.lineTo (0.5f, 0.18f); p.lineTo (0.5f, 0.82f);
            p.lineTo (0.28f, 0.62f); p.lineTo (0.1f, 0.62f); p.closeSubPath();
            p.startNewSubPath (0.64f, 0.38f); p.lineTo (0.9f, 0.62f);
            p.startNewSubPath (0.9f, 0.38f); p.lineTo (0.64f, 0.62f);
            break;
        case Tool::erase:     // an eraser
            p.startNewSubPath (0.1f, 0.6f); p.lineTo (0.5f, 0.2f); p.lineTo (0.9f, 0.6f); p.lineTo (0.65f, 0.85f);
            p.lineTo (0.35f, 0.85f); p.closeSubPath();
            p.startNewSubPath (0.3f, 0.4f); p.lineTo (0.7f, 0.8f);
            break;
        case Tool::line:      // a line rising between two points
            p.addRectangle (0.08f, 0.68f, 0.18f, 0.18f);
            p.startNewSubPath (0.26f, 0.77f); p.cubicTo (0.65f, 0.77f, 0.35f, 0.23f, 0.74f, 0.23f);
            p.addRectangle (0.74f, 0.14f, 0.18f, 0.18f);
            break;
        case Tool::marker:    // a warp marker: its diamond over the line it pins
            p.startNewSubPath (0.5f, 0.08f); p.lineTo (0.7f, 0.28f); p.lineTo (0.5f, 0.48f); p.lineTo (0.3f, 0.28f); p.closeSubPath();
            p.startNewSubPath (0.5f, 0.48f); p.lineTo (0.5f, 0.92f);
            break;
    }
    return p;
}

namespace
{
/** An icon as a pointer, its hotspot at `hot` in the unit square. */
ToolPointer pointerFrom (const Theme& t, juce::Path icon, juce::Point<float> hot, float scale)
{
    const auto logical = (float) (t.size.row + t.size.row / 4);
    const auto side = juce::roundToInt (logical * scale);
    const auto pad = (float) t.space.xs * scale;
    const auto span = (float) side - 2 * pad;
    juce::Image image (juce::Image::ARGB, side, side, true);
    {
        juce::Graphics g (image);
        icon.applyTransform (juce::AffineTransform::scale (span).translated (pad, pad));
        g.setColour (t.roles.surface);
        g.strokePath (icon, juce::PathStrokeType ((float) t.line * 3.0f * scale, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (t.roles.textPrimary);
        g.strokePath (icon, juce::PathStrokeType ((float) t.line * 1.5f * scale, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    // In points, not the picture's pixels: a hotspot outside its size in points is one macOS can't use.
    return { juce::ScaledImage (image, scale), ((juce::Point<float> (pad, pad) + hot * span) / scale).roundToInt() };
}
} // namespace

ToolPointer toolPointer (const Theme& t, Tool tool, float scale)
{
    return pointerFrom (t, toolIcon (tool), tool == Tool::draw ? juce::Point (0.15f, 0.85f)    // the pencil's point
                                          : tool == Tool::erase ? juce::Point (0.5f, 0.8f)     // the eraser's edge
                                          : juce::Point (0.5f, 0.5f), scale);                  // the blade's cut
}

ToolPointer refusingPointer (const Theme& t, float scale)
{
    juce::Path p;
    p.addEllipse (0.2f, 0.2f, 0.6f, 0.6f);
    p.startNewSubPath (0.29f, 0.29f);
    p.lineTo (0.71f, 0.71f);
    return pointerFrom (t, p, { 0.5f, 0.5f }, scale);
}

//==============================================================================
void ToolSet::set (Tool t)
{
    tool = t;
    if (onChange != nullptr)
        onChange();
    actions.onRun();   // menus' ticks
    juce::Desktop::getInstance().getMainMouseSource().triggerFakeMove();   // its pointer at once, before the mouse moves
    component.repaint();
}

bool ToolSet::isKeyDown (const juce::String& id) const
{
    if (actions.keysOf == nullptr)
        return false;
    const auto mods = juce::ModifierKeys::getCurrentModifiersRealtime().withoutMouseButtons();
    for (const auto& k : actions.keysOf (id))
        if (juce::KeyPress::isKeyCurrentlyDown (k.getKeyCode()) && k.getModifiers().withoutMouseButtons() == mods)
            return true;
    return false;
}

void ToolSet::choose (const Item& item)
{
    // Run by its key: remember the tool before, in case the key is held (key repeats change nothing).
    const auto held = isKeyDown (item.action);
    if (held && borrow.id == item.action)
        return;
    const auto before = borrow.id.isNotEmpty() ? borrow.before : tool;   // a second key while one is held: back to the first's
    borrow = held ? Borrow { item.action, before, juce::Time::getMillisecondCounter() } : Borrow {};
    set (item.tool);
}

void ToolSet::keysChanged()
{
    if (borrow.id.isEmpty() || isKeyDown (borrow.id))
        return;
    if (juce::Time::getMillisecondCounter() - borrow.since >= holdMs)
        set (borrow.before);   // a borrow: let go, back to the tool before
    borrow = {};
}

bool ToolSet::putDown()
{
    if (tool == Tool::pointer)
        return false;
    set (Tool::pointer);
    return true;
}

juce::MouseCursor ToolSet::pointerOf (Tool t) const { return drawnPointer (t); }

juce::MouseCursor ToolSet::drawnPointer (std::optional<Tool> t) const
{
    const auto& theme = ThemeLookAndFeel::theme (component);
    const auto scale = (float) juce::Desktop::getInstance().getDisplays().getDisplayForRect (component.getScreenBounds())->scale;
    const auto ink = theme.roles.textPrimary, halo = theme.roles.surface;
    if (! drawn.has_value() || drawn->tool != t || drawn->ink != ink || drawn->halo != halo || drawn->scale != scale)
    {
        const auto picture = t.has_value() ? toolPointer (theme, *t, scale) : refusingPointer (theme, scale);
        drawn = Drawn { t, ink, halo, scale, juce::MouseCursor (picture.image, picture.hotspot) };
    }
    return drawn->cursor;
}

const ToolSet::Item& ToolSet::item() const
{
    for (const auto& one : items)
        if (one.tool == tool)
            return one;
    jassertfalse;   // a tool this window doesn't have
    return items.front();
}

juce::String ToolSet::tipFor (const Item& item) const
{
    const auto* info = findAction (item.action);
    const auto key = actions.shortcutOf != nullptr ? actions.shortcutOf (info->id) : juce::String();
    return info->name + (key.isNotEmpty() ? "  (" + key + "; hold the key to borrow)" : juce::String()) + ". " + item.does + ". Its options are in Properties.";
}

std::vector<const ToolSet::Item*> ToolSet::row() const
{
    const auto isVariant = [this] (const Item& item)
    {
        return std::any_of (items.begin(), items.end(), [&item] (const Item& other)
                            { return std::any_of (other.variants.begin(), other.variants.end(), [&item] (auto* id) { return juce::String (id) == item.action; }); });
    };
    std::vector<const Item*> shown;
    for (const auto& one : items)
        if (! isVariant (one))
            shown.push_back (&one);
    return shown;
}

juce::PopupMenu ToolSet::variantsOf (const Item& head) const
{
    const auto& t = ThemeLookAndFeel::theme (component);
    auto* scope = dynamic_cast<ActionScope*> (&component);
    juce::PopupMenu menu;
    const auto add = [&] (const char* id)
    {
        const auto same = std::find_if (items.begin(), items.end(), [id] (const Item& item) { return juce::String (item.action) == id; });
        auto icon = std::make_unique<juce::DrawablePath>();
        icon->setPath (toolIcon (same != items.end() ? same->tool : head.tool));
        icon->setFill (juce::Colours::transparentBlack);
        icon->setStrokeFill (actions.isTicked (id, scope) ? t.roles.accent : actions.isEnabled (id, scope) ? t.roles.textPrimary : t.roles.textDisabled);
        icon->setStrokeType (juce::PathStrokeType (0.1f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));   // of the icon's own size
        actions.addTo (menu, id, scope, {}, std::move (icon));
    };
    add (head.action);
    for (const auto* id : head.variants)
        add (id);
    return menu;
}

//==============================================================================
/** A tool's button. A tool with variants opens them on a press held 400 ms (Adobe's tool groups; DRAFT time) and shows
    a small mark in its corner that says so; one without has no mark. A right-click never opens variants. */
class ToolRow::Button final : public juce::TextButton, private juce::Timer
{
public:
    explicit Button (const ToolSet::Item& i) : item (i), tool (i.tool) { setWantsKeyboardFocus (false); }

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

    const ToolSet::Item& item;
    Tool tool;   // the one it shows: its own, or its variant in hand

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

ToolRow::ToolRow (ToolSet& t) : tools (t)
{
    setInterceptsMouseClicks (false, true);
    for (const auto* item : tools.row())
    {
        auto* b = buttons.add (new Button (*item));
        b->onClick = [this, b] { if (! b->takeHeld()) tools.set (b->tool); };
        if (! item->variants.empty())
            b->onVariants = [this, b] { tools.variantsOf (b->item).showMenuAsync (juce::PopupMenu::Options().withTargetComponent (b)); };
        addAndMakeVisible (b);
    }
    refresh();
}

ToolRow::~ToolRow() = default;

void ToolRow::refresh()
{
    const auto& inHand = tools.item();
    for (auto* b : buttons)
    {
        const auto& variants = b->item.variants;
        const auto isIts = std::any_of (variants.begin(), variants.end(), [&inHand] (auto* id) { return juce::String (id) == inHand.action; });
        b->tool = isIts ? inHand.tool : b->item.tool;
        b->setToggleState (tools.get() == b->tool, juce::dontSendNotification);
        b->setTooltip (tools.tipFor (isIts ? inHand : b->item) + (b->onVariants != nullptr ? " Hold for more tools." : juce::String()));
    }
    repaint();
}

void ToolRow::setColumn (bool is)
{
    column = is;
    resized();
}

int ToolRow::end() const { return column ? buttons.getLast()->getBottom() : buttons.getLast()->getRight(); }

void ToolRow::resized()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto area = getLocalBounds();
    const auto count = std::max (1, buttons.size());
    const auto width = std::min (area.getHeight() + t.space.s, (area.getWidth() - (count - 1) * t.space.xxs) / count);
    for (auto* b : buttons)
        if (column)
        {
            b->setBounds (area.removeFromTop (area.getWidth()));
            area.removeFromTop (t.space.xxs);
        }
        else
        {
            b->setBounds (area.removeFromLeft (width));
            area.removeFromLeft (t.space.xxs);
        }
}
} // namespace wwd
