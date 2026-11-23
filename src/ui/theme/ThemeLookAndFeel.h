#pragma once

#include "Theme.h"

namespace wwd
{
/** JUCE's default LookAndFeel for the whole app: every colour ID, font and draw call comes from the current Theme,
    so stock widgets (including the audio device selector) need no per-component code. */
class ThemeLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    /** Sets every colour ID from the tokens and keeps the theme for the draw calls. */
    void apply (const Theme&);
    const Theme& getTheme() const { return current; }

    /** The theme of a component's LookAndFeel. Layout code reads sizes and fonts from it. */
    static const Theme& theme (const juce::Component&);

    /** Picks the font of a Label, TextButton or Slider text box. Components default to TextStyle::body. */
    static void setTextStyle (juce::Component&, TextStyle);

    enum class Edge { raised, inset };

    /** Fills `area` (local to `component`) with a surface: its gradient, the inner top and bottom lines, and a 1 px
        outline unless `outline` is transparent. Lines snap to whole physical pixels. */
    static void drawSurface (juce::Graphics&, const juce::Component&, const Theme&, juce::Rectangle<float> area,
                             const Surface&, Edge, float radius, juce::Colour outline);

    /** A `line`-thick divider along one side of `area`, snapped to physical pixels. */
    static void drawDivider (juce::Graphics&, const juce::Component&, const Theme&, juce::Rectangle<float> area, bool top);

    /** Stock JUCE widgets that ask for the default font get the theme's ui font. */
    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;

    // Buttons
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawTickBox (juce::Graphics&, juce::Component&, float x, float y, float w, float h,
                      bool ticked, bool enabled, bool highlighted, bool down) override;

    // Combo boxes, labels, text editors
    void drawComboBox (juce::Graphics&, int width, int height, bool down, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getLabelFont (juce::Label&) override;
    void fillTextEditorBackground (juce::Graphics&, int width, int height, juce::TextEditor&) override;
    void drawTextEditorOutline (juce::Graphics&, int width, int height, juce::TextEditor&) override;

    // Sliders and meters
    void drawLinearSlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos, float minSliderPos,
                           float maxSliderPos, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float startAngle, float endAngle, juce::Slider&) override;
    int getSliderThumbRadius (juce::Slider&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
    void drawLevelMeter (juce::Graphics&, int width, int height, float level) override;

    // Menus
    void drawPopupMenuBackground (juce::Graphics&, int width, int height) override;
    void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                            bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                            const juce::String& shortcutKeyText, const juce::Drawable* icon,
                            const juce::Colour* textColour) override;
    void getIdealPopupMenuItemSize (const juce::String& text, bool isSeparator, int standardMenuItemHeight,
                                    int& idealWidth, int& idealHeight) override;
    juce::Font getPopupMenuFont() override;
    void drawMenuBarBackground (juce::Graphics&, int width, int height, bool isMouseOverBar, juce::MenuBarComponent&) override;
    void drawMenuBarItem (juce::Graphics&, int width, int height, int itemIndex, const juce::String& itemText,
                          bool isMouseOverItem, bool isMenuOpen, bool isMouseOverBar, juce::MenuBarComponent&) override;
    juce::Font getMenuBarFont (juce::MenuBarComponent&, int itemIndex, const juce::String& itemText) override;
    int getDefaultMenuBarHeight() override;

    // Scrollbars and tooltips
    int getDefaultScrollbarWidth() override;
    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int width, int height, bool isScrollbarVertical,
                        int thumbStartPosition, int thumbSize, bool isMouseOver, bool isMouseDown) override;
    juce::Rectangle<int> getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos,
                                           juce::Rectangle<int> parentArea) override;
    void drawTooltip (juce::Graphics&, const juce::String& text, int width, int height) override;

private:
    Theme current;

    juce::Font fontFor (const juce::Component&) const;
    void drawChevron (juce::Graphics&, juce::Rectangle<float> area, bool pointsRight) const;
};
} // namespace wwd
