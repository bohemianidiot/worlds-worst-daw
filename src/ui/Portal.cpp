#include "Portal.h"
#include "engine/AudioEngine.h"
#include "theme/Elements.h"
#include "theme/Material.h"
#include "theme/ThemeText.h"

namespace wwd
{
namespace
{
using Range = SliderRange;

juce::String rangeText (const Range& r) { return juce::String (r.min) + " " + juce::String (r.max) + " " + juce::String (r.step) + (r.fine ? " fine" : " even"); }

std::optional<Range> parseRange (const juce::String& s)
{
    const auto parts = juce::StringArray::fromTokens (s, " ", "");
    if (parts.size() < 4)
        return std::nullopt;
    Range r { parts[0].getDoubleValue(), parts[1].getDoubleValue(), parts[2].getDoubleValue(), parts[3] == "fine" };
    if (! (r.max > r.min) || r.step < 0.0)
        return std::nullopt;
    return r;
}

/** The number in typed text, if there is one ("20", "-5", "+5", "20%"). */
std::optional<double> plainNumber (const juce::String& typed)
{
    const auto t = typed.trim().trimCharactersAtEnd ("%").trim();
    if (t.isEmpty() || ! t.containsAnyOf ("0123456789"))
        return std::nullopt;
    return t.getDoubleValue();
}

/** The tab's reset mark: most of a circle with an arrowhead (two short strokes) at its open end. */
juce::Path resetIcon (juce::Rectangle<float> r)
{
    juce::Path p;
    const auto c = r.getCentre();
    const auto radius = std::min (r.getWidth(), r.getHeight()) * 0.26f;
    const auto from = juce::MathConstants<float>::pi * 0.25f, to = juce::MathConstants<float>::twoPi;   // clockwise from 12 o'clock
    p.addCentredArc (c.x, c.y, radius, radius, 0.0f, from, to, true);
    const auto end = c.getPointOnCircumference (radius, from);   // the arc's start: the head points back along it
    const auto head = radius * 0.6f;
    p.startNewSubPath (end.translated (-head, -head * 0.15f));
    p.lineTo (end);
    p.lineTo (end.translated (head * 0.1f, -head));
    return p;
}

/** The presets mark: three short lines. */
juce::Path presetsIcon (juce::Rectangle<float> r)
{
    juce::Path p;
    const auto w = std::min (r.getWidth(), r.getHeight()) * 0.5f;
    const auto c = r.getCentre();
    for (int i = -1; i <= 1; ++i)
    {
        p.startNewSubPath (c.x - w / 2.0f, c.y + (float) i * w / 3.0f);
        p.lineTo (c.x + w / 2.0f, c.y + (float) i * w / 3.0f);
    }
    return p;
}

constexpr int dragSlop = 4;
} // namespace

//======================================================================================================================
struct Portal::Saved
{
    static juce::String get (const Portal& p, const juce::String& name)
    {
        return p.storage != nullptr ? p.storage->getPortalState (p.description.key + "." + name) : memory()[p.description.key + "." + name];
    }
    static void set (const Portal& p, const juce::String& name, const juce::String& value)
    {
        if (p.storage != nullptr)
            p.storage->setPortalState (p.description.key + "." + name, value);
        else
            memory()[p.description.key + "." + name] = value;
    }
    /** Without app settings (tests), the session's. */
    static std::map<juce::String, juce::String>& memory() { static std::map<juce::String, juce::String> m; return m; }
};

//======================================================================================================================
/** One row's label and control. A slider's value can be clicked and typed (Enter keeps, Esc leaves it). */
class Portal::RowView final : public juce::Component,
                              public juce::SettableTooltipClient
{
public:
    RowView (Portal& p, const PortalRow& r, juce::String o) : portal (p), row (r), owner (std::move (o))
    {
        setTooltip (row.tip);
        switch (row.kind)
        {
            case PortalRow::Kind::toggle:
            {
                auto b = std::make_unique<juce::ToggleButton>();
                b->setWantsKeyboardFocus (false);
                b->setTooltip (row.tip);
                b->onClick = [this, raw = b.get()] { if (! updating) change ([&] { row.set (raw->getToggleState() ? 1.0 : 0.0); }); };
                control = std::move (b);
                break;
            }
            case PortalRow::Kind::slider:
            {
                auto s = std::make_unique<juce::Slider> (juce::Slider::LinearHorizontal, juce::Slider::NoTextBox);
                s->setWantsKeyboardFocus (false);
                s->setScrollWheelEnabled (false);   // the wheel scrolls the panel
                s->setTooltip (row.tip);
                s->onValueChange = [this, raw = s.get()] { if (! updating) { row.set (raw->getValue()); portal.refresh(); } };
                s->onDragStart = [this] { if (row.dragStarted) row.dragStarted(); };
                s->onDragEnd = [this] { if (row.dragEnded) row.dragEnded(); };
                control = std::move (s);
                applyRange();
                if (! row.units.empty())
                {
                    unitButton.setWantsKeyboardFocus (false);
                    unitButton.setTooltip ("What this value is measured in. Click for the next; the value stays the same where it can.");
                    unitButton.onClick = [this] { change ([this] { row.setUnit ((row.unit() + 1) % (int) row.units.size()); }); };
                    addAndMakeVisible (unitButton);
                }
                break;
            }
            case PortalRow::Kind::choice:
            {
                auto c = std::make_unique<juce::ComboBox>();
                c->setWantsKeyboardFocus (false);
                c->setTooltip (row.tip);
                c->setTextWhenNothingSelected (row.unset);
                c->onChange = [this, raw = c.get()] { if (! updating && raw->getSelectedItemIndex() >= 0) change ([&] { row.set ((double) raw->getSelectedItemIndex()); }); };
                control = std::move (c);
                break;
            }
            case PortalRow::Kind::field:
                break;
            case PortalRow::Kind::buttons:
                for (const auto& spec : row.buttons)
                {
                    auto* b = buttons.add (new juce::TextButton (spec.name));
                    b->setWantsKeyboardFocus (false);
                    b->setTooltip (spec.tip);
                    b->onClick = [this, click = spec.click] { click(); portal.refresh(); };
                    addAndMakeVisible (b);
                }
                break;
            case PortalRow::Kind::custom:
                control = row.make();
                break;
        }
        if (control != nullptr)
            addAndMakeVisible (*control);
        editor.setWantsKeyboardFocus (true);
        editor.onReturnKey = [this] { finishTyping (true); };
        editor.onEscapeKey = [this] { finishTyping (false); };
        editor.onFocusLost = [this] { finishTyping (true); };
        addChildComponent (editor);
    }

    const PortalRow& row;

    bool applies() const { return row.shown == nullptr || row.shown(); }

    int heightFor (const Theme& t) const
    {
        const auto h = t.size.portalRow;
        switch (row.kind)
        {
            case PortalRow::Kind::slider:  return 2 * h;
            case PortalRow::Kind::custom:  return (row.label.isNotEmpty() && ! row.beside ? h : 0) + (row.customHeight > 0 ? row.customHeight : h);
            default:                       return h;
        }
    }

    void update()
    {
        const juce::ScopedValueSetter<bool> quiet (updating, true);
        const auto on = row.enabled == nullptr || row.enabled();
        if (control != nullptr)
            control->setEnabled (on);
        if (auto* b = dynamic_cast<juce::ToggleButton*> (control.get()))
            b->setToggleState (row.get() > 0.5, juce::dontSendNotification);
        else if (auto* s = dynamic_cast<juce::Slider*> (control.get()))
        {
            applyRange();
            s->setValue (row.get(), juce::dontSendNotification);
            if (! row.units.empty())
            {
                unitButton.setButtonText (row.units[(size_t) row.unit()].name);
                unitButton.setEnabled (on);
            }
        }
        else if (auto* c = dynamic_cast<juce::ComboBox*> (control.get()))
        {
            const auto items = row.options();
            if (items != shownItems)
            {
                c->clear (juce::dontSendNotification);
                c->addItemList (items, 1);
                shownItems = items;
            }
            c->setSelectedItemIndex (juce::roundToInt (row.get()), juce::dontSendNotification);
        }
        else if (row.kind == PortalRow::Kind::custom && row.update != nullptr && control != nullptr)
            row.update (*control);
        for (size_t i = 0; i < row.buttons.size() && (int) i < buttons.size(); ++i)
            buttons[(int) i]->setEnabled (row.buttons[i].enabled == nullptr || row.buttons[i].enabled());
        repaint();
    }

    /** The slider's travel: the user's range for this row, else the row's own. */
    void applyRange()
    {
        auto* s = dynamic_cast<juce::Slider*> (control.get());
        if (s == nullptr)
            return;
        const auto r = portal.rangeOf (row);
        s->setRange (r.min, r.max, r.step);
        s->setDoubleClickReturnValue (true, juce::jlimit (r.min, r.max, row.neutral));
        // Fine near zero: half the travel for the smallest fifth of the range (either side of zero when it spans it).
        if (r.fine)
            s->setSkewFactor (0.5, r.min < 0.0 && r.max > 0.0);
        else
            s->setSkewFactor (1.0);
    }

    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        auto area = getLocalBounds().withTrimmedLeft (row.indent * t.space.l);
        const auto h = t.size.portalRow;
        switch (row.kind)
        {
            case PortalRow::Kind::slider:
                labelArea = area.removeFromTop (h);
                if (! row.units.empty())
                {
                    unitButton.setBounds (labelArea.removeFromRight (2 * h).reduced (0, t.space.xxs));
                    labelArea.removeFromRight (t.space.xs);
                }
                valueArea = labelArea.withTrimmedLeft (labelArea.getWidth() / 2);
                control->setBounds (area);
                break;
            case PortalRow::Kind::field:
                labelArea = area.withWidth (area.getWidth() / 2);
                valueArea = area.withTrimmedLeft (labelArea.getWidth()).reduced (0, t.space.xxs);
                break;
            case PortalRow::Kind::toggle:
                labelArea = area;
                control->setBounds (area.removeFromRight (t.size.switchWidth + t.space.s).reduced (0, t.space.xxs));
                break;
            case PortalRow::Kind::choice:
                labelArea = area.withWidth (area.getWidth() / 2);
                control->setBounds (area.withTrimmedLeft (labelArea.getWidth()).reduced (0, t.space.xxs));
                break;
            case PortalRow::Kind::buttons:
            {
                labelArea = {};
                const auto gap = t.space.xs;
                const auto each = buttons.isEmpty() ? 0 : (area.getWidth() - gap * (buttons.size() - 1)) / buttons.size();
                for (auto* b : buttons)
                {
                    b->setBounds (area.removeFromLeft (each).reduced (0, t.space.xxs));
                    area.removeFromLeft (gap);
                }
                break;
            }
            case PortalRow::Kind::custom:
                if (row.beside)
                {
                    labelArea = area.withWidth (area.getWidth() / 2);
                    control->setBounds (area.withTrimmedLeft (labelArea.getWidth()).reduced (0, t.space.xxs));
                    break;
                }
                labelArea = row.label.isNotEmpty() ? area.removeFromTop (h) : juce::Rectangle<int>();
                if (control != nullptr)
                    control->setBounds (area);
                break;
        }
        if (editor.isVisible())
            editor.setBounds (valueArea);
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto on = row.enabled == nullptr || row.enabled();
        g.setColour (on ? t.roles.textPrimary : t.roles.textDisabled);
        ThemeText::draw (g, t, TextStyle::body, row.label, labelArea.toFloat(), juce::Justification::centredLeft);
        if (row.kind == PortalRow::Kind::slider && ! editor.isVisible())
        {
            g.setColour (t.roles.textMuted);
            ThemeText::draw (g, t, TextStyle::readout, valueText(), valueArea.toFloat(), juce::Justification::centredRight);
        }
        if (row.kind == PortalRow::Kind::field && ! editor.isVisible())   // the chosen value in a darker field, as the pickers'
        {
            paintMaterial (g, valueArea.toFloat(), t.material (MaterialRole::inset, "field"), { t, this, isMouseOver() && on });
            g.setColour (on ? t.roles.textPrimary : t.roles.textDisabled);
            ThemeText::draw (g, t, TextStyle::body, row.fieldText(), valueArea.toFloat().reduced ((float) t.space.s, 0.0f), juce::Justification::centredLeft);
        }
    }

    void mouseEnter (const juce::MouseEvent&) override { if (row.kind == PortalRow::Kind::field) repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { if (row.kind == PortalRow::Kind::field) repaint(); }

    juce::String valueText() const
    {
        if (row.kind == PortalRow::Kind::field)
            return row.fieldText();
        const auto v = row.get();
        return row.text != nullptr ? row.text (v) : juce::String (v, row.step < 1.0 ? 1 : 0);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            return portal.showRowMenu (*this);
        if ((row.kind == PortalRow::Kind::slider || row.kind == PortalRow::Kind::field) && valueArea.contains (e.getPosition()) && (row.enabled == nullptr || row.enabled()))
            startTyping();
    }

    void startTyping()
    {
        editor.setText (valueText(), juce::dontSendNotification);
        editor.setJustification (row.kind == PortalRow::Kind::field ? juce::Justification::centredLeft : juce::Justification::centredRight);
        editor.setBounds (valueArea);
        editor.setVisible (true);
        editor.grabKeyboardFocus();
        editor.selectAll();
        repaint();
    }

    void finishTyping (bool keep)
    {
        if (! editor.isVisible())
            return;
        editor.setVisible (false);
        if (keep)
            type (editor.getText());
        repaint();
    }

    /** Typed text, kept if it reads as a value: past the slider's travel, as far as the row allows. */
    void type (const juce::String& typed)
    {
        if (typed == valueText())   // left as it was: the value keeps what its text rounds off
            return;
        if (row.kind == PortalRow::Kind::field)
        {
            row.setFieldText (typed);
        }
        else if (row.parse != nullptr ? row.parse (typed).has_value() : plainNumber (typed).has_value())
        {
            return change ([&]
            {
                if (const auto unit = row.typedUnit != nullptr ? row.typedUnit (typed) : std::nullopt; unit && *unit != row.unit())
                    row.setUnit (*unit);
                const auto r = portal.rangeOf (row), usual = usualRange (row);
                const auto low = row.lowest.value_or (std::min (r.min, usual.min)), high = row.highest.value_or (std::max (r.max, usual.max));
                row.set (juce::jlimit (low, high, row.parse != nullptr ? *row.parse (typed) : *plainNumber (typed)));
            });
        }
        portal.refresh();
    }

    /** A change that isn't a drag (typing, a switch, a choice, another unit): one undo step, as a drag is. */
    template <typename Fn>
    void change (Fn&& fn)
    {
        if (row.dragStarted)
            row.dragStarted();
        fn();
        if (row.dragEnded)
            row.dragEnded();
        portal.refresh();
    }

    const juce::String owner;   // "now:<block>", "settings:<group>" or "tab:<id>"

private:
    Portal& portal;
    std::unique_ptr<juce::Component> control;
    juce::OwnedArray<juce::TextButton> buttons;
    juce::TextEditor editor;
    juce::TextButton unitButton;
    juce::StringArray shownItems;
    juce::Rectangle<int> labelArea, valueArea;
    bool updating = false;
};

//======================================================================================================================
/** An adjustment tab's title row: its fold mark and name, what it acts on, and its presets and reset buttons. A click folds
    or opens it (Ctrl: opens it alone), a drag moves it in the list, a right-click lists every tab. */
class Portal::TabTitle final : public juce::Component,
                               public juce::SettableTooltipClient
{
public:
    TabTitle (Portal& p, juce::String i) : portal (p), id (std::move (i))
    {
        setTooltip ("Click to fold or open; Ctrl-click to open only this one; drag to move it; right-click to show or hide tabs.");
    }

    const juce::String id;
    bool dragging = false;

    juce::Rectangle<int> resetArea() const   { return getLocalBounds().removeFromRight (getHeight()); }
    juce::Rectangle<int> presetsArea() const { return getLocalBounds().withTrimmedRight (getHeight()).removeFromRight (getHeight()); }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto opened = portal.isTabOpen (id);
        auto& lf = getLookAndFeel();
        juce::TextButton look;   // the zone's button, as the old section headers were
        look.setLookAndFeel (&lf);
        look.setSize (getWidth(), getHeight());
        look.setToggleState (opened, juce::dontSendNotification);
        lf.drawButtonBackground (g, look, findColour (juce::TextButton::buttonColourId), isMouseOver (true), false);
        const auto ink = ThemeLookAndFeel::buttonInk (look);
        const auto mark = [&] (juce::Colour usual) { return ink == t.roles.textPrimary ? usual : ink; };   // on a lit title with its own text colour, every mark takes it
        paintChevron (g, t, { (float) t.space.m + (float) t.space.xs, (float) getHeight() / 2.0f }, opened ? Chevron::down : Chevron::right, mark (t.roles.textFaint));
        auto text = getLocalBounds().withTrimmedLeft (2 * t.space.m + t.space.xs).withTrimmedRight (2 * getHeight());
        const auto* tab = portal.tab (id);
        g.setColour (ink);
        const auto name = tab != nullptr ? tab->name : id;
        ThemeText::draw (g, t, TextStyle::button, name, text.toFloat(), juce::Justification::centredLeft);
        const auto nameWidth = juce::roundToInt (ThemeText::width (t, TextStyle::button, name)) + t.space.s;
        if (tab != nullptr && tab->previewing != nullptr && tab->previewing())   // a preview showing, folded or not
        {
            g.setColour (mark (t.roles.accent));
            const auto r = (float) t.space.xs * 0.75f;
            g.fillEllipse (juce::Rectangle<float> (2 * r, 2 * r).withCentre ({ (float) (text.getX() + nameWidth), (float) getHeight() / 2.0f }));
        }
        if (tab != nullptr && tab->actsOn != nullptr)
        {
            g.setColour (mark (t.roles.textMuted));
            ThemeText::draw (g, t, TextStyle::small, tab->actsOn(), text.withTrimmedLeft (nameWidth + t.space.s).toFloat(), juce::Justification::centredRight);
        }
        g.setColour (mark (t.roles.textMuted));
        g.strokePath (presetsIcon (presetsArea().toFloat()), juce::PathStrokeType ((float) t.line * 1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.strokePath (resetIcon (resetArea().toFloat()), juce::PathStrokeType ((float) t.line * 1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }
    void mouseMove (const juce::MouseEvent& e) override
    {
        setTooltip (resetArea().contains (e.getPosition())   ? "Reset: every control in this tab back to where it starts"
                    : presetsArea().contains (e.getPosition()) ? "Presets: this tab's saved settings"
                    : "Click to fold or open; Ctrl-click to open only this one; drag to move it; right-click to show or hide tabs.");
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragging = false;
        if (e.mods.isPopupMenu())
            portal.showTabMenu (id);
    }

    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    Portal& portal;
};

//======================================================================================================================
/** The scrolling column: the parts' and blocks' headings, the rows, the tab titles and, while a title is dragged, where
    it would land. */
class Portal::Column final : public juce::Component
{
public:
    explicit Column (Portal& p) : portal (p) {}

    struct Heading { juce::String text; juce::Rectangle<int> area; bool part; };
    std::vector<Heading> headings;
    std::vector<int> dividers;          // y of the lines between parts
    std::optional<int> dropLine;        // y where a dragged tab would land
    int dropIndex = -1;
    int settingsTop = 0;

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        for (const auto& h : headings)
        {
            g.setColour (h.part ? t.roles.textPrimary : t.roles.textMuted);
            ThemeText::draw (g, t, h.part ? TextStyle::title : TextStyle::label, h.text, h.area.toFloat(), juce::Justification::centredLeft);
        }
        g.setColour (t.roles.divider);
        for (const auto y : dividers)
            g.fillRect (0.0f, (float) y, (float) getWidth(), (float) t.line);
        if (dropLine)
        {
            g.setColour (t.roles.accent);
            g.fillRect (0.0f, (float) *dropLine - (float) t.line, (float) getWidth(), 2.0f * (float) t.line);
        }
    }

    /** A title dragged to `y`: the line between the visible tabs nearest it. */
    void dragTitle (TabTitle&, int y)
    {
        dropIndex = 0;
        dropLine.reset();
        int index = 0;
        for (const auto& id : portal.order)
        {
            if (portal.isTabHidden (id))
                continue;
            for (auto* title : portal.titles)
                if (title->id == id)
                {
                    if (y > title->getBounds().getCentreY())
                        dropIndex = index + 1;
                    if (index == 0 || y > title->getBounds().getCentreY())
                        dropLine = y > title->getBounds().getCentreY() ? bottomOfTab (*title) : title->getY();
                }
            ++index;
        }
        repaint();
    }

    void dropTitle (TabTitle& title)
    {
        if (dropIndex >= 0)
        {
            // From an index among the visible tabs to one in the whole order.
            int visible = 0, at = portal.order.size();
            for (int i = 0; i < portal.order.size(); ++i)
                if (! portal.isTabHidden (portal.order[i]) && visible++ == dropIndex)
                {
                    at = i;
                    break;
                }
            const auto from = portal.order.indexOf (title.id);
            portal.moveTab (title.id, from < at ? at - 1 : at);
        }
        dropLine.reset();
        dropIndex = -1;
        repaint();
    }

private:
    Portal& portal;

    int bottomOfTab (const TabTitle& title) const
    {
        auto bottom = title.getBottom();
        for (auto* r : portal.rows)
            if (r->owner == "tab:" + title.id && r->isVisible())
                bottom = std::max (bottom, r->getBottom());
        return bottom;
    }
};

void Portal::TabTitle::mouseDrag (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() || (! dragging && e.getDistanceFromDragStart() < dragSlop))
        return;
    dragging = true;
    portal.column->dragTitle (*this, e.getEventRelativeTo (portal.column.get()).y);
}

void Portal::TabTitle::mouseUp (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        return;
    if (std::exchange (dragging, false))
        return portal.column->dropTitle (*this);
    if (resetArea().contains (e.getPosition()))
        return portal.resetTab (id);
    if (presetsArea().contains (e.getPosition()))
        return portal.showPresets (id, *this);
    if (portal.isTabOpen (id) && ! e.mods.isCommandDown())
        portal.foldTab (id);
    else
        portal.openTab (id, e.mods.isCommandDown());
}

//======================================================================================================================
Portal::Portal (PortalDescription d, AppPropertyStorage* s) : description (std::move (d)), storage (s), column (std::make_unique<Column> (*this))
{
    if (description.element != nullptr)
        tagElement (*this, description.element);
    viewport.setViewedComponent (column.get(), false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollOnDragMode (juce::Viewport::ScrollOnDragMode::never);
    addAndMakeVisible (viewport);
    menuButton.setWantsKeyboardFocus (false);
    menuButton.setTooltip ("Show or hide parts, rows and tabs; open or fold every tab; the panel's side; reset its layout");
    menuButton.onClick = [this] { showMenu(); };
    addAndMakeVisible (menuButton);
    load();
    build();
}

Portal::~Portal() = default;

PortalTab* Portal::tab (const juce::String& id)
{
    for (auto& t : description.tabs)
        if (t.id == id)
            return &t;
    return nullptr;
}
const PortalTab* Portal::tab (const juce::String& id) const { return const_cast<Portal*> (this)->tab (id); }

void Portal::load()
{
    juce::StringArray defaults;
    for (const auto& t : description.tabs)
        defaults.add (t.id);
    order = juce::StringArray::fromTokens (Saved::get (*this, "order"), " ", "");
    for (int i = order.size(); --i >= 0;)
        if (! defaults.contains (order[i]))
            order.remove (i);
    for (const auto& id : defaults)   // a tab added in a newer version goes at the end
        if (! order.contains (id))
            order.add (id);
    hidden = juce::StringArray::fromTokens (Saved::get (*this, "hidden"), " ", "");
    hiddenRows = juce::StringArray::fromTokens (Saved::get (*this, "hiddenRows"), " ", "");
    const auto openText = Saved::get (*this, "open");
    open = openText.isEmpty() ? description.openByDefault : juce::StringArray::fromTokens (openText, " ", "");
    open.removeString ("-");
}

void Portal::save() const
{
    Saved::set (*this, "order", order.joinIntoString (" "));
    Saved::set (*this, "hidden", hidden.joinIntoString (" "));
    Saved::set (*this, "hiddenRows", hiddenRows.joinIntoString (" "));
    Saved::set (*this, "open", open.isEmpty() ? juce::String ("-") : open.joinIntoString (" "));   // "-": all folded, not "never set"
}

void Portal::build()
{
    rows.clear();
    titles.clear();
    const auto add = [this] (const PortalRow& r, const juce::String& owner)
    {
        column->addChildComponent (rows.add (new RowView (*this, r, owner)));
    };
    for (const auto& b : description.now)
        for (const auto& r : b.rows)
            add (r, "now:" + b.id);
    for (const auto& b : description.settings)
        for (const auto& r : b.rows)
            add (r, "settings:" + b.id);
    for (const auto& t : description.tabs)
    {
        column->addChildComponent (titles.add (new TabTitle (*this, t.id)));
        for (const auto& r : t.rows)
            add (r, "tab:" + t.id);
    }
    refresh();
}

std::vector<Portal::RowView*> Portal::rowsOf (const juce::String& owner) const
{
    std::vector<RowView*> out;
    for (auto* r : rows)
        if (r->owner == owner)
            out.push_back (r);
    return out;
}

Range Portal::usualRange (const PortalRow& row)
{
    if (row.units.empty())
        return { row.min, row.max, row.step, false };
    const auto& u = row.units[(size_t) row.unit()];
    return { u.min, u.max, u.step, false };
}

juce::String Portal::rangeKey (const PortalRow& row)
{
    return "range." + row.id + (row.units.empty() ? juce::String() : "." + juce::String (row.unit()));
}

const PortalRow* Portal::row (const juce::String& id) const
{
    for (auto* r : rows)
        if (r->row.id == id)
            return &r->row;
    return nullptr;
}

void Portal::setRange (const juce::String& rowId, std::optional<Range> r)
{
    if (const auto* found = row (rowId))
        Saved::set (*this, rangeKey (*found), r ? rangeText (*r) : juce::String());
    refresh();
}

Range Portal::getRange (const juce::String& rowId) const
{
    const auto* found = row (rowId);
    return found != nullptr ? rangeOf (*found) : Range();
}

Range Portal::rangeOf (const PortalRow& row) const
{
    if (row.id.isNotEmpty())
        if (auto r = parseRange (Saved::get (*this, rangeKey (row))))
            return *r;
    return usualRange (row);
}

void Portal::refresh()
{
    for (auto* r : rows)
        r->update();
    for (auto* t : titles)
        t->repaint();
    resized();
    repaint();
}

int Portal::layOut (int w)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto y = t.space.s;
    const auto pad = t.space.s;
    column->headings.clear();
    column->dividers.clear();
    const auto heading = [&] (const juce::String& text, bool part)
    {
        const auto h = part ? t.size.portalRow + t.space.xs : t.size.portalRow;
        column->headings.push_back ({ text, { pad, y, w - 2 * pad, h }, part });
        y += h;
    };
    const auto placeRows = [&] (const juce::String& owner, bool hideable)
    {
        auto any = false, parentHidden = false;   // a row's options go with it when it's hidden
        for (auto* r : rowsOf (owner))
        {
            const auto hiddenByUser = hideable && hiddenRows.contains (r->row.id);
            if (r->row.indent == 0)
                parentHidden = hiddenByUser;
            const auto shows = r->applies() && ! hiddenByUser && ! (r->row.indent > 0 && parentHidden);
            r->setVisible (shows);
            if (! shows)
                continue;
            const auto h = r->heightFor (t);
            r->setBounds (pad, y, w - 2 * pad, h);
            y += h;
            any = true;
        }
        return any;
    };
    const auto partShown = [this] (const char* part) { return ! hiddenRows.contains (juce::String ("part:") + part); };

    // 1. Now: each block that applies, under its own heading.
    if (partShown ("now"))
        for (const auto& b : description.now)
        {
            const auto shows = b.shown == nullptr || b.shown();
            if (! shows)
            {
                for (auto* r : rowsOf ("now:" + b.id))
                    r->setVisible (false);
                continue;
            }
            heading (b.heading(), false);
            placeRows ("now:" + b.id, false);
            y += t.space.s;
        }
    else
        for (auto* r : rows)
            if (r->owner.startsWith ("now:"))
                r->setVisible (false);

    // 2. The window's settings, grouped by where they're saved.
    column->dividers.push_back (y);
    y += t.space.s;
    column->settingsTop = y;
    if (partShown ("settings") && ! description.settings.empty())
    {
        heading (description.settingsName, true);
        for (const auto& b : description.settings)
        {
            heading (b.heading(), false);
            placeRows ("settings:" + b.id, true);
            y += t.space.s;
        }
    }
    else
        for (auto* r : rows)
            if (r->owner.startsWith ("settings:"))
                r->setVisible (false);

    // 3. The adjustment tabs, in the user's order.
    column->dividers.push_back (y);
    y += t.space.s;
    const auto tabsShown = partShown ("adjustments");
    if (tabsShown)
        heading ("Adjustments", true);
    for (auto* title : titles)
        title->setVisible (false);
    for (const auto& id : order)
    {
        TabTitle* title = nullptr;
        for (auto* tt : titles)
            if (tt->id == id)
                title = tt;
        const auto shows = tabsShown && title != nullptr && ! hidden.contains (id);
        if (title != nullptr)
            title->setVisible (shows);
        const auto opened = shows && open.contains (id);
        for (auto* r : rowsOf ("tab:" + id))
            if (! opened)
                r->setVisible (false);
        if (! shows)
            continue;
        title->setBounds (pad, y, w - 2 * pad, t.size.portalRow + t.space.xs);
        y += title->getHeight() + t.space.xxs;
        if (opened)
        {
            y += t.space.xs;
            placeRows ("tab:" + id, false);
            y += t.space.s;
        }
    }
    return y + t.space.l;
}

juce::Rectangle<int> Portal::headerArea() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto area = getLocalBounds();
    (void) (place.left ? area.removeFromRight (t.space.xs) : area.removeFromLeft (t.space.xs));
    return area.removeFromTop (t.size.notesToolbar);
}

juce::Rectangle<int> Portal::edgeArea() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto depth = std::max (t.space.xs, t.size.edgeGrab / 2);
    auto area = getLocalBounds();
    return place.left ? area.removeFromRight (depth) : area.removeFromLeft (depth);   // the edge toward the window's middle
}

int Portal::widthIn (int available) const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    if (place.folded)
        return t.size.notesToolbar;
    const auto most = std::max (minWidth, available / 2);
    return juce::jlimit (minWidth, most, place.width > 0 ? place.width : t.size.portal);
}

void Portal::resized()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto header = headerArea();
    menuButton.setVisible (! place.folded);
    viewport.setVisible (! place.folded);
    if (place.folded)
        return;
    menuButton.setBounds (header.removeFromRight (header.getHeight() + t.space.s).reduced (t.space.xxs));
    auto body = getLocalBounds().withTrimmedTop (header.getBottom());
    body = place.left ? body.withTrimmedRight (edgeArea().getWidth()) : body.withTrimmedLeft (edgeArea().getWidth());
    viewport.setBounds (body);
    const auto w = std::max (0, body.getWidth() - viewport.getScrollBarThickness());
    column->setSize (w, layOut (w));   // once: a shorter column on the way would scroll the view to the top
    column->repaint();
}

void Portal::lookAndFeelChanged() { refresh(); }

void Portal::paint (juce::Graphics& g)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto* element = description.element != nullptr ? description.element : "";
    paintMaterial (g, getLocalBounds().toFloat(), t.material (MaterialRole::card, element), { t, this });
    if (place.folded)   // a strip with its name sideways
    {
        g.setColour (t.roles.textPrimary);
        juce::Graphics::ScopedSaveState state (g);
        g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, (float) getWidth() / 2.0f, (float) getWidth() / 2.0f));
        ThemeText::draw (g, t, TextStyle::title, "Properties",
                         juce::Rectangle<float> ((float) -getHeight() + (float) getWidth(), 0.0f, (float) getHeight() - (float) t.space.m, (float) getWidth()),
                         juce::Justification::centredRight);
        return;
    }
    const auto header = headerArea();
    paintHeader (g, *this, t, header.toFloat(), element, Side::bottom);
    g.setColour (t.roles.textPrimary);
    paintChevron (g, t, { (float) header.getX() + (float) t.space.m, (float) header.getCentreY() }, Chevron::down);
    ThemeText::draw (g, t, TextStyle::title, "Properties", header.withTrimmedLeft (2 * t.space.m).withTrimmedRight (header.getHeight()).toFloat(),
                     juce::Justification::centredLeft);
}

void Portal::mouseMove (const juce::MouseEvent& e)
{
    const auto onEdge = ! place.folded && edgeArea().contains (e.getPosition());
    setMouseCursor (onEdge ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
    setTooltip (onEdge ? "Drag to make Properties wider or narrower; double-click for its usual width"
                : place.folded ? "Click to open Properties; drag it to the other side of the panel"
                : headerArea().contains (e.getPosition()) ? "Click to fold Properties to a strip; drag it to the other side of the panel" : "");
}

void Portal::mouseDown (const juce::MouseEvent& e)
{
    const auto onEdge = ! place.folded && edgeArea().contains (e.getPosition());
    dragFrom = onEdge ? getWidth() : -1;
    gripping = ! onEdge && (place.folded || headerArea().contains (e.getPosition()));
}

void Portal::mouseDrag (const juce::MouseEvent& e)
{
    if (dragFrom >= 0)
        changePlace ({ place.left, false, juce::jlimit (minWidth, std::max (minWidth, getParentWidth() / 2), dragFrom + (place.left ? 1 : -1) * e.getDistanceFromDragStartX()) });
    else if (gripping && onGripDrag != nullptr)
        onGripDrag (e);
}

void Portal::mouseUp (const juce::MouseEvent& e)
{
    if (std::exchange (dragFrom, -1) >= 0 || ! std::exchange (gripping, false))
        return;
    if (e.mouseWasClicked())
        changePlace ({ place.left, ! place.folded, place.width });
    else if (onGripDrop != nullptr)
        onGripDrop();
}

void Portal::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! place.folded && edgeArea().contains (e.getPosition()))
        changePlace ({ place.left, false, 0 });
}

void Portal::setPlace (Place p)
{
    if (p == place)
        return;
    place = p;
    resized();
    repaint();
}

void Portal::changePlace (Place p)
{
    if (p == place)
        return;
    setPlace (p);
    if (onPlaceChanged != nullptr)
        onPlaceChanged();
}

bool Portal::isTabOpen (const juce::String& id) const   { return open.contains (id); }
bool Portal::isTabHidden (const juce::String& id) const { return hidden.contains (id); }
juce::StringArray Portal::tabOrder() const              { return order; }

void Portal::openTab (const juce::String& id, bool alone)
{
    if (tab (id) == nullptr)
        return;
    hidden.removeString (id);
    if (alone)
        open.clear();
    open.addIfNotAlreadyThere (id);
    save();
    changePlace ({ place.left, false, place.width });   // unfolded
    refresh();
    for (auto* title : titles)
        if (title->id == id)
            viewport.setViewPosition (0, title->getY() - ThemeLookAndFeel::theme (*this).space.s);
}

void Portal::foldTab (const juce::String& id)
{
    open.removeString (id);
    save();
    refresh();
}

void Portal::setTabHidden (const juce::String& id, bool hide)
{
    if (hide)
        hidden.addIfNotAlreadyThere (id);
    else
        hidden.removeString (id);
    save();
    refresh();
}

void Portal::moveTab (const juce::String& id, int toIndex)
{
    const auto from = order.indexOf (id);
    if (from < 0)
        return;
    order.move (from, juce::jlimit (0, order.size() - 1, toIndex));
    save();
    refresh();
}

void Portal::showSettings()
{
    changePlace ({ place.left, false, place.width });   // unfolded
    hiddenRows.removeString ("part:settings");
    save();
    refresh();
    viewport.setViewPosition (0, column->settingsTop);
}

void Portal::setRowValue (const juce::String& id, double v)
{
    for (auto* r : rows)
        if (r->row.id == id && r->row.set != nullptr)
        {
            r->row.set (v);
            refresh();
            return;
        }
}

void Portal::typeInRow (const juce::String& id, const juce::String& text)
{
    for (auto* r : rows)
        if (r->row.id == id)
            return r->type (text);
}

void Portal::resetTab (const juce::String& id)
{
    if (auto* t = tab (id))
    {
        if (t->reset != nullptr)
            t->reset();
        else
            for (const auto& r : t->rows)
                if (r.kind == PortalRow::Kind::slider && r.set != nullptr)
                    r.set (r.neutral);
        refresh();
    }
}

void Portal::showMenu()
{
    juce::PopupMenu show;
    const auto toggleRow = [this] (const juce::String& rowId)
    {
        if (hiddenRows.contains (rowId))
            hiddenRows.removeString (rowId);
        else
            hiddenRows.add (rowId);
        save();
        refresh();
    };
    show.addSectionHeader ("Parts");
    show.addItem ("Now", true, ! hiddenRows.contains ("part:now"), [toggleRow] { toggleRow ("part:now"); });
    show.addItem (description.settingsName, true, ! hiddenRows.contains ("part:settings"), [toggleRow] { toggleRow ("part:settings"); });
    show.addItem ("Adjustments", true, ! hiddenRows.contains ("part:adjustments"), [toggleRow] { toggleRow ("part:adjustments"); });
    for (const auto& b : description.settings)
    {
        show.addSectionHeader (b.heading());
        for (const auto& r : b.rows)
            if (r.id.isNotEmpty() && r.label.isNotEmpty())
                show.addItem (r.label, true, ! hiddenRows.contains (r.id), [toggleRow, id = r.id] { toggleRow (id); });
    }
    show.addSectionHeader ("Adjustment tabs");
    for (const auto& id : order)
        if (const auto* t = tab (id))
            show.addItem (t->name, true, ! hidden.contains (id), [this, id] { setTabHidden (id, ! hidden.contains (id)); });

    juce::PopupMenu m;
    m.addSubMenu ("Show", show);
    m.addItem ("Open every tab", [this]
    {
        for (const auto& id : order)
            if (! hidden.contains (id))
                open.addIfNotAlreadyThere (id);
        save();
        refresh();
    });
    m.addItem ("Fold every tab", [this] { open.clear(); save(); refresh(); });
    m.addSeparator();
    m.addItem ("Reset the layout of Properties", [this]
    {
        order.clear();
        for (const auto& t : description.tabs)
            order.add (t.id);
        hidden.clear();
        hiddenRows.clear();
        open = description.openByDefault;
        save();
        refresh();
        changePlace ({});
    });
    m.addItem (place.left ? "Properties on the right" : "Properties on the left", [this] { changePlace ({ ! place.left, place.folded, place.width }); });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (menuButton));
}

void Portal::showRowMenu (RowView& r)
{
    if (! r.owner.startsWith ("settings:") || r.row.id.isEmpty())
        return;
    juce::PopupMenu m;
    m.addItem ("Hide this row", [this, id = r.row.id] { hiddenRows.addIfNotAlreadyThere (id); save(); refresh(); });
    m.addItem ("Bring back hidden rows...", [this] { showMenu(); });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (r));
}

void Portal::showTabMenu (const juce::String& id)
{
    juce::PopupMenu m;
    for (const auto& other : order)
        if (const auto* t = tab (other))
            m.addItem (t->name, true, ! hidden.contains (other), [this, other] { setTabHidden (other, ! hidden.contains (other)); });
    m.addSeparator();
    m.addItem ("Reset this tab", [this, id] { resetTab (id); });
    m.addItem ("Slider ranges...", [this, id] { showRanges (id); });
    m.addItem ("Fold every tab", [this] { open.clear(); save(); refresh(); });
    juce::Component* near = nullptr;
    for (auto* t : titles)
        if (t->id == id)
            near = t;
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (near));
}

//======================================================================================================================
// Presets (properties-portal.md "Adjustment tabs": a tab's values, saved for you)

namespace
{
juce::var presetsOf (const juce::String& text)
{
    auto v = juce::JSON::parse (text);
    return v.isObject() ? v : juce::var (new juce::DynamicObject());
}
} // namespace

juce::StringArray Portal::presetNames (const juce::String& tabId) const
{
    juce::StringArray names;
    const auto all = presetsOf (Saved::get (*this, "presets." + tabId));
    for (const auto& p : all.getDynamicObject()->getProperties())
        names.add (p.name.toString());
    return names;
}

void Portal::savePreset (const juce::String& tabId, const juce::String& name)
{
    const auto* t = tab (tabId);
    if (t == nullptr)
        return;
    const juce::var values (new juce::DynamicObject());
    if (t->presetValues != nullptr)
        for (const auto& [id, v] : t->presetValues())
            values.getDynamicObject()->setProperty (id, v);
    else
        for (const auto& r : t->rows)
            if (r.id.isNotEmpty() && r.get != nullptr)
                values.getDynamicObject()->setProperty (r.id, r.get());
    auto presets = presetsOf (Saved::get (*this, "presets." + tabId));
    presets.getDynamicObject()->setProperty (name, values);
    Saved::set (*this, "presets." + tabId, juce::JSON::toString (presets, true));
}

void Portal::applyPreset (const juce::String& tabId, const juce::String& name)
{
    auto* t = tab (tabId);
    const auto presets = presetsOf (Saved::get (*this, "presets." + tabId));
    if (t == nullptr || ! presets.hasProperty (name))
        return;
    const auto values = presets[juce::Identifier (name)];
    std::map<juce::String, double> map;
    if (auto* o = values.getDynamicObject())
        for (const auto& p : o->getProperties())
            map[p.name.toString()] = (double) p.value;
    if (t->applyPreset != nullptr)
        t->applyPreset (map);
    else
        for (const auto& r : t->rows)
            if (auto it = map.find (r.id); it != map.end() && r.set != nullptr)
                r.set (it->second);
    refresh();
}

void Portal::showPresets (const juce::String& tabId, juce::Component& near)
{
    auto* t = tab (tabId);
    if (t == nullptr)
        return;
    const auto key = "presets." + tabId;
    const auto names = presetNames (tabId);
    juce::PopupMenu m, rename, remove;
    m.addItem ("Default", [this, tabId] { resetTab (tabId); });
    for (const auto& name : names)
    {
        m.addItem (name, [this, tabId, name] { applyPreset (tabId, name); });
        rename.addItem (name, [this, key, name]
        {
            auto* w = new juce::AlertWindow ("Rename preset", {}, juce::MessageBoxIconType::NoIcon);
            w->addTextEditor ("name", name);
            w->addButton ("Rename", 1, juce::KeyPress (juce::KeyPress::returnKey));
            w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
            w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w, key, name] (int result)
            {
                const auto to = w->getTextEditorContents ("name").trim();
                if (result == 1 && to.isNotEmpty() && to != name)
                {
                    auto presets = presetsOf (Saved::get (*this, key));
                    auto* o = presets.getDynamicObject();
                    o->setProperty (to, o->getProperty (name));
                    o->removeProperty (name);
                    Saved::set (*this, key, juce::JSON::toString (presets, true));
                }
            }), true);
        });
        remove.addItem (name, [this, key, name]
        {
            auto presets = presetsOf (Saved::get (*this, key));
            presets.getDynamicObject()->removeProperty (name);
            Saved::set (*this, key, juce::JSON::toString (presets, true));
        });
    }
    m.addSeparator();
    m.addItem ("Save as preset...", [this, tabId]
    {
        auto* w = new juce::AlertWindow ("Save as preset", "A name for this tab's settings", juce::MessageBoxIconType::NoIcon);
        w->addTextEditor ("name", {});
        w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w, tabId] (int result)
        {
            if (const auto name = w->getTextEditorContents ("name").trim(); result == 1 && name.isNotEmpty())
                savePreset (tabId, name);
        }), true);
    });
    m.addSubMenu ("Rename", rename, ! names.isEmpty());
    m.addSubMenu ("Delete", remove, ! names.isEmpty());
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (near));
}

//======================================================================================================================
// Slider ranges (Stephen: "customize the proportions, the values, what your sliders are doing")

namespace
{
/** Each of a tab's sliders with its lowest, highest, step and feel, typed; saved as they change. */
class RangesEditor final : public juce::Component
{
public:
    /** `text` and `parse`: a limit as the row reads it ("1/16", "F#3"), for a row that does (its step stays a number). */
    struct Line
    {
        juce::String id, name;
        Range range, fallback;
        std::function<juce::String (double)> text;
        std::function<std::optional<double> (const juce::String&)> parse;
    };
    RangesEditor (std::vector<Line> l, std::function<void (const juce::String&, std::optional<Range>)> s) : lines (std::move (l)), store (std::move (s))
    {
        for (size_t i = 0; i < lines.size(); ++i)
        {
            for (int f = 0; f < 3; ++f)
            {
                auto* e = fields.add (new juce::TextEditor());
                if (f == 2 || lines[i].parse == nullptr)
                    e->setInputRestrictions (12, "-0123456789.");
                e->onTextChange = [this, i] { changed (i); };
                addAndMakeVisible (e);
            }
            auto* feel = feels.add (new juce::ComboBox());
            feel->addItemList ({ "Even", "Fine near zero" }, 1);
            feel->onChange = [this, i] { changed (i); };
            addAndMakeVisible (feel);
        }
        resetButton.onClick = [this]
        {
            for (size_t i = 0; i < lines.size(); ++i)
            {
                store (lines[i].id, std::nullopt);
                lines[i].range = lines[i].fallback;
            }
            show();
        };
        addAndMakeVisible (resetButton);
        show();
        setSize (440, (int) (lines.size() + 2) * 28 + 8);
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        g.setColour (t.roles.textMuted);
        auto top = juce::Rectangle<int> (8, 4, getWidth() - 16, 24);
        const auto cols = columns (top);
        const char* names[] { "Lowest", "Highest", "Step", "Feel" };
        for (int c = 0; c < 4; ++c)
            ThemeText::draw (g, t, TextStyle::small, names[c], cols[(size_t) c + 1].toFloat(), juce::Justification::centredLeft);
        g.setColour (t.roles.textPrimary);
        for (size_t i = 0; i < lines.size(); ++i)
            ThemeText::draw (g, t, TextStyle::body, lines[i].name, columns (top.translated (0, (int) (i + 1) * 28))[0].toFloat(), juce::Justification::centredLeft);
    }

    void resized() override
    {
        auto top = juce::Rectangle<int> (8, 4, getWidth() - 16, 24);
        for (size_t i = 0; i < lines.size(); ++i)
        {
            const auto cols = columns (top.translated (0, (int) (i + 1) * 28));
            for (int f = 0; f < 3; ++f)
                fields[(int) i * 3 + f]->setBounds (cols[(size_t) f + 1].reduced (2, 1));
            feels[(int) i]->setBounds (cols[4].reduced (2, 1));
        }
        resetButton.setBounds (juce::Rectangle<int> (8, (int) (lines.size() + 1) * 28 + 4, 200, 24));
    }

private:
    std::vector<Line> lines;
    std::function<void (const juce::String&, std::optional<Range>)> store;
    juce::OwnedArray<juce::TextEditor> fields;
    juce::OwnedArray<juce::ComboBox> feels;
    juce::TextButton resetButton { "Reset to default ranges" };
    bool showing = false;

    static std::array<juce::Rectangle<int>, 5> columns (juce::Rectangle<int> r)
    {
        const auto w = r.getWidth();
        return { r.removeFromLeft (w * 30 / 100), r.removeFromLeft (w * 16 / 100), r.removeFromLeft (w * 16 / 100), r.removeFromLeft (w * 13 / 100), r };
    }

    void show()
    {
        const juce::ScopedValueSetter<bool> quiet (showing, true);
        for (size_t i = 0; i < lines.size(); ++i)
        {
            const auto& r = lines[i].range;
            const auto text = [&line = lines[i]] (double v) { return line.parse != nullptr ? line.text (v) : juce::String (v); };
            fields[(int) i * 3]->setText (text (r.min), false);
            fields[(int) i * 3 + 1]->setText (text (r.max), false);
            fields[(int) i * 3 + 2]->setText (juce::String (r.step), false);
            feels[(int) i]->setSelectedItemIndex (r.fine ? 1 : 0, juce::dontSendNotification);
        }
    }

    void changed (size_t i)
    {
        if (showing)
            return;
        const auto read = [&line = lines[i], this, i] (int f)
        {
            const auto typed = fields[(int) i * 3 + f]->getText();
            return line.parse != nullptr ? line.parse (typed) : std::optional<double> (typed.getDoubleValue());
        };
        const auto min = read (0), max = read (1);
        if (! min || ! max)   // half typed
            return;
        Range r { *min, *max, fields[(int) i * 3 + 2]->getText().getDoubleValue(), feels[(int) i]->getSelectedItemIndex() == 1 };
        if (r.max > r.min && r.step >= 0.0)
        {
            lines[i].range = r;
            store (lines[i].id, r);
        }
    }
};
} // namespace

void Portal::showRanges (const juce::String& tabId)
{
    const auto* t = tab (tabId);
    if (t == nullptr)
        return;
    std::vector<RangesEditor::Line> lines;
    for (const auto& r : t->rows)
        if (r.kind == PortalRow::Kind::slider && r.id.isNotEmpty())
            lines.push_back ({ r.id, r.label, rangeOf (r), usualRange (r), r.text, r.text != nullptr ? r.parse : nullptr });
    if (lines.empty())
        return;
    auto editor = std::make_unique<RangesEditor> (std::move (lines), [this] (const juce::String& id, std::optional<Range> r) { setRange (id, r); });
    juce::Component* near = this;
    for (auto* title : titles)
        if (title->id == tabId)
            near = title;
    juce::CallOutBox::launchAsynchronously (std::move (editor), near->getScreenBounds(), nullptr);
}
} // namespace wwd
