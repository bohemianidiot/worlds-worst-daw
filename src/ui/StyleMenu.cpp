#include "StyleMenu.h"
#include "InnerDock.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace wwd::styleMenu
{
namespace
{
void addItem (juce::PopupMenu& menu, const StyleTarget& target)
{
    if (target.thing == nullptr || open == nullptr)
        return;
    if (menu.getNumItems() > 0)
        menu.addSeparator();
    const auto label = juce::String (target.thing->label);
    const auto isPanel = target.panel == target.thing->key;
    menu.addItem ("Style " + (isPanel ? "the " + label + " panel" : label.toLowerCase()) + juce::String (juce::CharPointer_UTF8 ("\xe2\x80\xa6")), [target]
    {
        if (open != nullptr)
            open (target);
    });
}

bool styleable (const juce::Component& c)
{
    for (auto* p = &c; p != nullptr; p = p->getParentComponent())
        if (dynamic_cast<const juce::TextEditor*> (p) != nullptr || dynamic_cast<const juce::AudioProcessorEditor*> (p) != nullptr)
            return false;
    return true;
}

std::function<void (const StyleTarget&)> picked;   // while a part is picked: who's told

class Fallback final : public juce::MouseListener
{
public:
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (picked != nullptr || ! e.mods.isPopupMenu() || e.eventComponent == nullptr || ! styleable (*e.eventComponent))
            return;
        // A moment later, once every handler of this click has run: if none opened a menu, offer the Style item.
        juce::Component::SafePointer<juce::Component> c (e.eventComponent);
        const auto where = e.getPosition();
        juce::MessageManager::callAsync ([c, where]
        {
            if (c == nullptr || juce::ModalComponentManager::getInstance()->getNumModalComponents() > 0)
                return;
            juce::PopupMenu menu;
            addItem (menu, targetAt (*c, where));
            if (menu.getNumItems() > 0)
                menu.showMenuAsync ({});
        });
    }
};

/** How far the element at `where` reaches, for something a component draws itself: outwards from there until it's another. */
juce::Rectangle<int> extentOf (const DrawsElements& draws, const juce::String& name, juce::Point<int> where, juce::Rectangle<int> bounds)
{
    constexpr int step = 3;
    const auto reach = [&] (juce::Point<int> by)
    {
        auto p = where;
        const auto same = [&] (juce::Point<int> next)
        {
            const auto* there = bounds.contains (next) ? draws.elementAt (next) : nullptr;
            return there != nullptr && name == there;
        };
        while (same (p + by))
            p += by;
        return p;
    };
    return juce::Rectangle<int> (juce::Point<int> (reach ({ -step, 0 }).x, reach ({ 0, -step }).y),
                                 juce::Point<int> (reach ({ step, 0 }).x, reach ({ 0, step }).y)).expanded (step).getIntersection (bounds);
}

void finishPicking (const StyleTarget&);

/** Over a whole window while a part is picked: what's under the mouse is outlined and named, and nothing else hears it. */
class PickLayer final : public juce::Component
{
public:
    explicit PickLayer (juce::Component& window)
    {
        setAlwaysOnTop (true);
        setMouseCursor (juce::MouseCursor::CrosshairCursor);
        window.addAndMakeVisible (*this);
        parentSizeChanged();
    }

    void parentSizeChanged() override
    {
        if (auto* p = getParentComponent())
            setBounds (p->getLocalBounds());
    }

    /** The Look panel stays in reach. */
    bool hitTest (int x, int y) override
    {
        if (looking)
            return false;
        const auto* c = under ({ x, y });
        return c == nullptr || zoneOf (*c) != Zone::look;
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        StyleTarget now;
        if (auto* c = under (e.getPosition()))
        {
            now = targetAt (*c, c->getLocalPoint (this, e.getPosition()));
            now.area = getLocalArea (c, now.area);
        }
        target = now;
        mouse = e.position;
        repaint();
    }
    void mouseDrag (const juce::MouseEvent& e) override { mouseMove (e); }
    void mouseExit (const juce::MouseEvent&) override { target = {}; repaint(); }

    void mouseUp (const juce::MouseEvent& e) override
    {
        mouseMove (e);
        juce::MessageManager::callAsync ([t = target] { finishPicking (t); });   // it takes this away
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        if (auto* c = under (e.getPosition()))
            c->mouseWheelMove (e.getEventRelativeTo (c), wheel);
    }

    void paint (juce::Graphics& g) override
    {
        if (target.thing == nullptr)
            return;
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto colour = t.partsOf ("window/drop").drop.colour.value_or (t.roles.accent);
        paintLanding (g, t, target.area, colour);
        paintDragWords (g, t, target.thing->label, mouse, getLocalBounds().toFloat(), colour);
    }

private:
    StyleTarget target;
    juce::Point<float> mouse;
    bool looking = false;

    juce::Component* under (juce::Point<int> p)
    {
        const juce::ScopedValueSetter<bool> through (looking, true);
        auto* c = getParentComponent()->getComponentAt (p);
        return c != nullptr && styleable (*c) ? c : nullptr;
    }
};

std::vector<std::unique_ptr<PickLayer>> layers;

void finishPicking (const StyleTarget& target)
{
    layers.clear();
    if (const auto tell = std::exchange (picked, nullptr))
        tell (target);
}
} // namespace

const look::Thing* thingOf (const ElementInfo& element)
{
    const juce::String name (element.name);
    if (! name.containsChar ('/'))
        return look::findThing (look::panelKey (element.zone));
    for (const auto& wanted : { name, "window/" + name.fromFirstOccurrenceOf ("/", false, false) })
        for (const auto& thing : look::things())
            if (! thing.code && std::any_of (thing.elements.begin(), thing.elements.end(), [&] (const char* e) { return wanted == e; }))
                return &thing;
    return element.part != nullptr ? look::findThing (element.part) : nullptr;
}

StyleTarget targetAt (juce::Component& clicked, juce::Point<int> where)
{
    const auto zone = zoneOf (clicked);
    if (zone == Zone::look)
        return {};
    StyleTarget out;
    out.panel = look::panelKey (zone);
    if (auto* draws = dynamic_cast<DrawsElements*> (&clicked))
        if (const auto* name = draws->elementAt (where))
            if (const auto* element = findElement (name))
                if ((out.thing = thingOf (*element)) != nullptr)
                {
                    out.area = extentOf (*draws, name, where, clicked.getLocalBounds());
                    return out;
                }
    for (auto* c = &clicked; c != nullptr; c = c->getParentComponent())
    {
        const auto isPanel = zoneRootOf (*c).has_value();
        if (const auto* element = elementOf (*c); element != nullptr && ! isPanel)
            out.thing = thingOf (*element);
        else if (isPanel)
            out.thing = look::findThing (out.panel);
        if (out.thing == nullptr)
            continue;
        if (const auto* button = dynamic_cast<juce::Button*> (c); button != nullptr && button->getToggleState() && out.thing == look::findThing ("button"))
            out.thing = look::findThing ("button.on");
        out.area = clicked.getLocalArea (c, c->getLocalBounds());
        break;
    }
    return out;
}

void show (juce::PopupMenu menu)
{
    if (auto* c = juce::Desktop::getInstance().getMainMouseSource().getComponentUnderMouse(); c != nullptr && styleable (*c))
        addItem (menu, targetAt (*c, c->getMouseXYRelative()));
    menu.showMenuAsync ({});
}

void installFallback()
{
    static Fallback fallback;
    juce::Desktop::getInstance().addGlobalMouseListener (&fallback);
}

void pick (std::function<void (const StyleTarget&)> onPicked)
{
    stopPicking();
    picked = std::move (onPicked);
    auto& desktop = juce::Desktop::getInstance();
    for (int i = 0; i < desktop.getNumComponents(); ++i)
        if (auto* window = dynamic_cast<juce::ResizableWindow*> (desktop.getComponent (i)); window != nullptr && window->isShowing())
            if (auto* content = window->getContentComponent(); content != nullptr && styleable (*content))
                layers.push_back (std::make_unique<PickLayer> (*content));
}

bool stopPicking()
{
    if (picked == nullptr)
        return false;
    finishPicking ({});
    return true;
}
} // namespace wwd::styleMenu
