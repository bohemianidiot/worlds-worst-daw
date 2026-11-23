#include "ThemeLookAndFeel.h"

namespace wwd
{
namespace
{
const juce::Identifier textStyleProperty { "textStyle" };

/** Converts logical positions to whole physical pixels, so 1 px lines never smear across two at 125% or 150%.
    Snapping works in top-level window coordinates, where a physical pixel boundary is a whole multiple of 1 / scale. */
struct PixelGrid
{
    PixelGrid (juce::Graphics& g, const juce::Component* c)
        : scale (g.getInternalContext().getPhysicalPixelScaleFactor()),
          origin (c != nullptr ? c->getTopLevelComponent()->getLocalPoint (c, juce::Point<float>()) : juce::Point<float>())
    {
    }

    float x (float v) const { return std::round ((v + origin.x) * scale) / scale - origin.x; }
    float y (float v) const { return std::round ((v + origin.y) * scale) / scale - origin.y; }

    juce::Rectangle<float> snap (juce::Rectangle<float> r) const
    {
        return juce::Rectangle<float>::leftTopRightBottom (x (r.getX()), y (r.getY()), x (r.getRight()), y (r.getBottom()));
    }

    float line (int logical) const { return std::max (1.0f, std::round ((float) logical * scale)) / scale; }

    float scale;
    juce::Point<float> origin;
};

void drawOutline (juce::Graphics& g, const PixelGrid& grid, const Theme& t, juce::Rectangle<float> area, float radius,
                  juce::Colour colour)
{
    const auto r = grid.snap (area);
    const auto lw = grid.line (t.line);
    g.setColour (colour);
    g.drawRoundedRectangle (r.reduced (lw / 2), std::min (radius, r.getHeight() / 2), lw);
}

void fillSurface (juce::Graphics& g, const PixelGrid& grid, const Theme& t, juce::Rectangle<float> area,
                  const Surface& s, ThemeLookAndFeel::Edge edge, float radius, juce::Colour outline)
{
    const auto r = grid.snap (area);
    const auto lw = grid.line (t.line);
    radius = std::min ({ radius, r.getWidth() / 2, r.getHeight() / 2 });

    g.setGradientFill (juce::ColourGradient::vertical (s.top, r.getY(), s.bottom, r.getBottom()));
    g.fillRoundedRectangle (r, radius);

    // Raised: light above, dark below. Inset: the reverse.
    const auto light = juce::Colours::white.withAlpha (s.highlight);
    const auto dark = juce::Colours::black.withAlpha (s.shade);
    const bool raised = edge == ThemeLookAndFeel::Edge::raised;
    const auto inner = outline.isTransparent() ? r : r.reduced (lw);
    const auto span = inner.reduced (std::max (0.0f, radius - lw), 0);

    g.setColour (raised ? light : dark);
    g.fillRect (span.withHeight (lw));
    g.setColour (raised ? dark : light);
    g.fillRect (span.withTop (inner.getBottom() - lw).withHeight (lw));

    if (! outline.isTransparent())
        drawOutline (g, grid, t, r, radius, outline);
}

void drawTick (juce::Graphics& g, juce::Rectangle<float> box, juce::Colour colour)
{
    juce::Path tick;
    tick.startNewSubPath (box.getRelativePoint (0.25f, 0.52f));
    tick.lineTo (box.getRelativePoint (0.43f, 0.70f));
    tick.lineTo (box.getRelativePoint (0.76f, 0.32f));
    g.setColour (colour);
    g.strokePath (tick, juce::PathStrokeType (box.getHeight() * 0.14f, juce::PathStrokeType::curved,
                                              juce::PathStrokeType::rounded));
}
} // namespace

//==============================================================================
void ThemeLookAndFeel::apply (const Theme& t)
{
    current = t;
    const auto& r = t.roles;
    const auto& s = t.surfaces;
    const auto none = juce::Colours::transparentBlack;

    // The scheme covers every colour ID set below as a baseline, including ones we don't list.
    setColourScheme ({ r.surfaceWindow, s.raised.top, r.surfacePanel, r.edge, r.textPrimary,
                       r.accentDeep, r.textPrimary, r.surfaceHighlight, r.textPrimary });

    const std::pair<int, juce::Colour> ids[] = {
        { juce::ResizableWindow::backgroundColourId,         r.surfaceWindow },
        { juce::DocumentWindow::textColourId,                r.textPrimary },
        { juce::TextButton::buttonColourId,                  s.raised.top },
        { juce::TextButton::buttonOnColourId,                s.pressed.top },
        { juce::TextButton::textColourOffId,                 r.textPrimary },
        { juce::TextButton::textColourOnId,                  r.textPrimary },
        { juce::ToggleButton::textColourId,                  r.textPrimary },
        { juce::ToggleButton::tickColourId,                  r.accent },
        { juce::ToggleButton::tickDisabledColourId,          r.textDisabled },
        { juce::ComboBox::backgroundColourId,                s.raised.top },
        { juce::ComboBox::textColourId,                      r.textPrimary },
        { juce::ComboBox::outlineColourId,                   r.edge },
        { juce::ComboBox::buttonColourId,                    s.raised.top },
        { juce::ComboBox::arrowColourId,                     r.textFaint },
        { juce::ComboBox::focusedOutlineColourId,            r.focus },
        { juce::PopupMenu::backgroundColourId,               r.surfacePanel },
        { juce::PopupMenu::textColourId,                     r.textPrimary },
        { juce::PopupMenu::headerTextColourId,               r.textMuted },
        { juce::PopupMenu::highlightedBackgroundColourId,    r.surfaceHighlight },
        { juce::PopupMenu::highlightedTextColourId,          r.textPrimary },
        { juce::Label::backgroundColourId,                   none },
        { juce::Label::textColourId,                         r.textPrimary },
        { juce::Label::outlineColourId,                      none },
        { juce::Label::backgroundWhenEditingColourId,        r.surfaceField },
        { juce::Label::textWhenEditingColourId,              r.textPrimary },
        { juce::Label::outlineWhenEditingColourId,           r.focus },
        { juce::TextEditor::backgroundColourId,              r.surfaceField },
        { juce::TextEditor::textColourId,                    r.textPrimary },
        { juce::TextEditor::highlightColourId,               r.surfaceHighlight },
        { juce::TextEditor::highlightedTextColourId,         r.textPrimary },
        { juce::TextEditor::outlineColourId,                 r.edge },
        { juce::TextEditor::focusedOutlineColourId,          r.focus },
        { juce::TextEditor::shadowColourId,                  none },
        { juce::CaretComponent::caretColourId,               r.accent },
        { juce::ListBox::backgroundColourId,                 r.surfaceField },
        { juce::ListBox::outlineColourId,                    r.edge },
        { juce::ListBox::textColourId,                       r.textPrimary },
        { juce::ScrollBar::backgroundColourId,               none },
        { juce::ScrollBar::thumbColourId,                    r.edge },
        { juce::ScrollBar::trackColourId,                    none },
        { juce::Slider::backgroundColourId,                  s.inset.top },
        { juce::Slider::thumbColourId,                       s.raised.top },
        { juce::Slider::trackColourId,                       r.accent },
        { juce::Slider::rotarySliderFillColourId,            r.accent },
        { juce::Slider::rotarySliderOutlineColourId,         s.inset.top },
        { juce::Slider::textBoxTextColourId,                 r.textPrimary },
        { juce::Slider::textBoxBackgroundColourId,           none },
        { juce::Slider::textBoxHighlightColourId,            r.surfaceHighlight },
        { juce::Slider::textBoxOutlineColourId,              none },
        { juce::TooltipWindow::backgroundColourId,           r.surfacePanel },
        { juce::TooltipWindow::textColourId,                 r.textPrimary },
        { juce::TooltipWindow::outlineColourId,              r.edge },
        { juce::AlertWindow::backgroundColourId,             r.surfacePanel },
        { juce::AlertWindow::textColourId,                   r.textPrimary },
        { juce::AlertWindow::outlineColourId,                r.edge },
    };

    for (const auto& [id, colour] : ids)
        setColour (id, colour);
}

const Theme& ThemeLookAndFeel::theme (const juce::Component& c)
{
    auto* lf = dynamic_cast<ThemeLookAndFeel*> (&c.getLookAndFeel());
    jassert (lf != nullptr);   // ThemeManager sets ThemeLookAndFeel as the default before any window exists
    return lf->current;
}

void ThemeLookAndFeel::setTextStyle (juce::Component& c, TextStyle style)
{
    c.getProperties().set (textStyleProperty, (int) style);
    c.sendLookAndFeelChange();   // e.g. a Slider recreates its text box with the new style
}

juce::Font ThemeLookAndFeel::fontFor (const juce::Component& c) const
{
    return current.font ((TextStyle) (int) c.getProperties().getWithDefault (textStyleProperty, (int) TextStyle::body));
}

void ThemeLookAndFeel::drawSurface (juce::Graphics& g, const juce::Component& c, const Theme& t,
                                    juce::Rectangle<float> area, const Surface& s, Edge edge, float radius,
                                    juce::Colour outline)
{
    fillSurface (g, PixelGrid (g, &c), t, area, s, edge, radius, outline);
}

void ThemeLookAndFeel::drawDivider (juce::Graphics& g, const juce::Component& c, const Theme& t,
                                    juce::Rectangle<float> area, bool top)
{
    const PixelGrid grid (g, &c);
    const auto lw = grid.line (t.line);
    const auto r = grid.snap (area);
    g.setColour (t.roles.divider);
    g.fillRect (r.withTop (top ? r.getY() : r.getBottom() - lw).withHeight (lw));
}

void ThemeLookAndFeel::drawChevron (juce::Graphics& g, juce::Rectangle<float> area, bool pointsRight) const
{
    const auto a = (float) current.space.xs;
    const auto c = area.getCentre();
    juce::Path p;

    if (pointsRight)
    {
        p.startNewSubPath (c.x - a / 2, c.y - a);
        p.lineTo (c.x + a / 2, c.y);
        p.lineTo (c.x - a / 2, c.y + a);
    }
    else
    {
        p.startNewSubPath (c.x - a, c.y - a / 2);
        p.lineTo (c.x, c.y + a / 2);
        p.lineTo (c.x + a, c.y - a / 2);
    }

    g.setColour (current.roles.textFaint);
    g.strokePath (p, juce::PathStrokeType ((float) current.line * 1.5f, juce::PathStrokeType::curved,
                                           juce::PathStrokeType::rounded));
}

juce::Typeface::Ptr ThemeLookAndFeel::getTypefaceForFont (const juce::Font& font)
{
    const auto& ui = current.type.fonts.ui;
    if (font.getTypefaceName() == juce::Font::getDefaultSansSerifFontName() && ui.regular != nullptr)
        return font.isBold() ? ui.strong : ui.regular;

    return LookAndFeel_V4::getTypefaceForFont (font);
}

//==============================================================================
void ThemeLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour&,
                                             bool highlighted, bool down)
{
    const auto& t = current;
    const bool pressedIn = down || button.getToggleState();
    const auto& surface = pressedIn ? t.surfaces.pressed : highlighted ? t.surfaces.raisedHover : t.surfaces.raised;
    const auto outline = button.hasKeyboardFocus (true) ? t.roles.focus
                         : button.getToggleState()      ? t.roles.accentDeep
                                                        : t.roles.edge;

    drawSurface (g, button, t, button.getLocalBounds().toFloat(), surface, pressedIn ? Edge::inset : Edge::raised,
                 (float) t.radius.m, outline);
}

juce::Font ThemeLookAndFeel::getTextButtonFont (juce::TextButton& button, int)
{
    return fontFor (button);
}

void ThemeLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button, bool, bool)
{
    const auto& t = current;
    const auto bounds = button.getLocalBounds().toFloat();
    const auto trackHeight = (float) (t.size.row - 2 * t.space.xs);
    const juce::Rectangle<float> track (bounds.getX(), bounds.getCentreY() - trackHeight / 2,
                                        (float) t.size.switchWidth, trackHeight);
    const bool on = button.getToggleState();

    drawSurface (g, button, t, track, t.surfaces.inset, Edge::inset, trackHeight / 2,
                 button.hasKeyboardFocus (true) ? t.roles.focus : t.roles.edge);

    if (on)
    {
        const auto fill = track.reduced ((float) t.line);
        g.setGradientFill (juce::ColourGradient::horizontal (t.roles.accentDeep, fill.getX(), t.roles.accent, fill.getRight()));
        g.fillRoundedRectangle (fill, fill.getHeight() / 2);
    }

    const auto knobSize = trackHeight - 2.0f * (float) t.space.xxs;
    const auto knobX = on ? track.getRight() - (float) t.space.xxs - knobSize : track.getX() + (float) t.space.xxs;
    const Surface knob { t.roles.switchKnob, t.roles.switchKnob, t.surfaces.raised.highlight, t.surfaces.raised.shade };
    drawSurface (g, button, t, { knobX, track.getCentreY() - knobSize / 2, knobSize, knobSize }, knob, Edge::raised,
                 knobSize / 2, juce::Colours::transparentBlack);

    g.setColour (button.isEnabled() ? button.findColour (juce::ToggleButton::textColourId) : t.roles.textDisabled);
    g.setFont (fontFor (button));
    g.drawFittedText (button.getButtonText(),
                      bounds.withTrimmedLeft ((float) (t.size.switchWidth + t.space.s)).toNearestInt(),
                      juce::Justification::centredLeft, 1);
}

void ThemeLookAndFeel::drawTickBox (juce::Graphics& g, juce::Component& c, float x, float y, float w, float h,
                                    bool ticked, bool enabled, bool, bool)
{
    const auto& t = current;
    const juce::Rectangle<float> box (x, y, w, h);
    drawSurface (g, c, t, box, t.surfaces.inset, Edge::inset, (float) t.radius.s, t.roles.edge);

    if (ticked)
        drawTick (g, box, enabled ? t.roles.accent : t.roles.textDisabled);
}

//==============================================================================
void ThemeLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool down, int, int, int, int,
                                     juce::ComboBox& box)
{
    const auto& t = current;
    const auto& surface = down ? t.surfaces.pressed : box.isMouseOver (true) ? t.surfaces.raisedHover : t.surfaces.raised;
    drawSurface (g, box, t, { (float) width, (float) height }, surface, down ? Edge::inset : Edge::raised,
                 (float) t.radius.m, box.hasKeyboardFocus (true) ? t.roles.focus : t.roles.edge);

    drawChevron (g, { (float) (width - 2 * t.space.m), 0.0f, (float) t.space.m, (float) height }, false);
}

juce::Font ThemeLookAndFeel::getComboBoxFont (juce::ComboBox& box)
{
    return fontFor (box);
}

void ThemeLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    const auto& t = current;
    label.setBounds (box.getLocalBounds().withTrimmedRight (2 * t.space.m + t.space.xs));
    label.setBorderSize ({ 0, t.space.m, 0, 0 });
    label.setFont (getComboBoxFont (box));
}

juce::Font ThemeLookAndFeel::getLabelFont (juce::Label& label)
{
    return fontFor (label);
}

void ThemeLookAndFeel::fillTextEditorBackground (juce::Graphics& g, int width, int height, juce::TextEditor& editor)
{
    drawSurface (g, editor, current, { (float) width, (float) height }, current.surfaces.inset, Edge::inset,
                 (float) current.radius.m, juce::Colours::transparentBlack);
}

void ThemeLookAndFeel::drawTextEditorOutline (juce::Graphics& g, int width, int height, juce::TextEditor& editor)
{
    const bool focused = editor.hasKeyboardFocus (true) && ! editor.isReadOnly();
    drawOutline (g, PixelGrid (g, &editor), current, { (float) width, (float) height }, (float) current.radius.m,
                 focused ? current.roles.focus : current.roles.edge);
}

//==============================================================================
void ThemeLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                         float minSliderPos, float maxSliderPos, juce::Slider::SliderStyle style,
                                         juce::Slider& slider)
{
    const auto& t = current;
    const auto outline = slider.hasKeyboardFocus (true) ? t.roles.focus : t.roles.edge;

    // A bar (the BPM field) is an inset field; its text box draws the value on top.
    if (slider.isBar())
    {
        drawSurface (g, slider, t, juce::Rectangle<int> (x, y, width, height).toFloat(), t.surfaces.inset,
                     Edge::inset, (float) t.radius.m, outline);
        return;
    }

    if (style != juce::Slider::LinearHorizontal)
    {
        LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos, minSliderPos, maxSliderPos, style, slider);
        return;
    }

    const auto trackHeight = (float) t.size.sliderTrack;
    const juce::Rectangle<float> track ((float) x, (float) y + ((float) height - trackHeight) / 2, (float) width, trackHeight);
    drawSurface (g, slider, t, track, t.surfaces.inset, Edge::inset, trackHeight / 2, outline);

    const auto fill = track.withRight (sliderPos);
    g.setGradientFill (juce::ColourGradient::horizontal (t.roles.accentDeep, fill.getX(), t.roles.accent, fill.getRight()));
    g.fillRoundedRectangle (fill, trackHeight / 2);

    if (slider.isEnabled() && slider.isMouseOverOrDragging())
    {
        const auto d = (float) t.size.sliderThumb;
        drawSurface (g, slider, t, juce::Rectangle<float> (d, d).withCentre ({ sliderPos, track.getCentreY() }),
                     t.surfaces.raised, Edge::raised, d / 2, t.roles.edge);
    }
}

void ThemeLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                         float startAngle, float endAngle, juce::Slider& slider)
{
    // A raised cap inside an inset arc; the arc fills from the start, or from the slider's "arcOrigin" (0-1).
    const auto& t = current;
    const auto arcWidth = (float) t.size.knobArc;
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat();
    const auto d = std::min (bounds.getWidth(), bounds.getHeight());
    const auto ring = juce::Rectangle<float> (d, d).withCentre (bounds.getCentre()).reduced (arcWidth / 2);
    const auto valueAngle = startAngle + sliderPos * (endAngle - startAngle);
    const auto fromAngle = startAngle + (float) slider.getProperties().getWithDefault ("arcOrigin", 0.0) * (endAngle - startAngle);

    const auto arc = [&] (float from, float to)
    {
        juce::Path p;
        p.addCentredArc (ring.getCentreX(), ring.getCentreY(), ring.getWidth() / 2, ring.getHeight() / 2, 0, from, to, true);
        return p;
    };
    const juce::PathStrokeType stroke (arcWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

    g.setColour (t.roles.surfaceField);
    g.strokePath (arc (startAngle, endAngle), stroke);
    g.setColour (slider.isEnabled() ? t.roles.accent : t.roles.textDisabled);
    g.strokePath (arc (std::min (fromAngle, valueAngle), std::max (fromAngle, valueAngle)), stroke);

    const auto cap = ring.reduced (arcWidth + (float) t.space.xxs);
    drawSurface (g, slider, t, cap, slider.isMouseButtonDown() ? t.surfaces.pressed : t.surfaces.raised, Edge::raised,
                 cap.getWidth() / 2, slider.hasKeyboardFocus (true) ? t.roles.focus : t.roles.edge);

    const auto tip = cap.getCentre().getPointOnCircumference (cap.getWidth() / 2 - (float) t.space.xxs, valueAngle);
    const auto base = cap.getCentre().getPointOnCircumference (cap.getWidth() / 4, valueAngle);
    g.setColour (t.roles.textPrimary);
    g.drawLine ({ base, tip }, (float) t.line * 2);
}

int ThemeLookAndFeel::getSliderThumbRadius (juce::Slider&)
{
    return current.size.sliderThumb / 2;
}

juce::Label* ThemeLookAndFeel::createSliderTextBox (juce::Slider& slider)
{
    auto* label = LookAndFeel_V4::createSliderTextBox (slider);
    label->getProperties().set (textStyleProperty, slider.getProperties().getWithDefault (textStyleProperty, (int) TextStyle::body));
    return label;
}

void ThemeLookAndFeel::drawLevelMeter (juce::Graphics& g, int width, int height, float level)
{
    const auto& t = current;
    const PixelGrid grid (g, nullptr);
    const juce::Rectangle<float> area ((float) width, (float) height);
    fillSurface (g, grid, t, area, t.surfaces.inset, Edge::inset, (float) t.radius.s, t.roles.edge);

    g.setColour (t.roles.meterOk);
    const auto inner = area.reduced ((float) t.line);
    g.fillRoundedRectangle (inner.withWidth (inner.getWidth() * juce::jlimit (0.0f, 1.0f, level)), (float) t.radius.s);
}

//==============================================================================
void ThemeLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int width, int height)
{
    g.fillAll (current.roles.surfacePanel);
    drawOutline (g, PixelGrid (g, nullptr), current, { (float) width, (float) height }, 0.0f, current.roles.edge);
}

void ThemeLookAndFeel::drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator,
                                          bool isActive, bool isHighlighted, bool isTicked, bool hasSubMenu,
                                          const juce::String& text, const juce::String& shortcutKeyText,
                                          const juce::Drawable*, const juce::Colour* textColour)
{
    const auto& t = current;
    const PixelGrid grid (g, nullptr);

    if (isSeparator)
    {
        const auto r = area.toFloat().reduced ((float) t.space.s, 0);
        g.setColour (t.roles.edge);
        g.fillRect (r.withTop (grid.y (r.getCentreY())).withHeight (grid.line (t.line)));
        return;
    }

    const auto r = area.toFloat().reduced ((float) t.space.xxs, 0);
    if (isHighlighted && isActive)
    {
        g.setColour (t.roles.surfaceHighlight);
        g.fillRoundedRectangle (r, (float) t.radius.s);
    }

    auto content = r.reduced ((float) t.space.s, 0);
    const auto gutter = content.removeFromLeft ((float) t.space.xl);
    content.removeFromLeft ((float) t.space.xs);

    if (isTicked)
        drawTick (g, gutter.withSizeKeepingCentre (gutter.getWidth(), gutter.getWidth()), isActive ? t.roles.accent : t.roles.textDisabled);

    if (hasSubMenu)
        drawChevron (g, content.removeFromRight ((float) t.space.m), true);

    g.setFont (getPopupMenuFont());

    if (shortcutKeyText.isNotEmpty())
    {
        g.setColour (isActive ? t.roles.textFaint : t.roles.textDisabled);
        g.drawFittedText (shortcutKeyText, content.toNearestInt(), juce::Justification::centredRight, 1);
    }

    g.setColour (! isActive ? t.roles.textDisabled : textColour != nullptr ? *textColour : t.roles.textPrimary);
    g.drawFittedText (text, content.toNearestInt(), juce::Justification::centredLeft, 1);
}

void ThemeLookAndFeel::getIdealPopupMenuItemSize (const juce::String& text, bool isSeparator, int,
                                                  int& idealWidth, int& idealHeight)
{
    LookAndFeel_V4::getIdealPopupMenuItemSize (text, isSeparator, current.size.row, idealWidth, idealHeight);
}

juce::Font ThemeLookAndFeel::getPopupMenuFont()
{
    return current.font (TextStyle::body);
}

void ThemeLookAndFeel::drawMenuBarBackground (juce::Graphics& g, int width, int height, bool, juce::MenuBarComponent& bar)
{
    g.fillAll (current.roles.surfaceStrip);
    drawDivider (g, bar, current, { (float) width, (float) height }, false);
}

void ThemeLookAndFeel::drawMenuBarItem (juce::Graphics& g, int width, int height, int itemIndex,
                                        const juce::String& itemText, bool isMouseOverItem, bool isMenuOpen,
                                        bool isMouseOverBar, juce::MenuBarComponent& bar)
{
    const auto& t = current;
    const bool active = isMenuOpen || (isMouseOverItem && isMouseOverBar);

    if (active)
    {
        g.setColour (t.surfaces.raisedHover.top);
        g.fillRoundedRectangle (juce::Rectangle<float> ((float) width, (float) height).reduced (0, (float) t.space.xxs),
                                (float) t.radius.s);
    }

    g.setColour (active ? t.roles.textPrimary : t.roles.textMuted);
    g.setFont (getMenuBarFont (bar, itemIndex, itemText));
    g.drawFittedText (itemText, 0, 0, width, height, juce::Justification::centred, 1);
}

juce::Font ThemeLookAndFeel::getMenuBarFont (juce::MenuBarComponent&, int, const juce::String&)
{
    return current.font (TextStyle::body);
}

int ThemeLookAndFeel::getDefaultMenuBarHeight()
{
    return current.size.row;
}

//==============================================================================
int ThemeLookAndFeel::getDefaultScrollbarWidth()
{
    return current.size.scrollbar;
}

void ThemeLookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int width, int height,
                                      bool isScrollbarVertical, int thumbStartPosition, int thumbSize,
                                      bool isMouseOver, bool isMouseDown)
{
    const auto thumb = (isScrollbarVertical ? juce::Rectangle<int> (x, thumbStartPosition, width, thumbSize)
                                            : juce::Rectangle<int> (thumbStartPosition, y, thumbSize, height))
                           .toFloat()
                           .reduced ((float) current.space.xxs);

    g.setColour (isMouseOver || isMouseDown ? current.roles.textFaint : current.roles.edge);
    g.fillRoundedRectangle (thumb, std::min (thumb.getWidth(), thumb.getHeight()) / 2);
}

juce::Rectangle<int> ThemeLookAndFeel::getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos,
                                                         juce::Rectangle<int> parentArea)
{
    const auto& t = current;
    const auto w = juce::GlyphArrangement::getStringWidthInt (t.font (TextStyle::body), tipText) + 2 * t.space.m;
    const auto h = t.size.row;
    const auto x = screenPos.x > parentArea.getCentreX() ? screenPos.x - (w + t.space.l) : screenPos.x + t.space.xxl;
    const auto y = screenPos.y > parentArea.getCentreY() ? screenPos.y - (h + t.space.s) : screenPos.y + t.space.s;
    return juce::Rectangle<int> (x, y, w, h).constrainedWithin (parentArea);
}

void ThemeLookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& text, int width, int height)
{
    const auto& t = current;
    g.fillAll (t.roles.surfacePanel);
    drawOutline (g, PixelGrid (g, nullptr), t, { (float) width, (float) height }, 0.0f, t.roles.edge);
    g.setColour (t.roles.textPrimary);
    g.setFont (t.font (TextStyle::body));
    g.drawFittedText (text, 0, 0, width, height, juce::Justification::centred, 1);
}
} // namespace wwd
