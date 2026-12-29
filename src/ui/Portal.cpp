#include "Portal.h"
#include "Container.h"
#include "DragFeel.h"
#include "MapSpot.h"
#include "StyleMenu.h"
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

/** The menu mark: three dots. */
void paintDots (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto d = std::min (r.getWidth(), r.getHeight()) * 0.2f;
    for (int i = -1; i <= 1; ++i)
        g.fillEllipse (juce::Rectangle<float> (d, d).withCentre ({ r.getCentreX() + (float) i * d * 1.9f, r.getCentreY() }));
}

/** In a chooser's items: "--Name" is a heading, ">>Name" a list of its own holding the items after it. */
bool isHeading (const juce::String& item) { return item.startsWith ("--") || item.startsWith (">>"); }

// How it feels (DRAFT).
constexpr double dragTravel = 200.0;    // pixels to drag a number across its whole travel
constexpr int buttonsPerLine = 3;
constexpr float adjustmentsShare = 0.55f;   // the most of the panel its adjustments take by themselves
constexpr float adjustmentsLeast = 0.33f;   // and the least

constexpr const char* sideNames[] { "Tool", "Settings" };
constexpr const char* hiddenPane[] { "part:now", "part:settings" };   // in the ... menu's Show
constexpr const char* hiddenAdjustments = "part:adjustments";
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

/** A click anywhere in the panel gives the keys back to the window: only Tab and the arrows keep them here. */
struct Portal::Clicks final : juce::MouseListener
{
    explicit Clicks (Portal& p) : portal (p) {}
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (portal.keysAt != nullptr && dynamic_cast<juce::TextEditor*> (e.eventComponent) == nullptr
            && e.eventComponent->findParentComponentOfClass<juce::TextEditor>() == nullptr)
            portal.leaveKeys();
    }
    Portal& portal;
};

//======================================================================================================================
/** One row's label and control. A number is typed (click it; Enter keeps, Esc leaves it) or dragged (Ctrl: fine). */
class Portal::RowView final : public juce::Component,
                              public juce::SettableTooltipClient
{
public:
    RowView (Portal& p, const PortalRow& r, juce::String o) : row (r), owner (std::move (o)), portal (p)
    {
        setTooltip (row.tip);
        switch (row.kind)
        {
            case PortalRow::Kind::toggle:
                portal.tag (*this, "check");
                break;
            case PortalRow::Kind::slider:
            {
                auto s = std::make_unique<juce::Slider> (juce::Slider::LinearHorizontal, juce::Slider::NoTextBox);
                s->setScrollWheelEnabled (false);   // the wheel scrolls the panel
                s->setTooltip (row.tip);
                s->onValueChange = [this, raw = s.get()] { if (! updating) { row.set (raw->getValue()); portal.refresh(); } };
                s->onDragStart = [this] { if (row.dragStarted) row.dragStarted(); };
                s->onDragEnd = [this] { if (row.dragEnded) row.dragEnded(); };
                control = std::move (s);
                applyRange();
                break;
            }
            case PortalRow::Kind::choice:
            {
                auto c = std::make_unique<juce::ComboBox>();
                c->setTooltip (row.tip);
                c->setTextWhenNothingSelected (row.unset);
                c->onChange = [this, raw = c.get()] { if (! updating && raw->getSelectedItemIndex() >= 0) change ([&] { row.set ((double) raw->getSelectedItemIndex()); }); };
                control = std::move (c);
                break;
            }
            case PortalRow::Kind::icons:
            {
                const auto names = row.options();
                for (int i = 0; i < names.size(); ++i)
                {
                    auto* b = addButton (new DrawingButton (row.icon (i)), names[i] + ": " + (i < row.iconTips.size() ? row.iconTips[i] : row.tip));
                    b->onClick = [this, i] { change ([&] { row.set (i); }); };
                    portal.tag (*b, "icon");
                }
                break;
            }
            case PortalRow::Kind::buttons:
                for (const auto& spec : row.buttons)
                {
                    auto* made = new IconTextButton (spec.name);
                    made->icon = spec.icon;
                    addButton (made, spec.tip)->onClick = [this, click = spec.click] { click(); portal.refresh(); };
                }
                break;
            case PortalRow::Kind::custom:
                control = row.make();
                break;
            case PortalRow::Kind::number:
            case PortalRow::Kind::field:
                break;
        }
        for (const auto& m : row.marks)
        {
            auto* b = marks.add (new juce::TextButton (m.name));
            b->setWantsKeyboardFocus (false);
            b->setTooltip (m.tip);
            b->onClick = [this, &m] { change ([&] { m.set (! m.get()); }); };
            portal.tag (*b, "icon");
            addAndMakeVisible (b);
        }
        if (hasField())
            portal.tag (*this, "field");
        if (control != nullptr)
        {
            control->setWantsKeyboardFocus (false);
            addAndMakeVisible (*control);
        }
        portal.tag (editor, "field");
        editor.onReturnKey = [this] { finishTyping (true, true); };
        editor.onEscapeKey = [this] { finishTyping (false, true); };
        editor.onFocusLost = [this] { finishTyping (true, false); };
        addChildComponent (editor);
        if (row.mapSpot != nullptr)
        {
            spot = row.mapSpot();
            addChildComponent (*spot);
        }
    }

    const PortalRow row;
    const juce::String owner;   // "now:<block>", "settings:<group>" or "tab:<id>"
    bool second = false;        // the right half of a shared line
    bool half = false;

    bool applies() const { return (row.shown == nullptr || row.shown()) && (row.kind != PortalRow::Kind::buttons || shownButtons() > 0); }
    bool isLit() const   { return spot != nullptr && spot->isVisible(); }
    bool isOn() const    { return row.enabled == nullptr || row.enabled(); }

    int heightFor (const Theme& t) const
    {
        const auto h = t.size.portalRow;
        if (row.kind == PortalRow::Kind::custom)
            return (row.label.isNotEmpty() && ! row.beside ? h : 0) + (row.customHeight > 0 ? row.customHeight : h);
        return row.kind == PortalRow::Kind::buttons ? h * ((shownButtons() + buttonsPerLine - 1) / buttonsPerLine) : h;
    }

    /** Whether it reads in full in `w`: a place like 100.1.000 can need the whole line in a narrow panel. */
    bool fits (int w) const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        return row.kind != PortalRow::Kind::field
            || ThemeText::width (t, TextStyle::body, row.label) + ThemeText::width (t, TextStyle::readout, valueText()) + (float) (3 * t.space.s) <= (float) w;
    }

    void update()
    {
        const juce::ScopedValueSetter<bool> quiet (updating, true);
        const auto on = isOn();
        if (control != nullptr)
            control->setEnabled (on);
        if (auto* s = dynamic_cast<juce::Slider*> (control.get()); s != nullptr && row.kind == PortalRow::Kind::slider)
        {
            applyRange();
            s->setValue (row.get(), juce::dontSendNotification);
        }
        else if (auto* c = dynamic_cast<juce::ComboBox*> (control.get()); c != nullptr && row.kind == PortalRow::Kind::choice)
        {
            const auto items = row.options();
            if (items != shownItems)
            {
                c->clear (juce::dontSendNotification);
                int id = 1;
                juce::PopupMenu inner;
                juce::String innerName;
                for (const auto& item : items)
                    if (item.startsWith (">>"))
                        innerName = item.substring (2);
                    else if (isHeading (item))
                        c->addSectionHeading (item.substring (2));
                    else if (innerName.isNotEmpty())
                        inner.addItem (id++, item);
                    else
                        c->addItem (item, id++);
                if (innerName.isNotEmpty())
                    c->getRootMenu()->addSubMenu (innerName, inner);
                shownItems = items;
            }
            c->setSelectedItemIndex (juce::roundToInt (row.get()), juce::dontSendNotification);
        }
        else if (row.kind == PortalRow::Kind::custom && row.update != nullptr && control != nullptr)
            row.update (*control);
        for (int i = 0; i < marks.size(); ++i)
        {
            marks[i]->setToggleState (row.marks[(size_t) i].get(), juce::dontSendNotification);
            marks[i]->setEnabled (on);
        }
        for (int i = 0; i < buttons.size(); ++i)
        {
            if (row.kind == PortalRow::Kind::icons)
            {
                buttons[i]->setToggleState (i == juce::roundToInt (row.get()), juce::dontSendNotification);
                buttons[i]->setEnabled (on);
                continue;
            }
            const auto& spec = row.buttons[(size_t) i];
            buttons[i]->setVisible (spec.shown == nullptr || spec.shown());
            if (spec.text != nullptr)
                buttons[i]->setButtonText (spec.text());
            buttons[i]->setEnabled (spec.enabled == nullptr || spec.enabled());
            buttons[i]->setToggleState (spec.on != nullptr && spec.on(), juce::dontSendNotification);
        }
        poll();
        repaint();
    }

    void poll()
    {
        if (spot != nullptr)
            spot->refresh();
        if (row.moved != nullptr && isVisible())
            if (auto now = row.moved(); now != shownMove)
            {
                shownMove = now;
                repaint();
            }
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
        const auto indent = second ? 0 : row.indent * t.space.l;
        auto area = getLocalBounds().withTrimmedLeft (indent);
        const auto h = t.size.portalRow;
        // The label takes its share, or as much as its words need, up to where the control would be too small.
        const auto takeLabel = [&] (float share)
        {
            const auto words = juce::roundToInt (ThemeText::width (t, TextStyle::body, row.label)) + t.space.s + (row.swatch >= 0 ? t.space.s + t.space.xs : 0);
            const auto w = (float) (area.getWidth() + indent);   // an option's control lines up with its parent's
            return area.removeFromLeft (juce::roundToInt (juce::jlimit (w * share - (float) indent, w * 0.64f - (float) indent, (float) words)));
        };
        const auto share = half ? 0.32f : 0.5f;   // half a line has just room for a place in bars.beats.ticks
        for (int i = marks.size(); --i >= 0;)
        {
            marks[i]->setBounds (area.removeFromRight (h).reduced (0, t.space.xxs).withTrimmedLeft (t.space.xxs));
        }
        switch (row.kind)
        {
            case PortalRow::Kind::slider:
                valueArea = area.removeFromRight (t.size.portalField + unitWidth (t)).reduced (0, t.space.xxs);
                labelArea = takeLabel (0.36f);
                control->setBounds (area.reduced (t.space.xs, 0));
                break;
            case PortalRow::Kind::number:
            case PortalRow::Kind::field:
                labelArea = takeLabel (share);
                valueArea = area.reduced (0, t.space.xxs);
                break;
            case PortalRow::Kind::toggle:
                valueArea = area.removeFromRight (t.size.portalIcon).withSizeKeepingCentre (t.size.portalIcon, t.size.portalIcon);
                labelArea = area.withTrimmedRight (t.space.xs);
                break;
            case PortalRow::Kind::choice:
                labelArea = takeLabel (share);
                control->setBounds (area.reduced (0, t.space.xxs));
                break;
            case PortalRow::Kind::icons:
            {
                const auto gap = t.space.xxs, count = buttons.size();
                const auto wide = std::min (area.getWidth() * 3 / 4, std::max (area.getWidth() / 2, count * (h + gap) - gap));
                auto line = area.removeFromRight (wide).reduced (0, gap);
                labelArea = area;
                for (int i = 0; i < count; ++i)
                {
                    buttons[i]->setBounds (line.removeFromLeft ((line.getWidth() - gap * (count - 1 - i)) / (count - i)));
                    line.removeFromLeft (gap);
                }
                break;
            }
            case PortalRow::Kind::buttons:
            {
                labelArea = {};
                const auto gap = t.space.xs;
                const auto columns = std::min (shownButtons(), buttonsPerLine);
                auto onLine = 0;
                juce::Rectangle<int> line;
                for (auto* b : buttons)
                {
                    if (! b->isVisible())
                        continue;
                    if (onLine == 0)
                    {
                        line = area.removeFromTop (h).reduced (0, t.space.xxs);
                        onLine = columns;
                    }
                    b->setBounds (line.removeFromLeft ((line.getWidth() - gap * (onLine - 1)) / onLine));
                    line.removeFromLeft (gap);
                    --onLine;
                }
                break;
            }
            case PortalRow::Kind::custom:
                if (row.beside)
                {
                    labelArea = takeLabel (share);
                    control->setBounds (area.reduced (0, t.space.xxs));
                    break;
                }
                labelArea = row.label.isNotEmpty() ? area.removeFromTop (h) : juce::Rectangle<int>();
                if (control != nullptr)
                    control->setBounds (area);
                break;
        }
        if (editor.isVisible())
            editor.setBounds (valueArea);
        if (spot != nullptr)
            spot->setBounds (getLocalBounds());
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto on = isOn();
        const auto ink = on ? t.roles.textPrimary : t.roles.textDisabled;
        auto words = labelArea.toFloat();
        if (row.swatch >= 0)
        {
            const auto d = (float) t.space.s;
            g.setColour (t.trackColour (row.swatch).withMultipliedAlpha (on ? 1.0f : 0.5f));
            g.fillEllipse (words.removeFromLeft (d + (float) t.space.xs).withSizeKeepingCentre (d, d).translated (-(float) t.space.xxs, 0.0f));
        }
        g.setColour (ink);
        ThemeText::draw (g, t, TextStyle::body, row.label, words, juce::Justification::centredLeft);
        if (row.kind == PortalRow::Kind::toggle)
        {
            const auto box = valueArea.toFloat();
            const auto value = row.get();
            getLookAndFeel().drawTickBox (g, *this, box.getX(), box.getY(), box.getWidth(), box.getHeight(), value > 0.5, on, isMouseOver(), false);
            if (value < 0.0)   // mixed: a dash
            {
                g.setColour (on ? t.roles.accent : t.roles.textDisabled);
                g.fillRect (box.withSizeKeepingCentre (box.getWidth() * 0.5f, (float) t.line * 1.5f));
            }
        }
        if (hasField() && ! editor.isVisible())
        {
            const auto& m = t.material (MaterialRole::inset, portal.style ("field"));
            paintMaterial (g, valueArea.toFloat(), m, { t, this, on && hovered });
            auto inside = valueArea.toFloat().reduced ((float) t.space.xs, 0.0f);
            if (! row.units.empty())
            {
                auto unit = inside.removeFromRight ((float) unitWidth (t));
                paintChevron (g, t, { unit.getRight() - (float) t.space.xs, unit.getCentreY() }, Chevron::down);
                g.setColour (on ? t.roles.textMuted : t.roles.textDisabled);
                ThemeText::draw (g, t, TextStyle::small, row.units[(size_t) row.unit()].name, unit.withTrimmedRight ((float) (t.space.m + t.space.xxs)), juce::Justification::centredRight);
            }
            g.setColour (on ? textColour (t, m, t.roles.textPrimary) : t.roles.textDisabled);
            ThemeText::draw (g, t, TextStyle::readout, valueText(), inside, row.kind == PortalRow::Kind::slider ? juce::Justification::centred : juce::Justification::centredLeft);
        }
    }

    /** What a source makes of the number: a line in its colour along the bottom of the slider's track or the field, and a dot. */
    void paintMoved (juce::Graphics& g, const Theme& t) const
    {
        const auto& part = t.partsOf (portal.style ("modulation")).knobArc;
        if (! shownMove || ! part.show || editor.isVisible())
            return;
        auto* slider = dynamic_cast<juce::Slider*> (control.get());
        const auto over = slider != nullptr ? slider->getBounds() : valueArea;
        const auto r = portal.rangeOf (row);
        const auto at = [&] (double v)
        {
            v = juce::jlimit (r.min, r.max, v);
            return slider != nullptr ? (float) slider->getX() + (float) slider->getPositionOfValue (v)
                                     : (float) over.getX() + part.width + (float) ((v - r.min) / (r.max - r.min)) * ((float) over.getWidth() - 2.0f * part.width);
        };
        const auto y = slider != nullptr ? (float) over.getCentreY() + (float) t.space.s : (float) over.getBottom() - part.width;
        const auto a = at (std::min (shownMove->from, shownMove->to)), b = at (std::max (shownMove->from, shownMove->to));
        g.setColour (t.trackColour (shownMove->colour).withMultipliedAlpha (isOn() ? 1.0f : 0.5f));
        g.fillRoundedRectangle (a, y, std::max (part.width, b - a), part.width, part.width / 2.0f);
        if (shownMove->now)
        {
            const auto d = part.width * 2.0f;
            g.setColour (t.roles.textPrimary);
            g.fillEllipse (juce::Rectangle<float> (d, d).withCentre ({ at (*shownMove->now), y + part.width / 2.0f }));
        }
    }

    void paintOverChildren (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        paintMoved (g, t);
        if (! hasKeyboardFocus (false))
            return;
        const auto* button = row.kind == PortalRow::Kind::buttons && juce::isPositiveAndBelow (keyButton, buttons.size()) ? buttons[keyButton] : nullptr;
        g.setColour (t.roles.focus);
        g.drawRoundedRectangle ((button != nullptr ? button->getBounds() : getLocalBounds()).toFloat().reduced ((float) t.line / 2.0f), (float) t.radius.s, (float) t.line);
    }

    juce::String valueText() const
    {
        if (row.kind == PortalRow::Kind::field)
            return row.fieldText();
        if (row.mixed != nullptr && row.mixed())
            return "mixed";
        const auto v = row.get();
        return row.text != nullptr ? row.text (v) : juce::String (v, row.step < 1.0 ? 1 : 0);
    }

    //==================================================================================================================
    void mouseEnter (const juce::MouseEvent& e) override { mouseMove (e); }
    void mouseExit (const juce::MouseEvent&) override    { hovered = false; repaint(); }
    void mouseMove (const juce::MouseEvent& e) override
    {
        const auto over = valueArea.contains (e.getPosition()) && isOn();
        setMouseCursor (over && drags() && ! unitArea().contains (e.getPosition()) ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
        if (std::exchange (hovered, over) != over)
            repaint();
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragging = false;
        if (e.mods.isPopupMenu())
            portal.showRowMenu (*this);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() || ! isOn() || ! drags())
            return;
        if (! dragging)
        {
            if (! valueArea.contains (e.getMouseDownPosition()) || e.getDistanceFromDragStart() < dragSlop)
                return;
            dragging = true;
            dragged = 0.0f;
            dragFrom = row.isNumeric() ? row.get() : 0.0;
            dragAt = e.getScreenPosition();   // the screen's: the row can move under the mouse as others come and go
            if (row.dragStarted)
                row.dragStarted();
        }
        const auto moved = e.getScreenPosition() - std::exchange (dragAt, e.getScreenPosition());
        dragged += (float) (moved.x - moved.y) * (e.mods.isCommandDown() ? fineDrag : 1.0f);   // right or up: more
        if (row.kind == PortalRow::Kind::field)
            row.nudge (juce::roundToInt ((double) dragged * row.nudgeSteps / dragTravel));
        else
        {
            const auto r = portal.rangeOf (row);
            move (dragFrom, dragged * (r.max - r.min) / dragTravel);
        }
        portal.refresh();
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (std::exchange (dragging, false))
        {
            if (row.dragEnded)
                row.dragEnded();
            portal.refresh();
            return;
        }
        if (e.mods.isPopupMenu() || ! e.mouseWasClicked() || ! isOn())
            return;
        if (row.kind == PortalRow::Kind::toggle)
            press();
        else if (unitArea().contains (e.getPosition()))
            showUnits();
        else if (hasField() && valueArea.contains (e.getPosition()))
            startTyping (false);
    }

    void mouseDoubleClick (const juce::MouseEvent&) override {}   // the first click already types

    //==================================================================================================================
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override   { repaint(); }

    bool keyPressed (const juce::KeyPress& key) override
    {
        if (editor.isVisible())   // the keys it has no use for don't reach the window's notes
        {
            if (! key.isKeyCode (juce::KeyPress::tabKey))
                return key.isKeyCode (juce::KeyPress::upKey) || key.isKeyCode (juce::KeyPress::downKey);
            finishTyping (true, false);
            portal.keysAt = this;   // and on to the next row
            return false;
        }
        for (int i = 0; i < marks.size(); ++i)
            if (const auto k = row.marks[(size_t) i].key; k != 0 && key.getTextCharacter() == k && isOn())
            {
                change ([&] { row.marks[(size_t) i].set (! row.marks[(size_t) i].get()); });
                return true;
            }
        const auto way = key.isKeyCode (juce::KeyPress::rightKey) ? 1 : key.isKeyCode (juce::KeyPress::leftKey) ? -1 : 0;
        if (spot != nullptr && key.isKeyCode (juce::KeyPress::returnKey) && spot->choose (key.getModifiers().isShiftDown()))
            return true;
        if (way != 0 && isOn())
            step (way * (key.getModifiers().isShiftDown() && row.kind != PortalRow::Kind::choice ? 10 : 1));
        else if (key.isKeyCode (juce::KeyPress::returnKey) && isOn() && key.getModifiers().isShiftDown() && ! row.units.empty())
            showUnits();
        else if (key.isKeyCode (juce::KeyPress::returnKey) && isOn())
            press();
        else
            return false;   // the panel's (Tab, Up, Down, Esc) or the window's
        return true;
    }

    /** Enter, or a click on a check: turns it, types it, opens its list or presses it. */
    void press()
    {
        if (row.kind == PortalRow::Kind::toggle)
            change ([this] { row.set (row.get() > 0.5 ? 0.0 : 1.0); });
        else if (hasField())
            startTyping (true);
        else if (auto* c = dynamic_cast<juce::ComboBox*> (control.get()))
            c->showPopup();
        else if (auto* b = dynamic_cast<juce::Button*> (control.get()))
            b->triggerClick();
        else if (row.kind == PortalRow::Kind::buttons && juce::isPositiveAndBelow (keyButton, buttons.size()) && buttons[keyButton]->isVisible())
            buttons[keyButton]->triggerClick();
    }

    void resetValue() { change ([this] { row.set (row.neutral); }); }

    void startTyping (bool byKey)
    {
        typedByKey = byKey;
        editor.setText (valueText(), juce::dontSendNotification);
        editor.setJustification (row.kind == PortalRow::Kind::slider ? juce::Justification::centred : juce::Justification::centredLeft);
        editor.setBounds (valueArea);
        editor.setVisible (true);
        editor.grabKeyboardFocus();
        editor.selectAll();
        repaint();
    }

    void finishTyping (bool keep, bool byKey)
    {
        if (! editor.isVisible())
            return;
        editor.setVisible (false);
        if (keep)
            type (editor.getText());
        if (byKey && typedByKey && isVisible())   // back on the row it was opened from, unless the value took it away
            portal.giveKeys (this);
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

private:
    /** A drawing on a button, the chosen one lit. */
    struct DrawingButton final : juce::TextButton
    {
        explicit DrawingButton (Icon p) : icon (std::move (p)) {}
        void paintButton (juce::Graphics& g, bool highlighted, bool down) override
        {
            const auto& t = ThemeLookAndFeel::theme (*this);
            getLookAndFeel().drawButtonBackground (g, *this, findColour (getToggleState() ? buttonOnColourId : buttonColourId), highlighted, down);
            g.setColour (ThemeLookAndFeel::buttonInk (*this, down).withMultipliedAlpha (isEnabled() ? 1.0f : 0.5f));
            paintIcon (g, t, icon, getLocalBounds().toFloat().withSizeKeepingCentre ((float) t.size.portalIcon, (float) t.size.portalIcon));
        }
        const Icon icon;
    };

    Portal& portal;
    std::unique_ptr<juce::Component> control;
    juce::OwnedArray<juce::TextButton> buttons, marks;
    juce::TextEditor editor;
    std::unique_ptr<MapSpot> spot;
    std::optional<PortalRow::Moved> shownMove;
    juce::StringArray shownItems;
    juce::Rectangle<int> labelArea, valueArea;
    bool updating = false, hovered = false, dragging = false, typedByKey = false;
    double dragFrom = 0.0;
    float dragged = 0.0f;        // pixels, slowed by Ctrl
    juce::Point<int> dragAt;
    int keyButton = 0;           // of a line of buttons, the one Enter presses

    bool hasField() const { return row.isNumeric() || row.kind == PortalRow::Kind::field; }
    bool drags() const    { return row.isNumeric() || (row.kind == PortalRow::Kind::field && row.nudge != nullptr); }

    juce::TextButton* addButton (juce::TextButton* b, const juce::String& tip)
    {
        buttons.add (b);
        b->setWantsKeyboardFocus (false);
        b->setTooltip (tip);
        addAndMakeVisible (b);
        return b;
    }

    int shownButtons() const
    {
        return (int) std::count_if (row.buttons.begin(), row.buttons.end(), [] (const PortalRow::Button& b) { return b.shown == nullptr || b.shown(); });
    }

    /** What the unit takes inside the field: the widest of its names, and its mark. */
    int unitWidth (const Theme& t) const
    {
        auto widest = 0.0f;
        for (const auto& u : row.units)
            widest = std::max (widest, ThemeText::width (t, TextStyle::small, u.name));
        return row.units.empty() ? 0 : juce::roundToInt (widest) + t.space.m + t.space.s;
    }
    juce::Rectangle<int> unitArea() const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        return row.units.empty() ? juce::Rectangle<int>() : valueArea.withTrimmedLeft (std::max (0, valueArea.getWidth() - unitWidth (t) - t.space.xs));
    }

    void showUnits()
    {
        juce::PopupMenu m;
        juce::Component::SafePointer<RowView> safe (this);
        for (int i = 0; i < (int) row.units.size(); ++i)
            m.addItem (row.units[(size_t) i].name, true, i == row.unit(), [safe, i] { if (safe != nullptr) safe->change ([&] { safe->row.setUnit (i); }); });
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (unitArea())));
    }

    /** A number to `by` past `from`, on its steps and within its travel (or as far out as it already was). */
    void move (double from, double by)
    {
        const auto r = portal.rangeOf (row);
        auto to = from + by;
        if (r.step > 0.0)
            to = from + std::round (by / r.step) * r.step;
        if (row.shift != nullptr)
            return row.shift (to - from);
        to = juce::jlimit (std::min (r.min, from), std::max (r.max, from), to);
        if (! juce::exactlyEqual (to, row.get()))
            row.set (to);
    }

    /** Left and Right: `n` steps less or more, the next choice, or the next button. */
    void step (int n)
    {
        const auto r = row.isNumeric() ? portal.rangeOf (row) : Range();
        switch (row.kind)
        {
            case PortalRow::Kind::number:
            case PortalRow::Kind::slider:
                return change ([&] { move (row.get(), n * (r.step > 0.0 ? r.step : (r.max - r.min) / 100.0)); });
            case PortalRow::Kind::field:
                if (row.nudge != nullptr)
                    change ([&] { row.nudge (n); });
                return;
            case PortalRow::Kind::toggle:
                return change ([&] { row.set (n > 0 ? 1.0 : 0.0); });
            case PortalRow::Kind::choice:
            case PortalRow::Kind::icons:
            {
                auto count = 0;
                for (const auto& item : row.options())
                    count += isHeading (item) ? 0 : 1;
                const auto now = juce::roundToInt (row.get()), to = juce::jlimit (0, count - 1, now + (n > 0 ? 1 : -1));
                if (to != now)
                    change ([&] { row.set (to); });
                return;
            }
            case PortalRow::Kind::buttons:
                for (auto i = keyButton + (n > 0 ? 1 : -1); juce::isPositiveAndBelow (i, buttons.size()); i += n > 0 ? 1 : -1)
                    if (buttons[i]->isVisible())
                    {
                        keyButton = i;
                        break;
                    }
                return repaint();
            case PortalRow::Kind::custom:
                return;
        }
    }

    /** A change that isn't a drag (typing, a check, a choice, another unit): one undo step, as a drag is. */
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
};

//======================================================================================================================
/** The adjustments' header, for the keys: Enter, Left and Right fold and open it (the mouse goes through to the panel). */
class Portal::FoldKey final : public juce::Component
{
public:
    explicit FoldKey (Portal& p) : portal (p) { setInterceptsMouseClicks (false, false); }

    bool keyPressed (const juce::KeyPress& key) override
    {
        const auto left = key.isKeyCode (juce::KeyPress::leftKey), right = key.isKeyCode (juce::KeyPress::rightKey);
        if (! left && ! right && ! key.isKeyCode (juce::KeyPress::returnKey))
            return false;
        portal.foldAdjustments (left || (! right && ! portal.adjFolded));
        return true;
    }

private:
    Portal& portal;
};

//======================================================================================================================
/** The two tabs under the header, Tool and Settings: words, the chosen one with a line under it. */
class Portal::SideTabs final : public juce::Component,
                               public juce::TooltipClient
{
public:
    explicit SideTabs (Portal& p) : portal (p) { portal.tag (*this, "tab"); }

    juce::String getTooltip() override
    {
        const auto at = paneAt (getMouseXYRelative().x);
        return ! at ? juce::String() : *at == Pane::tool ? "What you're doing: the tool's options, what's selected, and quick actions" : "This window's settings";
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        g.setColour (t.roles.divider);
        g.fillRect (0, getHeight() - t.line, getWidth(), t.line);
        for (const auto& [pane, area] : cells())
        {
            const auto chosen = pane == portal.side();
            g.setColour (chosen ? t.roles.textPrimary : t.roles.textMuted);
            ThemeText::draw (g, t, TextStyle::button, sideNames[(int) pane], area.toFloat(), juce::Justification::centred);
            if (const auto line = t.partsOf (portal.style ("tab")).tab.focus; chosen && line > 0.0f)
            {
                g.setColour (t.roles.accent);
                g.fillRect (area.toFloat().removeFromBottom (line).reduced ((float) t.space.s, 0.0f));
            }
        }
        if (hasKeyboardFocus (false))
        {
            g.setColour (t.roles.focus);
            g.drawRect (getLocalBounds(), t.line);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (const auto at = paneAt (e.x); at && ! e.mods.isPopupMenu())
            portal.setSide (*at);
    }

    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override   { repaint(); }
    bool keyPressed (const juce::KeyPress& key) override
    {
        const auto left = key.isKeyCode (juce::KeyPress::leftKey);
        if (! left && ! key.isKeyCode (juce::KeyPress::rightKey))
            return false;
        const auto to = left ? Pane::tool : Pane::settings;
        const auto shown = portal.panes();
        if (std::find (shown.begin(), shown.end(), to) != shown.end())
            portal.setSide (to);
        return true;
    }

private:
    Portal& portal;

    std::vector<std::pair<Pane, juce::Rectangle<int>>> cells() const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        std::vector<std::pair<Pane, juce::Rectangle<int>>> out;
        auto bar = getLocalBounds();
        for (const auto pane : portal.panes())
            out.push_back ({ pane, bar.removeFromLeft (juce::roundToInt (ThemeText::width (t, TextStyle::button, sideNames[(int) pane])) + 2 * t.space.m) });
        return out;
    }
    std::optional<Pane> paneAt (int x) const
    {
        for (const auto& [pane, area] : cells())
            if (x >= area.getX() && x < area.getRight())
                return pane;
        return std::nullopt;
    }
};

//======================================================================================================================
/** An adjustment's title row: its fold mark and name, what it acts on, and its small reset and ••• marks. A click folds or
    opens it (Ctrl: opens it alone), a drag moves it in the list, a right-click opens its ••• menu. */
class Portal::TabTitle final : public juce::Component,
                               public juce::TooltipClient
{
public:
    TabTitle (Portal& p, juce::String i) : id (std::move (i)), portal (p) { portal.tag (*this, "block"); }

    const juce::String id;

    juce::Rectangle<int> dotsArea() const  { return getLocalBounds().removeFromRight (getHeight()); }
    juce::Rectangle<int> resetArea() const { return getLocalBounds().withTrimmedRight (getHeight()).removeFromRight (getHeight()); }
    juce::Rectangle<int> eyeArea() const   { return hasEye() ? getLocalBounds().withTrimmedRight (2 * getHeight()).removeFromRight (getHeight()) : juce::Rectangle<int>(); }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto* tab = portal.tab (id);
        if (tab == nullptr)
            return;
        const auto off = hasEye() && ! tab->isOn();
        const auto under = isMouseOver() ? getMouseXYRelative() : juce::Point<int> (-1, -1);
        if (getY() > t.size.portalRow / 2 && t.partsOf (portal.style ("block")).header.divider)   // flat: a line over it (not the first), no card
        {
            g.setColour (t.roles.divider);
            g.fillRect (0, 0, getWidth(), t.line);
        }
        const auto pad = t.size.portalPad;
        paintChevron (g, t, { (float) pad + (float) t.space.xs, (float) getHeight() / 2.0f }, portal.isTabOpen (id) ? Chevron::down : Chevron::right,
                      isMouseOver() ? std::optional (t.roles.textPrimary) : std::nullopt);
        auto text = getLocalBounds().withTrimmedLeft (pad + t.space.m + t.space.xs).withTrimmedRight ((hasEye() ? 3 : 2) * getHeight());
        g.setColour (off ? t.roles.textMuted : t.roles.textPrimary);
        ThemeText::draw (g, t, TextStyle::button, tab->name, text.toFloat(), juce::Justification::centredLeft);
        text.removeFromLeft (juce::roundToInt (ThemeText::width (t, TextStyle::button, tab->name)) + t.space.s);
        if (tab->actsOn != nullptr)
        {
            g.setColour (t.roles.textMuted);
            ThemeText::draw (g, t, TextStyle::small, tab->actsOn(), text.toFloat(), juce::Justification::centredRight);
        }
        const auto glyph = [&] (juce::Rectangle<int> box)
        {
            g.setColour (box.contains (under) ? t.roles.textPrimary : t.roles.textMuted);
            return box.toFloat().withSizeKeepingCentre ((float) t.size.portalIcon, (float) t.size.portalIcon);
        };
        if (hasEye())
        {
            const auto eye = glyph (eyeArea());
            paintIcon (g, t, portalIcons::eye (! off), eye);
        }
        const auto reset = glyph (resetArea());
        paintIcon (g, t, portalIcons::reset(), reset);
        const auto dots = glyph (dotsArea());
        paintDots (g, dots);
        if (hasKeyboardFocus (false))
        {
            g.setColour (t.roles.focus);
            g.drawRect (getLocalBounds(), t.line);
        }
    }

    juce::String getTooltip() override
    {
        const auto p = getMouseXYRelative();
        return eyeArea().contains (p)   ? "Shows the notes with or without this adjustment, which stays as it's set"
             : resetArea().contains (p) ? "Reset: every control here back to where it starts, and what it changed back as it was"
             : dotsArea().contains (p)  ? "Presets, slider ranges, and removing this adjustment"
                                        : "Click to fold or open; " + commandKey() + "-click to open only this one; drag to move it; right-click for its menu";
    }

    void mouseEnter (const juce::MouseEvent&) override { pointed (true); }
    void mouseExit (const juce::MouseEvent&) override  { pointed (false); }
    void mouseMove (const juce::MouseEvent&) override  { repaint(); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragging = false;
        if (e.mods.isPopupMenu())
            portal.showTabMenu (id, *this, true);
    }
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override   { repaint(); }
    bool keyPressed (const juce::KeyPress& key) override
    {
        const auto enter = key.isKeyCode (juce::KeyPress::returnKey);
        if (enter && key.getModifiers().isShiftDown())
            portal.showTabMenu (id, *this);
        else if (key.isKeyCode (juce::KeyPress::rightKey) || (enter && ! portal.isTabOpen (id)))
            portal.openTab (id);
        else if (key.isKeyCode (juce::KeyPress::leftKey) || enter)
            portal.foldTab (id);
        else
            return false;
        return true;
    }

private:
    Portal& portal;
    bool dragging = false;

    bool hasEye() const
    {
        const auto* tab = portal.tab (id);
        return tab != nullptr && tab->isOn != nullptr;
    }
    void pointed (bool at)
    {
        repaint();
        if (const auto* tab = portal.tab (id); tab != nullptr && tab->pointedAt != nullptr)
            tab->pointedAt (at);
    }
};

//======================================================================================================================
/** A block's *More* row: folds its rarely changed rows away or opens them under it. */
class Portal::MoreToggle final : public juce::Component,
                                 public juce::SettableTooltipClient
{
public:
    MoreToggle (Portal& p, juce::String o) : owner (std::move (o)), portal (p) { setTooltip ("The options here that rarely change"); }

    const juce::String owner;   // as its rows'

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto lit = isMouseOver() || hasKeyboardFocus (false);
        paintChevron (g, t, { (float) t.space.xs, (float) getHeight() / 2.0f }, portal.moreOpen.contains (portal.moreKey (owner)) ? Chevron::down : Chevron::right);
        g.setColour (lit ? t.roles.textPrimary : t.roles.textMuted);
        ThemeText::draw (g, t, TextStyle::small, "More", getLocalBounds().withTrimmedLeft (t.space.m + t.space.xs).toFloat(), juce::Justification::centredLeft);
        if (hasKeyboardFocus (false))
        {
            g.setColour (t.roles.focus);
            g.drawRoundedRectangle (getLocalBounds().toFloat().reduced ((float) t.line / 2.0f), (float) t.radius.s, (float) t.line);
        }
    }

    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }
    void mouseUp (const juce::MouseEvent& e) override  { if (e.mouseWasClicked() && ! e.mods.isPopupMenu()) portal.toggle (portal.moreOpen, portal.moreKey (owner)); }
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override   { repaint(); }
    bool keyPressed (const juce::KeyPress& key) override
    {
        if (! key.isKeyCode (juce::KeyPress::returnKey))
            return false;
        portal.toggle (portal.moreOpen, portal.moreKey (owner));
        return true;
    }

private:
    Portal& portal;
};

//======================================================================================================================
/** A scrolling column: the blocks' headings and dividers, the rows and, in the adjustments', where a dragged title would land. */
class Portal::Column final : public juce::Component,
                             public juce::TooltipClient
{
public:
    explicit Column (Portal& p) : portal (p) {}

    struct Heading { juce::String text, tip; juce::Rectangle<int> area; };
    std::vector<Heading> headings;
    std::vector<int> dividers;          // y of the lines between blocks
    std::optional<int> dropLine;        // y where a dragged title would land
    juce::String dropBefore;            // the adjustment it would land before (empty: last)

    juce::String getTooltip() override
    {
        for (const auto& h : headings)
            if (h.area.contains (getMouseXYRelative()))
                return h.tip;
        return {};
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        g.setColour (t.roles.textMuted);
        for (const auto& h : headings)
            ThemeText::draw (g, t, TextStyle::label, h.text, h.area.toFloat(), juce::Justification::centredLeft);
        g.setColour (t.roles.divider);
        for (const auto y : t.partsOf (portal.style ("block")).header.divider ? dividers : std::vector<int>())
            g.fillRect (0.0f, (float) y, (float) getWidth(), (float) t.line);
        if (dropLine)
        {
            g.setColour (t.roles.accent);
            g.fillRect (0.0f, (float) *dropLine - (float) t.line, (float) getWidth(), 2.0f * (float) t.line);
        }
    }

    /** A title dragged to `y`: the line between the titles nearest it, among those it can go between (at work, or resting). */
    void dragTitle (const TabTitle& dragged, int y)
    {
        dropLine.reset();
        dropBefore = {};
        const auto placed = isPlaced (dragged.id);
        for (const auto& id : portal.tabOrder())
            for (auto* title : portal.titles)
                if (title->id == id && isPlaced (id) == placed)
                {
                    if (y > title->getBounds().getCentreY())
                        dropLine = bottomOfTab (*title);
                    else if (dropBefore.isEmpty())
                    {
                        dropBefore = id;
                        dropLine = dropLine.value_or (title->getY());
                    }
                }
        repaint();
    }

    void dropTitle (const TabTitle& title)
    {
        const auto to = dropBefore;
        if (std::exchange (dropLine, std::nullopt) && to != title.id)
        {
            if (! isPlaced (title.id))
            {
                // From a place among those listed to one in the whole order.
                const auto kind = portal.kindOf (title.id);
                const auto at = to.isNotEmpty() ? portal.order.indexOf (portal.kindOf (to)) : portal.order.size();
                portal.moveTab (kind, portal.order.indexOf (kind) < at ? at - 1 : at);
            }
            else if (portal.description.moveTab != nullptr)
                portal.description.moveTab (title.id, to);
        }
        repaint();
    }

private:
    Portal& portal;

    bool isPlaced (const juce::String& id) const
    {
        const auto* tab = portal.tab (id);
        return tab != nullptr && tab->placed;
    }
    int bottomOfTab (const TabTitle& title) const
    {
        auto bottom = title.getBottom();
        for (auto* r : portal.rowsOf ("tab:" + title.id))
            if (r->isVisible())
                bottom = std::max (bottom, r->getBottom());
        return bottom;
    }
};

void Portal::TabTitle::mouseDrag (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() || (! dragging && e.getDistanceFromDragStart() < dragSlop))
        return;
    dragging = true;
    portal.adjColumn->dragTitle (*this, e.getEventRelativeTo (portal.adjColumn.get()).y);
}

void Portal::TabTitle::mouseUp (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        return;
    if (std::exchange (dragging, false))
        return portal.adjColumn->dropTitle (*this);
    if (eyeArea().contains (e.getPosition()))
    {
        const auto tab = *portal.tab (id);   // a copy: turning it may list the adjustments anew
        tab.setOn (! tab.isOn());
        return portal.refresh();
    }
    if (resetArea().contains (e.getPosition()))
        return portal.resetTab (id);
    if (dotsArea().contains (e.getPosition()))
        return portal.showTabMenu (id, *this);
    if (portal.isTabOpen (id) && ! e.mods.isCommandDown())
        portal.foldTab (id);
    else
        portal.openTab (id, e.mods.isCommandDown());
}

//======================================================================================================================
Portal::Portal (PortalDescription d, AppPropertyStorage* s)
    : description (std::move (d)), storage (s), column (std::make_unique<Column> (*this)), adjColumn (std::make_unique<Column> (*this)),
      sideTabs (std::make_unique<SideTabs> (*this)), foldKey (std::make_unique<FoldKey> (*this)), clicks (std::make_unique<Clicks> (*this))
{
    addAndMakeVisible (*foldKey);
    if (description.element != nullptr)
        tagElement (*this, description.element);
    addAndMakeVisible (*sideTabs);
    const auto scrolling = [this] (juce::Viewport& view, juce::Component& content)
    {
        view.setViewedComponent (&content, false);
        view.setScrollBarsShown (true, false);
        view.setScrollOnDragMode (juce::Viewport::ScrollOnDragMode::never);
        view.setWantsKeyboardFocus (false);
        addAndMakeVisible (view);
        runToEdge (view);
    };
    scrolling (viewport, *column);
    scrolling (adjViewport, *adjColumn);
    menuButton.setWantsKeyboardFocus (false);
    menuButton.setTooltip ("Show or hide parts and rows; open or fold every adjustment; the panel's side; reset its layout");
    menuButton.onClick = [this] { showMenu(); };
    addAndMakeVisible (menuButton);
    addButton.setWantsKeyboardFocus (false);
    addButton.setTooltip ("Adds an adjustment to the list. One that's already at work can be added again, for other notes or on top");
    addButton.onClick = [this] { showAddMenu(); };
    adjColumn->addAndMakeVisible (addButton);
    addMouseListener (clicks.get(), true);
    load();
    build();
}

Portal::~Portal() { removeMouseListener (clicks.get()); }

juce::String Portal::style (const char* part) const
{
    return description.element != nullptr ? juce::String (description.element) + "/" + part : juce::String();
}

void Portal::tag (juce::Component& c, const char* part) const
{
    if (const auto name = style (part); name.isNotEmpty())
        tagElement (c, name.toRawUTF8());
}

int Portal::minWidth() const { return ThemeLookAndFeel::theme (*this).size.portalMin; }

void Portal::toggle (juce::StringArray& list, const juce::String& id)
{
    if (list.contains (id))
        list.removeString (id);
    else
        list.add (id);
    save();
    refresh();
}

PortalTab* Portal::tab (const juce::String& id)
{
    for (auto& t : description.tabs)
        if (t.id == id)
            return &t;
    return nullptr;
}
const PortalTab* Portal::tab (const juce::String& id) const { return const_cast<Portal*> (this)->tab (id); }

juce::StringArray Portal::kinds() const
{
    juce::StringArray out;
    for (const auto& t : description.tabs)
        if (! t.placed)
            out.add (kindOf (t.id));
    return out;
}

juce::String Portal::kindOf (const juce::String& id) const
{
    const auto* t = tab (id);
    return t != nullptr && t->kind.isNotEmpty() ? t->kind : id;
}

juce::String Portal::moreKey (const juce::String& owner) const { return owner.startsWith ("tab:") ? "tab:" + kindOf (owner.substring (4)) : owner; }

bool Portal::isListed (const PortalTab& t) const { return t.placed || (! t.covered && added.contains (kindOf (t.id))); }

void Portal::load()
{
    const auto defaults = kinds();
    order = juce::StringArray::fromTokens (Saved::get (*this, "blocks"), " ", "");
    for (int i = order.size(); --i >= 0;)
        if (! defaults.contains (order[i]))
            order.remove (i);
    for (const auto& id : defaults)   // an adjustment added in a newer version goes at the end
        if (! order.contains (id))
            order.add (id);
    added = juce::StringArray::fromTokens (Saved::get (*this, "added"), " ", "");
    for (const auto& id : description.required)
        added.addIfNotAlreadyThere (id);
    for (int i = added.size(); --i >= 0;)
        if (! defaults.contains (added[i]))
            added.remove (i);
    hiddenRows = juce::StringArray::fromTokens (Saved::get (*this, "hiddenRows"), " ", "");
    open = description.required;   // at first
    if (Saved::get (*this, "blocks").isNotEmpty())
        open = juce::StringArray::fromTokens (Saved::get (*this, "openBlocks"), " ", "");
    moreOpen = juce::StringArray::fromTokens (Saved::get (*this, "moreOpen"), " ", "");
    sideTab = Saved::get (*this, "side") == "settings" ? Pane::settings : Pane::tool;
    adjFolded = Saved::get (*this, "adjFolded") == "1";
    adjHeight = std::max (0, Saved::get (*this, "adjHeight").getIntValue());
}

void Portal::save() const
{
    Saved::set (*this, "blocks", order.joinIntoString (" "));
    Saved::set (*this, "added", added.joinIntoString (" "));
    Saved::set (*this, "hiddenRows", hiddenRows.joinIntoString (" "));
    Saved::set (*this, "openBlocks", open.joinIntoString (" "));
    Saved::set (*this, "moreOpen", moreOpen.joinIntoString (" "));
    Saved::set (*this, "side", sideTab == Pane::settings ? "settings" : "tool");
    Saved::set (*this, "adjFolded", adjFolded ? "1" : "0");
    Saved::set (*this, "adjHeight", juce::String (adjHeight));
}

void Portal::buildRows (const std::vector<PortalRow>& list, const juce::String& owner, Column& to)
{
    for (const auto& r : list)
        to.addChildComponent (rows.add (new RowView (*this, r, owner)));
    if (std::any_of (list.begin(), list.end(), [] (const PortalRow& r) { return r.more; }))
        to.addChildComponent (mores.add (new MoreToggle (*this, owner)));
}

void Portal::buildTab (const PortalTab& t)
{
    adjColumn->addChildComponent (titles.add (new TabTitle (*this, t.id)));
    buildRows (t.rows, "tab:" + t.id, *adjColumn);
}

void Portal::build()
{
    for (const auto& b : description.now)
        buildRows (b.rows, "now:" + b.id, *column);
    for (const auto& b : description.settings)
        buildRows (b.rows, "settings:" + b.id, *column);
    for (const auto& t : description.tabs)
        buildTab (t);
    refresh();
}

void Portal::setTabs (std::vector<PortalTab> tabs)
{
    const auto stops = keysAt != nullptr ? keyStops() : std::vector<juce::Component*>();
    const auto at = (int) (std::find (stops.begin(), stops.end(), keysAt) - stops.begin());
    const auto hadFocus = keysAt != nullptr && keysAt->hasKeyboardFocus (true);
    description.tabs = std::move (tabs);
    const auto retire = [this] (auto& list, auto&& went)
    {
        for (int i = list.size(); --i >= 0;)
            if (went (*list[i]))
            {
                std::unique_ptr<juce::Component> c (list.removeAndReturn (i));
                c->setVisible (false);
                gone.push_back (std::move (c));
            }
    };
    const auto ownerWent = [this] (const juce::String& owner) { return owner.startsWith ("tab:") && tab (owner.substring (4)) == nullptr; };
    retire (titles, [this] (const TabTitle& t) { return tab (t.id) == nullptr; });
    juce::StringArray changed;   // the same tab with other rows: a source's came or went
    for (const auto& t : description.tabs)
    {
        const auto were = rowsOf ("tab:" + t.id);
        if (! were.empty() && ! std::equal (were.begin(), were.end(), t.rows.begin(), t.rows.end(), [] (auto* view, auto& r) { return view->row.id == r.id && view->row.label == r.label && view->row.swatch == r.swatch; }))
            changed.add ("tab:" + t.id);
    }
    retire (rows, [&] (const RowView& r) { return ownerWent (r.owner) || changed.contains (r.owner); });
    retire (mores, [&] (const MoreToggle& m) { return ownerWent (m.owner) || changed.contains (m.owner); });
    if (! gone.empty())
        triggerAsyncUpdate();
    for (const auto& t : description.tabs)
        if (std::none_of (titles.begin(), titles.end(), [&t] (auto* title) { return title->id == t.id; }))
            buildTab (t);
        else if (changed.contains ("tab:" + t.id))
            buildRows (t.rows, "tab:" + t.id, *adjColumn);
    refresh();
    keepKeys (at, hadFocus);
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
    const auto* r = viewOf (id);
    return r != nullptr ? &r->row : nullptr;
}

Portal::RowView* Portal::viewOf (const juce::String& id) const
{
    RowView* found = nullptr;
    for (auto* r : rows)
        if (r->row.id == id && (found == nullptr || (r->isVisible() && ! found->isVisible())))
            found = r;
    return found;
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

void Portal::poll()
{
    if (! isVisible())   // a row that follows a source works it out afresh
        return;
    for (auto* r : rows)
        r->poll();
}

void Portal::placeRows (const juce::String& owner, bool hideable, int w, int& y)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto pad = t.size.portalPad, gap = t.space.s;
    const auto inner = w - 2 * pad;
    const auto moreOn = moreOpen.contains (moreKey (owner));
    auto parentHidden = false;   // a row's options go with it when it's hidden
    RowView* before = nullptr;                    // the row a `pairWith` row can still join
    enum class Pass { usual, more, footer };
    for (const auto pass : { Pass::usual, Pass::more, Pass::footer })
    {
        if (pass == Pass::more)
            for (auto* m : mores)
                if (m->owner == owner)
                {
                    m->setVisible (true);
                    m->setBounds (pad, y, inner, t.size.portalRow);
                    y += t.size.portalRow;
                }
        before = nullptr;
        for (auto* r : rowsOf (owner))
        {
            if ((r->row.more ? Pass::more : r->row.footer ? Pass::footer : Pass::usual) != pass)
                continue;
            const auto hiddenByUser = hideable && hiddenRows.contains (r->row.id);
            if (r->row.indent == 0)
                parentHidden = hiddenByUser;
            const auto shows = r->applies() && ! hiddenByUser && ! (r->row.indent > 0 && parentHidden) && (pass != Pass::more || moreOn);
            r->setVisible (shows);
            if (! shows)
                continue;
            const auto h = r->heightFor (t);
            r->half = r->second = before != nullptr && r->row.pairWith.isNotEmpty() && r->row.pairWith == before->row.id
                                 && before->fits ((inner - gap) / 2) && r->fits ((inner - gap) / 2);
            if (r->second)
            {
                const auto line = before->getBounds();
                const auto left = (inner - gap) / 2;
                before->half = true;
                before->setBounds (line.withWidth (left));
                before->resized();
                r->setBounds (pad + left + gap, line.getY(), inner - left - gap, h);
                y = line.getY() + std::max (line.getHeight(), h);
            }
            else
            {
                r->setBounds (pad, y, inner, h);
                y += h;
            }
            r->resized();   // its half may have changed where its size didn't
            before = r->second ? nullptr : r;
        }
    }
}

int Portal::layOutTop (int w)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto pad = t.size.portalPad;
    auto y = 0;
    column->headings.clear();
    column->dividers.clear();
    const auto tool = side() == Pane::tool;
    const auto shows = [none = panes().empty()] (const PortalBlock& b) { return ! none && (b.shown == nullptr || b.shown()); };
    juce::StringArray owners;
    for (const auto& b : tool ? description.now : description.settings)
        if (shows (b))
            owners.add ((tool ? "now:" : "settings:") + b.id);
    // Only what goes is hidden: a row that stays keeps the keys and its editor.
    for (auto* r : rows)
        if (! r->owner.startsWith ("tab:") && ! owners.contains (r->owner))
            r->setVisible (false);
    for (auto* m : mores)
        if (! m->owner.startsWith ("tab:") && ! owners.contains (m->owner))
            m->setVisible (false);
    for (const auto& b : tool ? description.now : description.settings)
    {
        const auto owner = (tool ? "now:" : "settings:") + b.id;
        if (! owners.contains (owner))
            continue;
        if (y > 0)
            column->dividers.push_back (y);
        y += t.space.xs;
        column->headings.push_back ({ b.heading(), b.tip, { pad, y, w - 2 * pad, t.size.portalRow } });
        y += t.size.portalRow;
        placeRows (owner, ! tool, w, y);
        y += t.space.xs;
    }
    return y;
}

int Portal::layOutAdjustments (int w)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto y = 0;
    const auto listed = tabOrder();
    for (auto* title : titles)
        title->setVisible (listed.contains (title->id));
    const auto shows = [&] (const juce::String& id) { return listed.contains (id) && isTabOpen (id); };
    for (auto* r : rows)
        if (r->owner.startsWith ("tab:") && ! shows (r->owner.substring (4)))
            r->setVisible (false);
    for (auto* m : mores)
        if (m->owner.startsWith ("tab:") && ! shows (m->owner.substring (4)))
            m->setVisible (false);
    for (const auto& id : listed)
        for (auto* title : titles)
            if (title->id == id)
            {
                title->setBounds (0, y, w, t.size.portalRow);
                y += t.size.portalRow;
                if (isTabOpen (id))
                {
                    y += t.space.xxs;
                    placeRows ("tab:" + id, false, w, y);
                    y += t.space.s;
                }
            }
    y += t.space.xs;
    addButton.setBounds (t.size.portalPad, y, w - 2 * t.size.portalPad, t.size.portalRow);
    return y + t.size.portalRow + t.space.s;
}

juce::Rectangle<int> Portal::headerArea() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto area = getLocalBounds();
    (void) (place.left ? area.removeFromRight (t.space.xs) : area.removeFromLeft (t.space.xs));
    return area.removeFromTop (t.size.portalHeader);
}

juce::Rectangle<int> Portal::edgeArea() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto depth = std::max (t.space.xs, t.size.edgeGrab / 2);
    auto area = getLocalBounds();
    return place.left ? area.removeFromRight (depth) : area.removeFromLeft (depth);   // the edge toward the window's middle
}

juce::Rectangle<int> Portal::bodyArea() const
{
    auto body = getLocalBounds().withTrimmedTop (headerArea().getBottom());
    return place.left ? body.withTrimmedRight (edgeArea().getWidth()) : body.withTrimmedLeft (edgeArea().getWidth());
}

bool Portal::hasAdjustments() const { return ! description.tabs.empty() && ! hiddenRows.contains (hiddenAdjustments); }

Portal::Areas Portal::areas() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    Areas a;
    auto body = bodyArea();
    const auto hasTop = ! panes().empty();
    if (hasTop)
        a.tabs = body.removeFromTop (t.size.portalHeader);
    if (! hasAdjustments())
    {
        a.top = body;
        return a;
    }
    const auto most = std::max (0, body.getHeight() - t.size.portalHeader - (hasTop ? 3 * t.size.portalRow : 0));   // the tab above keeps a few rows
    const auto share = [&] (float of) { return juce::roundToInt ((float) body.getHeight() * of) - t.size.portalHeader; };
    const auto usual = juce::jlimit (share (adjustmentsLeast), share (adjustmentsShare), adjContent);
    const auto height = adjFolded ? 0 : ! hasTop ? most : juce::jlimit (0, most, adjHeight > 0 ? adjHeight : usual);
    a.adjBody = body.removeFromBottom (height);
    a.adjHeader = body.removeFromBottom (t.size.portalHeader);
    a.top = body;
    if (! adjFolded && hasTop)
    {
        const auto grab = std::max (t.space.xs, t.size.edgeGrab);
        a.splitter = a.adjHeader.withHeight (grab).translated (0, -grab / 2);
    }
    return a;
}

int Portal::widthIn (int available, bool folded) const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    if (folded)
        return t.size.portalHeader;
    const auto most = std::max (minWidth(), available / 2);
    return juce::jlimit (minWidth(), most, place.width > 0 ? place.width : t.size.portal);
}

void Portal::resized()
{
    const auto stops = keysAt != nullptr ? keyStops() : std::vector<juce::Component*>();
    const auto at = (int) (std::find (stops.begin(), stops.end(), keysAt) - stops.begin());
    const auto hadFocus = keysAt != nullptr && keysAt->hasKeyboardFocus (true);
    layOut();
    if (keysAt != nullptr)
        keepKeys (at, hadFocus);
}

void Portal::layOut()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto header = headerArea();
    const auto shown = ! place.folded;
    const auto adjShown = shown && hasAdjustments();
    menuButton.setVisible (shown);
    viewport.setVisible (shown);
    sideTabs->setVisible (shown && ! panes().empty());
    adjViewport.setVisible (adjShown && ! adjFolded);
    foldKey->setVisible (adjShown);
    if (place.folded)
        return;
    if (! place.left)   // clear of the card's corner; on the left, headerArea ends short of it already
        header.removeFromRight (t.space.xs);
    menuButton.setBounds (header.removeFromRight (header.getHeight()).withSizeKeepingCentre (t.size.row, t.size.row - t.space.xs));
    const auto w = std::max (0, bodyArea().getWidth() - viewport.getScrollBarThickness());
    adjContent = layOutAdjustments (w);   // once each: a shorter column on the way would scroll the view to the top
    const auto a = areas();
    sideTabs->setBounds (a.tabs);
    sideTabs->repaint();
    // The splitter's lower half is over the adjustments' header, its upper half over the tab's last pixels: nothing covers it.
    viewport.setBounds (a.top.withTrimmedBottom (a.splitter.isEmpty() ? 0 : a.top.getBottom() - a.splitter.getY()));
    column->setSize (w, layOutTop (w));
    foldKey->setBounds (a.adjHeader);
    adjViewport.setBounds (a.adjBody);
    adjColumn->setSize (w, adjContent);
    column->repaint();
    adjColumn->repaint();
    repaint();
}

void Portal::lookAndFeelChanged() { refresh(); }

void Portal::paintOverChildren (juce::Graphics& g)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    g.setColour (t.roles.focus);
    for (auto* b : std::initializer_list<juce::Component*> { &menuButton, foldKey.get() })
        if (b->isVisible() && b->hasKeyboardFocus (false))
            g.drawRoundedRectangle (b->getBounds().toFloat().reduced ((float) t.line / 2.0f), (float) t.radius.s, (float) t.line);
}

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
        ThemeText::draw (g, t, TextStyle::strong, "Properties",
                         juce::Rectangle<float> ((float) -getHeight() + (float) getWidth(), 0.0f, (float) getHeight() - (float) t.space.m, (float) getWidth()),
                         juce::Justification::centredRight);
        return;
    }
    const auto header = headerArea();
    paintHeader (g, *this, t, header.toFloat(), element, Side::bottom);
    paintChevron (g, t, { (float) header.getX() + (float) t.space.m, (float) header.getCentreY() }, Chevron::down);
    g.setColour (t.roles.textPrimary);
    ThemeText::draw (g, t, TextStyle::strong, "Properties", header.withTrimmedLeft (2 * t.space.m).withTrimmedRight (header.getHeight()).toFloat(),
                     juce::Justification::centredLeft);

    // The adjustments' header: a fold mark and the name.
    if (const auto area = areas().adjHeader; ! area.isEmpty())
    {
        paintHeader (g, *this, t, area.toFloat(), element, Side::top);
        paintChevron (g, t, { (float) area.getX() + (float) t.space.m, (float) area.getCentreY() }, adjFolded ? Chevron::right : Chevron::down);
        g.setColour (t.roles.textPrimary);
        ThemeText::draw (g, t, TextStyle::strong, "Adjustments", area.withTrimmedLeft (2 * t.space.m).toFloat(), juce::Justification::centredLeft);
    }
}

void Portal::mouseMove (const juce::MouseEvent& e)
{
    const auto a = areas();
    const auto onEdge = ! place.folded && edgeArea().contains (e.getPosition());
    const auto onSplitter = ! place.folded && ! onEdge && a.splitter.contains (e.getPosition());
    setMouseCursor (onEdge ? juce::MouseCursor::LeftRightResizeCursor : onSplitter ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
    setTooltip (onEdge ? "Drag to make Properties wider or narrower; double-click for its usual width"
                : onSplitter ? "Drag to give the adjustments more or less room; double-click for as much as they need"
                : place.folded ? "Click to open Properties; drag it to the other side of the panel"
                : headerArea().contains (e.getPosition()) ? "Click to fold Properties to a strip; drag it to the other side of the panel"
                : a.adjHeader.contains (e.getPosition()) ? "Click to fold or open the adjustments; right-click for all of them at once" : "");
}

void Portal::mouseDown (const juce::MouseEvent& e)
{
    const auto a = areas();
    const auto at = e.getPosition();
    dragFrom = -1;
    pressed = Press::none;
    if (e.mods.isPopupMenu() && ! place.folded && a.adjHeader.contains (at) && description.addToMenu != nullptr)
    {
        juce::PopupMenu m;
        description.addToMenu (m);
        return styleMenu::show (std::move (m));
    }
    if (! place.folded && edgeArea().contains (at))
    {
        pressed = Press::edge;
        dragFrom = getWidth();
    }
    else if (! place.folded && a.splitter.contains (at))
    {
        pressed = Press::splitter;
        dragFrom = a.adjBody.getHeight();
    }
    else if (place.folded || headerArea().contains (at))
        pressed = Press::grip;
    else if (a.adjHeader.contains (at))
        pressed = Press::adjustments;
}

void Portal::mouseDrag (const juce::MouseEvent& e)
{
    switch (pressed)
    {
        case Press::edge:
            changePlace ({ place.left, false, juce::jlimit (minWidth(), std::max (minWidth(), getParentWidth() / 2), dragFrom + (place.left ? 1 : -1) * e.getDistanceFromDragStartX()) });
            break;
        case Press::splitter:
        {
            adjHeight = std::max (ThemeLookAndFeel::theme (*this).size.portalRow, dragFrom - e.getDistanceFromDragStartY());
            adjFolded = false;
            save();
            resized();
            break;
        }
        case Press::grip:
            if (onGripDrag != nullptr)
                onGripDrag (e);
            break;
        default:
            break;
    }
}

void Portal::mouseUp (const juce::MouseEvent& e)
{
    const auto was = std::exchange (pressed, Press::none);
    dragFrom = -1;
    switch (was)
    {
        case Press::grip:
            if (e.mouseWasClicked())
                changePlace ({ place.left, ! place.folded, place.width });
            else if (onGripDrop != nullptr)
                onGripDrop();
            break;
        case Press::adjustments:
            if (e.mouseWasClicked())
                foldAdjustments (! adjFolded);
            break;
        default:
            break;
    }
}

void Portal::foldAdjustments (bool folded)
{
    adjFolded = folded;
    save();
    resized();
}

void Portal::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (place.folded)
        return;
    if (edgeArea().contains (e.getPosition()))
        changePlace ({ place.left, false, 0 });
    else if (areas().splitter.contains (e.getPosition()))
    {
        adjHeight = 0;
        save();
        resized();
    }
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

bool Portal::isTabOpen (const juce::String& id) const   { return open.contains (kindOf (id)); }
bool Portal::isTabHidden (const juce::String& id) const
{
    return std::none_of (description.tabs.begin(), description.tabs.end(), [&] (const PortalTab& t) { return (t.id == id || kindOf (t.id) == id) && isListed (t); });
}
juce::StringArray Portal::tabOrder() const
{
    juce::StringArray out;
    for (const auto& t : description.tabs)
        if (t.placed)
            out.add (t.id);
    for (const auto& kind : order)
        for (const auto& t : description.tabs)
            if (! t.placed && kindOf (t.id) == kind && isListed (t))
                out.add (t.id);
    return out;
}

std::vector<Portal::Pane> Portal::panes() const
{
    std::vector<Pane> out;
    for (const auto pane : { Pane::tool, Pane::settings })
        if (! hiddenRows.contains (hiddenPane[(int) pane]))
            out.push_back (pane);
    return out;
}

Portal::Pane Portal::side() const
{
    const auto shown = panes();
    return shown.size() == 1 ? shown.front() : sideTab;
}

void Portal::setSide (Pane s)
{
    if (s == sideTab)
        return;
    scrolled[sideTab] = viewport.getViewPositionY();
    sideTab = s;
    save();
    refresh();
    viewport.setViewPosition (0, scrolled[s]);
}

//======================================================================================================================
// The keys

std::vector<juce::Component*> Portal::keyStops() const
{
    std::vector<juce::Component*> out;
    if (menuButton.isVisible())
        out.push_back (const_cast<juce::TextButton*> (&menuButton));
    if (sideTabs->isVisible())
        out.push_back (sideTabs.get());
    for (const auto* view : { &viewport, &adjViewport })
    {
        if (view == &adjViewport && foldKey->isVisible())
            out.push_back (foldKey.get());
        if (! view->isVisible())
            continue;
        std::vector<juce::Component*> here;
        for (auto* c : view->getViewedComponent()->getChildren())
            if (c->isVisible())
                here.push_back (c);
        std::stable_sort (here.begin(), here.end(), [] (auto* a, auto* b) { return std::pair (a->getY(), a->getX()) < std::pair (b->getY(), b->getX()); });
        out.insert (out.end(), here.begin(), here.end());
    }
    return out;
}

void Portal::giveKeys (juce::Component* c)
{
    if (keysAt != nullptr && keysAt != c)
        keysAt->setWantsKeyboardFocus (false);   // only the one that has them, so a click never lands them in a row
    keysAt = c;
    c->setWantsKeyboardFocus (true);
    c->grabKeyboardFocus();
    if (auto* view = c->findParentComponentOfClass<juce::Viewport>())
        if (const auto at = c->getBounds(); ! view->getViewArea().contains (at.withX (view->getViewPositionX()).withWidth (1)))
            view->setViewPosition (0, at.getY() < view->getViewPositionY() ? at.getY() : at.getBottom() - view->getViewHeight());
    repaint();
}

void Portal::keepKeys (int was, bool hadFocus)
{
    const auto stops = keyStops();
    if (std::find (stops.begin(), stops.end(), keysAt) != stops.end())
        return;
    if (hadFocus && ! stops.empty())
        giveKeys (stops[(size_t) juce::jlimit (0, (int) stops.size() - 1, was)]);
    else if (hadFocus)
        leaveKeys();
    else if (auto* c = std::exchange (keysAt, nullptr))   // the keys had gone elsewhere already
        c->setWantsKeyboardFocus (false);
}

void Portal::leaveKeys()
{
    if (auto* c = std::exchange (keysAt, nullptr))
        c->setWantsKeyboardFocus (false);
    if (auto* window = getParentComponent())
        window->grabKeyboardFocus();
}

void Portal::takeKeys()
{
    changePlace ({ place.left, false, place.width });   // unfolded
    const auto stops = keyStops();
    const auto first = std::find_if (stops.begin(), stops.end(), [this] (auto* c) { return c != &menuButton && c != sideTabs.get(); });   // past the header
    if (first != stops.end())
        giveKeys (*first);
}

bool Portal::keyPressed (const juce::KeyPress& key)
{
    if (keysAt == nullptr)
        return false;
    const auto tabKey = key.isKeyCode (juce::KeyPress::tabKey);
    const auto up = key.isKeyCode (juce::KeyPress::upKey) || (tabKey && key.getModifiers().isShiftDown());
    if (key.isKeyCode (juce::KeyPress::escapeKey))
    {
        if (std::any_of (rows.begin(), rows.end(), [] (auto* r) { return r->isLit(); }))   // Map to...'s: the window ends it
            return false;
        leaveKeys();
    }
    else if (up || tabKey || key.isKeyCode (juce::KeyPress::downKey))
    {
        const auto stops = keyStops();
        const auto at = (int) (std::find (stops.begin(), stops.end(), keysAt) - stops.begin());
        if (const auto to = at + (up ? -1 : 1); juce::isPositiveAndBelow (to, (int) stops.size()))
            giveKeys (stops[(size_t) to]);
    }
    else   // the others that would move the window's notes stop here
        return key.isKeyCode (juce::KeyPress::leftKey) || key.isKeyCode (juce::KeyPress::rightKey) || key.isKeyCode (juce::KeyPress::returnKey);
    return true;
}

void Portal::addTab (const juce::String& id)
{
    const auto kind = kindOf (id);
    const auto resting = std::find_if (description.tabs.begin(), description.tabs.end(), [&] (const PortalTab& t) { return ! t.placed && kindOf (t.id) == kind; });
    if (resting == description.tabs.end() || isListed (*resting))
        return;
    const auto another = resting->covered ? resting->another : nullptr;   // a copy: it lists the adjustments anew
    if (! added.contains (kind))
    {
        added.add (kind);
        order.removeString (kind);
        order.add (kind);   // at the end of the list
    }
    open.addIfNotAlreadyThere (kind);
    adjFolded = false;
    if (another != nullptr)
        another();
    save();
    refresh();
}

void Portal::removeTab (const juce::String& id)
{
    const auto* t = tab (id);
    const auto kind = kindOf (id);
    if (t != nullptr && t->remove != nullptr)
    {
        const auto remove = t->remove;   // a copy: it lists the adjustments anew
        remove();
        if (std::any_of (description.tabs.begin(), description.tabs.end(), [&] (const PortalTab& other) { return other.placed && kindOf (other.id) == kind; }))
            return;   // others of its kind are at work: it stays among the added
    }
    if (description.required.contains (kind))
        return;
    added.removeString (kind);
    open.removeString (kind);
    save();
    refresh();
}

void Portal::openTab (const juce::String& id, bool alone)
{
    if (isTabHidden (id))
        addTab (id);
    if (isTabHidden (id))   // there's no such adjustment
        return;
    if (alone)
        open.clear();
    open.addIfNotAlreadyThere (kindOf (id));
    hiddenRows.removeString (hiddenAdjustments);
    adjFolded = false;
    save();
    changePlace ({ place.left, false, place.width });   // unfolded
    refresh();
    for (auto* title : titles)
        if (title->isVisible() && (title->id == id || kindOf (title->id) == id))
            return adjViewport.setViewPosition (0, title->getY() - ThemeLookAndFeel::theme (*this).space.xs);
}

void Portal::foldTab (const juce::String& id)
{
    open.removeString (kindOf (id));
    save();
    refresh();
}

void Portal::moveTab (const juce::String& kind, int toIndex)
{
    const auto from = order.indexOf (kind);
    if (from < 0)
        return;
    order.move (from, juce::jlimit (0, order.size() - 1, toIndex));
    save();
    refresh();
}

void Portal::showSettings()
{
    changePlace ({ place.left, false, place.width });   // unfolded
    hiddenRows.removeString (hiddenPane[(int) Pane::settings]);
    setSide (Pane::settings);
    refresh();
}

void Portal::setRowValue (const juce::String& id, double v)
{
    if (auto* r = viewOf (id); r != nullptr && r->row.set != nullptr)
    {
        r->row.set (v);
        refresh();
    }
}

void Portal::typeInRow (const juce::String& id, const juce::String& text)
{
    if (auto* r = viewOf (id))
        r->type (text);
}

juce::Rectangle<int> Portal::rowBounds (const juce::String& id) const
{
    const auto* r = viewOf (id);
    return r != nullptr && r->isVisible() ? r->getBounds() : juce::Rectangle<int>();
}

void Portal::openMore (const juce::String& owner, bool shouldOpen)
{
    if (moreOpen.contains (moreKey (owner)) != shouldOpen)
        toggle (moreOpen, moreKey (owner));
}

void Portal::resetTab (const juce::String& id)
{
    if (const auto* found = tab (id))
    {
        const auto t = *found;   // a copy: it may list the adjustments anew
        if (t.placed && ! description.required.contains (kindOf (id)))
            added.addIfNotAlreadyThere (kindOf (id));   // it rests in the list, also one another song brought
        if (t.reset != nullptr)
            t.reset();
        else
            for (const auto& r : t.rows)
                if (r.isNumeric() && r.set != nullptr)
                    r.set (r.neutral);
        refresh();
    }
}

void Portal::showMenu()
{
    juce::PopupMenu show;
    const auto item = [this, &show] (const juce::String& name, const juce::String& id)
    {
        show.addItem (name, true, ! hiddenRows.contains (id), [this, id] { toggle (hiddenRows, id); });
    };
    show.addSectionHeader ("Parts");
    for (const auto pane : { Pane::tool, Pane::settings })
        item (sideNames[(int) pane], hiddenPane[(int) pane]);
    if (! description.tabs.empty())
        item ("Adjustments", hiddenAdjustments);
    for (const auto& b : description.settings)
    {
        show.addSectionHeader (b.heading());
        juce::String parent;   // a row's options go by its name too: "Other clips' notes: Strength"
        for (const auto& r : b.rows)
        {
            if (r.indent == 0)
                parent = r.label;
            if (r.id.isNotEmpty() && r.label.isNotEmpty())
                item (r.indent > 0 ? parent + ": " + r.label : r.label, r.id);
        }
    }

    juce::PopupMenu m;
    m.addSubMenu ("Show", show);
    m.addItem ("Open every adjustment", [this]
    {
        for (const auto& id : tabOrder())
            open.addIfNotAlreadyThere (kindOf (id));
        adjFolded = false;
        save();
        refresh();
    });
    m.addItem ("Fold every adjustment", [this] { open.clear(); save(); refresh(); });
    m.addSeparator();
    m.addItem ("Reset the layout of Properties", [this]
    {
        order = kinds();
        added = description.required;
        hiddenRows.clear();
        moreOpen.clear();
        open.clear();
        adjHeight = 0;
        adjFolded = false;
        save();
        refresh();
        changePlace ({});
    });
    m.addItem (place.left ? "Properties on the right" : "Properties on the left", [this] { changePlace ({ ! place.left, place.folded, place.width }); });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (menuButton));
}

void Portal::showAddMenu()
{
    juce::PopupMenu m;
    for (const auto& t : description.tabs)   // in the order the window listed them
        if (! t.placed)
            m.addItem (t.name, ! isListed (t), isListed (t), [this, id = t.id] { addTab (id); });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (addButton));
}

void Portal::showRowMenu (RowView& r)
{
    juce::PopupMenu m;
    juce::Component::SafePointer<RowView> safe (&r);
    if (r.row.isNumeric() && r.row.shift == nullptr)
        m.addItem ("Reset", [safe] { if (safe != nullptr) safe->resetValue(); });
    if (r.owner.startsWith ("settings:") && r.row.id.isNotEmpty())
    {
        m.addItem ("Hide this row", [this, id = r.row.id] { hiddenRows.addIfNotAlreadyThere (id); save(); refresh(); });
        m.addItem ("Bring back hidden rows...", [this] { showMenu(); });
    }
    if (r.row.openMenu != nullptr)
        return r.row.openMenu (std::move (m));
    styleMenu::show (std::move (m));
}

void Portal::showTabMenu (const juce::String& id, juce::Component& near, bool rightClick)
{
    const auto* t = tab (id);
    if (t == nullptr)
        return;
    juce::PopupMenu m;
    m.addSubMenu ("Presets", presetMenu (id));
    m.addItem ("Slider ranges...", [this, id] { showRanges (id); });
    m.addItem ("Reset", [this, id] { resetTab (id); });
    m.addSeparator();
    for (const auto& b : t->menu)
        if (b.shown == nullptr || b.shown())
            m.addItem (b.name, b.enabled == nullptr || b.enabled(), false, [this, click = b.click] { click(); refresh(); });
    m.addItem ("Remove", t->remove != nullptr || ! description.required.contains (kindOf (id)), false, [this, id] { removeTab (id); });
    if (rightClick)   // the Style item too
        return styleMenu::show (std::move (m));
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
    const auto all = presetsOf (Saved::get (*this, "presets." + kindOf (tabId)));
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
    auto presets = presetsOf (Saved::get (*this, "presets." + kindOf (tabId)));
    presets.getDynamicObject()->setProperty (name, values);
    Saved::set (*this, "presets." + kindOf (tabId), juce::JSON::toString (presets, true));
}

void Portal::applyPreset (const juce::String& tabId, const juce::String& name)
{
    const auto* found = tab (tabId);
    const auto presets = presetsOf (Saved::get (*this, "presets." + kindOf (tabId)));
    if (found == nullptr || ! presets.hasProperty (name))
        return;
    const auto t = *found;   // a copy: it may list the adjustments anew
    const auto values = presets[juce::Identifier (name)];
    std::map<juce::String, double> map;
    if (auto* o = values.getDynamicObject())
        for (const auto& p : o->getProperties())
            map[p.name.toString()] = (double) p.value;
    if (t.applyPreset != nullptr)
        t.applyPreset (map);
    else
        for (const auto& r : t.rows)
            if (auto it = map.find (r.id); it != map.end() && r.set != nullptr)
                r.set (it->second);
    refresh();
}

juce::PopupMenu Portal::presetMenu (const juce::String& tabId)
{
    juce::PopupMenu m;
    auto* t = tab (tabId);
    if (t == nullptr)
        return m;
    const auto key = "presets." + kindOf (tabId);
    const auto names = presetNames (tabId);
    juce::PopupMenu rename, remove;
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
    return m;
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
        const auto& t = ThemeLookAndFeel::theme (*this);
        setSize (2 * t.size.trackHeader, (int) (lines.size() + 2) * rowStep() + 2 * t.space.xs);
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        g.setColour (t.roles.textMuted);
        const auto top = topRow();
        const auto cols = columns (top);
        const char* names[] { "Lowest", "Highest", "Step", "Feel" };
        for (int c = 0; c < 4; ++c)
            ThemeText::draw (g, t, TextStyle::small, names[c], cols[(size_t) c + 1].toFloat(), juce::Justification::centredLeft);
        g.setColour (t.roles.textPrimary);
        for (size_t i = 0; i < lines.size(); ++i)
            ThemeText::draw (g, t, TextStyle::body, lines[i].name, columns (top.translated (0, (int) (i + 1) * rowStep()))[0].toFloat(), juce::Justification::centredLeft);
    }

    void resized() override
    {
        const auto top = topRow();
        for (size_t i = 0; i < lines.size(); ++i)
        {
            const auto cols = columns (top.translated (0, (int) (i + 1) * rowStep()));
            for (int f = 0; f < 3; ++f)
                fields[(int) i * 3 + f]->setBounds (cols[(size_t) f + 1].reduced (2, 1));
            feels[(int) i]->setBounds (cols[4].reduced (2, 1));
        }
        resetButton.setBounds (top.translated (0, (int) (lines.size() + 1) * rowStep()).withWidth (ThemeText::fitWidth (ThemeLookAndFeel::theme (*this), TextStyle::button, resetButton.getButtonText())));
    }

private:
    std::vector<Line> lines;
    std::function<void (const juce::String&, std::optional<Range>)> store;
    juce::OwnedArray<juce::TextEditor> fields;
    juce::OwnedArray<juce::ComboBox> feels;
    juce::TextButton resetButton { "Reset to default ranges" };
    bool showing = false;

    int rowStep() const { const auto& t = ThemeLookAndFeel::theme (*this); return t.size.row + t.space.xs; }
    juce::Rectangle<int> topRow() const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        return { t.space.m, t.space.xs, getWidth() - 2 * t.space.m, t.size.row };
    }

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
        if (r.isNumeric() && r.id.isNotEmpty() && r.swatch < 0)   // how far a source moves one has its own travel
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
