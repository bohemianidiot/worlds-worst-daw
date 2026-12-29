#include "LookPage.h"
#include "AskForName.h"
#include "ColourPicker.h"
#include "FontList.h"
#include "theme/ThemeText.h"

namespace wwd
{
namespace
{
const juce::String ellipsis (juce::CharPointer_UTF8 ("\xe2\x80\xa6"));
constexpr const char* lastTab = "look.tab";
constexpr const char* openRows = "look.open";

/** What each theme that comes with the app is like (DRAFT words). */
juce::String noteFor (const juce::String& theme)
{
    static const std::map<juce::String, const char*> notes {
        { "Graphite", "Calm and docked. The lightest to draw." },
        { "Calm", "Larger letters, soft colours, easy to read." },
        { "Console 70", "Warm grey hardware with orange keys." },
        { "Lava", "Glass over slow coloured light." },
        { "Orbit", "Black and square, with thin bright lines." },
        { "Porcelain", "Soft, light, one material." },
        { "Signal", "Black, round, and loud colours that glow." },
        { "Terminal", "Beige plastic and a green screen." } };
    const auto found = notes.find (theme);
    return found != notes.end() ? found->second : "Yours.";
}

/** The accents Adjust offers before the picker (DRAFT). */
const juce::Colour offered[] { juce::Colour (0xff3fc1c9), juce::Colour (0xff4b6bdb), juce::Colour (0xff8a63d2),
                               juce::Colour (0xffff3d9a), juce::Colour (0xffe8742c), juce::Colour (0xff4e9b76) };

} // namespace

/** Words side by side in one trough, of which one is on. */
class LookPage::Segments final : public juce::Component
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

namespace
{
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

juce::Colour fillOf (const Material& m)
{
    return m.fill.kind == Fill::Kind::glass ? m.glass.tint.approx() : m.fill.main().withMultipliedAlpha (m.opacity);
}

/** The app in miniature, in a theme's own colours and corners: its background and lights, the bar on top, then three
    tracks and their clips. */
void paintPicture (juce::Graphics& g, juce::Rectangle<float> r, float radius, const Theme& p)
{
    juce::Graphics::ScopedSaveState state (g);
    clipToShape (g, r, radius);
    const auto& b = p.background;
    g.setColour (b.base.withAlpha (1.0f));
    if (b.kind == Background::Kind::gradient && b.stops.size() >= 2)
        g.setGradientFill (juce::ColourGradient (b.stops.front().colour, r.getTopLeft(), b.stops.back().colour, r.getBottomRight(), false));
    g.fillRect (r);
    if (b.kind == Background::Kind::freeform)
        for (const auto& l : b.lights)
        {
            const juce::Point<float> c { r.getX() + l.x * r.getWidth(), r.getY() + l.y * r.getHeight() };
            g.setGradientFill (juce::ColourGradient (l.colour.withMultipliedAlpha (l.a), c, l.colour.withAlpha (0.0f), c.translated (l.r * r.getWidth(), 0), true));
            g.fillRect (r);
        }

    const auto scale = r.getWidth() / 640.0f;   // of a small window
    const auto box = [&] (juce::Rectangle<float> area, juce::Colour fill, float corner, bool outlined)
    {
        corner = std::min (corner, area.getHeight() / 2);
        g.setColour (fill);
        g.fillRoundedRectangle (area, corner);
        if (outlined)
        {
            g.setColour (p.roles.edge);
            g.drawRoundedRectangle (area.reduced ((float) p.line / 2), corner, (float) p.line);
        }
    };
    const auto& panel = p.material (MaterialRole::panel);
    const auto corner = panel.radius * scale * 1.5f;
    const auto gap = std::max (1.0f, (float) p.gap * scale * 1.5f);
    auto area = r.reduced (p.gap > 0 ? gap : 0.0f);
    auto bar = area.removeFromTop (r.getHeight() * 0.15f);
    area.removeFromTop (gap);
    box (bar, fillOf (panel), corner, panel.stroke.has_value());
    box (area, fillOf (panel), corner, panel.stroke.has_value());

    bar = bar.reduced (r.getWidth() * 0.04f, bar.getHeight() * 0.28f);
    box (bar.removeFromLeft (r.getWidth() * 0.11f), p.roles.accent, p.material (MaterialRole::active).radius * scale * 1.5f, false);

    area = area.reduced (r.getWidth() * 0.04f, r.getHeight() * 0.07f);
    const auto lane = area.getHeight() / 3;
    for (int i = 0; i < 3; ++i)
    {
        auto row = area.removeFromTop (lane).reduced (0, lane * 0.12f);
        const auto& card = p.material (MaterialRole::card);
        box (row.removeFromLeft (r.getWidth() * 0.24f), fillOf (card), card.radius * scale * 1.5f, card.stroke.has_value());
        if (! p.trackPalette.empty())
            box (row.withTrimmedLeft (r.getWidth() * (0.04f + 0.1f * (float) i)).withWidth (r.getWidth() * (i == 1 ? 0.32f : 0.38f)),
                 p.trackPalette[(size_t) i % p.trackPalette.size()], p.parts.clip.radius * scale * 1.5f, false);
    }
}

juce::String percent (double v) { return juce::String (juce::roundToInt (v * 100)) + "%"; }
} // namespace

//==============================================================================
class LookPage::Row final : public juce::Component
{
public:
    /** A row of the register, in one panel or everywhere (""). `name`: what to call it here, if not its own label. */
    Row (ThemeManager& tm, const look::Row& r, juce::String inPanel = {}, const juce::String& name = {})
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
    Row (ThemeManager& tm, const look::Look::Control& c) : themes (tm), key (c.name.name), label (c.name.label)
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
        return t.size.row + t.space.s + t.space.xs + (reason.isNotEmpty() ? t.size.row - t.space.xs : 0);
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
        if (reason.isNotEmpty())
        {
            g.setColour (t.roles.textMuted);
            ThemeText::draw (g, t, TextStyle::small, reason, getLocalBounds().withTrimmedTop (t.size.row).withLeft (control->getX()).toFloat(), juce::Justification::topLeft);
        }
    }

    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        auto line = getLocalBounds().withHeight (t.size.row);
        const auto name = line.removeFromLeft (std::min (t.size.caption * 5 / 6, line.getWidth() / 3));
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
        juce::OwnedArray<Swatch> swatches;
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
    bool changed = false, changedBehind = false, indented = false;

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
            auto c = std::make_unique<Segments> (labels, [this, words] (int i) { write (words[i]); });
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
        auto b = std::make_unique<ListButton>();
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
        auto s = std::make_unique<HandleSlider> (juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
        s->setRange (low, high, isPercent ? 0.01 : high - low > 5 ? 1.0 : 0.1);
        s->setScrollWheelEnabled (false);   // the wheel scrolls the page
        s->textFromValueFunction = [isPercent, atNothing, roundAtTop, high] (double v)
        {
            if (roundAtTop && v >= high)
                return juce::String ("round");
            return atNothing.isNotEmpty() && v <= 0 ? atNothing : isPercent ? percent (v) : juce::String (juce::roundToInt (v * 10) / 10.0);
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
            auto* s = c->swatches.add (new Swatch (name));
            c->addAndMakeVisible (s);
            return s;
        };
        if (withOffers)
            for (const auto colour : offered)
            {
                auto* s = add (label + " " + look::written (colour));
                s->colour = colour;
                s->onClick = [this, colour] { write (look::written (colour)); };
            }
        auto* any = add (label + ": any colour");
        any->setTooltip ("Any colour" + ellipsis);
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
                    auto* s = c->swatches.add (new Swatch (look::written (*colour)));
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

//==============================================================================
/** A theme's picture, its name and a line on it. */
class LookPage::ThemeCard final : public juce::Button
{
public:
    ThemeCard (LookPage& p, const juce::String& theme) : Button (theme), page (p), note (noteFor (theme)) { setTooltip (note); }

    int heightFor (int width) const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        return pictureHeight (width) + 2 * t.space.s + t.size.row + (int) std::ceil (words (width).getHeight());
    }

    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        auto area = getLocalBounds().toFloat();
        const auto radius = (float) t.radius.l;
        if (getToggleState() || over || hasKeyboardFocus (false))
        {
            g.setColour (getToggleState() ? t.roles.accent : hasKeyboardFocus (false) ? t.roles.focus : t.roles.edge);
            g.drawRoundedRectangle (area.reduced ((float) t.line), radius, (float) t.line * (getToggleState() ? 2.0f : 1.0f));
        }
        auto in = area.reduced ((float) t.space.s);
        const auto picture = in.removeFromTop ((float) pictureHeight (getWidth()));
        const auto inner = nest (radius, (float) t.space.s);
        if (const auto* theme = page.pictureOf (getName()))
            paintPicture (g, picture, inner, *theme);
        g.setColour (t.roles.edge);
        g.drawRoundedRectangle (picture, inner, (float) t.line);

        const auto name = in.removeFromTop ((float) t.size.row);
        g.setColour (t.roles.textPrimary);
        ThemeText::draw (g, t, TextStyle::strong, getName(), name, juce::Justification::centredLeft);
        if (page.themes.hasChanges (getName()))
        {
            g.setColour (t.roles.textMuted);
            ThemeText::draw (g, t, TextStyle::small, "changed", name.withTrimmedLeft (ThemeText::width (t, TextStyle::strong, getName()) + (float) t.space.s),
                             juce::Justification::centredLeft);
        }
        words (getWidth()).draw (g, in);
    }

private:
    LookPage& page;
    const juce::String note;

    int pictureHeight (int width) const { return (width - 2 * ThemeLookAndFeel::theme (*this).space.s) * 3 / 5; }
    juce::TextLayout words (int width) const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        return ThemeText::wrapped (t, TextStyle::small, note, (float) std::max (1, width - 2 * t.space.s), t.roles.textMuted);
    }
};

class LookPage::Gallery final : public juce::Component
{
public:
    explicit Gallery (LookPage& p) : page (p), mode (p.themes, look::rows().front())
    {
        jassert (look::rows().front().key == "mode");
        startNew.onClick = [this]
        {
            askForName ("Name your theme", "My theme", [safe = juce::Component::SafePointer (&page)] (const juce::String& name)
            {
                if (safe != nullptr)
                    safe->say (safe->themes.newTheme (name));
            });
        };
        openFolder.setTooltip ("Theme files put there show up here");
        openFolder.onClick = [this]
        {
            page.themes.getThemesFolder().createDirectory();
            page.themes.getThemesFolder().startAsProcess();
        };
        remove.onClick = [this]
        {
            const auto name = page.themes.getSelectedTheme();
            juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Delete theme",
                                                "Delete your theme \"" + name + "\"? Its file goes to the bin.", "Delete", "Cancel", nullptr,
                                                juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer (&page), name] (int result)
            {
                if (safe != nullptr && result == 1 && safe->themes.getSelectedTheme() == name)
                    safe->themes.deleteSelected();
            }));
        };
        addAndMakeVisible (mode);
        for (auto* b : { &startNew, &openFolder, &remove })
            addChildComponent (b);
        startNew.setVisible (true);
        openFolder.setVisible (true);
    }

    void refresh()
    {
        mode.refresh();
        const auto& names = page.themes.themeNames();
        if (names != shown)
        {
            shown = names;
            cards.clear();
            for (const auto& n : names)
            {
                auto* c = cards.add (new ThemeCard (page, n));
                c->onClick = [this, n]
                {
                    if (n != page.themes.getSelectedTheme())
                        page.themes.selectTheme (n);
                };
                addAndMakeVisible (c);
            }
        }
        for (auto* c : cards)
        {
            c->setToggleState (c->getName() == page.themes.getSelectedTheme(), juce::dontSendNotification);
            c->repaint();
        }
        remove.setVisible (page.themes.isOwn (page.themes.getSelectedTheme()));
        remove.setButtonText ("Delete " + page.themes.getSelectedTheme());
        layout (getWidth());
    }

    /** Lays it out `width` wide, and sets its height. */
    void layout (int width)
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        mode.setBounds (0, 0, width, mode.height());
        int y = mode.height() + t.space.s;
        const auto perRow = std::max (2, width / (t.size.caption * 4 / 3));
        const auto each = (width - t.space.s * (perRow - 1)) / perRow;
        for (int i = 0; i < cards.size(); i += perRow)
        {
            int height = 0;
            for (int j = i; j < std::min (i + perRow, cards.size()); ++j)
                height = std::max (height, cards[j]->heightFor (each));
            for (int j = i; j < std::min (i + perRow, cards.size()); ++j)
                cards[j]->setBounds ((j - i) * (each + t.space.s), y, each, height);
            y += height + t.space.s;
        }
        y += t.space.s;
        int x = 0;
        for (auto* b : { &startNew, &openFolder, &remove })
            if (b->isVisible())
            {
                const auto w = std::min (width, ThemeText::fitWidth (t, TextStyle::button, b->getButtonText()));
                if (x > 0 && x + w > width)
                {
                    x = 0;
                    y += t.size.row + t.space.s;
                }
                b->setBounds (x, y, w, t.size.row);
                x += w + t.space.s;
            }
        setSize (width, y + t.size.row + t.space.m);
    }

private:
    LookPage& page;
    Row mode;
    juce::StringArray shown;
    juce::OwnedArray<ThemeCard> cards;
    juce::TextButton startNew { "Start a new one" }, openFolder { "Open the folder" }, remove;
};

//==============================================================================
class LookPage::Adjust final : public juce::Component
{
public:
    explicit Adjust (ThemeManager& tm) : themes (tm)
    {
        const auto open = juce::StringArray::fromTokens (themes.getStorage().getPortalState (openRows), " ", {});
        for (const auto& r : look::rows())
            if (r.thing == nullptr && r.setting->tier == look::Tier::page && r.key != "mode")
            {
                auto* group = groups.add (new Group { r.key, std::make_unique<Row> (themes, r), {}, open.contains (r.key) });
                addAndMakeVisible (*group->row);
                if (r.setting->more == nullptr)
                    continue;
                for (const auto& behind : juce::StringArray::fromTokens (r.setting->more, "|", {}))
                {
                    auto* row = group->more.add (new Row (themes, *look::findRow (behind.fromFirstOccurrenceOf ("=", false, false)), {},
                                                          behind.upToFirstOccurrenceOf ("=", false, false)));
                    row->setIndent (true);
                    addChildComponent (row);
                }
                group->row->unfolds ([this, group] { unfold (*group, ! group->open); });
            }
    }

    /** Opens or folds a row that has more behind it, by its key ("corners"). */
    void unfold (const juce::String& key, bool open)
    {
        for (auto* g : groups)
            if (g->key == key)
                unfold (*g, open);
    }

    void refresh()
    {
        const auto theme = themes.getSelectedTheme();
        juce::StringArray offers { theme };
        auto controls = themes.getLook().controls();
        controls.resize (std::min (controls.size(), (size_t) 4));
        for (const auto& c : controls)
            offers.addArray ({ c.name.name, c.name.label, c.name.low, c.name.high });
        if (offers != offered)
        {
            offered = offers;
            own.clear();
            themes.hold (false);   // one may have gone from under a drag
            for (const auto& c : controls)
                addAndMakeVisible (own.add (new Row (themes, c)));
        }
        for (auto* g : groups)
        {
            g->row->refresh();
            bool behind = false;
            for (auto* r : g->more)
                if (g->open)
                    r->refresh();
                else
                    behind = behind || r->isChanged();
            g->row->setChangedBehind (behind);
        }
        for (auto* r : own)
            r->refresh();
        layout (getWidth());
    }

    void layout (int width)
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        int y = 0;
        const auto place = [&] (Row& r)
        {
            r.setBounds (0, y, width, r.height());
            y += r.height();
        };
        for (auto* g : groups)
        {
            place (*g->row);
            if (! g->more.isEmpty())
                g->row->setOpen (g->open);
            for (auto* r : g->more)
            {
                r->setVisible (g->open);
                if (g->open)
                    place (*r);
            }
        }
        heading = {};
        if (! own.isEmpty())
        {
            y += t.space.m;
            heading = { t.space.m, y, width - t.space.m, t.size.row };
            y += t.size.row + t.space.xs;
            for (auto* r : own)
                place (*r);
        }
        setSize (width, y + t.space.m);
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        if (heading.isEmpty())
            return;
        const auto& t = ThemeLookAndFeel::theme (*this);
        g.setColour (t.roles.textMuted);
        ThemeText::draw (g, t, TextStyle::strong, themes.getSelectedTheme() + "'s own", heading.toFloat(), juce::Justification::centredLeft);
    }

private:
    struct Group
    {
        juce::String key;
        std::unique_ptr<Row> row;
        juce::OwnedArray<Row> more;   // what its setting's `more` names
        bool open = false;
    };

    ThemeManager& themes;
    juce::OwnedArray<Group> groups;
    juce::OwnedArray<Row> own;
    juce::StringArray offered;   // what `own` was made for
    juce::Rectangle<int> heading;

    void unfold (Group& group, bool open)
    {
        group.open = open;
        juce::StringArray now;
        for (const auto* g : groups)
            if (g->open)
                now.add (g->key);
        themes.getStorage().setPortalState (openRows, now.joinIntoString (" "));
        refresh();
    }
};

//==============================================================================
LookPage::LookPage (ThemeManager& tm, bool onItsOwn)
    : themes (tm), framed (onItsOwn), tabs (std::make_unique<Segments> (juce::StringArray { "Themes", "Adjust" }, [this] (int i) { show ((Tab) i); })),
      saveNew ("Save as" + ellipsis)
{
    ThemeLookAndFeel::setZone (*this, Zone::look);
    gallery = std::make_unique<Gallery> (*this);
    adjust = std::make_unique<Adjust> (themes);
    view.setScrollBarsShown (true, false);
    undo.onClick = [this] { themes.undo(); };
    drop.setTooltip ("Back to the theme as it was. Undo brings them back");
    drop.onClick = [this] { themes.dropChanges(); };
    save.setTooltip ("Puts your changes into this theme of yours");
    save.onClick = [this] { say (themes.save()); };
    saveNew.setTooltip ("A theme of your own, from this one and your changes");
    saveNew.onClick = [this] { saveAs(); };
    for (auto* c : std::initializer_list<juce::Component*> { tabs.get(), &view, &undo, &drop, &save, &saveNew })
        addAndMakeVisible (c);
    handle ("edit.undo", [this] { themes.undo(); }, [this] { return themes.canUndo(); });
    handle ("edit.redo", [] {}, [] { return false; });   // the song's stays out of here
    themes.addChangeListener (this);
    show (themes.getStorage().getPortalState (lastTab) == "adjust" ? Tab::adjust : Tab::themes);
    refresh();
}

LookPage::~LookPage()
{
    themes.removeChangeListener (this);
    view.setViewedComponent (nullptr, false);
    setLookAndFeel (nullptr);
}

void LookPage::show (Tab tab)
{
    tabs->set ((int) tab);
    themes.getStorage().setPortalState (lastTab, tab == Tab::adjust ? "adjust" : "");
    view.setViewedComponent (tab == Tab::themes ? (juce::Component*) gallery.get() : adjust.get(), false);
    resized();
}

void LookPage::unfold (const juce::String& key, bool open) { adjust->unfold (key, open); }

void LookPage::saveAs()
{
    const auto from = themes.getSelectedTheme();
    askForName ("Name your theme", themes.isOwn (from) ? from + " 2" : from + " (mine)", [safe = juce::Component::SafePointer (this)] (const juce::String& name)
    {
        if (safe != nullptr)
            safe->say (safe->themes.saveAs (name));
    });
}

void LookPage::say (const juce::String& problem)
{
    if (problem.isNotEmpty() && themes.onNotice != nullptr)
        themes.onNotice (problem);
}

void LookPage::refresh()
{
    if (named != themes.themeNames())
    {
        named = themes.themeNames();
        pictures.clear();
    }
    pictures.insert_or_assign (themes.getSelectedTheme(), themes.getResolved().theme);
    gallery->refresh();
    adjust->refresh();
    undo.setEnabled (themes.canUndo());
    const auto changed = themes.hasChanges (themes.getSelectedTheme());
    for (auto* b : { &drop, &save })
        b->setEnabled (changed);
    save.setVisible (themes.isOwn (themes.getSelectedTheme()));
    measured = false;
    stopTimer();   // painting asks again: a drag is measured when it rests
    resized();
    repaint (footText);
}

const Theme* LookPage::pictureOf (const juce::String& theme)
{
    if (const auto found = pictures.find (theme); found != pictures.end())
        return &found->second;
    wanted.addIfNotAlreadyThere (theme);
    if (! isTimerRunning())
        startTimer (20);
    return nullptr;
}

void LookPage::measure()
{
    measured = true;
    const auto& look = themes.getResolved();
    const auto drawing = renderingCost (look);
    cost = "Drawing cost: " + drawing.level + (drawing.drivers.isEmpty() ? juce::String() : " (" + drawing.drivers.joinIntoString (", ") + ")");
    const auto text = readability (look);
    readable = text.passes() ? juce::String ("Text is readable everywhere.")
                             : "Hard to read in " + juce::String (zoneLabel (text.zone)) + " (" + juce::String (text.ratio, 1) + " to 1; 4.5 reads well).";
    repaint (footText);
}

/** What was put off until it shows: the foot's words, once a drag lets go of the machine, then a picture at a time. */
void LookPage::timerCallback()
{
    stopTimer();
    if (! isShowing())
        return;   // painting asks again
    if (! measured)
        measure();
    else if (! wanted.isEmpty())
    {
        const auto theme = wanted[0];
        wanted.remove (0);
        if (named.contains (theme))
        {
            pictures.insert_or_assign (theme, resolveZone (look::paint (themes.lookOf (theme), {}), Zone::window));
            gallery->repaint();
        }
    }
    if (! wanted.isEmpty())
        startTimer (20);
}

juce::Rectangle<int> LookPage::inside() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    return framed ? getLocalBounds().reduced (containerInset (t, t.material (MaterialRole::card))) : getLocalBounds();
}

std::vector<juce::TextButton*> LookPage::footButtons()
{
    std::vector<juce::TextButton*> shown;
    for (auto* b : { &undo, &drop, &save, &saveNew })
        if (b->isVisible())
            shown.push_back (b);
    return shown;
}

juce::Point<int> LookPage::minimumContent() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    return { t.size.caption * 2, t.size.row * 10 };
}

void LookPage::paint (juce::Graphics& g)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    if (framed)
        paintMaterial (g, getLocalBounds().toFloat(), t.material (MaterialRole::card), { t, this });
    g.setColour (t.roles.divider);
    g.fillRect (footText.withHeight (t.line).translated (0, -t.space.s));
    if (! measured && ! isTimerRunning())
        startTimer (150);
    g.setColour (t.roles.textMuted);
    auto words = footText;
    ThemeText::draw (g, t, TextStyle::small, cost, words.removeFromTop (words.getHeight() / 2).toFloat(), juce::Justification::centredLeft);
    ThemeText::draw (g, t, TextStyle::small, readable, words.toFloat(), juce::Justification::centredLeft);
}

void LookPage::resized()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto area = inside();
    if (area.isEmpty())
        return;
    tabs->setBounds (area.removeFromTop (t.size.row + t.space.xs));
    area.removeFromTop (t.space.m);

    // The foot, from the bottom: the buttons in as many rows as they need, then the two lines.
    std::vector<int> widths;
    const auto buttons = footButtons();
    for (auto* b : buttons)
        widths.push_back (std::min (area.getWidth(), ThemeText::fitWidth (t, TextStyle::button, b->getButtonText())));
    const auto rows = balancedRows (widths, area.getWidth(), t.space.s);
    auto foot = area.removeFromBottom ((int) rows.size() * (t.size.row + t.space.s) - t.space.s);
    size_t next = 0;
    for (const auto count : rows)
    {
        auto line = foot.removeFromTop (t.size.row);
        foot.removeFromTop (t.space.s);
        for (int i = 0; i < count; ++i, ++next)
        {
            buttons[next]->setBounds (line.removeFromLeft (widths[next]));
            line.removeFromLeft (t.space.s);
        }
    }
    area.removeFromBottom (t.space.s);
    footText = area.removeFromBottom (2 * (t.size.row - t.space.xs));
    area.removeFromBottom (2 * t.space.s);

    view.setBounds (area);
    const auto width = area.getWidth() - view.getScrollBarThickness() - t.space.xs;
    gallery->layout (width);
    adjust->layout (width);
}
} // namespace wwd
