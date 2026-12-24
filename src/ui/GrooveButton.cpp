#include "GrooveButton.h"
#include "PortalRows.h"
#include "OperationCard.h"
#include "PortalRows.h"
#include "theme/Material.h"
#include "theme/ThemeLookAndFeel.h"
#include "theme/ThemeText.h"

namespace wwd
{
namespace
{
constexpr float chosenAmount = 50.0f;     // DRAFT: a template chosen while the groove is off starts here
constexpr float percentPerPixel = 0.5f;   // a drag on the button
constexpr int clickSlop = 3;

juce::String percent (double v) { return juce::String (juce::roundToInt (v)) + "%"; }
} // namespace

GrooveButton::GrooveButton (std::function<te::MidiClip*()> c, Actions& a, ActionScope& s) : clipOf (std::move (c)), actions (a), scope (s)
{
    setWantsKeyboardFocus (false);
    setTooltip ("The clip's groove: swing, or a feel taken from another clip. Drag up or down to change the amount; "
                "click for the list.");   // DRAFT wording
    refresh();
}

void GrooveButton::refresh()
{
    auto* clip = clipOf();
    setEnabled (clip != nullptr);
    setButtonText (clip != nullptr ? grooveLabel (grooveOf (*clip)) : juce::String ("No groove"));
}

int GrooveButton::idealWidth() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    return juce::roundToInt (ThemeText::width (t, TextStyle::body, grooveLabel ({ "Swing 16ths", 100.0f }))) + 2 * t.space.l;
}

void GrooveButton::mouseDown (const juce::MouseEvent& e)
{
    dragging = false;
    if (auto* clip = clipOf())
        dragFrom = grooveOf (*clip);
    TextButton::mouseDown (e);
}

void GrooveButton::mouseDrag (const juce::MouseEvent& e)
{
    auto* clip = clipOf();
    if (clip == nullptr || dragFrom.isOff() || (! dragging && e.getDistanceFromDragStart() <= clickSlop))
        return TextButton::mouseDrag (e);
    if (! dragging)
        clip->edit.getUndoManager().beginNewTransaction();   // the whole drag is one undo step
    dragging = true;
    auto g = dragFrom;
    g.amount = juce::jlimit (0.0f, 100.0f, dragFrom.amount + (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) * percentPerPixel);
    if (! (g == grooveOf (*clip)))
        setGroove (*clip, g);
    refresh();
}

void GrooveButton::mouseUp (const juce::MouseEvent& e)
{
    if (dragging)
    {
        dragging = false;
        setState (buttonNormal);
        return;
    }
    TextButton::mouseUp (e);
}

void GrooveButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    if (! dropDown)
        return TextButton::paintButton (g, highlighted, down);
    // A drop-down field (the operations panel's picker): an inset well with the name at its left, not a header's look.
    paintMaterial (g, getLocalBounds().toFloat(), t.material (down ? MaterialRole::active : MaterialRole::inset, "arrangement/notes/portal/field"),
                   { t, this, highlighted && ! down });
    g.setColour (isEnabled() ? t.roles.textPrimary : t.roles.textDisabled);
    ThemeText::draw (g, t, TextStyle::body, getButtonText(), getLocalBounds().toFloat().reduced ((float) t.space.m, 0.0f), juce::Justification::centredLeft);
    paintChevron (g, t, { (float) getWidth() - (float) t.space.m - (float) t.space.xs, (float) getHeight() / 2.0f }, Chevron::down);
}

void GrooveButton::clicked()
{
    showMenu();
}

void GrooveButton::showMenu()
{
    auto* clip = clipOf();
    if (clip == nullptr)
        return;
    const auto now = grooveOf (*clip);
    juce::Component::SafePointer<GrooveButton> safe (this);
    const auto choose = [safe] (juce::String name)
    {
        return [safe, name]
        {
            auto* c = safe != nullptr ? safe->clipOf() : nullptr;
            if (c == nullptr)
                return;
            auto g = grooveOf (*c);
            if (g.isOff() || g.amount <= 0.0f)
                g.amount = chosenAmount;
            g.name = name;
            c->edit.getUndoManager().beginNewTransaction();
            setGroove (*c, name.isEmpty() ? GrooveSettings() : g);
            safe->refresh();
        };
    };

    juce::PopupMenu menu;
    menu.addItem ("None", true, now.isOff(), choose ({}));
    for (const auto& g : builtInGrooves())
        menu.addItem (g.name, true, now.name == g.name, choose (g.name));
    if (const auto own = songGrooves (clip->edit); ! own.empty())
    {
        menu.addSeparator();
        for (const auto& g : own)
            menu.addItem (g.name, true, now.name == g.name, choose (g.name));
    }
    // Kept for every song, those this song hasn't taken yet (one of its own may have the same name).
    const auto saved = savedGrooves (clip->edit.engine);
    juce::PopupMenu mine;
    for (const auto& g : saved)
        if (const auto here = findGroove (clip->edit, g.name); ! here.has_value() || ! (*here == g))
            mine.addItem (g.name, [safe, g]
            {
                auto* c = safe != nullptr ? safe->clipOf() : nullptr;
                if (c == nullptr)
                    return;
                auto settings = grooveOf (*c);
                settings.amount = 100.0f;   // it was shaped to be heard whole
                settings.velocity = 100.0f;
                c->edit.getUndoManager().beginNewTransaction();
                useSavedGroove (*c, g, settings);
                safe->refresh();
            });
    if (mine.getNumItems() > 0)
        menu.addSubMenu ("My grooves", mine);
    menu.addSeparator();
    actions.addTo (menu, "notes.shapeGroove", &scope);
    if (listsAmounts)
        menu.addItem ("Amounts...", ! now.isOff(), false, [safe] { if (safe != nullptr) safe->showAmounts(); });
    const auto isOwn = findGroove (clip->edit, now.name).has_value()
                    && std::none_of (builtInGrooves().begin(), builtInGrooves().end(), [&] (auto& g) { return g.name == now.name; });
    if (isOwn)
    {
        menu.addItem ("Rename " + now.name + "...", [safe, name = now.name] { if (safe != nullptr) safe->rename (name); });
        const auto kept = std::find_if (saved.begin(), saved.end(), [&] (auto& g) { return g.name == now.name; });
        const auto groove = *findGroove (clip->edit, now.name);
        if (kept == saved.end() || ! (*kept == groove))
            menu.addItem (kept == saved.end() ? "Keep in my grooves" : "Update my grooves", [safe, groove]
            {
                if (auto* c = safe != nullptr ? safe->clipOf() : nullptr; c != nullptr && ! saveGroove (c->edit.engine, groove))
                    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Couldn't keep the groove", "Its file couldn't be written in the app's settings folder.");
            });
        else
            menu.addItem ("Remove from my grooves", [safe, name = now.name]
            {
                if (auto* c = safe != nullptr ? safe->clipOf() : nullptr)
                    forgetGroove (c->edit.engine, name);
            });
        menu.addItem ("Delete " + now.name + " from this song", [safe, name = now.name]
        {
            if (auto* c = safe != nullptr ? safe->clipOf() : nullptr)
            {
                c->edit.getUndoManager().beginNewTransaction();
                deleteGroove (c->edit, name);
                safe->refresh();
            }
        });
    }
    menu.addSeparator();
    actions.addTo (menu, "notes.extractGroove", &scope);
    actions.addTo (menu, "notes.commitGroove", &scope);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this));
}

void GrooveButton::showAmounts()
{
    if (onAmounts != nullptr)
        return onAmounts();
    auto* clip = clipOf();
    if (clip == nullptr)
        return;
    const auto before = grooveOf (*clip);
    clip->edit.getUndoManager().beginNewTransaction();   // every move while it's open is one undo step
    juce::Component::SafePointer<GrooveButton> safe (this);
    const auto set = [safe, before] (const std::vector<double>& v)
    {
        if (auto* c = safe != nullptr ? safe->clipOf() : nullptr)
        {
            auto g = before;
            g.amount = (float) v[0];
            g.velocity = (float) v[1];
            g.random = timeFromSlider (v[2], before.random.unit);
            setGroove (*c, g);
            safe->refresh();
        }
    };
    const TimeValue mostRandom = TimeValue { 0.125 }.in (before.random.unit, { 0.25, 2.0 });   // a 1/32 (at 120 BPM)
    OperationCard::show (before.name,
                         { { "Amount", 0.0, 100.0, 1.0, before.amount, percent },
                           { "Velocity", -100.0, 100.0, 1.0, before.velocity, percent },
                           { "Random", 0.0, timeToSlider (mostRandom), 1.0, timeToSlider (before.random),
                             [unit = before.random.unit] (double v) { return v <= 0.0 ? juce::String ("Off") : eitherWay (timeFromSlider (v, unit)); } } },
                         set,
                         [safe, before] (bool keep)
                         {
                             auto* c = safe != nullptr ? safe->clipOf() : nullptr;
                             if (c == nullptr || keep)
                                 return;
                             setGroove (*c, before);   // Esc: as it was (within the same undo step)
                             safe->refresh();
                         },
                         getScreenBounds());
}

void GrooveButton::rename (const juce::String& name)
{
    juce::Component::SafePointer<GrooveButton> safe (this);
    auto* window = new juce::AlertWindow ("Rename groove", {}, juce::MessageBoxIconType::NoIcon, this);
    window->addTextEditor ("name", name);
    window->addButton ("Rename", 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    window->enterModalState (true, juce::ModalCallbackFunction::create ([window, safe, name] (int result)
    {
        auto* c = safe != nullptr ? safe->clipOf() : nullptr;
        if (result != 1 || c == nullptr)
            return;
        c->edit.getUndoManager().beginNewTransaction();
        renameGroove (c->edit, name, window->getTextEditorContents ("name"));
        safe->refresh();
    }), true);
}

PortalRow grooveRow (const juce::String& id, std::function<te::MidiClip*()> clipOf, Actions& actions, ActionScope& scope, std::function<void()> onAmounts)
{
    auto row = rowOf (PortalRow::Kind::custom, id, "Groove", "The clip's groove: swing, or a feel taken from another clip. Drag it up or down for how much plays");
    row.make = [=, &actions, &scope]
    {
        auto b = std::make_unique<GrooveButton> (clipOf, actions, scope);
        b->dropDown = true;
        b->onAmounts = onAmounts;
        return b;
    };
    row.update = [] (juce::Component& c) { static_cast<GrooveButton&> (c).refresh(); };
    row.beside = true;
    return row;
}
} // namespace wwd
