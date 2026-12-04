#include "ColourPicker.h"
#include "theme/ThemeText.h"
#include "AppearanceControls.h"

namespace wwd::appearance
{
juce::String hexString (juce::Colour c)
{
    return "#" + c.withAlpha ((juce::uint8) 255).toDisplayString (false).toUpperCase()
           + (c.getAlpha() < 255 ? juce::String::toHexString ((int) c.getAlpha()).paddedLeft ('0', 2).toUpperCase() : juce::String());
}

namespace
{
/** A run of colour squares: click picks, right-click removes (where allowed). */
class Swatches final : public juce::Component
{
public:
    struct Entry { juce::var value; juce::Colour colour; };

    std::vector<Entry> entries;
    std::function<void (const juce::var&)> onPick, onRemove;

    int heightFor (int width, const Theme& t) const
    {
        const auto cell = t.size.row;
        const auto perRow = std::max (1, (width + t.space.xs) / (cell + t.space.xs));
        return ((int) entries.size() + perRow - 1) / perRow * (cell + t.space.xs);
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        for (size_t i = 0; i < entries.size(); ++i)
        {
            const auto r = cellAt ((int) i).toFloat();
            g.setColour (t.roles.edge);
            g.fillRoundedRectangle (r, (float) t.radius.s);
            g.setColour (entries[i].colour);
            g.fillRoundedRectangle (r.reduced ((float) t.line), (float) t.radius.s);
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        for (size_t i = 0; i < entries.size(); ++i)
            if (cellAt ((int) i).contains (e.getPosition()))
            {
                if (e.mods.isPopupMenu())
                {
                    if (onRemove != nullptr)
                        onRemove (entries[i].value);
                }
                else if (onPick != nullptr)
                    onPick (entries[i].value);
                return;
            }
    }

private:
    juce::Rectangle<int> cellAt (int i) const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto cell = t.size.row;
        const auto perRow = std::max (1, (getWidth() + t.space.xs) / (cell + t.space.xs));
        return { (i % perRow) * (cell + t.space.xs), (i / perRow) * (cell + t.space.xs), cell, cell };
    }
};

class Picker final : public juce::Component,
                     private juce::ChangeListener
{
public:
    Picker (ThemeManager& tm, const juce::var& current, std::function<void (const juce::var&)> pick)
        : themes (tm), onPick (std::move (pick))
    {
        value = current.isString() && current.toString() != "none" && current.toString().isNotEmpty()
                    ? current : juce::var (hexString (themes.getTheme().roles.accent));
        start = value;

        hex.onReturnKey = hex.onFocusLost = [this]
        {
            auto v = hex.getText().trim();
            if (v.isEmpty())
                return;
            if (v.containsOnly ("0123456789abcdefABCDEF") && (v.length() == 6 || v.length() == 8))
                v = "#" + v.toUpperCase();
            if (! colourValue (themes.getResolved().merged, v).has_value())
            {
                sync();   // not a colour: back to the current one
                return;
            }
            choose (v);
        };
        wheel.onClick = [this] { openWheel(); };
        alpha.setRange (0, 100, 1);
        alpha.setSliderStyle (juce::Slider::LinearHorizontal);
        alpha.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        alpha.onValueChange = [this]
        {
            if (! juce::approximatelyEqual (alpha.getValue(), juce::roundToInt (colour().getFloatAlpha() * 100) * 1.0))
                choose (hexString (colour().withAlpha ((float) alpha.getValue() / 100.0f)));
        };
        alphaCaption.setText ("Opacity", juce::dontSendNotification);
        ThemeLookAndFeel::setTextStyle (alphaCaption, TextStyle::small);
        addSaved.onClick = [this]
        {
            auto& lib = themes.colourLibrary();
            lib.saved.addIfNotAlreadyThere (hexString (colour()));
            themes.saveColourLibrary();
            juce::Component::SafePointer<Picker> self (this);
            juce::MessageManager::callAsync ([self] { if (self != nullptr) self->build(); });   // not inside the swatch's own click
        };
        for (auto* c : std::initializer_list<juce::Component*> { &hex, &wheel, &alpha, &alphaCaption, &addSaved })
            addAndMakeVisible (c);
        build();
    }

    ~Picker() override
    {
        // Recent takes the colour you ended on, once: dragging through the wheel isn't fifty picks.
        if (! themeJson::same (value, start) && value.toString().startsWith ("#"))
        {
            auto& recent = themes.colourLibrary().recent;
            recent.removeString (value.toString());
            recent.insert (0, value.toString());
            recent.removeRange (12, recent.size());
            themes.saveColourLibrary();
        }
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        g.setColour (t.roles.edge);
        g.fillRoundedRectangle (big.toFloat(), (float) t.radius.s);
        g.setColour (colour());
        g.fillRoundedRectangle (big.toFloat().reduced ((float) t.line), (float) t.radius.s);
        g.setColour (t.roles.textMuted);
        for (const auto& [area, text] : headings)
            ThemeText::draw (g, t, TextStyle::label, text, area.toFloat(), juce::Justification::bottomLeft);
    }

    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        auto area = getLocalBounds().reduced (t.space.m);
        auto top = area.removeFromTop (t.size.row);
        big = top.removeFromLeft (t.size.row * 2);
        top.removeFromLeft (t.space.s);
        wheel.setBounds (top.removeFromRight (t.size.button * 2));
        top.removeFromRight (t.space.s);
        hex.setBounds (top);
        auto row = area.removeFromTop (t.size.row);
        alphaCaption.setBounds (row.removeFromLeft (t.size.caption / 2));
        alpha.setBounds (row);

        headings.clear();
        for (auto& [title, s] : groups)
        {
            auto head = area.removeFromTop (t.size.row - t.space.xs);
            if (s.get() == savedSwatches)
                addSaved.setBounds (head.removeFromRight (t.size.row));
            headings.push_back ({ head, title });
            s->setBounds (area.removeFromTop (s->heightFor (area.getWidth(), t)));
        }
    }

    int idealHeight() const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto w = width() - 2 * t.space.m;
        int h = 2 * t.space.m + 2 * t.size.row;
        for (const auto& [title, s] : groups)
            h += t.size.row - t.space.xs + s->heightFor (w, t);
        return h;
    }

    int width() const { return ThemeLookAndFeel::theme (*this).size.settingsWidth * 3 / 5; }

private:
    ThemeManager& themes;
    std::function<void (const juce::var&)> onPick;
    juce::var value, start;
    juce::TextEditor hex;
    Press wheel { juce::String (juce::CharPointer_UTF8 ("Wheel\xe2\x80\xa6")) }, addSaved { "+" };
    juce::Slider alpha;
    juce::Label alphaCaption;
    juce::Rectangle<int> big;
    std::vector<std::pair<juce::String, std::unique_ptr<Swatches>>> groups;
    std::vector<std::pair<juce::Rectangle<int>, juce::String>> headings;
    Swatches* savedSwatches = nullptr;

    juce::Colour colour() const { return colourOf (themes, value); }

    void choose (const juce::var& v)
    {
        value = v;
        onPick (v);
        sync();
    }

    void sync()
    {
        hex.setText (value.toString(), false);
        alpha.setValue (juce::roundToInt (colour().getFloatAlpha() * 100), juce::dontSendNotification);
        repaint();
    }

    Swatches& group (const juce::String& title)
    {
        groups.emplace_back (title, std::make_unique<Swatches>());
        auto& s = *groups.back().second;
        s.onPick = [this] (const juce::var& v) { choose (v); };
        addAndMakeVisible (s);
        return s;
    }

    void build()
    {
        groups.clear();
        const auto& merged = themes.getResolved().merged;
        auto& theirs = group ("Theme colours (follow the theme)");
        if (auto* palette = merged["palette"].getDynamicObject())
            for (const auto& p : palette->getProperties())
                theirs.entries.push_back ({ p.name.toString(), colourOf (themes, p.name.toString()) });

        auto& tracks = group ("Track colours");
        for (auto c : themes.getTheme().trackPalette)
            tracks.entries.push_back ({ hexString (c), c });

        const auto add = [&] (const juce::String& title, const juce::StringArray& list, bool always)
        {
            if (list.isEmpty() && ! always)
                return (Swatches*) nullptr;
            auto& s = group (title);
            for (const auto& c : list)
                s.entries.push_back ({ c, colourOf (themes, c) });
            return &s;
        };
        auto& lib = themes.colourLibrary();
        add ("Recent", lib.recent, false);
        savedSwatches = add ("Saved (right-click removes)", lib.saved, true);
        savedSwatches->onRemove = [this] (const juce::var& v)
        {
            themes.colourLibrary().saved.removeString (v.toString());
            themes.saveColourLibrary();
            juce::Component::SafePointer<Picker> self (this);
            juce::MessageManager::callAsync ([self] { if (self != nullptr) self->build(); });   // not inside the swatch's own click
        };
        for (const auto& g : lib.groups)
            add (g.name, g.colours, false);

        addSaved.toFront (false);
        setSize (width(), idealHeight());
        resized();
        sync();
    }

    void openWheel()
    {
        auto selector = std::make_unique<juce::ColourSelector> (juce::ColourSelector::showColourspace
                                                                | juce::ColourSelector::showSliders
                                                                | juce::ColourSelector::showAlphaChannel);
        selector->setCurrentColour (colour(), juce::dontSendNotification);
        selector->addChangeListener (this);
        const auto side = ThemeLookAndFeel::theme (*this).size.settingsWidth / 2;
        selector->setSize (side, side);
        juce::CallOutBox::launchAsynchronously (std::move (selector), wheel.getScreenBounds(), nullptr);
    }

    void changeListenerCallback (juce::ChangeBroadcaster* source) override
    {
        if (auto* s = dynamic_cast<juce::ColourSelector*> (source))
            choose (hexString (s->getCurrentColour()));
    }
};
} // namespace

void openColourPicker (ThemeManager& tm, juce::Component& anchor, const juce::var& current,
                       std::function<void (const juce::var&)> onPick)
{
    auto picker = std::make_unique<Picker> (tm, current, std::move (onPick));
    juce::CallOutBox::launchAsynchronously (std::move (picker), anchor.getScreenBounds(), nullptr);
}
} // namespace wwd::appearance
