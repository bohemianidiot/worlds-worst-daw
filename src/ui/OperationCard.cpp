#include "OperationCard.h"
#include "theme/ThemeLookAndFeel.h"
#include "theme/ThemeText.h"

namespace wwd
{
void OperationCard::show (const juce::String& title, std::vector<Amount> amounts, std::function<void (const std::vector<double>&)> onChange,
                          std::function<void (bool)> onClose, juce::Rectangle<int> screenArea)
{
    std::unique_ptr<OperationCard> card (new OperationCard (title, std::move (amounts), std::move (onChange), std::move (onClose)));
    juce::Component::SafePointer<OperationCard> safe (card.get());
    juce::CallOutBox::launchAsynchronously (std::move (card), screenArea, nullptr);
    juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->grabKeyboardFocus(); });   // for Enter and Esc
}

OperationCard::OperationCard (const juce::String& t, std::vector<Amount> a, std::function<void (const std::vector<double>&)> change,
                              std::function<void (bool)> closing)
    : title (t), amounts (std::move (a)), onChange (std::move (change)), onClose (std::move (closing))
{
    setWantsKeyboardFocus (true);
    for (const auto& amount : amounts)
    {
        auto* s = sliders.add (new juce::Slider (juce::Slider::LinearHorizontal, juce::Slider::NoTextBox));
        s->setRange (amount.min, amount.max, amount.step);
        s->setValue (amount.value, juce::dontSendNotification);
        s->setDoubleClickReturnValue (true, amount.value);
        s->setWantsKeyboardFocus (false);
        s->onValueChange = [this]
        {
            repaint();
            if (onChange)
                onChange (values());
        };
        addAndMakeVisible (s);
    }
    const auto& theme = ThemeLookAndFeel::theme (*this);
    setSize (theme.size.field * 2 + 2 * theme.space.m, theme.size.row + (int) amounts.size() * 2 * theme.size.row + 2 * theme.space.s);
}

OperationCard::~OperationCard()
{
    close (true);   // a click outside dismissed it: keep
}

std::vector<double> OperationCard::values() const
{
    std::vector<double> v;
    for (auto* s : sliders)
        v.push_back (s->getValue());
    return v;
}

void OperationCard::close (bool keep)
{
    if (closed)
        return;
    closed = true;
    if (onClose)
        onClose (keep);
}

bool OperationCard::keyPressed (const juce::KeyPress& key)
{
    if (key != juce::KeyPress::escapeKey && key != juce::KeyPress::returnKey)
        return false;
    close (key == juce::KeyPress::returnKey);
    if (auto* box = findParentComponentOfClass<juce::CallOutBox>())
        box->dismiss();
    return true;
}

void OperationCard::resized()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto area = getLocalBounds().reduced (t.space.m, t.space.s);
    area.removeFromTop (t.size.row);   // the title
    for (auto* s : sliders)
    {
        area.removeFromTop (t.size.row);   // its name and value
        s->setBounds (area.removeFromTop (t.size.row));
    }
}

void OperationCard::paint (juce::Graphics& g)
{
    // The popover draws the card (plain, like a menu); this draws its words.
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto area = getLocalBounds().reduced (t.space.m, t.space.s).toFloat();
    g.setColour (t.roles.textPrimary);
    ThemeText::draw (g, t, TextStyle::label, title, area.removeFromTop ((float) t.size.row), juce::Justification::centredLeft);
    for (size_t i = 0; i < amounts.size(); ++i)
    {
        const auto row = area.removeFromTop ((float) t.size.row);
        const auto value = sliders[(int) i]->getValue();
        g.setColour (t.roles.textMuted);
        ThemeText::draw (g, t, TextStyle::body, amounts[i].name, row, juce::Justification::centredLeft);
        g.setColour (t.roles.textPrimary);
        ThemeText::draw (g, t, TextStyle::readout, amounts[i].text ? amounts[i].text (value) : juce::String (value), row, juce::Justification::centredRight);
        area.removeFromTop ((float) t.size.row);
    }
}
} // namespace wwd
