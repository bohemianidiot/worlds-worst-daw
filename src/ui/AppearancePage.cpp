#include "AppearancePage.h"
#include "theme/Icons.h"
#include "theme/ThemeText.h"
#include "ColourPicker.h"
#include "SettingRows.h"

namespace wwd
{
using namespace appearance;

namespace
{
const juce::String ellipsis (juce::CharPointer_UTF8 ("\xe2\x80\xa6"));

juce::var array (std::initializer_list<juce::var> items) { return juce::Array<juce::var> (items); }

/** What an Undo item says it goes back to. */
juce::String say (const juce::var& v)
{
    if (v.isVoid())                return "theme";
    if (v.isBool())                return (bool) v ? "on" : "off";
    if (v.isInt() || v.isDouble()) return juce::String ((double) v, 2).trimCharactersAtEnd ("0").trimCharactersAtEnd (".");
    if (v.isString())              return v.toString().length() > 18 ? v.toString().substring (0, 16) + ellipsis : v.toString();
    return "before";
}

/** Text that wraps, in the muted colour. Empty text takes no space. */
class Hint final : public juce::Component
{
public:
    explicit Hint (std::function<juce::String()> t) : text (std::move (t)) { setInterceptsMouseClicks (false, false); }

    int heightFor (int width) const
    {
        const auto s = text();
        return s.isEmpty() ? 0 : juce::roundToInt (layout (s, width).getHeight());
    }

    void paint (juce::Graphics& g) override { layout (text(), getWidth()).draw (g, getLocalBounds().toFloat()); }

private:
    std::function<juce::String()> text;

    juce::TextLayout layout (const juce::String& s, int width) const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        juce::AttributedString a;
        a.append (ThemeText::spelled (t, TextStyle::small, s), t.font (TextStyle::small), t.roles.textMuted);
        a.setWordWrap (juce::AttributedString::byWord);
        juce::TextLayout l;
        l.createLayout (a, (float) std::max (1, width));
        return l;
    }
};

/** A caption and its control. Right-click: Undo and Reset to theme; double-click the caption: reset. */
class Row final : public juce::Component
{
public:
    Row (const juce::String& text, std::unique_ptr<Control> c) : control (std::move (c))
    {
        caption.setText (text, juce::dontSendNotification);
        ThemeLookAndFeel::setTextStyle (caption, TextStyle::label);
        caption.setBorderSize ({});   // the caption's text starts where the hints' does
        addAndMakeVisible (caption);
        addAndMakeVisible (*control);
        addMouseListener (this, true);
        lookAndFeelChanged();
    }

    ~Row() override { removeMouseListener (this); }

    Control& get() { return *control; }
    int heightFor (int width) const { return control->heightFor (width - captionWidth()); }

    void resized() override
    {
        auto area = getLocalBounds();
        caption.setBounds (area.removeFromLeft (captionWidth()).removeFromTop (ThemeLookAndFeel::theme (*this).size.row));
        control->setBounds (area);
    }

    void lookAndFeelChanged() override
    {
        caption.setColour (juce::Label::textColourId, ThemeLookAndFeel::theme (*this).roles.textMuted);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (! e.mods.isPopupMenu() || e.eventTime == lastMenu || control->takesRightClicks())
            return;
        lastMenu = e.eventTime;   // this listens to itself and its children: one menu per click
        const auto settings = control->settings();
        if (settings.empty())
            return;

        Setting* latest = nullptr;
        for (auto* s : settings)
            if (s->canUndo() && (latest == nullptr || s->lastEdit() > latest->lastEdit()))
                latest = s;
        juce::Component::SafePointer<Row> self (this);
        juce::PopupMenu menu;
        menu.addItem (latest != nullptr ? "Undo (back to " + say (latest->undoValue()) + ")" : juce::String ("Undo"),
                      latest != nullptr, false, [self, latest] { if (self != nullptr) latest->undo(); });
        menu.addItem ("Reset to theme", [self, settings] { if (self != nullptr) for (auto* s : settings) s->reset(); });
        menu.showMenuAsync ({});
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (e.eventComponent == &caption)
            for (auto* s : control->settings())
                s->reset();
    }

private:
    juce::Label caption;
    std::unique_ptr<Control> control;
    juce::Time lastMenu;

    /** A row without a caption (the gallery, buttons) takes the full width. */
    int captionWidth() const { return caption.getText().isEmpty() ? 0 : ThemeLookAndFeel::theme (*this).size.caption; }
};

//==============================================================================
// Custom editors

/** The theme gallery: a live thumbnail per theme (background, panel, card, accent, button), its name and a tag. */
class Gallery final : public Control
{
public:
    explicit Gallery (ThemeManager& tm) : Control (tm) {}

    void refresh() override
    {
        // Only the selected theme changes while you edit; the others are resolved again when the list changes.
        const auto now = themes.themeNames();
        if (now != names)
        {
            names = now;
            previews.clear();
            for (const auto& n : names)
                previews.push_back (themes.preview (n));
        }
        if (const auto i = names.indexOf (themes.getSelectedTheme()); i >= 0)
            previews[(size_t) i] = themes.getResolved();
        repaint();
    }

    int heightFor (int width) const override
    {
        const auto [w, h, perRow] = grid (width);
        juce::ignoreUnused (w);
        return std::max (1, (names.size() + perRow - 1) / perRow) * (h + theme().space.s);
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = theme();
        for (int i = 0; i < names.size(); ++i)
        {
            const auto card = cardAt (i);
            const auto selected = names[i] == themes.getSelectedTheme();
            auto frame = t.material (selected ? MaterialRole::active : MaterialRole::raised);
            frame.glow.reset();
            paintMaterial (g, card.toFloat(), frame, { t, this });

            auto inner = card.reduced (t.space.xs);
            const auto label = inner.removeFromBottom (t.size.row);
            // Concentric with the card's corners.
            const auto cardRadius = materialRadius (frame, card.toFloat());
            paintThumb (g, inner.toFloat(), concentricRadius (cardRadius, cardRadius, (float) t.space.xs), previews[(size_t) i].theme);

            g.setColour (selected ? textColour (frame, t.roles.textPrimary) : t.roles.textPrimary);
            const auto tag = (themes.hasDraft (names[i]) ? juce::String (juce::CharPointer_UTF8 ("\xe2\x97\x8f ")) : juce::String())
                             + (themes.isOwn (names[i]) ? "YOURS" : "DRAFT");
            const auto text = label.reduced (t.space.xs, 0).toFloat();
            const auto tagWidth = ThemeText::width (t, TextStyle::small, tag);
            ThemeText::draw (g, t, TextStyle::small, names[i], text.withTrimmedRight (tagWidth + (float) t.space.xs), juce::Justification::centredLeft);
            g.setColour (t.roles.textMuted);
            ThemeText::draw (g, t, TextStyle::small, tag, text, juce::Justification::centredRight);
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            return;
        for (int i = 0; i < names.size(); ++i)
            if (cardAt (i).contains (e.getPosition()))
            {
                if (names[i] != themes.getSelectedTheme())
                    themes.selectTheme (names[i]);
                return;   // the new theme's sizes have moved the cards
            }
    }

private:
    juce::StringArray names;
    std::vector<ResolvedTheme> previews;

    std::tuple<int, int, int> grid (int width) const
    {
        const auto& t = theme();
        const auto w = t.size.caption + t.size.button, h = t.size.row * 4;
        return { w, h, std::max (1, (width + t.space.s) / (w + t.space.s)) };
    }

    juce::Rectangle<int> cardAt (int i) const
    {
        const auto& t = theme();
        const auto [w, h, perRow] = grid (getWidth());
        return { (i % perRow) * (w + t.space.s), (i / perRow) * (h + t.space.s), w, h };
    }

    static juce::Colour fillOf (const Material& m)
    {
        return m.fill.kind == Fill::Kind::glass ? m.glass.tint.approx() : m.fill.main().withMultipliedAlpha (m.opacity);
    }

    static void paintThumb (juce::Graphics& g, juce::Rectangle<float> r, float radius, const Theme& p)
    {
        juce::Graphics::ScopedSaveState state (g);
        juce::Path rounded;
        rounded.addRoundedRectangle (r, radius);
        g.reduceClipRegion (rounded);
        const auto& b = p.background;
        g.setColour (b.base.withAlpha (1.0f));
        if (b.kind == Background::Kind::gradient && b.stops.size() >= 2)
        {
            juce::ColourGradient grad (b.stops.front().colour, r.getTopLeft(), b.stops.back().colour, r.getBottomRight(), false);
            g.setGradientFill (grad);
        }
        g.fillRect (r);
        if (b.kind == Background::Kind::freeform)
            for (const auto& l : b.lights)
            {
                const juce::Point<float> c { r.getX() + l.x * r.getWidth(), r.getY() + l.y * r.getHeight() };
                g.setGradientFill (juce::ColourGradient (l.colour.withMultipliedAlpha (l.a), c, l.colour.withAlpha (0.0f),
                                                         c.translated (l.r * r.getWidth(), 0), true));
                g.fillRect (r);
            }

        const auto block = [&] (float x, float y, float w, float h, juce::Colour c)
        {
            const juce::Rectangle<float> area { r.getX() + x * r.getWidth(), r.getY() + y * r.getHeight(), w * r.getWidth(), h * r.getHeight() };
            g.setColour (c);
            g.fillRect (area);
            g.setColour (p.roles.edge);
            g.drawRect (area, (float) p.line);
        };
        block (0.06f, 0.1f, 0.3f, 0.8f, fillOf (p.material (MaterialRole::panel)));
        block (0.4f, 0.1f, 0.54f, 0.36f, fillOf (p.material (MaterialRole::card)));
        block (0.4f, 0.56f, 0.24f, 0.34f, p.roles.accent);
        block (0.68f, 0.56f, 0.26f, 0.34f, fillOf (p.material (MaterialRole::raised)));
    }
};

/** Squares of colour in a row, the last one opening the picker. */
class Swatchbar final : public Control
{
public:
    Swatchbar (ThemeManager& tm, juce::StringArray c, Setting::Get g, Setting::Set s)
        : Control (tm), colours (std::move (c)), value (setting (std::move (g), std::move (s))) {}

    void refresh() override { repaint(); }

    void paint (juce::Graphics& g) override
    {
        const auto& t = theme();
        const auto now = colourOf (themes, value.get());
        for (int i = 0; i <= colours.size(); ++i)
        {
            const auto r = cell (i).toFloat();
            if (i == colours.size())
            {
                // "Any colour": the picker's own sign, the same on every theme.
                g.setGradientFill (juce::ColourGradient::horizontal (juce::Colours::red, r.getX(), juce::Colours::blue, r.getRight()));
                g.fillRoundedRectangle (r.reduced ((float) t.space.xxs), (float) t.radius.s);
                continue;
            }
            const auto c = colourOf (themes, colours[i]);
            g.setColour (c);
            g.fillRoundedRectangle (r.reduced ((float) t.space.xxs), (float) t.radius.s);
            if (c == now)
            {
                g.setColour (t.roles.textPrimary);
                g.drawRoundedRectangle (r, (float) t.radius.s, 2.0f * (float) t.line);
            }
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            return;
        for (int i = 0; i <= colours.size(); ++i)
            if (cell (i).contains (e.getPosition()))
            {
                if (i < colours.size())
                    value.set (colours[i]);
                else
                    openColourPicker (themes, *this, value.get(), [this] (const juce::var& v) { value.set (v); });
            }
    }

private:
    juce::StringArray colours;
    Setting& value;

    juce::Rectangle<int> cell (int i) const
    {
        const auto s = theme().size.row;
        return { i * (s + theme().space.xs), (getHeight() - s) / 2, s, s };
    }
};

/** The track colours: a swatch each (click for the picker), then + and −. */
class TrackColours final : public Control
{
public:
    explicit TrackColours (ThemeManager& tm)
        : Control (tm),
          value (setting ([this] { return themes.valueAt ("tracks"); },
                          [this] (const juce::var& v) { themes.clear ("trackRange"); themes.edit ("tracks", v); }))
    {
    }

    void refresh() override { repaint(); }

    int heightFor (int width) const override
    {
        const auto s = theme().size.row + theme().space.xs;
        const auto perRow = std::max (1, width / s);
        return std::max (theme().size.row, ((count() + 2 + perRow - 1) / perRow) * s);
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = theme();
        const auto& palette = themes.getTheme().trackPalette;
        for (int i = 0; i < count() + 2; ++i)
        {
            const auto r = cell (i).toFloat().reduced ((float) t.space.xxs);
            if (i < count())
            {
                g.setColour (palette[(size_t) i]);
                g.fillRoundedRectangle (r, (float) t.radius.s);
                continue;
            }
            paintMaterial (g, r, t.material (MaterialRole::raised), { t, this });
            g.setColour (t.roles.textPrimary);
            ThemeText::draw (g, t, TextStyle::button, i == count() ? "+" : juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x92")), r, juce::Justification::centred);
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            return;
        auto list = current();
        for (int i = 0; i < count() + 2; ++i)
        {
            if (! cell (i).contains (e.getPosition()))
                continue;
            if (i < count())
                openColourPicker (themes, *this, list[i], [this, i] (const juce::var& v)
                {
                    auto l = current();
                    l.set (i, v);
                    value.set (l);
                });
            else if (i == count())
            {
                // DRAFT: a new colour a golden-angle turn on from the last.
                const auto last = themes.getTheme().trackPalette.back();
                list.add (hexString (juce::Colour::fromHSV (std::fmod (last.getHue() + 0.382f, 1.0f), 0.55f, 0.75f, 1.0f)));
                value.set (list);
            }
            else if (count() > 1)
            {
                list.remove (count() - 1);
                value.set (list);
            }
        }
    }

private:
    Setting& value;

    int count() const { return (int) themes.getTheme().trackPalette.size(); }

    juce::Array<juce::var> current() const
    {
        juce::Array<juce::var> list;
        for (auto c : themes.getTheme().trackPalette)
            list.add (hexString (c));
        return list;
    }

    juce::Rectangle<int> cell (int i) const
    {
        const auto s = theme().size.row + theme().space.xs;
        const auto perRow = std::max (1, getWidth() / s);
        return { (i % perRow) * s, (i / perRow) * s, theme().size.row, theme().size.row };
    }
};

/** Your colour groups: click one to use it as the track colours, right-click to delete it. */
class Groups final : public Control
{
public:
    explicit Groups (ThemeManager& tm)
        : Control (tm),
          value (setting ([this] { return themes.valueAt ("tracks"); },
                          [this] (const juce::var& v) { themes.clear ("trackRange"); themes.edit ("tracks", v); }))
    {
    }

    bool takesRightClicks() const override { return true; }
    void refresh() override { repaint(); }

    int heightFor (int) const override
    {
        return std::max (1, (int) themes.colourLibrary().groups.size()) * theme().size.row;
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = theme();
        const auto& groups = themes.colourLibrary().groups;
        for (size_t i = 0; i < groups.size(); ++i)
        {
            auto r = juce::Rectangle<int> (0, (int) i * t.size.row, getWidth(), t.size.row).reduced (0, t.space.xs);
            g.setColour (t.roles.textPrimary);
            ThemeText::draw (g, t, TextStyle::small, groups[i].name, r.removeFromLeft (t.size.caption).toFloat(), juce::Justification::centredLeft);
            const auto w = (float) r.getWidth() / (float) std::max (1, groups[i].colours.size());
            for (int c = 0; c < groups[i].colours.size(); ++c)
            {
                g.setColour (colourOf (themes, groups[i].colours[c]));
                g.fillRect (juce::Rectangle<float> ((float) r.getX() + w * (float) c, (float) r.getY(), w, (float) r.getHeight()));
            }
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        auto& groups = themes.colourLibrary().groups;
        const auto i = (size_t) (e.y / theme().size.row);
        if (i >= groups.size())
            return;
        if (! e.mods.isPopupMenu())
        {
            juce::Array<juce::var> list;
            for (const auto& c : groups[i].colours)
                list.add (c);
            value.set (list);
            return;
        }
        juce::Component::SafePointer<Groups> self (this);
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Delete colour group",
                                            "Delete the group \"" + groups[i].name + "\"?", "Delete", "Cancel", nullptr,
                                            juce::ModalCallbackFunction::create ([self, i] (int result)
        {
            if (self == nullptr || result != 1)
                return;
            auto& g = self->themes.colourLibrary().groups;
            if (i < g.size())
                g.erase (g.begin() + (long) i);
            self->themes.saveColourLibrary();
            self->themes.sendChangeMessage();
        }));
    }

private:
    Setting& value;
};

/** An angle on a dial, in 5° steps. */
class Dial final : public Control
{
public:
    Dial (ThemeManager& tm, Setting::Get g, Setting::Set s) : Control (tm), value (setting (std::move (g), std::move (s))) {}

    void refresh() override { repaint(); }

    void paint (juce::Graphics& g) override
    {
        const auto& t = theme();
        const auto r = dial().toFloat();
        auto well = t.material (MaterialRole::inset);
        well.radius = 999.0f;
        paintMaterial (g, r, well, { t, this });
        const auto a = juce::degreesToRadians ((float) numberOr (value.get(), 0));
        const auto dot = r.getCentre() + juce::Point<float> (std::sin (a), -std::cos (a)) * r.getWidth() * 0.34f;
        g.setColour (t.roles.accent);
        g.fillEllipse (juce::Rectangle<float> ((float) t.space.s, (float) t.space.s).withCentre (dot));
        g.setColour (t.roles.textMuted);
        ThemeText::draw (g, t, TextStyle::readout, juce::String (juce::roundToInt (numberOr (value.get(), 0))) + juce::String (juce::CharPointer_UTF8 ("\xc2\xb0")),
                         getLocalBounds().withTrimmedLeft (dial().getRight() + t.space.s).toFloat(), juce::Justification::centredLeft);
    }

    void mouseDown (const juce::MouseEvent& e) override { mouseDrag (e); }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            return;
        const auto d = e.position - dial().toFloat().getCentre();
        const auto deg = juce::roundToInt (juce::radiansToDegrees (std::atan2 (d.x, -d.y)) / 5.0f) * 5;
        value.set ((deg + 360) % 360);
    }

private:
    Setting& value;
    juce::Rectangle<int> dial() const { return getLocalBounds().withWidth (getHeight()).reduced (theme().space.xxs); }
};

/** The gradient builder: the bar shows the gradient; click it to add a stop, drag a stop to move it, click one to
    recolour it. */
class GradientBar final : public Control
{
public:
    explicit GradientBar (ThemeManager& tm)
        : Control (tm),
          value (setting ([this] { return gradient(); }, [this] (const juce::var& v) { themes.edit ("background/gradient", v); }))
    {
    }

    int selected = 0;

    juce::var gradient() const
    {
        if (const auto g = themes.valueAt ("background/gradient"); g.getDynamicObject() != nullptr)
            return g;
        // No gradient yet: from the base colour to the accent.
        return juce::JSON::parse (R"({ "angle": 180, "stops": [ { "color": )" + juce::JSON::toString (themes.valueAt ("background/base"))
                                  + R"(, "at": 0 }, { "color": "accent", "at": 1 } ] })");
    }

    int heightFor (int) const override { return theme().size.row * 2; }
    void refresh() override { repaint(); }

    void paint (juce::Graphics& g) override
    {
        const auto& t = theme();
        const auto b = bar().toFloat();
        juce::ColourGradient grad;
        grad.point1 = b.getTopLeft();
        grad.point2 = b.getTopRight();
        for (const auto& [c, at] : stops())
            grad.addColour (at, c);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (b, (float) t.radius.s);
        g.setColour (t.roles.edge);
        g.drawRoundedRectangle (b, (float) t.radius.s, (float) t.line);
        const auto list = stops();
        for (size_t i = 0; i < list.size(); ++i)
        {
            const auto h = handle ((int) i).toFloat();
            g.setColour (list[i].first);
            g.fillRect (h);
            g.setColour ((int) i == selected ? t.roles.textPrimary : t.roles.edge);
            g.drawRect (h, (int) i == selected ? 2.0f * (float) t.line : (float) t.line);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            return;
        moved = false;
        dragging = -1;
        for (int i = 0; i < (int) stops().size(); ++i)
            if (handle (i).contains (e.getPosition()))
            {
                dragging = selected = i;
                repaint();
                return;
            }
        if (bar().contains (e.getPosition()))
        {
            auto g = themeJson::clone (value.get());
            const auto at = juce::jlimit (0.0, 1.0, (double) (e.x - bar().getX()) / bar().getWidth());
            juce::ColourGradient grad;
            for (const auto& [c, a] : stops())
                grad.addColour (a, c);
            if (auto* list = g["stops"].getArray())
            {
                auto* stop = new juce::DynamicObject();
                stop->setProperty ("color", hexString (grad.getColourAtPosition (at)));
                stop->setProperty ("at", std::round (at * 1000) / 1000);
                list->add (stop);
                selected = list->size() - 1;
            }
            value.set (g);
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging < 0 || (! moved && e.getDistanceFromDragStart() < theme().space.xs))
            return;
        moved = true;
        auto g = themeJson::clone (value.get());
        if (auto* list = g["stops"].getArray(); list != nullptr && dragging < list->size())
            (*list)[dragging].getDynamicObject()->setProperty ("at", std::round (juce::jlimit (0.0, 1.0, (double) (e.x - bar().getX()) / bar().getWidth()) * 1000) / 1000);
        value.set (g);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (dragging < 0 || moved || e.mods.isPopupMenu())
            return;
        const auto i = dragging;
        const auto list = value.get()["stops"];
        openColourPicker (themes, *this, list[i]["color"], [this, i] (const juce::var& v)
        {
            auto g = themeJson::clone (value.get());
            if (auto* l = g["stops"].getArray(); l != nullptr && i < l->size())
                (*l)[i].getDynamicObject()->setProperty ("color", v);
            value.set (g);
        });
    }

    void removeSelected()
    {
        auto g = themeJson::clone (value.get());
        if (auto* l = g["stops"].getArray(); l != nullptr && l->size() > 2 && selected < l->size())
        {
            l->remove (selected);
            selected = 0;
            value.set (g);
        }
    }

    void reverse()
    {
        auto g = themeJson::clone (value.get());
        if (auto* l = g["stops"].getArray())
            for (auto& s : *l)
                s.getDynamicObject()->setProperty ("at", std::round ((1.0 - (double) s["at"]) * 1000) / 1000);
        value.set (g);
    }

private:
    Setting& value;
    int dragging = -1;
    bool moved = false;

    std::vector<std::pair<juce::Colour, double>> stops() const
    {
        std::vector<std::pair<juce::Colour, double>> out;
        if (const auto* l = gradient()["stops"].getArray())
            for (const auto& s : *l)
                out.emplace_back (colourOf (themes, s["color"]), juce::jlimit (0.0, 1.0, numberOr (s["at"], 0)));
        return out;
    }

    juce::Rectangle<int> bar() const { return getLocalBounds().removeFromTop (theme().size.row).reduced (0, theme().space.xs); }

    juce::Rectangle<int> handle (int i) const
    {
        const auto& t = theme();
        const auto list = stops();
        const auto x = bar().getX() + juce::roundToInt (list[(size_t) i].second * bar().getWidth());
        return { x - t.space.s, t.size.row + t.space.xs, 2 * t.space.s, t.size.row - 2 * t.space.xs };
    }
};

/** The freeform background's points: drag a dot to move it, click one to pick it for the rows below. */
class PointsMap final : public Control
{
public:
    PointsMap (ThemeManager& tm, int& sel)
        : Control (tm), selected (sel),
          value (setting ([this] { return lights (themes); }, [this] (const juce::var& v) { themes.edit ("background/lights", v); }))
    {
    }

    /** The points as written, or the ones a freeform background without any gets. */
    static juce::var lights (const ThemeManager& themes)
    {
        if (const auto l = themes.valueAt ("background/lights"); l.isArray())
            return l;
        juce::Array<juce::var> out;
        for (const auto& l : themes.getTheme().background.lights)
        {
            auto* o = new juce::DynamicObject();
            o->setProperty ("x", l.x);
            o->setProperty ("y", l.y);
            o->setProperty ("r", l.r);
            o->setProperty ("a", l.a);
            o->setProperty ("color", hexString (l.colour));
            out.add (o);
        }
        return out;
    }

    int heightFor (int width) const override { return std::min (width * 10 / 16, theme().size.row * 6); }
    void refresh() override { repaint(); }

    void paint (juce::Graphics& g) override
    {
        const auto& t = theme();
        const auto m = map().toFloat();
        const auto& b = themes.getTheme().background;
        g.setColour (b.base.withAlpha (1.0f));
        g.fillRect (m);
        for (const auto& l : b.lights)
        {
            const juce::Point<float> c { m.getX() + l.x * m.getWidth(), m.getY() + l.y * m.getHeight() };
            g.setGradientFill (juce::ColourGradient (l.colour.withMultipliedAlpha (l.a), c, l.colour.withAlpha (0.0f),
                                                     c.translated (l.r * m.getWidth(), 0), true));
            g.fillRect (m);
        }
        g.setColour (t.roles.edge);
        g.drawRect (m, (float) t.line);
        const auto* list = value.get().getArray();
        for (int i = 0; list != nullptr && i < list->size(); ++i)
        {
            const auto d = dot (i).toFloat();
            g.setColour (colourOf (themes, (*list)[i]["color"]));
            g.fillEllipse (d);
            g.setColour (i == selected ? t.roles.textPrimary : t.roles.edge);
            g.drawEllipse (d, i == selected ? 2.0f * (float) t.line : (float) t.line);
            if ((bool) (*list)[i]["light"])
            {
                ThemeText::draw (g, t, TextStyle::small, juce::String (juce::CharPointer_UTF8 ("\xe2\x98\x80")), d.translated (d.getWidth(), 0), juce::Justification::centred);
            }
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragging = -1;
        if (e.mods.isPopupMenu())
            return;
        if (const auto* list = value.get().getArray())
            for (int i = list->size(); --i >= 0;)
                if (dot (i).expanded (theme().space.xs).contains (e.getPosition()))
                {
                    dragging = selected = i;
                    themes.sendChangeMessage();   // the point's rows below follow the pick
                    return;
                }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging < 0)
            return;
        auto l = themeJson::clone (value.get());
        const auto m = map().toFloat();
        if (auto* list = l.getArray(); list != nullptr && dragging < list->size())
        {
            auto* o = (*list)[dragging].getDynamicObject();
            o->setProperty ("x", std::round (juce::jlimit (0.0f, 1.0f, (e.position.x - m.getX()) / m.getWidth()) * 1000) / 1000);
            o->setProperty ("y", std::round (juce::jlimit (0.0f, 1.0f, (e.position.y - m.getY()) / m.getHeight()) * 1000) / 1000);
        }
        value.set (l);
    }

private:
    int& selected;
    Setting& value;
    int dragging = -1;

    juce::Rectangle<int> map() const
    {
        const auto h = getHeight();
        return getLocalBounds().withWidth (std::min (getWidth(), h * 16 / 10));
    }

    juce::Rectangle<int> dot (int i) const
    {
        const auto* list = value.get().getArray();
        const auto m = map();
        const auto s = theme().space.m * 2;
        const auto& p = (*list)[i];
        return juce::Rectangle<int> (s, s).withCentre ({ m.getX() + juce::roundToInt ((float) numberOr (p["x"], 0.5) * (float) m.getWidth()),
                                                         m.getY() + juce::roundToInt ((float) numberOr (p["y"], 0.5) * (float) m.getHeight()) });
    }
};

/** A font slot's font, drawn in itself (click for the list, every font drawn in itself, or to load a font file), and
    its size. */
class FontPick final : public Control
{
public:
    FontPick (ThemeManager& tm, juce::String s, std::function<FontFamily()> current)
        : Control (tm), slot (std::move (s)), font (std::move (current)),
          value (setting ([this] { return themes.valueAt ("adjust/fonts/" + slot); },
                          [this] (const juce::var& v) { if (v.isVoid()) themes.clear ("adjust/fonts/" + slot); else themes.edit ("adjust/fonts/" + slot, v); })),
          size (tm, 0.6, 2.4, 0.05, percent, [this] { const auto v = themes.valueAt ("adjust/sizes/" + slot); return v.isVoid() ? juce::var (1.0) : v; },
                [this] (const juce::var& v) { themes.edit ("adjust/sizes/" + slot, v); })
    {
        addAndMakeVisible (size);
    }

    void refresh() override
    {
        size.refresh();
        repaint();
    }

    void resized() override { size.setBounds (getLocalBounds().withTrimmedLeft (button().getRight() + theme().space.s)); }

    void paint (juce::Graphics& g) override
    {
        const auto& t = theme();
        const auto r = button().toFloat();
        paintMaterial (g, r, t.material (MaterialRole::raised), { t, this });
        g.setColour (t.roles.textPrimary);
        ThemeText::draw (g, t, makeFont (font(), t.font (TextStyle::button).getHeightInPoints()),
                         value.get().isVoid() ? juce::String ("Theme's (" + font().name + ")") : font().name, r.reduced ((float) t.space.s, 0),
                         juce::Justification::centredLeft);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() || ! button().contains (e.getPosition()))
            return;
        const auto& t = theme();
        const auto size = t.font (TextStyle::body).getHeightInPoints();
        juce::PopupMenu menu;
        menu.addItem ("Theme's font", true, value.get().isVoid(), [this] { value.set ({}); });
        for (const auto& name : fonts::stockNames())
        {
            juce::PopupMenu::Item item;
            item.text = name;
            item.isTicked = value.get().toString() == name;
            item.customComponent = new Sample (name, size);
            item.action = [this, name] { value.set (name); };
            menu.addItem (std::move (item));
        }
        menu.addSeparator();
        menu.addItem ("Load a font file" + ellipsis, [this] { load(); });
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this));
    }

private:
    /** A font list item drawn in its font. */
    struct Sample final : public juce::PopupMenu::CustomComponent
    {
        Sample (juce::String n, float s) : name (std::move (n)), size (s) {}
        void getIdealSize (int& w, int& h) override
        {
            const auto f = makeFont (*fonts::find (name), size);
            const auto& t = ThemeLookAndFeel::theme (*this);
            w = juce::roundToInt (juce::GlyphArrangement::getStringWidth (f, ThemeText::spelled (t, TextStyle::body, name))) + 2 * t.space.xxl;
            h = juce::roundToInt (f.getHeight() + 2 * ThemeLookAndFeel::theme (*this).space.s);
        }
        void paint (juce::Graphics& g) override
        {
            const auto& t = ThemeLookAndFeel::theme (*this);
            if (isItemHighlighted())
                paintRowHighlight (g, t, getLocalBounds().toFloat());
            g.setColour (t.roles.textPrimary);
            ThemeText::draw (g, t, makeFont (*fonts::find (name), size), name, getLocalBounds().withTrimmedLeft (t.space.xxl).toFloat(), juce::Justification::centredLeft);
        }
        juce::String name;
        float size;
    };

    juce::String slot;
    std::function<FontFamily()> font;
    Setting& value;
    Number size;
    std::unique_ptr<juce::FileChooser> chooser;

    juce::Rectangle<int> button() const { return getLocalBounds().withWidth (getWidth() / 2).withHeight (theme().size.row); }

    void load()
    {
        chooser = std::make_unique<juce::FileChooser> ("Load a font file", juce::File(), "*.ttf;*.otf;*.woff;*.woff2");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
        {
            const auto file = fc.getResult();
            if (! file.existsAsFile())
                return;
            // A copy in the fonts folder beside your themes, registered now and at every start.
            const auto copy = themes.getFontsFolder().getChildFile (file.getFileName());
            themes.getFontsFolder().createDirectory();
            if (copy != file)
                file.copyFileTo (copy);
            if (const auto name = fonts::registerFile (copy); name.isNotEmpty())
                value.set (name);
            else
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Load a font file",
                                                        "\"" + file.getFileName() + "\" isn't a font this can read.");
        });
    }
};

/** The Rendering cost line, and the readability line with Fix when text is hard to read somewhere. */
class Report final : public Control
{
public:
    explicit Report (ThemeManager& tm) : Control (tm)
    {
        fix.onClick = [this]
        {
            for (const auto& [path, v] : readabilityFix (themes.getResolved()))
                themes.edit (path, v);
        };
        addChildComponent (fix);
    }

    int heightFor (int) const override { return theme().size.row * (readable ? 1 : 2); }

    void refresh() override
    {
        cost = renderingCost (themes.getResolved());
        const auto r = readability (themes.getResolved());
        readable = r.passes();
        problem = "Text is hard to read on " + zoneLabel (r.zone) + " (" + juce::String (r.ratio, 1) + ":1)";
        fix.setVisible (! readable);
        resized();
        repaint();
    }

    void resized() override
    {
        const auto& t = theme();
        fix.setBounds (getLocalBounds().removeFromBottom (t.size.row).removeFromRight (t.size.button));
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = theme();
        auto area = getLocalBounds();
        g.setColour (t.roles.textPrimary);
        ThemeText::draw (g, t, TextStyle::body, "Rendering cost: " + cost.level + juce::String (juce::CharPointer_UTF8 (" \xc2\xb7 "))
                             + (cost.drivers.isEmpty() ? juce::String ("flat fills, gradients and lines only") : cost.drivers.joinIntoString (juce::String (juce::CharPointer_UTF8 (" \xc2\xb7 ")))),
                         area.removeFromTop (t.size.row).toFloat(), juce::Justification::centredLeft);
        if (! readable)
        {
            g.setColour (t.roles.stateWarning);
            ThemeText::draw (g, t, TextStyle::body, problem, area.withTrimmedRight (t.size.button + t.space.s).toFloat(), juce::Justification::centredLeft);
        }
    }

private:
    RenderingCost cost;
    bool readable = true;
    juce::String problem;
    Press fix { "Fix" };
};
} // namespace

//==============================================================================
class AppearancePage::Sheet final : public juce::Component
{
public:
    explicit Sheet (ThemeManager& tm) : themes (tm) {}

    void section (const juce::String& title)
    {
        auto label = std::make_unique<juce::Label> (title, title);
        ThemeLookAndFeel::setTextStyle (*label, TextStyle::title);
        label->setBorderSize ({});   // in line with the captions and hints below it
        add (std::move (label), Kind::heading);
    }

    template <typename C>
    C& row (const juce::String& caption, std::unique_ptr<C> c)
    {
        auto& control = *c;
        add (std::make_unique<Row> (caption, std::move (c)), Kind::row);
        return control;
    }

    void hint (std::function<juce::String()> f) { add (std::make_unique<Hint> (std::move (f)), Kind::hint); }
    void hint (const juce::String& s)           { hint ([s] { return s; }); }

    /** The Appearance group's settings, which are the app's, not the theme's (settings.md). */
    void appSettings (AppPropertyStorage& storage)
    {
        add (std::make_unique<SettingRows> (storage, settingsIn (settings::appearance)), Kind::settings);
    }

    /** Items added from now on show only while `f` is true (none: always). */
    void when (std::function<bool()> f) { condition = std::move (f); }

    void refresh()
    {
        for (auto& item : items)
        {
            item.comp->setVisible (item.shown == nullptr || item.shown());
            if (auto* r = dynamic_cast<Row*> (item.comp.get()))
                r->get().refresh();
        }
        layout (getWidth());
        repaint();
    }

    void layout (int width)
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto x = t.space.m, w = std::max (1, width - 2 * x);
        int y = t.space.m;
        cards.clear();
        for (auto& item : items)
        {
            if (! item.comp->isVisible())
                continue;
            const auto h = item.kind == Kind::heading ? t.size.row
                         : item.kind == Kind::settings ? static_cast<SettingRows*> (item.comp.get())->heightFor (w)
                         : item.kind == Kind::hint    ? static_cast<Hint*> (item.comp.get())->heightFor (w)
                                                      : static_cast<Row*> (item.comp.get())->heightFor (w);
            if (item.kind == Kind::heading)
            {
                if (! cards.empty())
                    y += t.space.xxl;
                cards.push_back ({ x, y, w, 0 });
            }
            else if (h > 0 && ! cards.empty() && y > cards.back().getY())
            {
                y += t.space.xs;   // every item in a card is spaced from the one above by the same gap
            }
            item.comp->setBounds (x, y, w, h);
            y += h;
            if (! cards.empty())
                cards.back().setBottom (y);
        }
        setSize (width, y + t.space.m);
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        for (const auto& card : cards)
            paintMaterial (g, card.expanded (t.space.m).toFloat(), t.material (MaterialRole::card, "settings/section"), { t, this });
    }

private:
    enum class Kind { heading, row, hint, settings };
    struct Item
    {
        std::unique_ptr<juce::Component> comp;
        Kind kind;
        std::function<bool()> shown;
    };

    ThemeManager& themes;
    std::vector<Item> items;
    std::vector<juce::Rectangle<int>> cards;
    std::function<bool()> condition;

    void add (std::unique_ptr<juce::Component> c, Kind kind)
    {
        addAndMakeVisible (*c);
        items.push_back ({ std::move (c), kind, condition });
    }
};

//==============================================================================
namespace
{
using Sheet = AppearancePage::Sheet;

Setting::Get at (ThemeManager& tm, const juce::String& path, juce::var fallback = {})
{
    return [&tm, path, fallback] { const auto v = tm.valueAt (path); return v.isVoid() ? fallback : v; };
}

/** Every material role as a choice, by its key ("Inset"). */
Choice::Options roleOptions()
{
    Choice::Options roles;
    for (auto r : materialRoles)
    {
        const juce::String key (roleKey (r));
        roles.push_back ({ key, key.substring (0, 1).toUpperCase() + key.substring (1) });
    }
    return roles;
}

/** Writes the value; "theme" or nothing clears the line instead. */
Setting::Set to (ThemeManager& tm, const juce::String& path)
{
    return [&tm, path] (const juce::var& v)
    {
        if (v.isVoid() || v.toString() == "theme")
            tm.clear (path);
        else
            tm.edit (path, v);
    };
}

std::function<juce::String (double)> offOr (std::function<juce::String (double)> f)
{
    return [f] (double v) { return v == 0.0 ? juce::String ("Off") : f (v); };
}

/** The effects controls, for the window's post or a zone's own (theme-engine.md "Effects"). */
void effectsBlock (Sheet& s, ThemeManager& tm, const juce::String& base, std::optional<Zone> zone, std::function<bool()> shown)
{
    using E = PostSpec::Effect;
    using K = PostSpec::Kind;
    const auto post = [&tm, zone] () -> const PostSpec& { return zone.has_value() ? tm.getResolved().zone (*zone).post : tm.getResolved().theme.post; };
    const auto when = [&s, shown] (std::function<bool()> f) { s.when ([shown, f] { return (shown == nullptr || shown()) && (f == nullptr || f()); }); };
    const auto on = [&] (E effect, const char* key, std::vector<K> kinds)
    {
        Choice::Options options;
        const std::map<K, const char*> labels { { K::lit, "Lit things" }, { K::screens, "Screens" }, { K::clips, "Clips" }, { K::meters, "Meters" },
                                                { K::controls, "Knobs and faders" }, { K::panels, "Whole panels" }, { K::background, "Background" } };
        for (auto k : kinds)
            if (k != K::background || ! zone.has_value())
                options.push_back ({ kindKey (k), labels.at (k) });
        when ([post, effect] { return post().active (effect); });
        s.row ("On", std::make_unique<Chips> (tm, options, [post, effect]
        {
            juce::Array<juce::var> list;
            for (auto k : post().aims (effect))
                list.add (kindKey (k));
            return juce::var (list);
        }, to (tm, base + "/on/" + key)));
        when (nullptr);
    };

    when (nullptr);
    s.row ("Pixels", std::make_unique<Choice> (tm, Choice::Options { { 0, "Off" }, { 2, "2" }, { 3, "3" }, { 4, "4" }, { 6, "6" } },
                                              at (tm, base + "/pixel", 0), to (tm, base + "/pixel")));
    on (E::pixel, "pixel", { K::screens, K::clips, K::meters, K::controls, K::background });
    when (nullptr);
    s.row ("Dither", std::make_unique<Number> (tm, 0, 1, 0.05, offOr (percent), at (tm, base + "/dither", 0), to (tm, base + "/dither")));
    when ([post] { return post().active (E::dither); });
    s.row ("Monochrome", std::make_unique<Switch> (tm, at (tm, base + "/ditherMono", false), to (tm, base + "/ditherMono")));
    on (E::dither, "dither", { K::screens, K::clips, K::meters, K::controls, K::background });
    when (nullptr);
    s.hint ("Each effect has an On row: the kinds of thing it covers. Text is only touched by Whole panels. Dither shows on shading and "
            "gradients (screens, knobs, meters, a gradient or freeform background); a flat colour stays flat.");
    s.row ("Scanlines", std::make_unique<Number> (tm, 0, 1, 0.05, offOr (percent), at (tm, base + "/scanlines", 0), to (tm, base + "/scanlines")));
    on (E::scanlines, "scanlines", { K::screens, K::clips, K::meters, K::controls, K::panels });
    when (nullptr);
    s.row ("Bloom", std::make_unique<Number> (tm, 0, 1, 0.05, offOr (percent), at (tm, base + "/bloom", 0), to (tm, base + "/bloom")));
    when ([post] { return post().active (E::bloom); });
    s.row ("Bloom colour", std::make_unique<ColourField> (tm, Choice::Options { { {}, "Own colours" } }, at (tm, base + "/bloomColor"), to (tm, base + "/bloomColor")));
    on (E::bloom, "bloom", { K::lit, K::screens, K::clips, K::meters, K::panels });
    when (nullptr);
    s.hint ("Bloom makes the bright parts of lit things glow, in their own colour or one you pick. It only catches what is brighter "
            "than the panel underneath.");
    // DRAFT tints
    s.row ("Screen tint", std::make_unique<Choice> (tm, Choice::Options { { {}, "None" }, { "#39FF7A", "Green" }, { "#FFB000", "Amber" }, { "#7FC8FF", "Ice" } },
                                                    at (tm, base + "/tint"), to (tm, base + "/tint")));
    on (E::tint, "tint", { K::screens, K::clips, K::meters, K::panels });
    when (nullptr);
}

/** The material controls, the same at every tier (theme-engine.md "Material controls"). `paths` are the materials an
    edit writes ("materials/card", or all seven for Everything); the first is read. */
void materialBlock (Sheet& s, ThemeManager& tm, std::vector<juce::String> paths, juce::String fallback)
{
    const auto read = [&tm, paths, fallback] (const juce::String& key)
    {
        const auto v = tm.valueAt (paths.front() + "/" + key);
        return v.isVoid() ? tm.valueAt (fallback + "/" + key) : v;
    };
    const auto write = [&tm, paths] (const juce::String& key) -> Setting::Set
    {
        return [&tm, paths, key] (const juce::var& v)
        {
            for (const auto& p : paths)
                v.isVoid() ? tm.clear (p + "/" + key) : tm.edit (p + "/" + key, v);
        };
    };
    const auto get = [read] (const juce::String& key, juce::var def = {}) -> Setting::Get
    {
        return [read, key, def] { const auto v = read (key); return v.isVoid() ? def : v; };
    };
    /** One key of an object property ("shadow/size"), written as the whole object (a property replaces whole). */
    const auto part = [read, write] (const juce::String& object, const juce::String& key, juce::var def) -> std::pair<Setting::Get, Setting::Set>
    {
        return { [read, object, key, def] { const auto v = read (object)[key.toRawUTF8()]; return v.isVoid() ? def : v; },
                 [read, write, object, key] (const juce::var& v)
                 {
                     auto o = themeJson::clone (read (object));
                     if (o.getDynamicObject() == nullptr)
                         o = new juce::DynamicObject();
                     o.getDynamicObject()->setProperty (key, v);
                     write (object) (o);
                 } };
    };
    const auto fillKind = [read]
    {
        const auto f = read ("fill");
        return f.toString() == "glass" ? juce::String ("glass") : f.getDynamicObject() != nullptr ? juce::String ("gradient")
             : f.isVoid() || f.toString() == "none" ? juce::String ("none") : juce::String ("solid");
    };

    s.row ("Fill", std::make_unique<Choice> (tm, Choice::Options { { "solid", "Colour" }, { "gradient", "Gradient" }, { "glass", "Glass" }, { "none", "None" } },
        [fillKind] { return juce::var (fillKind()); },
        [read, write, &tm] (const juce::var& v)
        {
            const auto f = read ("fill");
            const auto first = f.getDynamicObject() != nullptr ? (f["linear"].isArray() ? f["linear"][0] : f["radial"][0])
                             : f.isVoid() || f.toString() == "glass" || f.toString() == "none" ? juce::var ("surface") : f;
            const auto c = hexString (colourOf (tm, first));
            if (v == "solid")
                write ("fill") (c);
            else if (v == "gradient")
                write ("fill") (juce::JSON::parse ("{ \"linear\": [\"" + c + "\", \"mix(" + c + ", #000000, 0.3)\"] }"));
            else
                write ("fill") (v);
        }));
    s.row ("Opacity", std::make_unique<Number> (tm, 0, 1, 0.02, percent, get ("opacity", 1.0), write ("opacity")));
    s.hint ("Opacity lets what is behind show through without blurring it: the cheap way to translucency (Glass blurs it too, heavier).");
    s.row ("Colour", std::make_unique<ColourField> (tm, Choice::Options {},
        [read]
        {
            const auto f = read ("fill");
            return f.getDynamicObject() != nullptr ? (f["linear"].isArray() ? f["linear"][0] : f["radial"][0])
                 : f.toString() == "glass" ? read ("glass")["tint"] : f;
        },
        [read, write, &tm] (const juce::var& v)
        {
            const auto f = read ("fill");
            if (f.toString() == "glass")
            {
                // The new colour at the tint's old see-through amount.
                auto g = themeJson::clone (read ("glass"));
                if (g.getDynamicObject() == nullptr)
                    g = new juce::DynamicObject();
                const auto alpha = g["tint"].isVoid() ? 0.5f : colourOf (tm, g["tint"]).getFloatAlpha();
                auto base = v.toString().upToLastOccurrenceOf ("@", false, false);
                if (base.isEmpty())
                    base = v.toString();
                if (base.startsWithChar ('#') && base.length() == 9)
                    base = base.substring (0, 7);
                g.getDynamicObject()->setProperty ("tint", base + "@" + juce::String (alpha, 2));
                write ("glass") (g);
            }
            else if (f.getDynamicObject() != nullptr)
                write ("fill") (juce::JSON::parse (juce::String ("{ \"") + (f["radial"].isArray() ? "radial" : "linear") + "\": ["
                                                   + juce::JSON::toString (v) + ", \"mix(" + v.toString() + ", #000000, 0.3)\"] }"));
            else
                write ("fill") (v);
        }));
    s.when ([fillKind] { return fillKind() == "glass"; });
    {
        auto [g, st] = part ("glass", "blur", 20);
        s.row ("Blur", std::make_unique<Number> (tm, 0, 60, 1, pixels, g, st));
    }
    s.when (nullptr);
    s.row ("Corners", std::make_unique<Number> (tm, 0, 40, 1, pixels, [read] { return juce::var (std::min (40.0, numberOr (read ("radius"), 0))); }, write ("radius")));
    s.row ("Fully round", std::make_unique<Switch> (tm, [read] { return juce::var (numberOr (read ("radius"), 0) >= 999); },
                                                   [write] (const juce::var& v) { write ("radius") ((bool) v ? 999 : 8); }));   // DRAFT: 8 px when turned off
    {
        auto [g, st] = part ("stroke", "width", 0);
        s.row ("Outline", std::make_unique<Number> (tm, 0, 4, 0.5, offOr (pixels), g, [read, write, st] (const juce::var& v)
        {
            if (numberOr (v, 0) == 0)
                write ("stroke") ({});
            else if (read ("stroke").getDynamicObject() == nullptr)
                write ("stroke") (juce::JSON::parse ("{ \"width\": " + v.toString() + ", \"color\": \"edge\" }"));
            else
                st (v);
        }));
    }
    s.when ([read] { return read ("stroke").getDynamicObject() != nullptr; });
    {
        auto [g, st] = part ("stroke", "color", "edge");
        s.row ("Outline colour", std::make_unique<ColourField> (tm, Choice::Options {}, g, st));
    }
    s.when (nullptr);

    // Shadow (outside) and inner shading (inside): each a group of its own; they work together.
    const auto depth = [&] (const juce::String& key, const juce::String& title, Choice::Options kinds, const juce::String& hint)
    {
        const auto kind = [read, key] { return read (key)["kind"].toString(); };
        s.row (title, std::make_unique<Choice> (tm, [&] { auto o = kinds; o.insert (o.begin(), { "none", "None" }); return o; }(),
            [kind] { return juce::var (kind().isEmpty() ? "none" : kind()); },
            [read, write, key] (const juce::var& v)
            {
                // DRAFT starting values for each kind.
                static const std::map<juce::String, const char*> start {
                    { "drop", R"({ "size": 12, "offset": 4, "color": "#000000@0.45" })" },
                    { "soft", R"({ "size": 8, "offset": 3, "light": "mix(surface, #FFFFFF, 0.6)@0.7", "dark": "#000000@0.45" })" },
                    { "inset", R"({ "size": 6, "offset": 2, "light": "#FFFFFF@0.1", "dark": "#000000@0.5" })" },
                    { "bevel", R"({ "size": 2, "light": "#FFFFFF@0.5", "dark": "#000000@0.45" })" },
                    { "bevelIn", R"({ "size": 2, "light": "#FFFFFF@0.5", "dark": "#000000@0.45" })" } };
                if (v == "none")
                {
                    write (key) ({});
                    return;
                }
                auto o = read (key)["kind"] == v ? themeJson::clone (read (key)) : juce::JSON::parse (start.at (v.toString()));
                o.getDynamicObject()->setProperty ("kind", v);
                write (key) (o);
            }));
        s.hint (hint);
        s.when ([kind] { return kind().isNotEmpty(); });
        {
            auto [g, st] = part (key, "size", 8);
            s.row ("Size", std::make_unique<Number> (tm, 0, 60, 1, pixels, g, st));
        }
        s.when ([kind] { return kind().isNotEmpty() && ! kind().startsWith ("bevel"); });
        {
            auto [g, st] = part (key, "offset", 3);
            s.row ("Distance", std::make_unique<Number> (tm, 0, 30, 1, pixels, g, st));
        }
        s.when ([kind] { return kind().isNotEmpty(); });
        {
            auto [g, st] = part (key, "strength", 1.0);
            s.row ("Strength", std::make_unique<Number> (tm, 0, 2, 0.05, percent, g, st));
        }
        s.when ([kind] { return kind() == "drop"; });
        {
            auto [g, st] = part (key, "color", "#000000@0.45");
            s.row ("Colour", std::make_unique<ColourField> (tm, Choice::Options {}, g, st));
        }
        s.when ([kind] { return kind().isNotEmpty() && kind() != "drop"; });
        {
            auto [g, st] = part (key, "light", {});
            s.row ("Lit side", std::make_unique<ColourField> (tm, Choice::Options {}, g, st));
        }
        {
            auto [g, st] = part (key, "dark", {});
            s.row ("Dark side", std::make_unique<ColourField> (tm, Choice::Options {}, g, st));
        }
        s.when (nullptr);
    };
    depth ("shadow", "Shadow", { { "drop", "Drop" }, { "soft", "Soft" } },
           "Shadow is outside the shape. Drop falls away from the light; Soft adds a lit side too, so the shape seems to rise out of the surface.");
    depth ("inner", "Inner shading", { { "inset", "Inset" }, { "bevel", "Bevel" }, { "bevelIn", "Bevel in" } },
           "Inner shading is inside the shape. Inset sinks it in; Bevel draws a hard lit edge and a dark edge, raised or pressed in.");

    {
        auto [g, st] = part ("glow", "strength", 0);
        s.row ("Glow", std::make_unique<Number> (tm, 0, 1, 0.05, offOr (percent), g, [read, write, st] (const juce::var& v)
        {
            if (numberOr (v, 0) == 0)
                write ("glow") ({});
            else if (read ("glow").getDynamicObject() == nullptr)
                write ("glow") (juce::JSON::parse ("{ \"size\": 14, \"color\": \"accent\", \"strength\": " + v.toString() + " }"));
            else
                st (v);
        }));
    }
    s.when ([read] { return read ("glow").getDynamicObject() != nullptr; });
    {
        auto [g, st] = part ("glow", "size", 12);
        s.row ("Glow size", std::make_unique<Number> (tm, 2, 60, 1, pixels, g, st));
    }
    {
        auto [g, st] = part ("glow", "color", "accent");
        s.row ("Glow colour", std::make_unique<ColourField> (tm, Choice::Options { { "accent", "Accent" } }, g, st));
    }
    s.when (nullptr);

    s.hint ("Edge light: a line on the side facing the light, and optionally a dark one on the far side.");
    const auto edgeAlpha = [read, &tm] (const char* side) { const auto v = read ("edge")[side]; return v.isVoid() ? 0.0 : (double) colourOf (tm, v).getFloatAlpha(); };
    const auto setEdge = [read, write] (const char* side, const char* colour) -> Setting::Set
    {
        return [read, write, side, colour] (const juce::var& v)
        {
            auto e = themeJson::clone (read ("edge"));
            if (e.getDynamicObject() == nullptr)
                e = new juce::DynamicObject();
            if (numberOr (v, 0) > 0)
                e.getDynamicObject()->setProperty (side, juce::String (colour) + "@" + juce::String (numberOr (v, 0), 2));
            else
                e.getDynamicObject()->removeProperty (side);
            write ("edge") (e.hasProperty ("top") || e.hasProperty ("bottom") ? e : juce::var());
        };
    };
    s.row ("Lit edge", std::make_unique<Number> (tm, 0, 1, 0.05, offOr (percent), [edgeAlpha] { return juce::var (edgeAlpha ("top")); }, setEdge ("top", "#FFFFFF")));
    s.row ("Dark edge", std::make_unique<Number> (tm, 0, 1, 0.05, offOr (percent), [edgeAlpha] { return juce::var (edgeAlpha ("bottom")); }, setEdge ("bottom", "#000000")));
    s.when ([read] { return read ("edge").getDynamicObject() != nullptr; });
    {
        auto [g, st] = part ("edge", "width", 1);
        s.row ("Edge width", std::make_unique<Number> (tm, 1, 8, 0.5, pixels, g, st));
    }
    {
        auto [g, st] = part ("edge", "soft", 0);
        s.row ("Softness", std::make_unique<Number> (tm, 0, 12, 1, [] (double v) { return v == 0 ? juce::String ("Sharp") : pixels (v); }, g, st));
    }
    s.when (nullptr);
    s.row ("Grain", std::make_unique<Number> (tm, 0, 0.2, 0.005, offOr ([] (double v) { return juce::String (juce::roundToInt (v * 500)) + "%"; }),
                                             get ("grain", 0), write ("grain")));
    s.row ("Text", std::make_unique<ColourField> (tm, Choice::Options { { {}, "Theme" } }, get ("text"), write ("text")));
    s.row ("", std::make_unique<Actions> (tm, std::vector<std::pair<juce::String, std::function<void()>>> {
        { "Reset to theme", [&tm, paths] { for (const auto& p : paths) tm.clear (p); } } }));
}

/** The part controls (theme-engine.md "parts"). */
void partBlock (Sheet& s, ThemeManager& tm, const juce::String& key, const juce::String& path, const juce::String& fallback)
{
    const auto num = [&] (const juce::String& caption, const juce::String& k, double def, double lo, double hi, double step,
                          std::function<juce::String (double)> fmt)
    {
        s.row (caption, std::make_unique<Number> (tm, lo, hi, step, fmt, [&tm, path, fallback, k, def]
        {
            auto v = tm.valueAt (path + "/" + k);
            if (v.isVoid())
                v = tm.valueAt (fallback + "/" + k);
            return v.isVoid() ? juce::var (def) : v;
        }, to (tm, path + "/" + k)));
    };
    const auto flag = [&] (const juce::String& caption, const juce::String& k, bool def = true)
    {
        s.row (caption, std::make_unique<Switch> (tm, [&tm, path, fallback, k, def]
        {
            auto v = tm.valueAt (path + "/" + k);
            if (v.isVoid())
                v = tm.valueAt (fallback + "/" + k);
            return v.isVoid() ? juce::var (def) : v;
        }, to (tm, path + "/" + k)));
    };
    const auto glow = offOr (pixels);

    if (key == "track")
    {
        num ("Lane tint", "lane", 0, 0, 0.4, 0.01, offOr (percent));
        s.row ("Automation lines", std::make_unique<Choice> (tm, Choice::Options { { "track", "Track colour" }, { "highlight", "Highlight" } }, at (tm, path + "/laneColour", "track"), to (tm, path + "/laneColour")));
        s.hint ("Colour mark: the track's colour on its header, session column and mixer strip.");
        flag ("Show mark", "mark/show");
        s.row ("Mark", std::make_unique<Choice> (tm, Choice::Options { { "bar", "Bar" }, { "dot", "Dot" }, { "wash", "Wash" } }, at (tm, path + "/mark/shape", "bar"), to (tm, path + "/mark/shape")));
        num ("Wash strength", "mark/wash", 0.35, 0.05, 1, 0.05, percent);
        num ("Mark width", "mark/width", 3, 1, 12, 1, pixels);
        num ("Rounding", "mark/radius", 0, 0, 6, 0.5, pixels);
        num ("Inset", "mark/inset", 0, 0, 16, 1, pixels);
        num ("Mark glow", "mark/glow", 0, 0, 20, 1, glow);
    }
    else if (key == "clip")
    {
        num ("Fill", "fill", 0.38, 0, 1, 0.02, percent);
        num ("Corners", "radius", 3, 0, 16, 1, pixels);
        num ("Outline", "outline", 0, 0, 3, 0.5, offOr (pixels));
        num ("Start line on notes", "start", 0, 0, 4, 0.5, offOr (pixels));
        num ("Repeats' notes", "repeat", 0.6, 0, 1, 0.05, percent);
        num ("Glow", "glow", 0, 0, 24, 1, glow);
        s.row ("Wave", std::make_unique<ColourField> (tm, Choice::Options { { "ink", "Contrast" }, { "ink.light", "Light" }, { "ink.dark", "Dark" } },
                                                     at (tm, path + "/wave", "ink"), to (tm, path + "/wave")));
        s.hint ("Contrast picks light or dark lines once for all the clips in a panel, from how light they are on average. Light and "
                "Dark force it. A fixed colour is used as is, unless it would vanish into a clip.");
    }
    else if (key == "meter")
    {
        num ("Width", "width", 6, 2, 16, 1, pixels);
        num ("Rounding", "radius", 0, 0, 8, 0.5, pixels);
        num ("Glow", "glow", 0, 0, 16, 1, glow);
    }
    else if (key == "playhead")
    {
        num ("Width", "width", 1, 1, 4, 0.5, pixels);
        num ("Glow", "glow", 0, 0, 20, 1, glow);
    }
    else if (key == "curve")
    {
        num ("Line", "width", 1.5, 0.5, 6, 0.25, [] (double v) { return juce::String (v, 2); });
        num ("Points", "point", 0, 0, 24, 1, [] (double v) { return v <= 0.0 ? juce::String ("Theme's") : juce::String (juce::roundToInt (v)) + " px"; });
        num ("Fill under it", "fill", 0, 0, 1, 0.05, offOr (percent));
        num ("Glow", "glow", 0, 0, 24, 1, glow);
    }
    else if (key == "drop")
    {
        num ("Places' outlines", "faint", 0.35, 0, 1, 0.05, offOr (percent));
        num ("Place under the mouse", "lit", 0.5, 0, 1, 0.05, offOr (percent));
        num ("Landing place", "wash", 0.25, 0, 1, 0.05, offOr (percent));
        num ("Landing outline", "width", 2, 0, 8, 0.5, [] (double v) { return v <= 0.0 ? juce::String ("Off") : juce::String (v, 1); });
        s.row ("Colour", std::make_unique<ColourField> (tm, Choice::Options { { {}, "Highlight" } }, at (tm, path + "/color"), to (tm, path + "/color")));
        s.hint ("Where a panel, a part of one or a lane can go while you drag it.");
    }
    else if (key == "float")
    {
        s.row ("Outline", std::make_unique<ColourField> (tm, Choice::Options { { {}, "Edge" } }, at (tm, path + "/outline"), to (tm, path + "/outline")));
        num ("Shadow", "shadow", 8, 0, 48, 1, offOr (pixels));
        num ("Shadow offset", "offset", 2, 0, 24, 1, pixels);
        num ("Shadow darkness", "darkness", 0.3, 0, 1, 0.05, offOr (percent));
    }
    else if (key == "handle")
    {
        num ("Size", "size", 0, 0, 24, 1, offOr (pixels));
        num ("Glow", "glow", 0, 0, 20, 1, glow);
        s.hint ("The diamond in the middle of a curve's segment: drag it to bend the segment. Off: the theme's handle size.");
    }
    else if (key == "selection")
    {
        num ("Outline", "width", 1, 0, 4, 0.5, offOr (pixels));
        num ("Glow", "glow", 0, 0, 20, 1, glow);
    }
    else if (key == "knobArc")
    {
        flag ("Show", "show");
        num ("Width", "width", 3, 1, 6, 0.5, pixels);
    }
    else if (key == "icon")
    {
        flag ("Letters on track buttons", "letters", false);
        num ("Line weight", "weight", 1.5, 0.5, 4, 0.25, [] (double v) { return juce::String (v, 2); });
        s.row ("Fold mark", std::make_unique<Choice> (tm, Choice::Options { { "triangle", "Triangle" }, { "chevron", "Chevron" } }, at (tm, path + "/fold", "triangle"), to (tm, path + "/fold")));
        num ("Fold mark size", "foldSize", 1, 0.5, 2, 0.1, percent);
    }
    else if (key == "grid")
    {
        s.row ("Lines", std::make_unique<Choice> (tm, Choice::Options { { {}, "Follow" }, { 0, "None" }, { 1, "Bars" }, { 2, "Beats" }, { 3, "1/8" }, { 4, "1/16" } },
                                                 at (tm, path + "/lines"), to (tm, path + "/lines")));
    }
    else if (key == "tab")
    {
        s.row ("Strip", std::make_unique<Choice> (tm, roleOptions(), at (tm, path + "/back", "inset"), to (tm, path + "/back")));
        flag ("Outline", "outline");
        num ("Focus line", "focus", 2, 0, 6, 0.5, offOr (pixels));
        s.hint ("The tabs you're not on sit back in the strip; the one you're on opens into its panel. The focus line shows "
                "which panel the keys go to.");
    }
    else if (key == "header" || key == "ruler")
    {
        s.row ("Surface", std::make_unique<Choice> (tm, roleOptions(), at (tm, path + "/material"), to (tm, path + "/material")));
        flag (key == "header" ? "Divider" : "Ticks", key == "header" ? "divider" : "ticks");
    }
    else if (key == "list")
    {
        s.row ("Dividers", std::make_unique<Choice> (tm, Choice::Options { { {}, "Follow" }, { false, "Off" }, { true, "On" } },
                                                    at (tm, path + "/dividers"), to (tm, path + "/dividers")));
    }
    s.row ("", std::make_unique<Actions> (tm, std::vector<std::pair<juce::String, std::function<void()>>> {
        { "Reset to theme", [&tm, path] { tm.clear (path); } } }));
}
} // namespace

//==============================================================================
AppearancePage::AppearancePage (ThemeManager& tm) : themes (tm)
{
    ThemeLookAndFeel::setTextStyle (title, TextStyle::title);
    ThemeLookAndFeel::setTextStyle (status, TextStyle::small);
    ThemeLookAndFeel::setTextStyle (notice, TextStyle::small);
    ThemeLookAndFeel::setTextStyle (codeNote, TextStyle::small);

    save.onClick = [this] { say (themes.save()); };
    saveAs.onClick = [this]
    {
        const auto from = themes.getSelectedTheme();
        askForName ("Name your theme", themes.isOwn (from) ? from + " 2" : from + " (mine)",
                    [this] (juce::String name) { say (themes.saveAs (name)); });
    };
    revert.onClick = [this] { themes.revert(); };
    remove.onClick = [this]
    {
        const auto name = themes.getSelectedTheme();
        juce::Component::SafePointer<AppearancePage> self (this);
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Delete theme",
                                            "Delete your theme \"" + name + "\"? Its file goes to the Recycle Bin.", "Delete", "Cancel", nullptr,
                                            juce::ModalCallbackFunction::create ([self] (int result)
        {
            if (self != nullptr && result == 1)
                self->themes.deleteSelected();
        }));
    };
    openFolder.onClick = [this]
    {
        themes.getThemesFolder().createDirectory();
        themes.getThemesFolder().startAsProcess();   // opens it in Explorer
    };

    for (auto* label : { "Settings", "Style", "Code" })
    {
        auto* b = tabButtons.add (new Press (label));
        const auto index = tabButtons.size() - 1;
        b->onClick = [this, index] { showTab (index); };
        addAndMakeVisible (b);
    }

    code.setMultiLine (true, false);
    code.setReturnKeyStartsNewLine (true);
    code.setTabKeyUsedAsCharacter (true);
    ThemeLookAndFeel::setTextStyle (code, TextStyle::readout);
    code.onTextChange = [this]
    {
        // Applies as you type, once the lines read as a theme file.
        juce::var json;
        if (const auto result = juce::JSON::parse (code.getText(), json); result.failed() || ! json.isObject())
        {
            codeNote.setText ("Your changes to \"" + themes.getSelectedTheme() + "\" can't be read ("
                              + (result.failed() ? result.getErrorMessage() : juce::String ("not a JSON object")) + "). Keeping the current look.",
                              juce::dontSendNotification);
            return;
        }
        if (auto* o = json.getDynamicObject())
            o->removeProperty ("extends");
        codeNote.setText ({}, juce::dontSendNotification);
        themes.setDraft (json);
    };

    for (auto* c : std::initializer_list<juce::Component*> { &title, &status, &notice, &save, &saveAs, &revert, &remove, &openFolder,
                                                             &settingsView, &styleView, &code, &codeNote })
        addAndMakeVisible (c);
    settingsView.setScrollBarsShown (true, false);
    styleView.setScrollBarsShown (true, false);

    buildSettings();
    buildStyle();
    showTab (0);
    themes.addChangeListener (this);
    refresh();
}

AppearancePage::~AppearancePage()
{
    themes.removeChangeListener (this);
    outlineTier (-1);
}

void AppearancePage::say (const juce::String& problem)
{
    notice.setText (problem, juce::dontSendNotification);
}

void AppearancePage::showTab (int index)
{
    tab = index;
    for (int i = 0; i < tabButtons.size(); ++i)
        tabButtons[i]->setToggleState (i == tab, juce::dontSendNotification);
    settingsView.setVisible (tab == 0);
    styleView.setVisible (tab == 1);
    code.setVisible (tab == 2);
    codeNote.setVisible (tab == 2);
    if (tab != 1)
        outlineTier (-1);
}

void AppearancePage::showStyle (const StyleTarget& t)
{
    target = t;
    onlyHere = false;
    buildStyle();
    showTab (1);
    refresh();
}

void AppearancePage::changeListenerCallback (juce::ChangeBroadcaster*)
{
    refresh();
}

void AppearancePage::refresh()
{
    const auto name = themes.getSelectedTheme();
    const auto dirty = themes.hasDraft (name);
    title.setText (name, juce::dontSendNotification);
    status.setText (dirty ? juce::String (juce::CharPointer_UTF8 ("\xe2\x97\x8f unsaved changes"))
                          : themes.isOwn (name) ? juce::String ("your theme") : juce::String ("built in: Save as keeps your changes"),
                    juce::dontSendNotification);
    const auto& t = ThemeLookAndFeel::theme (*this);
    status.setColour (juce::Label::textColourId, dirty ? t.roles.accent : t.roles.textMuted);
    notice.setColour (juce::Label::textColourId, t.roles.stateWarning);
    codeNote.setColour (juce::Label::textColourId, t.roles.stateWarning);
    save.setVisible (themes.isOwn (name));
    remove.setVisible (themes.isOwn (name));
    save.setEnabled (dirty);
    revert.setEnabled (dirty);

    settings->refresh();
    style->refresh();
    if (! code.hasKeyboardFocus (true))
    {
        auto lines = themeJson::clone (themes.getDraft());
        if (lines.getDynamicObject() == nullptr)
            lines = new juce::DynamicObject();
        code.setText (juce::JSON::toString (lines, juce::JSON::FormatOptions{}.withMaxDecimalPlaces (3)), false);
    }
    resized();
}

void AppearancePage::resized()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto area = getLocalBounds().reduced (t.space.xl, t.space.m);
    const auto fit = [&] (juce::Rectangle<int>& line, juce::Button& b, bool fromRight)
    {
        if (! b.isVisible())
            return;
        const auto w = ThemeText::fitWidth (t, TextStyle::button, b.getButtonText());
        b.setBounds (fromRight ? line.removeFromRight (w) : line.removeFromLeft (w));
        fromRight ? line.removeFromRight (t.space.xs) : line.removeFromLeft (t.space.xs);
    };

    auto heading = area.removeFromTop (t.size.row);
    title.setBounds (heading.removeFromLeft (heading.getWidth() / 2));
    status.setBounds (heading);
    auto buttons = area.removeFromTop (t.size.row);
    fit (buttons, openFolder, true);
    for (auto* b : { &save, &saveAs, &revert, &remove })
        fit (buttons, *b, false);
    notice.setBounds (area.removeFromTop (notice.getText().isEmpty() ? 0 : t.size.row));

    area.removeFromTop (t.space.m);
    auto tabs = area.removeFromTop (t.size.row);
    for (auto* b : tabButtons)
        fit (tabs, *b, false);
    area.removeFromTop (t.space.s);

    settingsView.setBounds (area);
    styleView.setBounds (area);
    const auto inner = area.getWidth() - settingsView.getScrollBarThickness();
    settings->layout (inner);
    style->layout (inner);
    codeNote.setBounds (area.removeFromBottom (codeNote.getText().isEmpty() ? 0 : t.size.row * 2));
    code.setBounds (area);
}

//==============================================================================
void AppearancePage::buildSettings()
{
    settings = std::make_unique<Sheet> (themes);
    auto& s = *settings;
    auto& tm = themes;
    using Options = Choice::Options;
    const auto window = [&tm] () -> const Theme& { return tm.getResolved().theme; };

    s.section ("Theme");
    s.row ("", std::make_unique<Gallery> (tm));
    s.row ("", std::make_unique<Actions> (tm, std::vector<std::pair<juce::String, std::function<void()>>> {
        { "New theme from scratch" + ellipsis, [this]
          {
              askForName ("Name your new theme", "My theme", [this] (juce::String name) { say (themes.newTheme (name)); });
          } } }));
    s.appSettings (tm.getStorage());

    s.section ("Colour");
    s.row ("Mode", std::make_unique<Choice> (tm, Options { { "dark", "Dark" }, { "light", "Light" } }, at (tm, "mode", "dark"),
        [&tm] (const juce::var& v)
        {
            // The theme's own variant if its preset declares one; otherwise the other mode is derived (adjust.flip).
            const auto own = tm.themeValueAt ("mode").toString().isEmpty() ? juce::String ("dark") : tm.themeValueAt ("mode").toString();   // a theme without "mode" is dark
            const auto declared = tm.hasVariant (v.toString());
            if (declared && v != own) tm.edit ("variant", v); else tm.clear ("variant");
            if (! declared && v != own) tm.edit ("adjust/flip", true); else tm.clear ("adjust/flip");
        }));
    s.hint ([&tm]
    {
        return (bool) tm.valueAt ("adjust/flip") ? "This theme has no " + tm.valueAt ("mode").toString()
                   + " version of its own, so its greys are flipped: colours and track colours stay. Fine-tune anything below."
                                                 : juce::String();
    });
    s.row ("Accent", std::make_unique<Swatchbar> (tm, juce::StringArray { "#3FC1C9", "#4C8DFF", "#9277F2", "#FF3D9A", "#FF5B14", "#FFD23F",
                                                                          "#C6FF3D", "#39FF7A", "#ECEAE3", "#2A2C31" },   // DRAFT
                                                  at (tm, "palette/accent"), to (tm, "palette/accent")));
    s.row ("Intensity", std::make_unique<Number> (tm, 0, 1.6, 0.05, percent, at (tm, "adjust/vibrance", 1.0), to (tm, "adjust/vibrance")));
    s.row ("Panel colours", std::make_unique<Choice> (tm, Options { { false, "One accent" }, { true, "Theme's" }, { "tracks", "Track colours" } },
                                                      at (tm, "adjust/zoneColours", true), to (tm, "adjust/zoneColours")));
    s.hint ("One accent: every panel uses the accent above. Theme's: the panels the theme colours itself. Track colours: each panel takes "
            "the next track colour. Right-click a panel to give it its own.");

    s.section ("Track colours");
    s.row ("Colours", std::make_unique<TrackColours> (tm));
    s.row ("", std::make_unique<Actions> (tm, std::vector<std::pair<juce::String, std::function<void()>>> {
        { "Generate from a range" + ellipsis, [&tm]
          {
              if (tm.valueAt ("trackRange").getDynamicObject() != nullptr)
                  tm.clear ("trackRange");
              else
                  tm.edit ("trackRange", juce::JSON::parse (R"({ "hue": 300, "span": 240, "sat": 0.75, "light": 0.6, "count": 6, "shuffle": 0 })"));
          } },
        { "Save as a group", [&tm]
          {
              askForName ("Name this colour group", "My colours", [&tm] (juce::String name)
              {
                  juce::StringArray colours;
                  for (auto c : tm.getTheme().trackPalette)
                      colours.add (hexString (c));
                  tm.colourLibrary().groups.push_back ({ name.trim().isEmpty() ? juce::String ("My colours") : name.trim(), colours });
                  tm.saveColourLibrary();
                  tm.sendChangeMessage();
              });
          } } }));
    s.when ([&tm] { return tm.valueAt ("trackRange").getDynamicObject() != nullptr; });
    s.hint ("A range spreads colours across part of the colour wheel. Keep it as a list to edit single colours.");
    const auto range = [&] (const juce::String& caption, const char* key, double lo, double hi, double step, std::function<juce::String (double)> fmt)
    {
        s.row (caption, std::make_unique<Number> (tm, lo, hi, step, fmt, at (tm, juce::String ("trackRange/") + key, lo), to (tm, juce::String ("trackRange/") + key)));
    };
    const auto degrees = [] (double v) { return juce::String (juce::roundToInt (v)) + juce::String (juce::CharPointer_UTF8 ("\xc2\xb0")); };
    range ("Start hue", "hue", 0, 360, 5, degrees);
    range ("Spread", "span", 0, 360, 5, degrees);
    range ("Saturation", "sat", 0, 1, 0.05, percent);
    range ("Lightness", "light", 0.2, 0.85, 0.05, percent);
    range ("How many", "count", 2, 12, 1, [] (double v) { return juce::String (juce::roundToInt (v)); });
    s.row ("Order", std::make_unique<Choice> (tm, Options { { 0, "In order" }, { 1, "Shuffle" } },
        [&tm] { return juce::var (numberOr (tm.valueAt ("trackRange/shuffle"), 0) > 0 ? 1 : 0); },
        [&tm] (const juce::var& v) { tm.edit ("trackRange/shuffle", (int) v == 0 ? 0 : 1 + juce::Random::getSystemRandom().nextInt (9999)); }));
    s.row ("", std::make_unique<Actions> (tm, std::vector<std::pair<juce::String, std::function<void()>>> {
        { "Keep as list", [&tm]
          {
              juce::Array<juce::var> list;
              for (auto c : tm.getTheme().trackPalette)
                  list.add (hexString (c));
              tm.clear ("trackRange");
              tm.edit ("tracks", list);
          } } }));
    s.when ([&tm] { return ! tm.colourLibrary().groups.empty(); });
    s.row ("Your groups", std::make_unique<Groups> (tm));
    s.when (nullptr);
    s.hint ("New tracks take these in order. Click a group to use it, right-click to delete it.");

    s.section ("Background");
    const auto kind = [&tm] { return tm.valueAt ("background/kind").toString(); };
    s.row ("Style", std::make_unique<Choice> (tm, Options { { "solid", "Solid" }, { "gradient", "Gradient" }, { "freeform", "Freeform" } },
                                              at (tm, "background/kind", "solid"), to (tm, "background/kind")));
    s.when ([kind] { return kind() != "gradient"; });
    s.row ("Colour", std::make_unique<ColourField> (tm, Options {}, at (tm, "background/base"), to (tm, "background/base")));
    s.when (nullptr);
    s.hint ([kind]
    {
        return kind() == "freeform" ? juce::String ("Freeform: soft points of colour over the base colour. Drag them; Motion makes them drift. "
                                                    "Mark one as the light and everything is lit from its side.")
             : kind() == "gradient" ? juce::String ("Click the bar to add a colour, drag a stop to move it, click a stop to change its colour.")
                                    : juce::String();
    });
    s.when ([kind] { return kind() == "gradient"; });
    auto& bar = s.row ("Gradient", std::make_unique<GradientBar> (tm));
    s.row ("Direction", std::make_unique<Dial> (tm, [&bar] { return bar.gradient()["angle"]; },
        [&tm, &bar] (const juce::var& v)
        {
            auto g = themeJson::clone (bar.gradient());
            g.getDynamicObject()->setProperty ("angle", v);
            tm.edit ("background/gradient", g);
        }));
    s.row ("", std::make_unique<Actions> (tm, std::vector<std::pair<juce::String, std::function<void()>>> {
        { "Remove stop", [&bar] { bar.removeSelected(); } }, { "Reverse", [&bar] { bar.reverse(); } } }));

    s.when ([kind] { return kind() == "freeform"; });
    s.row ("Points", std::make_unique<PointsMap> (tm, point));
    const auto pointKey = [this, &tm] (const char* key, juce::var def) -> std::pair<Setting::Get, Setting::Set>
    {
        return { [this, &tm, key, def]
                 {
                     const auto l = PointsMap::lights (tm);
                     const auto* list = l.getArray();
                     if (list == nullptr || list->isEmpty())
                         return def;
                     const auto v = (*list)[juce::jlimit (0, list->size() - 1, point)][key];
                     return v.isVoid() ? def : v;
                 },
                 [this, &tm, key] (const juce::var& v)
                 {
                     auto l = themeJson::clone (PointsMap::lights (tm));
                     auto* list = l.getArray();
                     if (list == nullptr || list->isEmpty())
                         return;
                     const auto i = juce::jlimit (0, list->size() - 1, point);
                     if (juce::String (key) == "light")
                         for (auto& p : *list)
                             p.getDynamicObject()->removeProperty ("light");   // at most one light
                     if (! v.isVoid() && ! (v.isBool() && ! (bool) v))
                         (*list)[i].getDynamicObject()->setProperty (key, v);
                     tm.edit ("background/lights", l);
                 } };
    };
    {
        auto [g, st] = pointKey ("color", {});
        s.row ("Point colour", std::make_unique<ColourField> (tm, Options {}, g, st));
    }
    {
        auto [g, st] = pointKey ("r", 0.5);
        s.row ("Size", std::make_unique<Number> (tm, 0.1, 1, 0.05, percent, g, st));
    }
    {
        auto [g, st] = pointKey ("a", 0.6);
        s.row ("Strength", std::make_unique<Number> (tm, 0, 1, 0.05, percent, g, st));
    }
    {
        auto [g, st] = pointKey ("light", false);
        s.row ("Is the light", std::make_unique<Switch> (tm, g, st));
    }
    s.row ("", std::make_unique<Actions> (tm, std::vector<std::pair<juce::String, std::function<void()>>> {
        { "+ Add point", [this, &tm]
          {
              auto l = themeJson::clone (PointsMap::lights (tm));
              l.append (juce::JSON::parse (R"({ "x": 0.5, "y": 0.5, "r": 0.45, "color": "accent", "a": 0.6 })"));
              point = l.size() - 1;
              tm.edit ("background/lights", l);
          } },
        { "Remove", [this, &tm]
          {
              auto l = themeJson::clone (PointsMap::lights (tm));
              if (l.size() > 1)
              {
                  l.getArray()->remove (juce::jlimit (0, l.size() - 1, point));
                  point = 0;
                  tm.edit ("background/lights", l);
              }
          } } }));
    s.row ("Spread", std::make_unique<Number> (tm, 0.05, 0.9, 0.05, percent, at (tm, "background/spread", 0.25), to (tm, "background/spread")));
    s.row ("Motion", std::make_unique<Number> (tm, 0, 1, 0.05, offOr (percent), at (tm, "background/motion", 0), to (tm, "background/motion")));
    s.when (nullptr);
    s.row ("Grain", std::make_unique<Number> (tm, 0, 0.2, 0.005, offOr ([] (double v) { return juce::String (juce::roundToInt (v * 500)) + "%"; }),
                                              at (tm, "background/grain", 0), to (tm, "background/grain")));

    s.section ("Panels");
    s.row ("Look", std::make_unique<Choice> (tm, Options { { "theme", "Theme" }, { "flat", "Flat" }, { "outline", "Outline" }, { "soft", "Soft" },
                                                           { "glass", "Glass" }, { "hardware", "Hardware" }, { "pixel", "Pixel" } },
                                             at (tm, "adjust/look", "theme"), to (tm, "adjust/look")));
    s.hint ([&tm]
    {
        static const std::map<juce::String, const char*> hints {
            { "theme", "A look restyles every panel, card, button and knob at once, keeping the theme's colours. Theme keeps the preset's own." },
            { "flat", "Flat: solid fills and thin outlines, no shadows or shine." },
            { "outline", "Outline: no fills, only lines. Very light, very quiet." },
            { "soft", "Soft: shapes rise out of the surface with a lit side and a shadow side, like moulded plastic." },
            { "glass", "Glass: panels blur and tint what is behind them." },
            { "hardware", "Hardware: brushed panels, raised buttons, screws in the corners, like a rack unit." },
            { "pixel", "Pixel: square corners, hard bevels and stepped knobs, like an old computer." },
            { "screen", "Screen: everything drawn like a glowing display." } };
        const auto look = tm.valueAt ("adjust/look").toString();
        return juce::String (hints.count (look) > 0 ? hints.at (look) : hints.at ("theme"));
    });
    s.row ("Gaps", std::make_unique<Number> (tm, 0, 24, 1, pixels, at (tm, "layout/gap", 0), to (tm, "layout/gap")));
    for (auto [key, label] : { std::pair { "panel", "Panel" }, std::pair { "card", "Card" } })
    {
        const auto base = juce::String ("materials/") + key;
        s.row (juce::String (label) + " colour", std::make_unique<ColourField> (tm, Options {},
            [&tm, base] { const auto f = tm.valueAt (base + "/fill"); return f.isString() && f != "glass" && f != "none" ? f : juce::var(); },
            to (tm, base + "/fill")));
        s.row (juce::String (label) + " opacity", std::make_unique<Number> (tm, 0, 1, 0.05, percent, at (tm, base + "/opacity", 1.0), to (tm, base + "/opacity")));
        s.row (juce::String (label) + " corners", std::make_unique<Number> (tm, 0, 40, 1, pixels,
            [&tm, base] { return juce::var (std::min (40.0, numberOr (tm.valueAt (base + "/radius"), 0))); }, to (tm, base + "/radius")));
        s.hint ([&tm, key = juce::String (key)]
        {
            juce::StringArray own;
            for (auto z : themedZones)
                if (tm.valueAt (juce::String ("zones/") + zoneKey (z) + "/materials/" + key).getDynamicObject() != nullptr)
                    own.add (zoneLabel (z));
            return own.isEmpty() ? juce::String()
                                 : own.joinIntoString (", ") + (own.size() > 1 ? " have their own " : " has its own ") + key
                                       + " style; right-click it and choose Style to change that.";
        });
    }
    s.row ("Round everything", std::make_unique<Number> (tm, 0, 2.5, 0.05, percent, at (tm, "adjust/radius", 1.0), to (tm, "adjust/radius")));
    s.hint ("Round everything scales every corner at once, buttons and knobs too. Panel corners show when Gaps is above 0 (docked "
            "panels have no corners to round).");
    s.row ("Borders", std::make_unique<Choice> (tm, Options { { "theme", "Theme" }, { "none", "None" }, { "line", "Line" }, { "corners", "Corners" } },
                                                at (tm, "adjust/border", "theme"), to (tm, "adjust/border")));
    const auto stroked = [window] { return window().material (MaterialRole::panel).stroke.has_value() || window().material (MaterialRole::card).stroke.has_value(); };
    s.when (stroked);
    s.row ("Border width", std::make_unique<Number> (tm, 0.5, 4, 0.5, pixels, at (tm, "adjust/borderWidth", 1.0), to (tm, "adjust/borderWidth")));
    s.row ("Border colour", std::make_unique<ColourField> (tm, Options { { {}, "Theme" } }, at (tm, "adjust/borderColor"), to (tm, "adjust/borderColor")));
    s.when ([window]
    {
        for (auto r : { MaterialRole::panel, MaterialRole::card })
            if (const auto& st = window().material (r).stroke; st.has_value() && st->corners)
                return true;
        return false;
    });
    s.row ("Bracket length", std::make_unique<Number> (tm, 4, 40, 1, pixels, at (tm, "adjust/cornerLength", 12), to (tm, "adjust/cornerLength")));
    s.when (nullptr);
    s.row ("Decals", std::make_unique<Choice> (tm, Options { { "theme", "Theme" }, { "none", "None" }, { "brackets", "Brackets" }, { "dots", "Dots" },
                                                             { "crosses", "Crosses" }, { "screws", "Screws" }, { "squares", "Squares" },
                                                             { "diamonds", "Diamonds" }, { "ticks", "Ticks" }, { "notches", "Notches" } },
                                               at (tm, "adjust/decals", "theme"), to (tm, "adjust/decals")));
    s.when ([window] { return window().material (MaterialRole::panel).decals.has_value() || window().material (MaterialRole::card).decals.has_value(); });
    s.row ("Decal size", std::make_unique<Number> (tm, 4, 24, 1, pixels, at (tm, "adjust/decalSize", 9), to (tm, "adjust/decalSize")));
    s.row ("Decal colour", std::make_unique<ColourField> (tm, Options { { {}, "Theme" } }, at (tm, "adjust/decalColor"), to (tm, "adjust/decalColor")));
    s.hint ("Decals sit in the corners, on top of any corner brackets. A theme file can draw its own decal as an SVG path.");
    s.when (nullptr);

    s.section ("Depth & light");
    const auto multiplier = [&] (const juce::String& caption, const char* key, double hi)
    {
        s.row (caption, std::make_unique<Number> (tm, 0, hi, 0.05, percent, at (tm, juce::String ("adjust/") + key, 1.0), to (tm, juce::String ("adjust/") + key)));
    };
    multiplier ("Shadows", "shadow", 2);
    multiplier ("Inner shading", "inner", 2);
    multiplier ("Glow", "glow", 2);
    multiplier ("Edge light", "edge", 4);
    s.row ("Edge width", std::make_unique<Number> (tm, 1, 6, 0.5, pixels, at (tm, "adjust/edgeWidth", 1.0), to (tm, "adjust/edgeWidth")));
    s.hint ("Edge light is a thin bright line on the side of each surface facing the light (and a dark one opposite, on some themes): it "
            "makes things look lit. Above 100% it also appears where a theme had none.");
    multiplier ("Glass blur", "blur", 2);
    s.row ("Light from", std::make_unique<Dial> (tm, [window] { return juce::var (juce::roundToInt (window().lightAngle)); },
        [&tm] (const juce::var& v)
        {
            // With a light point, the dial moves that point around the centre (16:10, as the window usually is).
            auto l = themeJson::clone (tm.valueAt ("background/lights"));
            auto* list = l.getArray();
            juce::var* light = nullptr;
            if (list != nullptr && tm.valueAt ("background/kind") == "freeform")
                for (auto& p : *list)
                    if ((bool) p["light"])
                        light = &p;
            if (light == nullptr)
            {
                tm.edit ("light/angle", v);
                return;
            }
            const auto a = juce::degreesToRadians ((double) v);
            const auto dx = (numberOr ((*light)["x"], 0.5) - 0.5) * 1.6, dy = numberOr ((*light)["y"], 0.5) - 0.5;
            const auto d = std::max (0.2, std::hypot (dx, dy));
            light->getDynamicObject()->setProperty ("x", std::round (juce::jlimit (0.0, 1.0, 0.5 + d * std::sin (a) / 1.6) * 1000) / 1000);
            light->getDynamicObject()->setProperty ("y", std::round (juce::jlimit (0.0, 1.0, 0.5 - d * std::cos (a)) * 1000) / 1000);
            tm.edit ("background/lights", l);
        }));
    s.hint ([window]
    {
        for (const auto& l : window().background.lights)
            if (l.isLight && window().background.kind == Background::Kind::freeform)
                return juce::String ("The light follows the freeform point marked as the light. Turning this moves that point around the centre.");
        return juce::String ("Sets which side edge light, shadows and shading come from. Mark a freeform background point as the light to link them.");
    });

    s.section ("Detail");
    s.row ("Detail", std::make_unique<Choice> (tm, Options { { 0, "Bare" }, { 1, "Clean" }, { 2, "Normal" }, { 3, "Detailed" }, { 4, "Cockpit" } },
                                               at (tm, "adjust/detail", 2), to (tm, "adjust/detail")));
    s.hint ("How many lines the window draws: from a clean floating void to a cockpit of grids and ticks. Each kind below follows it, or "
            "takes its own.");
    s.row ("Track grid", std::make_unique<Choice> (tm, Options { { {}, "Follow" }, { 0, "None" }, { 1, "Bars" }, { 2, "Beats" }, { 3, "1/8" }, { 4, "1/16" } },
                                                   at (tm, "parts/grid/lines"), to (tm, "parts/grid/lines")));
    s.row ("Meter ticks", std::make_unique<Choice> (tm, Options { { {}, "Follow" }, { 0, "None" }, { 4, "4" }, { 6, "6" }, { 12, "12" }, { 24, "24" } },
                                                    at (tm, "parts/meter/ticks"), to (tm, "parts/meter/ticks")));
    s.row ("Screen grid", std::make_unique<Choice> (tm, Options { { {}, "Follow" }, { 0, "None" }, { 2, "2" }, { 4, "4" }, { 8, "8" }, { 12, "12" } },
                                                    at (tm, "parts/screen/grid"), to (tm, "parts/screen/grid")));
    s.row ("List dividers", std::make_unique<Choice> (tm, Options { { {}, "Follow" }, { false, "Off" }, { true, "On" } },
                                                      at (tm, "parts/list/dividers"), to (tm, "parts/list/dividers")));

    s.section ("Icons");
    s.row ("Track buttons", std::make_unique<Choice> (tm, Options { { false, "Icons" }, { true, "Letters" } }, at (tm, "parts/icon/letters", false), to (tm, "parts/icon/letters")));
    s.row ("Line weight", std::make_unique<Number> (tm, 0.5, 4, 0.25, [] (double v) { return juce::String (v, 2); }, at (tm, "parts/icon/weight", 1.5), to (tm, "parts/icon/weight")));
    s.row ("Fold mark", std::make_unique<Choice> (tm, Options { { "triangle", "Triangle" }, { "chevron", "Chevron" } }, at (tm, "parts/icon/fold", "triangle"), to (tm, "parts/icon/fold")));
    s.row ("Fold mark size", std::make_unique<Number> (tm, 0.5, 2, 0.1, percent, at (tm, "parts/icon/foldSize", 1.0), to (tm, "parts/icon/foldSize")));
    s.hint ("A theme file can draw any icon its own way, under \"icons\": " + iconNames().joinIntoString (", ") + ".");

    s.section ("Type & density");
    s.row ("Text size", std::make_unique<Number> (tm, 0.6, 1.8, 0.05, percent, at (tm, "adjust/text", 1.0), to (tm, "adjust/text")));
    s.hint ("Text size scales everything. Each kind of text below has its own font and size on top. Headings are panel, device and track "
            "names; Numbers are the clock, tempo, ruler and readouts.");
    const std::pair<const char*, const char*> slots[] { { "ui", "Main text" }, { "head", "Headings" }, { "list", "Lists and files" },
                                                        { "num", "Numbers" }, { "button", "Buttons and tabs" } };
    for (const auto& [slot, label] : slots)
    {
        const auto key = juce::String (slot);
        s.row (label, std::make_unique<FontPick> (tm, key, [window, key]
        {
            const auto& f = window().type.fonts;
            return key == "ui" ? f.ui : key == "head" ? f.head : key == "list" ? f.list : key == "num" ? f.readout : f.button;
        }));
    }
    s.row ("Density", std::make_unique<Choice> (tm, Options { { 0.8, "Compact" }, { 1.0, "Normal" }, { 1.2, "Roomy" } },
                                                at (tm, "adjust/space", 1.0), to (tm, "adjust/space")));
    s.hint ("Fonts from Google aren't downloaded yet: install one in Windows, or use Load a font file.");

    s.section ("Effects");
    s.hint ("To give one panel its own effects, right-click it and choose Style.");
    effectsBlock (s, tm, "post", std::nullopt, nullptr);
    for (auto z : themedZones)
    {
        const auto path = juce::String ("zones/") + zoneKey (z) + "/post";
        s.when ([&tm, path] { return tm.valueAt (path).getDynamicObject() != nullptr; });
        s.row (zoneLabel (z), std::make_unique<Actions> (tm, std::vector<std::pair<juce::String, std::function<void()>>> {
            { "Same as window", [&tm, path] { tm.themeValueAt (path).getDynamicObject() != nullptr ? tm.edit (path, {}) : tm.clear (path); } } }));
    }
    s.when (nullptr);

    s.section ("Cost and readability");
    s.row ("", std::make_unique<Report> (tm));

    settingsView.setViewedComponent (settings.get(), false);
}

void AppearancePage::buildStyle()
{
    outlineTier (-1);
    styleView.setViewedComponent (nullptr);   // before the old sheet goes
    style = std::make_unique<Sheet> (themes);
    auto& s = *style;
    auto& tm = themes;
    using Options = Choice::Options;

    if (target.tiers.empty())
    {
        s.section ("Style");
        s.hint ("Right-click anything in the window (a panel, a card, a knob, a track, a clip, a meter, the playhead) and choose Style. "
                "Then pick the tiers above it to style what it sits in.");
        styleView.setViewedComponent (style.get(), false);
        return;
    }

    const auto& tier = target.tiers[target.selected];
    const auto zone = tier.zone;
    const auto z = juce::String (zoneKey (zone));

    // The tiers, widest first: hover one to outline it in the window, click one to edit it.
    struct Tiers final : public Control
    {
        Tiers (ThemeManager& t, AppearancePage& p) : Control (t), page (p)
        {
            for (size_t i = 0; i < page.target.tiers.size(); ++i)
            {
                auto* b = buttons.add (new Press ((i > 0 ? juce::String (juce::CharPointer_UTF8 ("\xe2\x80\xba ")) : juce::String()) + page.target.tiers[i].label));
                b->setToggleState (i == page.target.selected, juce::dontSendNotification);
                b->onClick = [this, i]
                {
                    juce::Component::SafePointer<AppearancePage> pg (&page);
                    juce::MessageManager::callAsync ([pg, i]   // not while this button is still in its click
                    {
                        if (pg == nullptr)
                            return;
                        pg->target.selected = i;
                        pg->buildStyle();
                        pg->refresh();
                    });
                };
                b->addMouseListener (this, false);
                addAndMakeVisible (b);
            }
        }
        void refresh() override {}
        void resized() override
        {
            auto area = getLocalBounds();
            const auto& t = theme();
            for (auto* b : buttons)
            {
                const auto w = ThemeText::fitWidth (t, TextStyle::button, b->getButtonText());
                b->setBounds (area.removeFromLeft (w).withHeight (t.size.row));
                area.removeFromLeft (t.space.xs);
            }
        }
        void mouseEnter (const juce::MouseEvent& e) override { page.outlineTier (buttons.indexOf (dynamic_cast<Press*> (e.eventComponent))); }
        void mouseExit (const juce::MouseEvent&) override    { page.outlineTier (-1); }

        AppearancePage& page;
        juce::OwnedArray<Press> buttons;
    };

    s.section ("Tiers");
    s.row ("", std::make_unique<Tiers> (tm, *this));
    s.hint ("Tiers, widest first: Everything (every surface at once), the panel, then each kind of thing in it. An edit applies to every "
            "element of that kind; Where narrows it to this panel.");

    if (tier.kind == StyleTier::Kind::panel)
    {
        s.section (zoneLabel (zone) + " panel");
        s.row ("Look", std::make_unique<Choice> (tm, Options { { {}, "Same" }, { "flat", "Flat" }, { "outline", "Outline" }, { "soft", "Soft" },
                                                               { "glass", "Glass" }, { "hardware", "Hardware" }, { "pixel", "Pixel" }, { "screen", "Screen" } },
                                                 at (tm, "zones/" + z + "/adjust/look"), to (tm, "zones/" + z + "/adjust/look")));
        s.row ("Accent", std::make_unique<ColourField> (tm, Options { { {}, "Theme" } }, at (tm, "zones/" + z + "/palette/accent"),
                                                        to (tm, "zones/" + z + "/palette/accent")));
        const auto path = "zones/" + z + "/post";
        const auto own = [&tm, path] { return tm.valueAt (path).getDynamicObject() != nullptr; };
        s.row ("Own effects", std::make_unique<Switch> (tm, [own] { return juce::var (own()); }, [&tm, path] (const juce::var& v)
        {
            if ((bool) v)
            {
                auto copy = themeJson::clone (tm.valueAt ("post"));
                tm.edit (path, copy.getDynamicObject() != nullptr ? copy : juce::var (new juce::DynamicObject()));
            }
            else if (tm.themeValueAt (path).getDynamicObject() != nullptr)
                tm.edit (path, {});   // null: same as the window, over the preset's own
            else
                tm.clear (path);
        }));
        effectsBlock (s, tm, path, zone, own);
        s.when (nullptr);
    }

    if (tier.kind == StyleTier::Kind::everything)
    {
        s.section ("Every surface");
        s.hint ("Sets the same value on every surface kind (panels, cards, buttons, fields, knobs, screens) at once. Refine any of them "
                "afterwards at its own tier.");
    }
    else
        s.section (tier.kind == StyleTier::Kind::panel ? juce::String ("Panel surface") : tier.label);

    s.row ("Where", std::make_unique<Choice> (tm, Options { { false, tier.kind == StyleTier::Kind::panel ? "Every panel" : "Whole window" },
                                                            { true, tier.kind == StyleTier::Kind::panel ? "Only this one" : "Only in " + zoneLabel (zone) } },
        [this] { return juce::var (onlyHere); },
        [this] (const juce::var& v)
        {
            onlyHere = (bool) v;
            juce::Component::SafePointer<AppearancePage> pg (this);
            juce::MessageManager::callAsync ([pg] { if (pg != nullptr) { pg->buildStyle(); pg->refresh(); } });
        }));

    const auto prefix = onlyHere ? "zones/" + z + "/" : juce::String();
    if (tier.kind == StyleTier::Kind::part)
        partBlock (s, tm, tier.part, prefix + "parts/" + tier.part, "parts/" + tier.part);
    else
    {
        std::vector<juce::String> paths;
        const auto roles = tier.kind == StyleTier::Kind::everything ? std::vector<MaterialRole> (materialRoles.begin(), materialRoles.end())
                         : std::vector<MaterialRole> { tier.kind == StyleTier::Kind::panel ? MaterialRole::panel : tier.role };
        for (auto r : roles)
            paths.push_back (prefix + "materials/" + roleKey (r));
        materialBlock (s, tm, paths, juce::String ("materials/") + roleKey (roles.front()));
    }

    styleView.setViewedComponent (style.get(), false);
}

void AppearancePage::outlineTier (int index)
{
    outline.reset();
    if (index < 0 || (size_t) index >= target.tiers.size())
        return;
    auto* c = target.tiers[(size_t) index].component.getComponent();
    if (target.tiers[(size_t) index].kind == StyleTier::Kind::everything && c == nullptr && target.tiers.size() > 1)
        c = target.tiers[1].component.getComponent();
    if (c == nullptr)
        return;
    auto* top = c->getTopLevelComponent();
    if (target.tiers[(size_t) index].kind == StyleTier::Kind::everything)
        c = top;

    // Drawn over the thing in its own window, never catching the mouse.
    struct Outline final : public juce::Component
    {
        void paint (juce::Graphics& g) override
        {
            const auto& t = ThemeLookAndFeel::theme (*this);
            g.setColour (t.roles.accent);
            g.drawRect (getLocalBounds(), 2 * t.line);
        }
    };
    outline = std::make_unique<Outline>();
    outline->setInterceptsMouseClicks (false, false);
    top->addAndMakeVisible (*outline);
    outline->setBounds (top->getLocalArea (c, c->getLocalBounds()));
    outline->toFront (false);
}
} // namespace wwd
