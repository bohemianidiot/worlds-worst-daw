#pragma once

#include "theme/ThemeManager.h"

namespace wwd
{
/** Settings → Appearance: theme, UI scale, font, Duplicate theme and Open themes folder. */
class AppearanceSection final : public juce::Component
{
public:
    explicit AppearanceSection (ThemeManager&);

    /** Re-reads the theme list and the current choices (the themes folder may have changed). */
    void refresh();

    static constexpr int numRows = 4;   // theme, UI scale, font, buttons; space.s between rows

    void resized() override;
    void lookAndFeelChanged() override;

private:
    ThemeManager& themeManager;
    juce::Label themeCaption, scaleCaption, fontCaption;
    juce::ComboBox theme, scale, font;
    juce::TextButton duplicate { "Duplicate theme" }, openFolder { "Open themes folder" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AppearanceSection)
};
} // namespace wwd
