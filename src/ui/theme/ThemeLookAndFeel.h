#pragma once

#include "Material.h"
#include "PostEffect.h"

namespace wwd
{
/** A text button with a named icon (Icons.h) before its text, in the text's colour. */
struct IconTextButton : juce::TextButton
{
    using TextButton::TextButton;
    juce::String icon;
};

/** JUCE's default LookAndFeel for the whole app, and one per zone (theme-engine.md "Per-zone themes in code"): every
    colour ID, font and draw call comes from that zone's Theme, and every surface is painted by paintMaterial, so stock
    widgets (including the audio device selector) need no per-component code. */
class ThemeLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    ThemeLookAndFeel();

    /** The window's LookAndFeel takes the window theme and hands each zone LookAndFeel its zone's theme. */
    void apply (const ResolvedTheme&);
    /** The Look panel's theme: Graphite without effects, in the theme's mode. */
    void applyPlain (const Theme& t) { plain->applyTheme (t); }
    const Theme& getTheme() const { return current; }

    /** The LookAndFeel for a zone (this one for Zone::window). */
    ThemeLookAndFeel& forZone (Zone);

    /** The window's LookAndFeel, the app's default (zones' are reached through it). */
    static ThemeLookAndFeel& window();

    /** The theme of a component's LookAndFeel. Layout code reads sizes and fonts from it. */
    static const Theme& theme (const juce::Component&);
    /** What a button's text and drawn icon are inked in, lit or not: the material's own text colour, else the button's. */
    static juce::Colour buttonInk (const juce::Button&, bool down = false);

    /** Makes a component a zone root: it and everything inside it draw with that zone's theme, and it wears the
        zone's whole-panel post effects. */
    static void setZone (juce::Component&, Zone);
    /** What this zone does to a whole panel's picture. */
    const PanelPostEffect& getPanelEffect() const { return panelEffect; }

    /** Puts each zone root at or under `c` in its zone's current whole-panel post effects (after a theme change). */
    static void updatePostEffects (juce::Component& c);

    /** Picks the font of a Label, TextButton or Slider text box. Components default to TextStyle::body. */
    static void setTextStyle (juce::Component&, TextStyle);

    /** Stock JUCE widgets that ask for the default font get the theme's ui font. */
    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;

    // Buttons
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    /** Resize edges (floats, pop-out windows) are invisible: the panel's own edge shows where they are. */
    void drawResizableFrame (juce::Graphics&, int, int, const juce::BorderSize<int>&) override {}
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawTickBox (juce::Graphics&, juce::Component&, float x, float y, float w, float h,
                      bool ticked, bool enabled, bool highlighted, bool down) override;

    // Combo boxes, labels, text editors
    void drawComboBox (juce::Graphics&, int width, int height, bool down, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getLabelFont (juce::Label&) override;
    void drawLabel (juce::Graphics&, juce::Label&) override;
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

    /** The pill of an on/off switch, at the left of `area` and halfway up it. `c`: what it's drawn on. */
    void drawSwitch (juce::Graphics&, juce::Component& c, juce::Rectangle<float> area, bool on) const;

    /** What a drag has come to ("2.0.000  50% speed"), beside the mouse and inside `within`: a tooltip's box, solid over anything. */
    static void drawReadout (juce::Graphics&, const Theme&, const juce::String&, juce::Point<int> mouse, juce::Rectangle<int> within);

    // Menus
    void drawPopupMenuBackground (juce::Graphics&, int width, int height) override;
    void drawCallOutBoxBackground (juce::CallOutBox&, juce::Graphics&, const juce::Path&, juce::Image&) override;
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
    int getMenuBarItemWidth (juce::MenuBarComponent&, int itemIndex, const juce::String& itemText) override;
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
    explicit ThemeLookAndFeel (Zone);

    Theme current;
    Zone zone = Zone::window;
    PanelPostEffect panelEffect;
    std::array<std::unique_ptr<ThemeLookAndFeel>, themedZones.size()> zones;   // the window's only

    std::unique_ptr<ThemeLookAndFeel> plain;                                   // Zone::look's

    void applyTheme (const Theme&);
    juce::Font fontFor (const juce::Component&) const;
    const Material& materialOf (const juce::Component&, MaterialRole) const;
    void drawChevron (juce::Graphics&, juce::Rectangle<float> area, bool pointsRight) const;
};
} // namespace wwd
