#include "StyleMenu.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace wwd::styleMenu
{
namespace
{
StyleTier tierOf (const ElementInfo& info, Zone zone, juce::Component* c)
{
    StyleTier tier;
    tier.zone = zone;
    tier.label = info.label;
    tier.component = c;
    if (info.role.has_value() && info.part == nullptr)
    {
        tier.kind = StyleTier::Kind::material;
        tier.role = *info.role;
    }
    else
    {
        tier.kind = StyleTier::Kind::part;
        tier.part = info.part;
    }
    return tier;
}

bool sameTier (const StyleTier& a, const StyleTier& b)
{
    return a.kind == b.kind && a.role == b.role && a.part == b.part;
}

void addItems (juce::PopupMenu& menu, const StyleTarget& target)
{
    if (target.tiers.empty())
        return;
    if (menu.getNumItems() > 0)
        menu.addSeparator();
    for (auto i = target.tiers.size(); i-- > 0;)
    {
        const auto& tier = target.tiers[i];
        const auto label = tier.kind == StyleTier::Kind::everything ? juce::String ("Style everything")
                         : tier.kind == StyleTier::Kind::panel      ? "Style " + tier.label + " panel"
                                                                    : "Style " + tier.label.toLowerCase() + "s";
        if (tier.kind != StyleTier::Kind::everything && tier.kind != StyleTier::Kind::panel && i + 1 != target.tiers.size())
            continue;   // the menu offers the thing clicked, its panel and everything; the tab shows the rest
        menu.addItem (label + juce::String (juce::CharPointer_UTF8 ("\xe2\x80\xa6")), [target, i]
        {
            auto t = target;
            t.selected = i;
            if (open != nullptr)
                open (t);
        });
    }
}

bool styleable (const juce::Component& c)
{
    for (auto* p = &c; p != nullptr; p = p->getParentComponent())
        if (dynamic_cast<const juce::TextEditor*> (p) != nullptr || dynamic_cast<const juce::AudioProcessorEditor*> (p) != nullptr)
            return false;
    return true;
}

class Fallback final : public juce::MouseListener
{
public:
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (! e.mods.isPopupMenu() || e.eventComponent == nullptr || ! styleable (*e.eventComponent))
            return;
        // A moment later, once every handler of this click has run: if none opened a menu, offer the Style items.
        juce::Component::SafePointer<juce::Component> c (e.eventComponent);
        const auto where = e.getPosition();
        juce::MessageManager::callAsync ([c, where]
        {
            if (c == nullptr || juce::ModalComponentManager::getInstance()->getNumModalComponents() > 0)
                return;
            const auto target = tiersAt (*c, where);
            if (target.tiers.empty())
                return;
            juce::PopupMenu menu;
            addItems (menu, target);
            menu.showMenuAsync ({});
        });
    }
};
} // namespace

StyleTarget tiersAt (juce::Component& clicked, juce::Point<int> where)
{
    StyleTarget target;
    const auto zone = zoneOf (clicked);
    if (zone == Zone::window || zone == Zone::settings)   // Settings styles the app, not itself
        return target;

    target.tiers.push_back ({ StyleTier::Kind::everything, zone, MaterialRole::panel, {}, "Everything", {} });

    // From the zone's root down to the thing clicked.
    std::vector<juce::Component*> path;
    juce::Component* root = nullptr;
    for (auto* p = &clicked; p != nullptr; p = p->getParentComponent())
    {
        path.insert (path.begin(), p);
        if (zoneRootOf (*p).has_value())
        {
            root = p;
            break;
        }
    }
    target.tiers.push_back ({ StyleTier::Kind::panel, zone, MaterialRole::panel, {}, zoneLabel (zone), root });

    const auto add = [&] (const ElementInfo* info, juce::Component* c)
    {
        if (info == nullptr || juce::String (info->name) == zoneKey (zone))
            return;
        auto tier = tierOf (*info, zone, c);
        if (! sameTier (tier, target.tiers.back()))
            target.tiers.push_back (tier);
    };
    for (auto* c : path)
        if (c != root)
            add (elementOf (*c), c);
    if (auto* draws = dynamic_cast<DrawsElements*> (&clicked))
        if (const auto* name = draws->elementAt (where))
            add (findElement (name), &clicked);

    target.selected = target.tiers.size() - 1;
    return target;
}

void show (juce::PopupMenu menu)
{
    if (auto* c = juce::Desktop::getInstance().getMainMouseSource().getComponentUnderMouse(); c != nullptr && styleable (*c))
        addItems (menu, tiersAt (*c, c->getMouseXYRelative()));
    menu.showMenuAsync ({});
}

void installFallback()
{
    static Fallback fallback;
    juce::Desktop::getInstance().addGlobalMouseListener (&fallback);
}
} // namespace wwd::styleMenu
