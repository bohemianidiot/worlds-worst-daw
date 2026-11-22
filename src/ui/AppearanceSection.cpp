#include "AppearanceSection.h"

namespace wwd
{
namespace
{
constexpr int scalePercents[] = { 75, 90, 100, 110, 125, 150, 175, 200 };
const juce::String themeDefault { "Theme default" };
} // namespace

AppearanceSection::AppearanceSection (ThemeManager& tm) : themeManager (tm)
{
    themeCaption.setText ("Theme", juce::dontSendNotification);
    scaleCaption.setText ("UI scale", juce::dontSendNotification);
    fontCaption.setText ("Font", juce::dontSendNotification);

    for (auto* caption : { &themeCaption, &scaleCaption, &fontCaption })
        ThemeLookAndFeel::setTextStyle (*caption, TextStyle::label);

    for (auto percent : scalePercents)
        scale.addItem (juce::String (percent) + "%", percent);   // item ID = percent

    theme.onChange = [this]
    {
        themeManager.selectTheme (theme.getText());
    };

    scale.onChange = [this]
    {
        themeManager.setUiScale ((float) scale.getSelectedId() / 100.0f);
    };

    font.onChange = [this]
    {
        themeManager.setFontChoice (font.getSelectedItemIndex() == 0 ? juce::String ("theme") : font.getText());
    };

    duplicate.onClick = [this]
    {
        themeManager.duplicateTheme();
        refresh();
    };

    openFolder.onClick = [this]
    {
        const auto folder = themeManager.getThemesFolder();
        folder.createDirectory();
        folder.startAsProcess();   // opens it in Explorer
    };

    for (auto* c : std::initializer_list<juce::Component*> { &themeCaption, &scaleCaption, &fontCaption, &theme,
                                                             &scale, &font, &duplicate, &openFolder })
        addAndMakeVisible (c);

    refresh();
    lookAndFeelChanged();
}

void AppearanceSection::refresh()
{
    theme.clear (juce::dontSendNotification);
    theme.addItemList (themeManager.themeNames(), 1);
    theme.setText (themeManager.getSelectedTheme(), juce::dontSendNotification);

    const auto percent = juce::roundToInt (themeManager.getUiScale() * 100.0f);
    scale.setSelectedId (percent, juce::dontSendNotification);
    if (scale.getSelectedId() == 0)   // a value typed into the settings file
        scale.setText (juce::String (percent) + "%", juce::dontSendNotification);

    // The bundled fonts plus Segoe UI, and any other installed font typed into the settings file.
    auto fontNames = fonts::bundledNames();
    fontNames.add ("Segoe UI");
    const auto choice = themeManager.getFontChoice();
    if (choice != "theme")
        fontNames.addIfNotAlreadyThere (choice);

    font.clear (juce::dontSendNotification);
    font.addItem (themeDefault, 1);
    font.addItemList (fontNames, 2);
    font.setText (choice == "theme" ? themeDefault : choice, juce::dontSendNotification);
}

void AppearanceSection::resized()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto area = getLocalBounds();
    const auto row = [&]
    {
        auto r = area.removeFromTop (t.size.row);
        area.removeFromTop (t.space.s);
        return r;
    };

    for (auto [caption, box] : { std::pair { &themeCaption, &theme }, { &scaleCaption, &scale }, { &fontCaption, &font } })
    {
        auto r = row();
        caption->setBounds (r.removeFromLeft (t.size.caption));
        box->setBounds (r);
    }

    auto buttons = row().withTrimmedLeft (t.size.caption);
    for (auto* button : { &duplicate, &openFolder })
    {
        const auto width = juce::GlyphArrangement::getStringWidthInt (t.font (TextStyle::body), button->getButtonText());
        button->setBounds (buttons.removeFromLeft (width + 2 * t.space.l));
        buttons.removeFromLeft (t.space.s);
    }
}

void AppearanceSection::lookAndFeelChanged()
{
    for (auto* caption : { &themeCaption, &scaleCaption, &fontCaption })
        caption->setColour (juce::Label::textColourId, ThemeLookAndFeel::theme (*this).roles.textMuted);
    resized();
}
} // namespace wwd
