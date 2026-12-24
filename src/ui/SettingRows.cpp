#include "SettingRows.h"
#include "Panel.h"
#include "theme/ThemeLookAndFeel.h"
#include "theme/ThemeText.h"

namespace wwd
{
namespace
{
constexpr const char* changedElement = "settings/changed";

/** A control whose right-click is its row's menu, never a change. */
template <typename Base>
struct LeftClicks final : Base
{
    using Base::Base;
    void mouseDown (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) Base::mouseDown (e); }
    void mouseDrag (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) Base::mouseDrag (e); }
    void mouseUp (const juce::MouseEvent& e) override   { if (! e.mods.isPopupMenu()) Base::mouseUp (e); }
};
} // namespace

int settingsCardPadding (const Theme& t)
{
    return std::max (t.space.m, Panel::insetsFor (t, t.material (MaterialRole::card, "settings/section")));
}

void paintSettingsCard (juce::Graphics& g, juce::Component& c, juce::Rectangle<int> content)
{
    const auto& t = ThemeLookAndFeel::theme (c);
    paintMaterial (g, content.expanded (settingsCardPadding (t)).toFloat(), t.material (MaterialRole::card, "settings/section"), { t, &c });
}

class SettingRows::Row final : public juce::Component,
                               public DrawsElements
{
public:
    Row (AppPropertyStorage& s, const SettingInfo& i) : storage (s), info (i)
    {
        if (info.kind == SettingInfo::Kind::toggle)
        {
            auto button = std::make_unique<LeftClicks<juce::ToggleButton>>();
            button->onClick = [this, b = button.get()] { storage.setValue (info, b->getToggleState() ? 1.0 : 0.0); };
            show = [b = button.get()] (double v) { b->setToggleState (v > 0.5, juce::dontSendNotification); };
            control = std::move (button);
        }
        else if (! info.choices.empty())
        {
            auto box = std::make_unique<juce::ComboBox>();
            for (int n = 0; n < (int) info.choices.size(); ++n)
                box->addItem (juce::String::fromUTF8 (info.choices[(size_t) n].name), n + 1);
            box->onChange = [this, b = box.get()]
            {
                if (const auto n = b->getSelectedItemIndex(); n >= 0)
                    storage.setValue (info, info.kind == SettingInfo::Kind::list ? (double) n : info.choices[(size_t) n].value);
            };
            show = [this, b = box.get()] (double v)
            {
                b->setSelectedItemIndex (info.choiceOf (v), juce::dontSendNotification);
                b->setTextWhenNothingSelected (info.text (v));   // a number set by hand in the file
            };
            control = std::move (box);
        }
        else
        {
            auto slider = std::make_unique<LeftClicks<juce::Slider>> (juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
            slider->setRange (info.min, info.max, info.step);
            slider->setDoubleClickReturnValue (true, info.usual);
            slider->setScrollWheelEnabled (false);   // the wheel scrolls the page
            slider->textFromValueFunction = [this] (double v) { return info.text (v); };
            slider->valueFromTextFunction = [] (const juce::String& text) { return text.retainCharacters ("-.0123456789").getDoubleValue(); };
            slider->onValueChange = [this, b = slider.get()] { storage.setValue (info, b->getValue()); };
            show = [b = slider.get()] (double v) { b->setValue (v, juce::dontSendNotification); b->updateText(); };
            control = std::move (slider);
        }
        control->setTitle (info.name);
        reset.setTooltip ("Back to " + usual());
        reset.onClick = [this] { storage.reset (info); };
        addAndMakeVisible (*control);
        addChildComponent (reset);
        control->addMouseListener (this, true);
        refresh();
    }

    void refresh()
    {
        show (storage.value (info));
        const auto isOn = info.under == nullptr || storage.value (*info.under) > 0.5;
        control->setEnabled (isOn);
        reset.setVisible (storage.isChanged (info));
        repaint();
    }

    int heightFor (int width) const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        return t.size.row + (int) std::ceil (help (width).getHeight()) + 2 * t.space.s;
    }

    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        auto line = nameLine();
        if (auto* slider = dynamic_cast<juce::Slider*> (control.get()))
        {
            int widest = 0;
            for (const auto v : { info.min, info.max, info.usual })
                widest = std::max (widest, ThemeText::fitWidth (t, TextStyle::body, info.text (v)));
            slider->setTextBoxStyle (juce::Slider::TextBoxRight, false, widest, t.size.row);
        }
        control->setBounds (line.removeFromRight (info.kind == SettingInfo::Kind::toggle ? t.size.switchWidth : std::min (t.size.field * 2, line.getWidth() * 9 / 20)));
        line.removeFromRight (t.space.m);
        reset.setBounds (line.removeFromRight (ThemeText::fitWidth (t, TextStyle::body, reset.getButtonText())));
        name = line.withTrimmedRight (t.space.s);
    }

    void lookAndFeelChanged() override { resized(); }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        if (reset.isVisible())
        {
            const auto& look = t.partsOf (changedElement).selection;
            const auto colour = look.colour.value_or (t.roles.accent);
            const auto bar = mark().toFloat().withWidth ((float) t.space.xxs * std::max (1.0f, look.width));
            if (look.glow > 0.0f)
                paintGlow (g, bar, bar.getWidth() / 2, colour, look.glow);
            g.setColour (colour);
            g.fillRoundedRectangle (bar, bar.getWidth() / 2);
        }
        g.setColour (control->isEnabled() ? t.roles.textPrimary : t.roles.textDisabled);
        ThemeText::draw (g, t, TextStyle::body, info.name, (reset.isVisible() ? name : name.withRight (reset.getRight())).toFloat(), juce::Justification::centredLeft);
        help (getWidth()).draw (g, inside().withTrimmedTop (t.space.s + t.size.row).toFloat());
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (! e.mods.isPopupMenu() || e.eventComponent == &reset)
            return;
        juce::PopupMenu menu;
        menu.addItem ("Reset to " + usual(), storage.isChanged (info), false, [&s = storage, &i = info] { s.reset (i); });
        styleMenu::show (std::move (menu));
    }

    const char* elementAt (juce::Point<int> p) const override { return reset.isVisible() && p.x < inside().getX() ? changedElement : nullptr; }

private:
    AppPropertyStorage& storage;
    const SettingInfo& info;
    std::unique_ptr<juce::Component> control;
    std::function<void (double)> show;
    juce::TextButton reset { "Reset" };
    juce::Rectangle<int> name;

    /** Its default, as a sentence says it: a number by its value, a choice by its name. */
    juce::String usual() const { return info.text (info.usual); }

    juce::Rectangle<int> inside() const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        return getLocalBounds().withTrimmedLeft (t.space.m);
    }
    juce::Rectangle<int> mark() const { return getLocalBounds().reduced (0, ThemeLookAndFeel::theme (*this).space.s); }
    juce::Rectangle<int> nameLine() const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        return inside().withTrimmedTop (t.space.s).withHeight (t.size.row);
    }
    juce::TextLayout help (int width) const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        return ThemeText::wrapped (t, TextStyle::small, info.help, (float) std::max (1, width - t.space.m), t.roles.textMuted);
    }
};

//==============================================================================
SettingRows::SettingRows (AppPropertyStorage& storage, std::vector<const SettingInfo*> settings)
    : watcher (storage, [&settings]
               {
                   auto watched = settings;
                   for (const auto* s : settings)
                       if (s->under != nullptr)
                           watched.push_back (s->under);
                   return watched;
               }(), [this] { for (auto& row : rows) row->refresh(); })
{
    for (const auto* s : settings)
        addAndMakeVisible (*rows.emplace_back (std::make_unique<Row> (storage, *s)));
}

SettingRows::~SettingRows() = default;

int SettingRows::heightFor (int width) const
{
    int height = 0;
    for (const auto& row : rows)
        height += row->heightFor (width);
    return height;
}

void SettingRows::resized()
{
    int y = 0;
    for (auto& row : rows)
    {
        const auto height = row->heightFor (getWidth());
        row->setBounds (0, y, getWidth(), height);
        y += height;
    }
}
} // namespace wwd
