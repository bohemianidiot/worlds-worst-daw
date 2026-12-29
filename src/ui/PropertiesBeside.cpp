#include "PropertiesBeside.h"
#include "PortalRows.h"

namespace wwd
{
PortalRow::Button actionButton (Actions& actions, ActionScope* scope, const juce::String& id, std::function<bool()> shown, const juce::String& name)
{
    const auto* action = findAction (id);
    PortalRow::Button b { name.isNotEmpty() ? name : action->name, action->description, [&actions, scope, id] { actions.run (id, scope); },
                          [&actions, scope, id] { return actions.isEnabled (id, scope); }, std::move (shown) };
    b.on = [&actions, scope, id] { return actions.isTicked (id, scope); };
    return b;
}

PortalBlock quickBlock (const juce::String& window, std::vector<PortalRow::Button> buttons)
{
    PortalBlock b;
    b.id = "quick";
    b.heading = [] { return juce::String ("Quick actions"); };
    b.shown = [buttons] { return std::any_of (buttons.begin(), buttons.end(), [] (const PortalRow::Button& one) { return one.shown == nullptr || one.shown(); }); };
    b.rows = { rowOf (PortalRow::Kind::buttons, window + ".quick", {}, {}) };
    b.rows.front().buttons = std::move (buttons);
    return b;
}

PropertiesBeside::~PropertiesBeside() = default;

void PropertiesBeside::makeProperties (juce::Component& content, PortalDescription description, AppPropertyStorage* storage, Actions& actions, ActionScope& s, bool folded)
{
    self = &content;
    actionList = &actions;
    scope = &s;
    usual.propertiesFolded = folded;
    layout = usual;
    description.element = "arrangement/notes/portal";   // one look for every Properties panel
    portal = std::make_unique<Portal> (std::move (description), storage);
    portal->onPlaceChanged = [this]
    {
        const auto place = portal->getPlace();
        layout.properties = place.left ? DockSide::left : DockSide::right;
        if (place.folded != now.propertiesFolded || place.width != layout.propertiesWidth)
            layout.fold (NotesLayout::Part::properties, place.folded);
        layout.propertiesWidth = place.width;
        placed (true);
    };
    portal->onGripDrag = [this] (const juce::MouseEvent& grip)
    {
        dock.drag (grip, [this]
        {
            self->grabKeyboardFocus();   // Esc cancels
            const auto area = dock.getLocalBounds();
            const auto width = portal->widthIn (area.getWidth());
            return std::vector<InnerDock::Place> { { DockSide::left, area.withWidth (width), "Properties down the left" },
                                                   { DockSide::right, area.withLeft (area.getWidth() - width), "Properties down the right" } };
        });
    };
    portal->onGripDrop = [this]
    {
        if (const auto side = dock.drop())
        {
            auto place = portal->getPlace();
            place.left = *side == DockSide::left;
            portal->setPlace (place);
            portal->onPlaceChanged();
        }
    };
    dock.setVisible (false);
    now = layout;
    place();
    shown = std::make_unique<Shown> (*this);
    scope->handle ("view.properties", [this] { showProperties (! propertiesShown()); }, [this] { return hasSubject(); }, [this] { return propertiesShown(); });
    scope->handle ("notes.focusProperties", [this] { showProperties (true); portal->takeKeys(); }, [this] { return hasSubject(); });
}

void PropertiesBeside::showProperties (bool show)
{
    layout.propertiesShown = show;
    if (show)
        layout.fold (NotesLayout::Part::properties, false);
    placed (true);
}

void PropertiesBeside::place()
{
    portal->setPlace ({ now.properties == DockSide::left, now.propertiesFolded, now.propertiesWidth });
}

void PropertiesBeside::setInnerLayout (const juce::String& text)
{
    dock.cancel();
    layout = NotesLayout::fromString (text, usual);
    placed (false);
}

void PropertiesBeside::placed (bool byUser)
{
    now = layout;
    place();
    if (auto* panel = self->findParentComponentOfClass<Panel>())
    {
        panel->resized();
        panel->repaint();   // its header's Properties button
    }
    refreshProperties();
    if (! byUser)
        return;
    if (onInnerLayoutChanged != nullptr)
        onInnerLayoutChanged();
    if (actionList->onRun != nullptr)
        actionList->onRun();   // menus' ticks
}

void PropertiesBeside::refreshProperties()
{
    if (auto* panel = portal->getParentComponent(); panel != nullptr && portal->isVisible() != (layout.propertiesShown && hasSubject() && self->isVisible()))
        panel->resized();
    stale = ! portal->isShowing();
    if (! stale)
        portal->refresh();
}

void PropertiesBeside::addPanelMenu (juce::PopupMenu& menu) 
{
    actionList->addTo (menu, "view.properties", scope);
    actionList->addTo (menu, "notes.focusProperties", scope);
}

juce::Rectangle<int> PropertiesBeside::layOutProperties (juce::Component& panel, juce::Rectangle<int> area, bool collapsed)
{
    if (portal->getParentComponent() != &panel)
    {
        panel.addChildComponent (*portal);
        panel.addChildComponent (dock);
    }
    dock.setBounds (area);
    const auto show = layout.propertiesShown && hasSubject() && ! collapsed;
    if (! area.isEmpty())   // the room rule: they fold in a narrow panel
    {
        now = layout.withRoom (area, [&] (const NotesLayout& l) { return show ? area.withTrimmedRight (portal->widthIn (area.getWidth(), l.propertiesFolded)) : area; });
        place();
    }
    if (show)
    {
        const auto width = portal->widthIn (area.getWidth());
        portal->setBounds (layout.properties == DockSide::left ? area.removeFromLeft (width) : area.removeFromRight (width));
    }
    if (show && ! portal->isVisible())
        portal->refresh();   // nothing kept it up to date meanwhile
    portal->setVisible (show);
    return area;
}
} // namespace wwd
