#pragma once

#include "ColourPicker.h"
#include "FontList.h"
#include "theme/ThemeManager.h"
#include "theme/ThemeText.h"

namespace wwd
{
/** What the Look panel is made of (graphics.md "The Look panel"): the row every setting has, and its controls. */
namespace lookParts
{
inline const juce::String ellipsis (juce::CharPointer_UTF8 ("\xe2\x80\xa6"));

/** The accents Adjust offers before the picker (DRAFT). */
inline const juce::Colour offered[] { juce::Colour (0xff3fc1c9), juce::Colour (0xff4b6bdb), juce::Colour (0xff8a63d2),
                               juce::Colour (0xffff3d9a), juce::Colour (0xffe8742c), juce::Colour (0xff4e9b76) };

/** Words side by side in one trough, of which one is on. */
class Segments final : public juce::Component
{
public:
    Segments (const juce::StringArray& labels, std::function<void (int)> onPick)
    {
        for (int i = 0; i < labels.size(); ++i)
        {
            auto* b = words.add (new Word (labels[i]));
            b->onClick = [onPick, i] { onPick (i); };
            addAndMakeVisible (b);
        }
    }
    void set (int chosen)
    {
        for (int i = 0; i < words.size(); ++i)
            words[i]->setToggleState (i == chosen, juce::dontSendNotification);
    }
    void resized() override
    {
        // Each as wide as its word asks, and the room left over (or lacking) shared out.
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto widthOf = [&t] (const juce::Button* b) { return ThemeText::fitWidth (t, TextStyle::strong, b->getButtonText()); };
        auto area = getLocalBounds().reduced (t.line);
        auto spare = area.getWidth();
        for (const auto* b : words)
            spare -= widthOf (b);
        for (int i = 0; i < words.size(); ++i)
        {
            const auto share = spare / (words.size() - i);
            spare -= share;
            words[i]->setBounds (area.removeFromLeft (widthOf (words[i]) + share));
        }
    }
    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        paintMaterial (g, getLocalBounds().toFloat(), t.material (MaterialRole::inset), { t, this });
    }

private:
    struct Word final : juce::Button
    {
        explicit Word (const juce::String& w) : Button (w) { setButtonText (w); }
        void paintButton (juce::Graphics& g, bool over, bool) override
        {
            const auto& t = ThemeLookAndFeel::theme (*this);
            const auto on = getToggleState();
            const auto area = getLocalBounds().toFloat().reduced ((float) t.line);
            if (on)
                paintMaterial (g, area, t.material (MaterialRole::raised), { t, this });
            if (hasKeyboardFocus (false))
            {
                g.setColour (t.roles.focus);
                g.drawRoundedRectangle (area, (float) t.radius.s, (float) t.line);
            }
            g.setColour (! isEnabled() ? t.roles.textDisabled : on || over ? t.roles.textPrimary : t.roles.textMuted);
            ThemeText::draw (g, t, on ? TextStyle::strong : TextStyle::body, getButtonText(), area, juce::Justification::centred);
        }
    };
    juce::OwnedArray<Word> words;
};

/** A slider whose handle always shows. */
struct HandleSlider final : juce::Slider
{
    using Slider::Slider;
    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto at = getPositionOfValue (getValue()), from = getPositionOfValue (getMinimum()), to = getPositionOfValue (getMaximum());
        const auto groove = juce::Rectangle<float> (from, ((float) getHeight() - (float) t.size.sliderTrack) / 2, to - from, (float) t.size.sliderTrack);
        const auto round = groove.getHeight() / 2;
        g.setColour (t.roles.knobTrack);
        g.fillRoundedRectangle (groove, round);
        g.setColour (isEnabled() ? t.roles.accent : t.roles.textDisabled);
        if (isEnabled())
            g.fillRoundedRectangle (groove.withRight (at), round);
        const auto handle = juce::Rectangle<float> ((float) t.size.sliderThumb, (float) t.size.sliderThumb).withCentre ({ at, groove.getCentreY() });
        g.fillEllipse (handle);
        if (hasKeyboardFocus (false))
        {
            g.setColour (t.roles.textPrimary);
            g.drawEllipse (handle, (float) t.line);
        }
    }
};

/** A button that opens a list. */
struct ListButton final : juce::TextButton
{
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        TextButton::paintButton (g, over, down);
        const auto& t = ThemeLookAndFeel::theme (*this);
        paintChevron (g, t, { (float) (getWidth() - t.space.m), (float) getHeight() / 2 }, Chevron::down, t.roles.textMuted);
    }
};

/** A square of colour to click. */
class Swatch final : public juce::Button
{
public:
    explicit Swatch (const juce::String& name) : Button (name) {}
    juce::Colour colour;

    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto side = (float) std::min (getWidth(), getHeight());
        const auto box = getLocalBounds().toFloat().withSizeKeepingCentre (side, side).reduced ((float) t.line);
        const auto r = (float) t.radius.s;
        g.setColour (colour);
        g.fillRoundedRectangle (box.reduced ((float) t.space.xxs), r);
        g.setColour (getToggleState() || hasKeyboardFocus (false) ? t.roles.focus : over ? t.roles.textMuted : t.roles.edge);
        g.drawRoundedRectangle (box, r, (float) t.line * (getToggleState() ? 2.0f : 1.0f));
    }
};

inline juce::String percent (double v) { return juce::String (juce::roundToInt (v * 100)) + "%"; }
} // namespace lookParts

/** Whatever holds the rows says whether the code is open: then each shows what it's called there. */
struct ShowsCode
{
    virtual ~ShowsCode() = default;
    virtual bool isCodeShown() const = 0;
};

/** One setting's row: a dot when you've changed it, its name, its control, and an arrow back to the theme's own. */
class LookRow final : public juce::Component
{
public:
    /** A row of the register, in one panel or everywhere (""). `name`: what to call it here, if not its own label. */
    LookRow (ThemeManager& tm, const look::Row& r, juce::String inPanel = {}, const juce::String& name = {})
        : themes (tm), key (r.key), label (name.isNotEmpty() ? name : juce::String (r.setting->label)), row (&r), panel (std::move (inPanel))
    {
        using T = look::Type;
        const auto& s = *r.setting;
        switch (s.type)
        {
            case T::choice:
            case T::marks:  addChoices (juce::StringArray::fromTokens (s.choices, "|", {})); break;
            case T::colour:
            case T::line:
            case T::fill:   addColours (key == "accent"); break;
            case T::colours:
            case T::lights: addList(); break;
            case T::font:   addFont(); break;
            case T::yesNo:  addSwitch(); break;
            case T::number:
            case T::percent:
            case T::corner: addSlider (s.min, s.max, s.type == T::percent, key == "movement" ? "still" : "", s.type == T::corner); break;
            case T::text:   jassertfalse; break;   // no row of the register is one
        }
        start();
    }

    /** A name the theme offers a slider for. */
    LookRow (ThemeManager& tm, const look::Look::Control& c) : themes (tm), key (c.name.name), label (c.name.label)
    {
        addSlider (c.low, c.high, c.percent, {});
        start();
    }

    /** Makes its name a button that folds the rows behind it out and in. */
    void unfolds (std::function<void()> onClick)
    {
        fold = std::make_unique<Fold>();
        fold->setTitle (label + ": more");
        fold->setTooltip ("Shows what's behind " + label.toLowerCase());
        fold->onClick = std::move (onClick);
        addAndMakeVisible (*fold);
    }
    void setOpen (bool open) { fold->setToggleState (open, juce::dontSendNotification); }
    /** Something behind it is changed while it's folded: the dot says so. */
    void setChangedBehind (bool is) { changedBehind = is; repaint(); }
    void setIndent (bool in) { indented = in; }
    /** The room its name needs, and the room it gets when that's more than usual: rows listed together share it. */
    int nameWidth() const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        return t.space.m + t.space.s + (int) std::ceil (ThemeText::width (t, TextStyle::body, label));
    }
    void setNameColumn (int width) { column = width; resized(); }

    void refresh()
    {
        const auto& now = themes.getLook();
        if (row != nullptr)
        {
            if (const auto v = now.get (*row, panel))
                show (*v);
            changed = key != "mode" && now.lineFor (key, panel, true) != nullptr;
        }
        else
        {
            for (const auto& c : now.controls())
                if (c.name.name == key)
                {
                    look::Value v;
                    v.kind = look::Value::Kind::number;
                    v.number = c.value;
                    show (v);
                }
            changed = themes.isNameChanged (key);
        }
        const auto nothingMoves = key == "movement" && themes.getResolved().theme.background.kind != Background::Kind::freeform;
        control->setEnabled (! nothingMoves);
        reason = nothingMoves ? "Nothing in this theme moves." : "";
        back.setVisible (changed);
        repaint();
    }

    /** Whether it's one of your changes now, shown or not. */
    bool isChanged() const { return themes.getLook().lineFor (key, panel, true) != nullptr; }

    int height() const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        return t.size.row + t.space.s + t.space.xs + (reason.isNotEmpty() || showsCode() ? t.size.row - t.space.xs : 0);
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        auto line = getLocalBounds().withHeight (t.size.row);
        const auto dot = line.removeFromLeft (t.space.m).toFloat();
        if (changed || changedBehind)
        {
            g.setColour (t.roles.accent);
            g.fillEllipse (dot.withSizeKeepingCentre ((float) t.space.xs, (float) t.space.xs).withX (dot.getX()));
        }
        if (indented)
            line.removeFromLeft (t.space.m);
        line.setRight (control->getX() - t.space.xs);
        g.setColour (! isEnabled() || ! control->isEnabled() ? t.roles.textDisabled : indented ? t.roles.textMuted : t.roles.textPrimary);
        ThemeText::draw (g, t, TextStyle::body, label, line.toFloat(), juce::Justification::centredLeft);
        if (fold != nullptr)
            paintChevron (g, t, { (float) line.getX() + ThemeText::width (t, TextStyle::body, label) + (float) t.space.m, (float) line.getCentreY() },
                          fold->getToggleState() ? Chevron::down : Chevron::right, fold->isOver() ? t.roles.textPrimary : t.roles.textMuted);
        g.setColour (t.roles.textMuted);
        if (showsCode())
        {
            const auto under = getLocalBounds().withTrimmedTop (t.size.row - t.space.xs).withLeft (line.getX()).withRight (reason.isEmpty() ? getWidth() : control->getX());
            ThemeText::draw (g, t, TextStyle::code, (panel.isNotEmpty() ? "in " + panel + "  " : juce::String()) + (row != nullptr ? key : "let " + key),
                             under.toFloat(), juce::Justification::topLeft);
        }
        if (reason.isNotEmpty())
        {
            ThemeText::draw (g, t, TextStyle::small, reason, getLocalBounds().withTrimmedTop (t.size.row).withLeft (control->getX()).toFloat(), juce::Justification::topLeft);
        }
    }

    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        auto line = getLocalBounds().withHeight (t.size.row);
        const auto name = line.removeFromLeft (std::max (column, std::min (t.size.caption * 5 / 6, line.getWidth() / 3)));
        if (fold != nullptr)
            fold->setBounds (name.withTrimmedLeft (t.space.s).withTrimmedRight (t.space.xs));
        back.setBounds (line.removeFromRight (t.size.row));
        line.removeFromRight (t.space.xs);
        if (auto* s = dynamic_cast<juce::Slider*> (control.get()))
            s->setTextBoxStyle (juce::Slider::TextBoxRight, false, ThemeText::fitWidth (t, TextStyle::body, "100%"), t.size.row);
        control->setBounds (line);
    }

    void lookAndFeelChanged() override { resized(); }

private:
    /** Swatches in a row; the last is the colour it has, and opens the picker. */
    struct Colours final : juce::Component
    {
        juce::OwnedArray<lookParts::Swatch> swatches;
        juce::String written;
        void resized() override
        {
            const auto& t = ThemeLookAndFeel::theme (*this);
            auto area = getLocalBounds();
            const auto step = std::min (t.size.row + t.space.xs, area.getWidth() / std::max (1, swatches.size()));
            for (auto* s : swatches)
                s->setBounds (area.removeFromLeft (step).withWidth (std::min (step, t.size.row)));
            writtenArea = area.withTrimmedLeft (t.space.xs);
        }
        void paint (juce::Graphics& g) override
        {
            const auto& t = ThemeLookAndFeel::theme (*this);
            g.setColour (t.roles.textMuted);
            ThemeText::draw (g, t, TextStyle::body, written, writtenArea.toFloat(), juce::Justification::centredLeft);
        }
        juce::Rectangle<int> writtenArea;
    };

    /** The name, as a button: the row draws it. */
    struct Fold final : juce::Button
    {
        Fold() : Button ("more") {}
        void paintButton (juce::Graphics& g, bool, bool) override
        {
            if (hasKeyboardFocus (false))
            {
                const auto& t = ThemeLookAndFeel::theme (*this);
                g.setColour (t.roles.focus);
                g.drawRoundedRectangle (getLocalBounds().toFloat().reduced ((float) t.line / 2), (float) t.radius.s, (float) t.line);
            }
        }
        void buttonStateChanged() override { if (auto* p = getParentComponent()) p->repaint(); }
    };

    ThemeManager& themes;
    const juce::String key, label;
    const look::Row* row = nullptr;           // nullptr: a name of the theme's
    const juce::String panel;                 // "" everywhere
    std::unique_ptr<juce::Component> control;
    std::unique_ptr<Fold> fold;
    std::function<void (const look::Value&)> show;
    juce::TextButton back { juce::String (juce::CharPointer_UTF8 ("\xe2\x86\xb6")) };
    juce::String reason;                      // why it does nothing here
    int column = 0;
    bool changed = false, changedBehind = false, indented = false;

    bool showsCode() const
    {
        const auto* p = findParentComponentOfClass<ShowsCode>();
        return p != nullptr && p->isCodeShown();
    }

    void write (const juce::String& value)
    {
        if (row != nullptr)
            themes.set (key, value, panel);
        else
            themes.setName (key, value);
    }

    void start()
    {
        control->setTitle (label);
        back.setTooltip ("Back to the theme's own");
        back.setTitle (label + ": back to the theme's own");
        back.onClick = [this] { if (row != nullptr) themes.clear (key, panel); else themes.clearName (key); };
        addAndMakeVisible (*control);
        addChildComponent (back);
        refresh();
    }

    static juce::String capital (const juce::String& w) { return w.substring (0, 1).toUpperCase() + w.substring (1); }

    /** Side by side while they fit; a list from four on. */
    void addChoices (const juce::StringArray& words)
    {
        if (words.size() <= 3)
        {
            juce::StringArray labels;
            for (const auto& w : words)
                labels.add (capital (w));
            auto c = std::make_unique<lookParts::Segments> (labels, [this, words] (int i) { write (words[i]); });
            show = [c = c.get(), words] (const look::Value& v) { c->set (words.indexOf (v.text)); };
            control = std::move (c);
            return;
        }
        auto c = std::make_unique<juce::ComboBox>();
        for (int i = 0; i < words.size(); ++i)
            c->addItem (capital (words[i]), i + 1);
        c->setTextWhenNothingSelected ("The theme's own");   // several marks, or one from a file
        c->onChange = [this, words, c = c.get()] { if (c->getSelectedId() > 0) write (words[c->getSelectedId() - 1]); };
        show = [c = c.get(), words] (const look::Value& v) { c->setSelectedId (words.indexOf (v.text) + 1, juce::dontSendNotification); };
        control = std::move (c);
    }

    void addSwitch()
    {
        auto b = std::make_unique<juce::ToggleButton>();
        b->onClick = [this, b = b.get()] { write (b->getToggleState() ? "yes" : "no"); };
        show = [b = b.get()] (const look::Value& v) { b->setToggleState (v.text == "yes", juce::dontSendNotification); };
        control = std::move (b);
    }

    void addFont()
    {
        const auto follows = key == "text.font" ? juce::String() : juce::String ("Same as the font");
        auto b = std::make_unique<lookParts::ListButton>();
        b->onClick = [this, b = b.get(), follows]
        {
            const auto now = themes.getLook().get (*row, panel);
            openFontList (themes, *b, now.has_value() && now->text != "auto" ? firstOf (now->text) : juce::String(), follows,
                          [safe = juce::Component::SafePointer (this)] (const juce::String& name)
            {
                if (safe != nullptr)
                    safe->write (name.isEmpty() ? "auto" : name.quoted());
            });
        };
        show = [b = b.get(), follows] (const look::Value& v) { b->setButtonText (v.text == "auto" ? follows : firstOf (v.text)); };
        control = std::move (b);
    }
    static juce::String firstOf (const juce::String& fonts) { return fonts.upToFirstOccurrenceOf (",", false, false).trim(); }

    void addSlider (double low, double high, bool isPercent, const juce::String& atNothing, bool roundAtTop = false)
    {
        auto s = std::make_unique<lookParts::HandleSlider> (juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
        s->setRange (low, high, isPercent ? 0.01 : high - low > 5 ? 1.0 : 0.1);
        s->setScrollWheelEnabled (false);   // the wheel scrolls the page
        s->textFromValueFunction = [isPercent, atNothing, roundAtTop, high] (double v)
        {
            if (roundAtTop && v >= high)
                return juce::String ("round");
            return atNothing.isNotEmpty() && v <= 0 ? atNothing : isPercent ? lookParts::percent (v) : juce::String (juce::roundToInt (v * 10) / 10.0);
        };
        s->valueFromTextFunction = [isPercent, roundAtTop, high] (const juce::String& text) { return roundAtTop && text.trim() == "round" ? high : text.retainCharacters ("-.0123456789").getDoubleValue() / (isPercent ? 100.0 : 1.0); };
        s->onDragStart = [this] { themes.hold (true); };
        s->onDragEnd = [this] { themes.hold (false); };
        s->onValueChange = [this, isPercent, roundAtTop, high, s = s.get()]
        {
            if (roundAtTop && s->getValue() >= high)
                return write ("round");
            look::Value v;
            v.kind = look::Value::Kind::number;
            v.number = s->getValue();
            write (look::written (v, isPercent ? look::Type::percent : look::Type::number));
        };
        show = [s = s.get()] (const look::Value& v)
        {
            if (! s->isMouseButtonDown (true))   // under the mouse it leads, and the look follows
                s->setValue (v.number, juce::dontSendNotification);
            s->updateText();
        };
        control = std::move (s);
    }

    /** What a colour setting has, as a colour to show: a mixed fill's first, or none for a word. */
    static std::optional<juce::Colour> colourIn (const look::Value& v)
    {
        using K = look::Value::Kind;
        if (v.kind == K::colour)
            return v.colour;
        return v.items.empty() ? std::nullopt : colourIn (v.items.front());
    }

    void addColours (bool withOffers)
    {
        auto c = std::make_unique<Colours>();
        const auto add = [&c] (const juce::String& name)
        {
            auto* s = c->swatches.add (new lookParts::Swatch (name));
            c->addAndMakeVisible (s);
            return s;
        };
        if (withOffers)
            for (const auto colour : lookParts::offered)
            {
                auto* s = add (label + " " + look::written (colour));
                s->colour = colour;
                s->onClick = [this, colour] { write (look::written (colour)); };
            }
        auto* any = add (label + ": any colour");
        any->setTooltip ("Any colour" + lookParts::ellipsis);
        any->onClick = [this, any]
        {
            openColourPicker (themes, *any, look::written (any->colour), [safe = juce::Component::SafePointer (this)] (const juce::String& v)
            {
                if (safe != nullptr)
                    safe->write (v);
            });
        };
        show = [this, c = c.get(), any, withOffers] (const look::Value& v)
        {
            const auto colour = colourIn (v);
            any->colour = colour.value_or (ThemeLookAndFeel::theme (*this).roles.textMuted);
            for (auto* s : c->swatches)
                s->setToggleState (s != any && colour == s->colour, juce::dontSendNotification);
            c->written = withOffers ? juce::String() : ! colour.has_value() ? capital (v.text)
                       : v.kind == look::Value::Kind::colour ? look::written (*colour) : juce::String ("Several, set in the code");
            c->repaint();
        };
        control = std::move (c);
    }

    /** Several colours or lights: shown here, set in the code. */
    void addList()
    {
        auto c = std::make_unique<Colours>();
        show = [c = c.get()] (const look::Value& v)
        {
            const auto one = std::vector<look::Value> { v };
            const auto& items = v.kind == look::Value::Kind::list ? v.items : one;
            c->swatches.clear();
            for (const auto& item : items)
                if (const auto colour = colourIn (item); colour.has_value() && c->swatches.size() < 8)
                {
                    auto* s = c->swatches.add (new lookParts::Swatch (look::written (*colour)));
                    s->colour = colour->withAlpha (1.0f);
                    s->setInterceptsMouseClicks (false, false);
                    s->setWantsKeyboardFocus (false);
                    c->addAndMakeVisible (s);
                }
            c->written = c->swatches.isEmpty() ? "None" : "";
            c->resized();
            c->repaint();
        };
        control = std::move (c);
    }
};
} // namespace wwd
