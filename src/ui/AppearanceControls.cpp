#include "AppearanceControls.h"
#include "theme/ThemeText.h"
#include "Panel.h"
#include "ColourPicker.h"

namespace wwd::appearance
{
//==============================================================================
Setting::Setting (ThemeManager& tm, Get g, Set s) : themes (tm), getter (std::move (g)), setter (std::move (s)) {}

void Setting::run (const juce::var& v, bool dry)
{
    ThemeManager::Recording r;
    r.dry = dry;
    themes.setRecording (&r);
    setter (v);
    themes.setRecording (nullptr);
    paths.insert (r.paths.begin(), r.paths.end());
}

void Setting::set (const juce::var& v)
{
    const auto now = juce::Time::getMillisecondCounterHiRes();
    if (now - last > 700.0)
    {
        history.push_back (themeJson::clone (get()));
        if (history.size() > 20)
            history.erase (history.begin());
    }
    last = now;
    run (v, false);
}

void Setting::undo()
{
    if (history.empty())
        return;
    const auto v = history.back();
    history.pop_back();
    last = 0;
    run (v, false);
}

void Setting::reset()
{
    run (get(), true);   // learn this setting's lines without writing
    history.push_back (themeJson::clone (get()));
    for (const auto& path : paths)
        themes.clear (path);
}

//==============================================================================
std::vector<Setting*> Control::settings()
{
    std::vector<Setting*> out;
    for (auto& s : owned)
        out.push_back (s.get());
    for (auto* child : getChildren())   // a control made of controls (a font and its size)
        if (auto* c = dynamic_cast<Control*> (child))
            for (auto* s : c->settings())
                out.push_back (s);
    return out;
}

int Control::heightFor (int) const { return theme().size.row; }

Setting& Control::setting (Setting::Get g, Setting::Set s)
{
    owned.push_back (std::make_unique<Setting> (themes, std::move (g), std::move (s)));
    return *owned.back();
}

const Theme& Control::theme() const { return ThemeLookAndFeel::theme (*this); }

//==============================================================================
namespace
{
/** Buttons in rows, each as wide as its text, wrapping to the width in balanced rows (never one orphan). */
std::vector<juce::Rectangle<int>> flow (const juce::OwnedArray<Press>& buttons, const Theme& t, int width)
{
    std::vector<int> widths;
    for (auto* b : buttons)
        widths.push_back (ThemeText::fitWidth (t, TextStyle::button, b->getButtonText()));

    std::vector<juce::Rectangle<int>> out;
    size_t i = 0;
    int y = 0;
    for (auto count : balancedRows (widths, width, t.space.xs))
    {
        for (int x = 0, k = 0; k < count; ++k, ++i)
        {
            out.push_back ({ x, y, widths[i], t.size.row });
            x += widths[i] + t.space.xs;
        }
        y += t.size.row + t.space.xs;
    }
    return out;
}

int flowHeight (const std::vector<juce::Rectangle<int>>& r, const Theme& t)
{
    return r.empty() ? t.size.row : r.back().getBottom();
}
} // namespace

Choice::Choice (ThemeManager& tm, Options o, Setting::Get g, Setting::Set s)
    : Control (tm), options (std::move (o)), value (setting (std::move (g), std::move (s)))
{
    for (const auto& [v, label] : options)
    {
        auto* b = buttons.add (new Press (label));
        b->onClick = [this, v = v] { value.set (v); };
        addAndMakeVisible (b);
    }
}

std::vector<juce::Rectangle<int>> Choice::place (int width) const { return flow (buttons, theme(), width); }
int Choice::heightFor (int width) const { return flowHeight (place (width), theme()); }

void Choice::resized()
{
    const auto r = place (getWidth());
    for (int i = 0; i < buttons.size(); ++i)
        buttons[i]->setBounds (r[(size_t) i]);
}

void Choice::refresh()
{
    const auto now = value.get();
    for (size_t i = 0; i < options.size(); ++i)
        buttons[(int) i]->setToggleState (themeJson::same (options[i].first, now)
                                          || (options[i].first.isVoid() && now.isVoid()), juce::dontSendNotification);
}

//==============================================================================
Chips::Chips (ThemeManager& tm, Choice::Options o, Setting::Get g, Setting::Set s)
    : Control (tm), options (std::move (o)), value (setting (std::move (g), std::move (s)))
{
    for (const auto& [key, label] : options)
    {
        auto* b = buttons.add (new Press (label));
        b->onClick = [this, key = key]
        {
            juce::Array<juce::var> on;
            bool had = false;
            if (const auto* a = value.get().getArray())
                for (const auto& k : *a)
                {
                    if (k == key)
                        had = true;
                    else
                        on.add (k);
                }
            if (! had)
                on.add (key);
            value.set (on);
        };
        addAndMakeVisible (b);
    }
}

std::vector<juce::Rectangle<int>> Chips::place (int width) const { return flow (buttons, theme(), width); }
int Chips::heightFor (int width) const { return flowHeight (place (width), theme()); }

void Chips::resized()
{
    const auto r = place (getWidth());
    for (int i = 0; i < buttons.size(); ++i)
        buttons[i]->setBounds (r[(size_t) i]);
}

void Chips::refresh()
{
    const auto now = value.get();
    for (size_t i = 0; i < options.size(); ++i)
        buttons[(int) i]->setToggleState (now.getArray() != nullptr && now.getArray()->contains (options[i].first),
                                          juce::dontSendNotification);
}

//==============================================================================
Number::Number (ThemeManager& tm, double lo, double hi, double st, std::function<juce::String (double)> f,
                Setting::Get g, Setting::Set s)
    : Control (tm), min (lo), max (hi), step (st), format (std::move (f)), value (setting (std::move (g), std::move (s)))
{
}

juce::Rectangle<float> Number::track() const
{
    const auto& t = theme();
    auto area = getLocalBounds().toFloat();
    area.removeFromRight ((float) t.size.caption * 0.55f);
    return area.withSizeKeepingCentre (area.getWidth() - (float) t.size.sliderThumb, (float) t.size.sliderTrack);
}

void Number::refresh()
{
    shown = numberOr (value.get(), min);
    repaint();
}

void Number::paint (juce::Graphics& g)
{
    const auto& t = theme();
    const auto r = track();
    const auto at = (float) juce::jlimit (0.0, 1.0, (shown - min) / (max - min));
    paintMaterial (g, r, t.material (MaterialRole::inset), { t, this });
    g.setColour (t.roles.accent);
    g.fillRoundedRectangle (r.withWidth (r.getWidth() * at).reduced ((float) t.line), r.getHeight() / 2);
    const auto thumb = juce::Rectangle<float> ((float) t.size.sliderThumb, (float) t.size.sliderThumb).withCentre ({ r.getX() + r.getWidth() * at, r.getCentreY() });
    auto knob = t.material (MaterialRole::knob);
    knob.radius = 999.0f;
    paintMaterial (g, thumb, knob, { t, this });

    g.setColour (t.roles.textMuted);
    ThemeText::draw (g, t, TextStyle::readout, format (shown), getLocalBounds().removeFromRight (juce::roundToInt ((float) t.size.caption * 0.5f)).toFloat(),
                     juce::Justification::centredRight);
}

void Number::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu())
        mouseDrag (e);
}

void Number::mouseDrag (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        return;
    const auto r = track();
    const auto at = juce::jlimit (0.0, 1.0, (double) (e.position.x - r.getX()) / (double) r.getWidth());
    auto v = min + at * (max - min);
    v = std::round (v / step) * step;
    v = std::round (v * 1000.0) / 1000.0;
    if (! juce::approximatelyEqual (v, numberOr (value.get(), min)))
    {
        value.set (step >= 1.0 ? juce::var ((int) v) : juce::var (v));
        shown = v;
        repaint();
    }
}

//==============================================================================
Switch::Switch (ThemeManager& tm, Setting::Get g, Setting::Set s) : Control (tm), value (setting (std::move (g), std::move (s)))
{
    button.onClick = [this] { value.set (button.getToggleState()); };
    addAndMakeVisible (button);
}

void Switch::refresh()
{
    const auto v = value.get();
    button.setToggleState (v.isBool() ? (bool) v : (v.isInt() || v.isDouble()) ? (double) v != 0.0 : false, juce::dontSendNotification);
}

//==============================================================================
ColourField::ColourField (ThemeManager& tm, Choice::Options e, Setting::Get g, Setting::Set s)
    : Control (tm), value (setting (std::move (g), std::move (s))), extraValues (std::move (e))
{
    swatch.onClick = [this] { openColourPicker (themes, swatch, value.get(), [this] (const juce::var& v) { value.set (v); }); };
    addAndMakeVisible (swatch);
    ThemeLookAndFeel::setTextStyle (name, TextStyle::small);
    addAndMakeVisible (name);
    for (const auto& [v, label] : extraValues)
    {
        auto* b = extras.add (new Press (label));
        b->onClick = [this, v = v] { value.set (v); };
        addAndMakeVisible (b);
    }
}

void ColourField::resized()
{
    const auto& t = theme();
    auto area = getLocalBounds();
    swatch.setBounds (area.removeFromLeft (t.size.row * 2).withHeight (t.size.row));
    area.removeFromLeft (t.space.s);
    for (auto i = extras.size(); --i >= 0;)
    {
        const auto w = ThemeText::fitWidth (t, TextStyle::button, extras[i]->getButtonText());
        extras[i]->setBounds (area.removeFromRight (w).withHeight (t.size.row));
        area.removeFromRight (t.space.xs);
    }
    name.setBounds (area);
}

void ColourField::refresh()
{
    const auto v = value.get();
    name.setText (v.isVoid() ? juce::String ("From the theme") : v.isString() ? colourName (v.toString()) : juce::String ("Gradient"),
                  juce::dontSendNotification);
    name.setColour (juce::Label::textColourId, theme().roles.textMuted);
    repaint();
}

void ColourField::paint (juce::Graphics& g)
{
    const auto& t = theme();
    const auto r = swatch.getBounds().toFloat().reduced ((float) t.space.xxs);
    const auto v = value.get();
    if (v.isVoid() || v.toString() == "none")
        return;
    if (v.toString().startsWith ("ink"))
    {
        // Ink is light or dark by what it's on: half white, half black, on every theme.
        juce::Path half;
        half.addTriangle (r.getTopLeft(), r.getTopRight(), r.getBottomLeft());
        g.setColour (juce::Colours::black);
        g.fillRoundedRectangle (r, (float) t.radius.s);
        g.setColour (juce::Colours::white);
        g.fillPath (half);
        return;
    }
    g.setColour (colourOf (themes, v));
    g.fillRoundedRectangle (r, (float) t.radius.s);
}

//==============================================================================
Actions::Actions (ThemeManager& tm, std::vector<std::pair<juce::String, std::function<void()>>> list) : Control (tm)
{
    for (auto& [label, f] : list)
    {
        auto* b = buttons.add (new Press (label));
        b->onClick = f;
        addAndMakeVisible (b);
    }
}

void Actions::resized()
{
    const auto r = flow (buttons, theme(), getWidth());
    for (int i = 0; i < buttons.size(); ++i)
        buttons[i]->setBounds (r[(size_t) i]);
}

//==============================================================================
juce::Colour colourOf (const ThemeManager& tm, const juce::var& v)
{
    return colourValue (tm.getResolved().merged, v).value_or (juce::Colours::transparentBlack);
}

double numberOr (const juce::var& v, double fallback)
{
    return v.isInt() || v.isDouble() || v.isInt64() ? (double) v : v.isBool() ? ((bool) v ? 1.0 : 0.0) : fallback;
}

juce::String percent (double v) { return juce::String (juce::roundToInt (v * 100)) + "%"; }
juce::String pixels (double v)  { return juce::String (v, v == std::floor (v) ? 0 : 1) + " px"; }

void askForName (const juce::String& title, const juce::String& suggestion, std::function<void (juce::String)> then)
{
    auto* w = new juce::AlertWindow (title, {}, juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", suggestion);
    w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([w, then] (int result)
    {
        if (result == 1)
            then (w->getTextEditorContents ("name"));
    }), true);
}
} // namespace wwd::appearance
