#include "ThemeLookAndFeel.h"
#include "Elements.h"
#include "Icons.h"
#include "ThemeText.h"

namespace wwd
{
namespace
{
const juce::Identifier textStyleProperty { "textStyle" };

TextStyle styleOf (const juce::Component& c)
{
    return (TextStyle) (int) c.getProperties().getWithDefault (textStyleProperty, (int) TextStyle::body);
}

/** The card colour menus and popovers are filled with: the window theme's card over its background's solid base, so
    it's opaque even where the card is glass (Lava's is white at 5 %), and reads the same over anything. */
juce::Colour menuFill (const Theme& t)
{
    return t.background.base.withAlpha (1.0f).overlaidWith (t.roles.surfacePanel);
}

void plainBox (juce::Graphics& g, const Theme& t, int width, int height)
{
    Material plain;
    plain.fill.kind = Fill::Kind::solid;
    plain.fill.colours = { menuFill (t) };
    plain.stroke = Material::Stroke { 1.0f, t.roles.edge };
    paintMaterial (g, { (float) width, (float) height }, plain, { t });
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
ThemeLookAndFeel::ThemeLookAndFeel()
{
    for (size_t i = 0; i < themedZones.size(); ++i)
        zones[i].reset (new ThemeLookAndFeel (themedZones[i]));
    plain.reset (new ThemeLookAndFeel (Zone::look));
}

ThemeLookAndFeel::ThemeLookAndFeel (Zone z) : zone (z) {}

void ThemeLookAndFeel::apply (const ResolvedTheme& resolved)
{
    applyTheme (resolved.theme);
    for (size_t i = 0; i < themedZones.size(); ++i)
        zones[i]->applyTheme (resolved.zones[i]);
}

ThemeLookAndFeel& ThemeLookAndFeel::forZone (Zone z)
{
    if (z == Zone::look && plain != nullptr)
        return *plain;
    for (size_t i = 0; i < themedZones.size(); ++i)
        if (themedZones[i] == z && zones[i] != nullptr)
            return *zones[i];
    return *this;
}

ThemeLookAndFeel& ThemeLookAndFeel::window()
{
    auto* window = dynamic_cast<ThemeLookAndFeel*> (&juce::LookAndFeel::getDefaultLookAndFeel());
    jassert (window != nullptr);   // ThemeManager sets ThemeLookAndFeel as the default before any window exists
    return *window;
}

void ThemeLookAndFeel::setZone (juce::Component& c, Zone z)
{
    markZone (c, z);
    auto& lf = window().forZone (z);
    c.setLookAndFeel (&lf);
    PanelScanlines::update (c, lf.current.post);
}

void ThemeLookAndFeel::updatePostEffects (juce::Component& c)
{
    if (const auto z = zoneRootOf (c))
        setZone (c, *z);
    for (auto* child : c.getChildren())
        updatePostEffects (*child);
}

void ThemeLookAndFeel::applyTheme (const Theme& t)
{
    current = t;
    panelEffect.setTheme (t);
    const auto& r = t.roles;
    const auto raised = t.material (MaterialRole::raised).fill.main();
    const auto inset = t.material (MaterialRole::inset).fill.main();
    const auto none = juce::Colours::transparentBlack;

    // The scheme covers every colour ID set below as a baseline, including ones we don't list.
    setColourScheme ({ r.surfaceWindow, raised, r.surfacePanel, r.edge, r.textPrimary,
                       r.accentDeep, r.textPrimary, r.surfaceHighlight, r.textPrimary });

    const std::pair<int, juce::Colour> ids[] = {
        { juce::ResizableWindow::backgroundColourId,         r.surfaceWindow },
        { juce::DocumentWindow::textColourId,                r.textPrimary },
        { juce::TextButton::buttonColourId,                  raised },
        { juce::TextButton::buttonOnColourId,                t.material (MaterialRole::active).fill.main() },
        { juce::TextButton::textColourOffId,                 r.textPrimary },
        { juce::TextButton::textColourOnId,                  r.textPrimary },
        { juce::ToggleButton::textColourId,                  r.textPrimary },
        { juce::ToggleButton::tickColourId,                  r.accent },
        { juce::ToggleButton::tickDisabledColourId,          r.textDisabled },
        { juce::ComboBox::backgroundColourId,                raised },
        { juce::ComboBox::textColourId,                      r.textPrimary },
        { juce::ComboBox::outlineColourId,                   r.edge },
        { juce::ComboBox::buttonColourId,                    raised },
        { juce::ComboBox::arrowColourId,                     r.textFaint },
        { juce::ComboBox::focusedOutlineColourId,            r.focus },
        { juce::PopupMenu::backgroundColourId,               menuFill (t) },   // opaque, so its window is too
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
        { juce::Slider::backgroundColourId,                  inset },
        { juce::Slider::thumbColourId,                       raised },
        { juce::Slider::trackColourId,                       r.accent },
        { juce::Slider::rotarySliderFillColourId,            r.accent },
        { juce::Slider::rotarySliderOutlineColourId,         inset },
        { juce::Slider::textBoxTextColourId,                 r.textPrimary },
        { juce::Slider::textBoxBackgroundColourId,           none },
        { juce::Slider::textBoxHighlightColourId,            r.surfaceHighlight },
        { juce::Slider::textBoxOutlineColourId,              none },
        { juce::TooltipWindow::backgroundColourId,           menuFill (t) },
        { juce::TooltipWindow::textColourId,                 r.textPrimary },
        { juce::TooltipWindow::outlineColourId,              r.edge },
        { juce::AlertWindow::backgroundColourId,             menuFill (t) },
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

juce::Colour ThemeLookAndFeel::buttonInk (const juce::Button& button, bool down)
{
    auto* lf = dynamic_cast<ThemeLookAndFeel*> (&button.getLookAndFeel());
    jassert (lf != nullptr);   // as theme()
    const bool on = button.getToggleState();
    return textColour (lf->current, lf->materialOf (button, on || down ? MaterialRole::active : MaterialRole::raised),
                       button.findColour (on ? juce::TextButton::textColourOnId : juce::TextButton::textColourOffId));
}

void ThemeLookAndFeel::setTextStyle (juce::Component& c, TextStyle style)
{
    c.getProperties().set (textStyleProperty, (int) style);
    c.sendLookAndFeelChange();   // e.g. a Slider recreates its text box with the new style
}

juce::Font ThemeLookAndFeel::fontFor (const juce::Component& c) const
{
    return current.font (styleOf (c));
}

const Material& ThemeLookAndFeel::materialOf (const juce::Component& c, MaterialRole role) const
{
    const auto* element = elementOf (c);
    return current.material (role, element != nullptr ? juce::String (element->name) : juce::String());
}

void ThemeLookAndFeel::drawChevron (juce::Graphics& g, juce::Rectangle<float> area, bool pointsRight) const
{
    paintChevron (g, current, area.getCentre(), pointsRight ? Chevron::right : Chevron::down);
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
    const bool on = down || button.getToggleState();
    const auto& m = materialOf (button, on ? MaterialRole::active : MaterialRole::raised);
    PaintContext ctx { current, &button, highlighted && ! on };
    if (button.hasKeyboardFocus (true))
        ctx.outline = current.roles.focus;

    // Bloom aimed at lit things (and not already at the whole panel): a button that's on glows whole, in its own
    // colour or the bloom colour. A material's own glow wins.
    const auto& post = current.post;
    const auto lit = Post::effectsOn (post, Post::Kind::lit);
    if (button.getToggleState() && std::find (lit.begin(), lit.end(), Post::Effect::bloom) != lit.end() && ! m.glow.has_value())
    {
        auto glowing = m;
        glowing.glow = Material::Glow { Post::bloomSize (post.bloom) * 2, Post::bloomStrength (post.bloom), 1.0f,
                                    post.bloomColour.value_or (m.fill.main()) };
        paintMaterial (g, button.getLocalBounds().toFloat(), glowing, ctx);
        return;
    }
    paintMaterial (g, button.getLocalBounds().toFloat(), m, ctx);
}

void ThemeLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& button, bool, bool down)
{
    // The material's own text colour wins (a theme that fills lit buttons with the accent sets one); else a colour
    // set on the button (a state colour); else the default.
    const auto colour = buttonInk (button, down);

    const auto font = getTextButtonFont (button, button.getHeight());
    g.setFont (font);
    g.setColour (colour.withMultipliedAlpha (button.isEnabled() ? 1.0f : 0.5f));

    const int yIndent = std::min (4, button.proportionOfHeight (0.3f));
    const int cornerSize = std::min (button.getHeight(), button.getWidth()) / 2;
    const int fontHeight = juce::roundToInt (font.getHeight() * 0.6f);
    int leftIndent = std::min (fontHeight, 2 + cornerSize / (button.isConnectedOnLeft() ? 4 : 2));
    const int rightIndent = std::min (fontHeight, 2 + cornerSize / (button.isConnectedOnRight() ? 4 : 2));
    if (const auto* drawn = dynamic_cast<const IconTextButton*> (&button); drawn != nullptr && ! drawn->icon.isEmpty())
    {
        const auto side = (float) current.size.portalIcon;
        const auto text = (float) ThemeText::fitWidth (current, styleOf (button), button.getButtonText()) - (float) (2 * current.space.s);
        const auto x = std::max ((float) leftIndent, ((float) button.getWidth() - side - (float) current.space.xs - text) / 2.0f);
        paintIcon (g, current, iconNamed (current, drawn->icon), { x, ((float) button.getHeight() - side) / 2.0f, side, side });
        leftIndent = juce::roundToInt (x + side) + current.space.xs;
    }
    const int textWidth = button.getWidth() - leftIndent - rightIndent;
    if (textWidth > 0)
        g.drawFittedText (ThemeText::spelled (current, styleOf (button), button.getButtonText()), leftIndent, yIndent, textWidth,
                          button.getHeight() - yIndent * 2, juce::Justification::centred, 2);
}

juce::Font ThemeLookAndFeel::getTextButtonFont (juce::TextButton& button, int)
{
    return fontFor (button);
}

void ThemeLookAndFeel::drawSwitch (juce::Graphics& g, juce::Component& c, juce::Rectangle<float> bounds, bool on) const
{
    const auto& t = current;
    const auto trackHeight = (float) (t.size.row - 2 * t.space.xs);
    const juce::Rectangle<float> track (bounds.getX(), bounds.getCentreY() - trackHeight / 2,
                                        (float) t.size.switchWidth, trackHeight);

    PaintContext trackCtx { t, &c };
    trackCtx.outline = c.hasKeyboardFocus (true) ? t.roles.focus : t.roles.edge;
    paintMaterial (g, track, materialOf (c, MaterialRole::inset), trackCtx, trackHeight / 2);

    if (on)
    {
        const auto fill = track.reduced ((float) t.line);
        g.setGradientFill (juce::ColourGradient::horizontal (t.roles.accentDeep, fill.getX(), t.roles.accent, fill.getRight()));
        g.fillRoundedRectangle (fill, fill.getHeight() / 2);
    }

    // The thumb is a knob in the switch.knob colour, without its outline.
    const auto knobSize = trackHeight - 2.0f * (float) t.space.xxs;
    const auto knobX = on ? track.getRight() - (float) t.space.xxs - knobSize : track.getX() + (float) t.space.xxs;
    PaintContext knobCtx { t, &c };
    knobCtx.outline = juce::Colours::transparentBlack;
    knobCtx.fill = ThemeColour (t.roles.switchKnob);
    // It asks for a circle, as a knob cap does: a pixel material steps it.
    paintMaterial (g, { knobX, track.getCentreY() - knobSize / 2, knobSize, knobSize }, t.material (MaterialRole::knob), knobCtx, knobSize / 2);
}

void ThemeLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button, bool, bool)
{
    const auto& t = current;
    const auto bounds = button.getLocalBounds().toFloat();
    drawSwitch (g, button, bounds, button.getToggleState());

    g.setColour (button.isEnabled() ? button.findColour (juce::ToggleButton::textColourId) : t.roles.textDisabled);
    g.setFont (fontFor (button));
    g.drawFittedText (ThemeText::spelled (t, styleOf (button), button.getButtonText()),
                      bounds.withTrimmedLeft ((float) (t.size.switchWidth + t.space.s)).toNearestInt(),
                      juce::Justification::centredLeft, 1);
}

void ThemeLookAndFeel::drawTickBox (juce::Graphics& g, juce::Component& c, float x, float y, float w, float h,
                                    bool ticked, bool enabled, bool, bool)
{
    const auto& t = current;
    const juce::Rectangle<float> box (x, y, w, h);
    paintMaterial (g, box, materialOf (c, MaterialRole::inset), { t, &c }, (float) t.radius.s);

    if (ticked)
        drawTick (g, box, enabled ? t.roles.accent : t.roles.textDisabled);
}

//==============================================================================
void ThemeLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool down, int, int, int, int,
                                     juce::ComboBox& box)
{
    const auto& t = current;
    PaintContext ctx { t, &box, ! down && box.isMouseOver (true) };
    if (box.hasKeyboardFocus (true))
        ctx.outline = t.roles.focus;
    paintMaterial (g, { (float) width, (float) height }, materialOf (box, down ? MaterialRole::active : MaterialRole::raised), ctx);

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

void ThemeLookAndFeel::drawLabel (juce::Graphics& g, juce::Label& label)
{
    // As JUCE's, with the theme's case (while it's being typed, the editor shows the text as it is).
    g.fillAll (label.findColour (juce::Label::backgroundColourId));
    if (! label.isBeingEdited())
    {
        const auto alpha = label.isEnabled() ? 1.0f : 0.5f;
        const auto font = getLabelFont (label);
        g.setColour (label.findColour (juce::Label::textColourId).withMultipliedAlpha (alpha));
        g.setFont (font);
        const auto area = getLabelBorderSize (label).subtractedFrom (label.getLocalBounds());
        g.drawFittedText (ThemeText::spelled (current, styleOf (label), label.getText()), area, label.getJustificationType(),
                          std::max (1, (int) ((float) area.getHeight() / font.getHeight())), label.getMinimumHorizontalScale());
        g.setColour (label.findColour (juce::Label::outlineColourId).withMultipliedAlpha (alpha));
    }
    else if (label.isEnabled())
    {
        g.setColour (label.findColour (juce::Label::outlineColourId));
    }
    g.drawRect (label.getLocalBounds());
}

void ThemeLookAndFeel::fillTextEditorBackground (juce::Graphics& g, int width, int height, juce::TextEditor& editor)
{
    PaintContext ctx { current, &editor };
    ctx.outline = editor.hasKeyboardFocus (true) && ! editor.isReadOnly() ? current.roles.focus : current.roles.edge;
    paintMaterial (g, { (float) width, (float) height }, materialOf (editor, MaterialRole::inset), ctx);
}

void ThemeLookAndFeel::drawTextEditorOutline (juce::Graphics&, int, int, juce::TextEditor&)
{
    // The field's material draws its own outline (fillTextEditorBackground).
}

//==============================================================================
void ThemeLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                         float minSliderPos, float maxSliderPos, juce::Slider::SliderStyle style,
                                         juce::Slider& slider)
{
    const auto& t = current;
    PaintContext ctx { t, &slider };
    ctx.outline = slider.hasKeyboardFocus (true) ? t.roles.focus : t.roles.edge;

    // A bar (the BPM field) is an inset field; its text box draws the value on top.
    if (slider.isBar())
    {
        paintMaterial (g, juce::Rectangle<int> (x, y, width, height).toFloat(), materialOf (slider, MaterialRole::inset), ctx);
        return;
    }

    const auto vertical = style == juce::Slider::LinearVertical;
    if (style != juce::Slider::LinearHorizontal && ! vertical)
    {
        LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos, minSliderPos, maxSliderPos, style, slider);
        return;
    }

    // The groove is the fader part's material; the filled part follows its corners. Upright, it fills from the bottom.
    const auto& fader = t.parts.fader;
    const auto trackWidth = fader.width > 0.0f ? fader.width : (float) t.size.sliderTrack;
    const auto track = vertical ? juce::Rectangle<float> ((float) x + ((float) width - trackWidth) / 2, (float) y, trackWidth, (float) height)
                                : juce::Rectangle<float> ((float) x, (float) y + ((float) height - trackWidth) / 2, (float) width, trackWidth);
    paintArt (g, slider, Post::Kind::controls, track, [&] (juce::Graphics& art)
    {
        const auto& m = materialOf (slider, fader.track);
        paintMaterial (art, track, m, ctx);
        // It can fill from its "arcOrigin", as a knob's ring does.
        const auto from = (float) slider.getProperties().getWithDefault ("arcOrigin", 0.0);
        const auto origin = vertical ? track.getBottom() - track.getHeight() * from : track.getX() + track.getWidth() * from;
        const auto fill = vertical ? track.withTop (std::min (origin, sliderPos)).withBottom (std::max (origin, sliderPos)) : track.withX (std::min (origin, sliderPos)).withRight (std::max (origin, sliderPos));
        art.setGradientFill (vertical ? juce::ColourGradient::vertical (t.roles.accent, fill.getY(), t.roles.accentDeep, fill.getBottom())
                                      : juce::ColourGradient::horizontal (t.roles.accentDeep, fill.getX(), t.roles.accent, fill.getRight()));
        art.fillRoundedRectangle (fill, materialRadius (m, track));
    });

    if (slider.isEnabled() && slider.isMouseOverOrDragging())
    {
        const auto d = (float) t.size.sliderThumb;
        PaintContext thumb { t, &slider };
        thumb.outline = t.roles.edge;
        const auto centre = vertical ? juce::Point<float> (track.getCentreX(), sliderPos) : juce::Point<float> (sliderPos, track.getCentreY());
        paintMaterial (g, juce::Rectangle<float> (d, d).withCentre (centre), t.material (MaterialRole::knob), thumb, d / 2);   // a circle, as a knob cap is
    }
}

void ThemeLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                         float startAngle, float endAngle, juce::Slider& slider)
{
    // A knob cap inside its value ring; the ring fills from the start, or from the slider's "arcOrigin" (0-1). The cap
    // never turns (light belongs to the scene): only the pointer and the ring move.
    const auto& t = current;
    const auto* element = elementOf (slider);
    const auto& arcPart = t.partsOf (element != nullptr ? element->name : "").knobArc;
    const auto arcWidth = arcPart.width;
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat();
    const auto d = std::min (bounds.getWidth(), bounds.getHeight());
    const auto ring = juce::Rectangle<float> (d, d).withCentre (bounds.getCentre()).reduced (arcWidth / 2);
    const auto valueAngle = startAngle + sliderPos * (endAngle - startAngle);
    const auto fromAngle = startAngle + (float) slider.getProperties().getWithDefault ("arcOrigin", 0.0) * (endAngle - startAngle);

    const auto cap = ring.reduced (arcWidth + (float) t.space.xxs);
    const auto& m = materialOf (slider, slider.isMouseButtonDown() ? MaterialRole::active : MaterialRole::knob);
    paintArt (g, slider, Post::Kind::controls, bounds, [&] (juce::Graphics& art)
    {
        if (arcPart.show)
        {
            const auto lit = slider.isEnabled() ? t.roles.accent : t.roles.textDisabled;
            const auto lo = std::min (fromAngle, valueAngle), hi = std::max (fromAngle, valueAngle);
            if (m.pixel)
            {
                // Stepped cells on the cap's 8 x 8 grid (snapped as paintMaterial snaps the cap): those whose centre lies
                // on the ring, within its sweep.
                const PixelGrid grid (art, &slider);
                const auto snapped = grid.snap (cap);
                const auto cell = snapped.getWidth() / 8.0f;
                const auto centre = snapped.getCentre();
                const auto outer = ring.getWidth() / 2 + arcWidth / 2;
                const auto inner = std::min (outer - cell, ring.getWidth() / 2 - arcWidth / 2);
                const auto n = (int) std::ceil (outer / cell);
                for (int cy = -n; cy < n; ++cy)
                    for (int cx = -n; cx < n; ++cx)
                    {
                        const juce::Point<float> at ((float) cx + 0.5f, (float) cy + 0.5f);
                        const auto distance = at.getDistanceFromOrigin() * cell;
                        auto angle = std::atan2 (at.x, -at.y);
                        while (angle < startAngle)
                            angle += juce::MathConstants<float>::twoPi;
                        if (distance < inner || distance > outer || angle > endAngle)
                            continue;
                        art.setColour (angle >= lo && angle <= hi ? lit : t.roles.knobTrack);
                        art.fillRect (grid.snap (juce::Rectangle<float> (cell, cell).withPosition (centre + at * cell - juce::Point<float> (cell, cell) / 2)));
                    }
            }
            else
            {
                const auto arc = [&] (float from, float to)
                {
                    juce::Path p;
                    p.addCentredArc (ring.getCentreX(), ring.getCentreY(), ring.getWidth() / 2, ring.getHeight() / 2, 0, from, to, true);
                    return p;
                };
                const juce::PathStrokeType stroke (arcWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
                art.setColour (t.roles.knobTrack);
                art.strokePath (arc (startAngle, endAngle), stroke);
                art.setColour (lit);
                art.strokePath (arc (lo, hi), stroke);
            }
        }

        PaintContext ctx { t, &slider };
        ctx.outline = slider.hasKeyboardFocus (true) ? t.roles.focus : t.roles.edge;
        paintMaterial (art, cap, m, ctx, cap.getWidth() / 2);

        const auto tip = cap.getCentre().getPointOnCircumference (cap.getWidth() / 2 - (float) t.space.xxs, valueAngle);
        const auto base = cap.getCentre().getPointOnCircumference (cap.getWidth() / 4, valueAngle);
        art.setColour (textColour (t, m, t.roles.textPrimary));
        art.drawLine ({ base, tip }, (float) t.line * 2);
    });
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
    const juce::Rectangle<float> area ((float) width, (float) height);
    PaintContext ctx { t };
    ctx.outline = t.roles.edge;
    paintMaterial (g, area, t.material (MaterialRole::inset), ctx, (float) t.radius.s);

    g.setColour (t.roles.meterOk);
    const auto inner = area.reduced ((float) t.line);
    g.fillRoundedRectangle (inner.withWidth (inner.getWidth() * juce::jlimit (0.0f, 1.0f, level)), (float) t.radius.s);
}

//==============================================================================
void ThemeLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int width, int height)
{
    plainBox (g, current, width, height);
}

void ThemeLookAndFeel::drawCallOutBoxBackground (juce::CallOutBox& box, juce::Graphics& g, const juce::Path& path, juce::Image& shadow)
{
    // A popover (the colour picker): plain like a menu, with JUCE's soft shadow under it.
    LookAndFeel_V4::drawCallOutBoxBackground (box, g, path, shadow);
    g.setColour (menuFill (current));
    g.fillPath (path);
    g.setColour (current.roles.edge);
    g.strokePath (path, juce::PathStrokeType (1.0f));
}

void ThemeLookAndFeel::drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator,
                                          bool isActive, bool isHighlighted, bool isTicked, bool hasSubMenu,
                                          const juce::String& text, const juce::String& shortcutKeyText,
                                          const juce::Drawable* icon, const juce::Colour* textColour)
{
    const auto& t = current;
    const PixelGrid grid (g, nullptr);

    if (isSeparator)
    {
        const auto r = area.toFloat().reduced ((float) t.space.s, 0);
        g.setColour (t.roles.edge);
        g.fillRect (r.withTop (grid.y (r.getCentreY())).withHeight (grid.line ((float) t.line)));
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

    if (icon != nullptr)   // a tool's: the one in hand has it in the accent, in the tick's place
        icon->drawWithin (g, gutter.withSizeKeepingCentre (gutter.getWidth(), gutter.getWidth()), juce::RectanglePlacement::centred, 1.0f);
    else if (isTicked)
        drawTick (g, gutter.withSizeKeepingCentre (gutter.getWidth(), gutter.getWidth()), isActive ? t.roles.accent : t.roles.textDisabled);

    if (hasSubMenu)
        drawChevron (g, content.removeFromRight ((float) t.space.m), true);

    g.setFont (getPopupMenuFont());

    if (shortcutKeyText.isNotEmpty())
    {
        g.setColour (isActive ? t.roles.textFaint : t.roles.textDisabled);
        g.drawFittedText (ThemeText::spelled (t, TextStyle::body, shortcutKeyText), content.toNearestInt(), juce::Justification::centredRight, 1);
    }

    g.setColour (! isActive ? t.roles.textDisabled : textColour != nullptr ? *textColour : t.roles.textPrimary);
    g.drawFittedText (ThemeText::spelled (t, TextStyle::body, text), content.toNearestInt(), juce::Justification::centredLeft, 1);
}

void ThemeLookAndFeel::getIdealPopupMenuItemSize (const juce::String& text, bool isSeparator, int,
                                                  int& idealWidth, int& idealHeight)
{
    LookAndFeel_V4::getIdealPopupMenuItemSize (ThemeText::spelled (current, TextStyle::body, text), isSeparator, current.size.row, idealWidth, idealHeight);
}

juce::Font ThemeLookAndFeel::getPopupMenuFont()
{
    return current.font (TextStyle::body);
}

void ThemeLookAndFeel::drawMenuBarBackground (juce::Graphics&, int, int, bool, juce::MenuBarComponent&)
{
    // Its Panel paints the surface.
}

void ThemeLookAndFeel::drawMenuBarItem (juce::Graphics& g, int width, int height, int itemIndex,
                                        const juce::String& itemText, bool isMouseOverItem, bool isMenuOpen,
                                        bool isMouseOverBar, juce::MenuBarComponent& bar)
{
    const auto& t = current;
    const bool active = isMenuOpen || (isMouseOverItem && isMouseOverBar);

    if (active)
    {
        g.setColour (t.material (MaterialRole::raised).fill.main().interpolatedWith (t.roles.textPrimary, 0.025f));
        g.fillRoundedRectangle (juce::Rectangle<float> ((float) width, (float) height).reduced (0, (float) t.space.xxs),
                                (float) t.radius.s);
    }

    g.setColour (active ? t.roles.textPrimary : t.roles.textMuted);
    g.setFont (getMenuBarFont (bar, itemIndex, itemText));
    g.drawFittedText (ThemeText::spelled (t, TextStyle::body, itemText), 0, 0, width, height, juce::Justification::centred, 1);
}

int ThemeLookAndFeel::getMenuBarItemWidth (juce::MenuBarComponent&, int, const juce::String& itemText)
{
    return juce::roundToInt (ThemeText::width (current, TextStyle::body, itemText)) + 2 * current.space.m;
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
    const auto width = current.parts.scrollbar.width;
    return width > 0.0f ? juce::roundToInt (width) : current.size.scrollbar;   // the whole bar, as size.scrollbar is
}

void ThemeLookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int width, int height,
                                      bool isScrollbarVertical, int thumbStartPosition, int thumbSize,
                                      bool isMouseOver, bool isMouseDown)
{
    const auto thumb = (isScrollbarVertical ? juce::Rectangle<int> (x, thumbStartPosition, width, thumbSize)
                                            : juce::Rectangle<int> (thumbStartPosition, y, thumbSize, height))
                           .toFloat()
                           .reduced ((float) current.space.xxs);

    const auto& part = current.parts.scrollbar;
    const auto hover = isMouseOver || isMouseDown;
    g.setColour (part.colour.has_value() ? (hover ? part.colour->interpolatedWith (current.roles.textPrimary, 0.3f) : *part.colour)
                                         : (hover ? current.roles.textFaint : current.roles.edge));
    const auto round = std::min (thumb.getWidth(), thumb.getHeight()) / 2;
    g.fillRoundedRectangle (thumb, part.radius < 0.0f ? round : std::min (part.radius, round));
}

juce::Rectangle<int> ThemeLookAndFeel::getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos,
                                                         juce::Rectangle<int> parentArea)
{
    const auto& t = current;
    const auto w = juce::roundToInt (ThemeText::width (t, TextStyle::body, tipText)) + 2 * t.space.m;
    const auto h = t.size.row;
    const auto x = screenPos.x > parentArea.getCentreX() ? screenPos.x - (w + t.space.l) : screenPos.x + t.space.xxl;
    const auto y = screenPos.y > parentArea.getCentreY() ? screenPos.y - (h + t.space.s) : screenPos.y + t.space.s;
    return juce::Rectangle<int> (x, y, w, h).constrainedWithin (parentArea);
}

void ThemeLookAndFeel::drawReadout (juce::Graphics& g, const Theme& t, const juce::String& text, juce::Point<int> mouse, juce::Rectangle<int> within)
{
    const auto box = juce::Rectangle<int> (mouse.x + t.space.l, mouse.y - t.size.row - t.space.s, ThemeText::fitWidth (t, TextStyle::readout, text) + 2 * t.space.s, t.size.row)
                         .constrainedWithin (within);
    const juce::Graphics::ScopedSaveState keep (g);
    g.setOrigin (box.getPosition());
    plainBox (g, t, box.getWidth(), box.getHeight());
    g.setColour (t.roles.textPrimary);
    ThemeText::draw (g, t, TextStyle::readout, text, box.withZeroOrigin().toFloat(), juce::Justification::centred);
}

void ThemeLookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& text, int width, int height)
{
    const auto& t = current;
    plainBox (g, t, width, height);
    g.setColour (t.roles.textPrimary);
    g.setFont (t.font (TextStyle::body));
    g.drawFittedText (ThemeText::spelled (t, TextStyle::body, text), 0, 0, width, height, juce::Justification::centred, 1);
}
} // namespace wwd
