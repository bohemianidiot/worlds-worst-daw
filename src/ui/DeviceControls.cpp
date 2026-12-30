#include "DeviceControls.h"
#include "engine/MixDevices.h"
#include "theme/Material.h"
#include "theme/ThemeLookAndFeel.h"
#include "theme/ThemeText.h"

namespace wwd
{
namespace
{
juce::StringArray bothValues (te::AutomatableParameter& param)
{
    const auto range = param.getValueRange();
    return { param.valueToString (range.getStart()), param.valueToString (range.getEnd()) };
}

bool isOnOff (const juce::StringArray& values)
{
    return values[0].equalsIgnoreCase ("off") && values[1].equalsIgnoreCase ("on");
}
} // namespace

ControlForm usualForm (te::AutomatableParameter& param)
{
    if (const auto choices = choicesOf (param); ! choices.isEmpty())
        return std::all_of (choices.begin(), choices.end(), [] (auto& c) { return pictureOf (c).isNotEmpty(); }) ? ControlForm::pictures : ControlForm::list;
    if (hasTwoStates (param))
        return isOnOff (bothValues (param)) ? ControlForm::onOff : ControlForm::twoWay;
    // Only ours: a plugin may call any amount whole steps.
    const auto& range = param.valueRange;
    if (dynamic_cast<StockPlugin*> (param.getPlugin()) != nullptr && range.interval >= 1.0f && range.getRange().getLength() / range.interval <= 48.0f)
        return ControlForm::stepper;
    return ControlForm::dial;
}

juce::String pictureOf (const juce::String& choice)
{
    static const std::map<juce::String, juce::String> pictures {
        { "Sine", "sine" }, { "Triangle", "triangle" }, { "Saw", "saw" }, { "Square", "square" }, { "Random", "random" },
        { "Low pass", "lowPass" }, { "Low 12", "lowPass" }, { "Low 24", "lowPassSteep" }, { "Band pass", "bandPass" }, { "Band", "bandPass" },
        { "High pass", "highPass" }, { "High", "highPass" }, { "Notch", "notch" }, { "Off", "flat" },
        { "Piano", "piano" }, { "Electric", "electricPiano" }, { "Organ", "organ" }, { "Clav", "clav" }, { "Mallets", "mallets" } };
    const auto found = pictures.find (choice);
    return found != pictures.end() ? found->second : juce::String();
}

juce::StringArray twoWayWords (te::AutomatableParameter& param)
{
    const auto values = bothValues (param);
    auto a = juce::StringArray::fromTokens (values[0], " ", {}), b = juce::StringArray::fromTokens (values[1], " ", {});
    while (a.size() > 1 && b.size() > 1 && a[a.size() - 1] == b[b.size() - 1])
    {
        a.remove (a.size() - 1);
        b.remove (b.size() - 1);
    }
    return { a.joinIntoString (" "), b.joinIntoString (" ") };
}

//==============================================================================
void ChoiceButton::setForm (ControlForm f, juce::StringArray p)
{
    form = f;
    parts = std::move (p);
    tagElement (*this, form == ControlForm::onOff ? "devices/switch" : "devices/button");
}

void ChoiceButton::setChosen (int now)
{
    if (std::exchange (chosen, now) != now)
        repaint();
}

bool ChoiceButton::showsAll() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    if (form == ControlForm::pictures)
        return getWidth() >= parts.size() * t.size.toggle;
    return form == ControlForm::twoWay
           && std::all_of (parts.begin(), parts.end(), [&] (auto& word) { return ThemeText::width (t, TextStyle::small, word) + (float) t.space.xxs <= (float) getWidth() / 2.0f; });
}

juce::Rectangle<float> ChoiceButton::partArea (int i) const
{
    const auto width = (float) getWidth() / (float) parts.size();
    return { (float) i * width, 0.0f, width, (float) getHeight() };
}

void ChoiceButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    auto& look = dynamic_cast<ThemeLookAndFeel&> (getLookAndFeel());
    const auto& t = ThemeLookAndFeel::theme (*this);
    const auto bounds = getLocalBounds().toFloat();
    if (form == ControlForm::onOff)
        return look.drawSwitch (g, *this, bounds.withSizeKeepingCentre ((float) t.size.switchWidth, bounds.getHeight()), chosen > 0);

    const auto side = (float) t.size.portalIcon;
    const auto picture = [&] (int i, juce::Rectangle<float> area) { paintIcon (g, t, iconNamed (t, parts[i]), area.withSizeKeepingCentre (side, side)); };
    if (! showsAll())
    {
        if (form != ControlForm::pictures)
            return TextButton::paintButton (g, highlighted, down);
        look.drawButtonBackground (g, *this, {}, highlighted, down);
        g.setColour (ThemeLookAndFeel::buttonInk (*this, down));
        return picture (chosen, bounds);
    }

    // Every part in one field, the one in use lit.
    paintMaterial (g, bounds, t.material (MaterialRole::inset, "devices/field"), { t, this });
    const auto& lit = t.material (MaterialRole::active, "devices/button");
    for (int i = 0; i < parts.size(); ++i)
    {
        const auto area = partArea (i);
        if (i == chosen)
            paintMaterial (g, area.reduced ((float) t.line), lit, { t, this });
        g.setColour (i == chosen ? textColour (t, lit, t.roles.textPrimary) : t.roles.textMuted);
        if (form == ControlForm::pictures)
            picture (i, area);
        else
            ThemeText::draw (g, t, TextStyle::small, parts[i], area, juce::Justification::centred);
    }
}

void ChoiceButton::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        if (onMenu != nullptr)
            onMenu();
        return;
    }
    if (showsAll())
        part = juce::jlimit (0, parts.size() - 1, (int) (e.position.x * (float) parts.size() / (float) getWidth()));
    const juce::Component::SafePointer<ChoiceButton> alive (this);
    TextButton::mouseDown (e);   // a list opens here
    if (alive != nullptr && getTriggeredOnMouseDown())
        part.reset();
}

void ChoiceButton::mouseUp (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        return;
    const juce::Component::SafePointer<ChoiceButton> alive (this);
    TextButton::mouseUp (e);
    if (alive != nullptr)
        part.reset();
}

//==============================================================================
namespace
{
/** A press that isn't this button's: what it stands on takes a right-click. */
bool passOn (juce::Component& button, const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu())
        return false;
    if (auto* under = button.getParentComponent())
        under->mouseDown (e.getEventRelativeTo (under));
    return true;
}
} // namespace

GroupTitle::GroupTitle (const juce::String& text) : juce::Button (text)
{
    setWantsKeyboardFocus (false);
    setTooltip ("Click to fold or unfold these controls.");
}

void GroupTitle::setFolded (bool now)
{
    if (std::exchange (folded, now) != now)
        repaint();
}

void GroupTitle::mouseDown (const juce::MouseEvent& e)
{
    if (! passOn (*this, e))
        Button::mouseDown (e);
}

void GroupTitle::paintButton (juce::Graphics& g, bool over, bool)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    g.setColour (over ? t.roles.textPrimary : t.roles.textMuted);
    auto area = getLocalBounds().toFloat();
    paintChevron (g, t, area.removeFromLeft ((float) t.space.l).getCentre(), folded ? Chevron::right : Chevron::down);
    ThemeText::draw (g, t, TextStyle::label, getName(), area, juce::Justification::centredLeft);
}

//==============================================================================
PictureButton::PictureButton (const juce::String& name, const juce::String& iconName) : juce::Button (name), icon (iconName)
{
    setWantsKeyboardFocus (false);
    setTooltip (name);
}

void PictureButton::mouseDown (const juce::MouseEvent& e)
{
    if (! passOn (*this, e))
        Button::mouseDown (e);
}

void PictureButton::setFaint (bool now)
{
    if (std::exchange (faint, now) != now)
        repaint();
}

void PictureButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    getLookAndFeel().drawButtonBackground (g, *this, {}, highlighted, down);
    g.setColour (ThemeLookAndFeel::buttonInk (*this, down).withMultipliedAlpha (faint ? 0.5f : 1.0f));
    paintIcon (g, t, iconNamed (t, icon), getLocalBounds().toFloat().withSizeKeepingCentre ((float) t.size.portalIcon, (float) t.size.portalIcon));
}
} // namespace wwd
