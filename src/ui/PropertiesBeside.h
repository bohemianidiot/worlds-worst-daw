#pragma once

#include "Actions.h"
#include "InnerDock.h"
#include "NotesLayout.h"
#include "Panel.h"
#include "Portal.h"

namespace wwd
{
/** An action as a button in Properties, shown while `shown` holds, by its own name unless given a shorter one; lit while it's ticked. */
PortalRow::Button actionButton (Actions&, ActionScope*, const juce::String& id, std::function<bool()> shown, const juce::String& name = {});
/** *Quick actions*, the last block of a window's Tool tab: the likely next steps, as they apply. */
PortalBlock quickBlock (const juce::String& window, std::vector<PortalRow::Button>);

/** A panel's content whose Properties sit beside it (properties-portal.md "The portal, in every window"): the content
    describes them, its Panel lays them out at one side of it, and the workspace keeps where. The content needn't know how
    much room they take. (The Notes panel has more parts than this and lays its own out.) Everything has the same behaviour:
    P and the header's button open and close them, the header drags to the other side, the edge drags the width. */
class PropertiesBeside : public PanelMenu,
                         public InnerLayoutOwner
{
public:
    ~PropertiesBeside() override;

    bool hasProperties() const override { return true; }
    /** Open: a folded strip isn't, so P and the button open that too. */
    bool propertiesShown() const override { return now.propertiesShown && ! now.propertiesFolded; }
    void showProperties (bool) override;
    juce::String innerLayout() const override { return layout.toString (usual); }
    void setInnerLayout (const juce::String&) override;
    void addPanelMenu (juce::PopupMenu&) override;

    /** Its panel's: puts Properties in `panel` at their side of `area`, and returns what's left for the content. */
    juce::Rectangle<int> layOutProperties (juce::Component& panel, juce::Rectangle<int> area, bool collapsed);

    Portal& propertiesPanel() { return *portal; }

protected:
    /** Once, as the content is made. `folded`: they start as a strip down the side (a panel that needs its width). */
    void makeProperties (juce::Component& content, PortalDescription, AppPropertyStorage*, Actions&, ActionScope&, bool folded);
    /** Something they show may have changed. Call it as often as you like: while they can't be seen it only notes that,
        and they catch up once they can. */
    void refreshProperties();
    /** Whether there's anything for them to be about (the Audio panel with no clip has none). */
    virtual bool hasSubject() const { return true; }

private:
    juce::Component* self = nullptr;
    Actions* actionList = nullptr;
    ActionScope* scope = nullptr;
    std::unique_ptr<Portal> portal;
    /** Their panel comes back into view (its tab, its workspace). */
    struct Shown final : juce::ComponentMovementWatcher
    {
        explicit Shown (PropertiesBeside& o) : ComponentMovementWatcher (o.portal.get()), owner (o) {}
        void componentMovedOrResized (bool, bool) override {}
        void componentPeerChanged() override {}
        void componentVisibilityChanged() override { if (owner.stale) owner.refreshProperties(); }
        PropertiesBeside& owner;
    };
    std::unique_ptr<Shown> shown;
    bool stale = false;
    InnerDock dock;
    NotesLayout usual, layout;   // only their Properties part
    NotesLayout now;             // `layout` in the room there is (NotesLayout::withRoom)
    void place();                // the portal, as `now` has it
    void placed (bool byUser);
};
} // namespace wwd
