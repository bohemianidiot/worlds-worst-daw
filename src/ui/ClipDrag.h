#pragma once

#include "engine/AudioEngine.h"

namespace wwd
{
/** A panel that takes clips dragged from another (session.md: between the arrangement and the Session grid). Positions
    are its own. */
class ClipDropTarget
{
public:
    virtual ~ClipDropTarget() = default;
    /** They're over `position`: show where they'd go. Returns whether they'd drop there. */
    virtual bool clipsOver (const juce::Array<te::Clip*>&, juce::Point<int> position) = 0;
    /** They left, or were dropped. */
    virtual void clipsGone() = 0;
    /** Called right after clipsOver() said yes. Copies them in, joining the drag's undo step. */
    virtual void dropClips (const juce::Array<te::Clip*>&, juce::Point<int> position) = 0;
};

/** The dragging side: a panel moving its own clips asks each time whether they've gone over another panel. */
class ClipDrag
{
public:
    /** Whether the mouse is over another panel that takes clips, which then shows where they'd land. */
    bool isOver (const juce::MouseEvent& e, const juce::Array<te::Clip*>& clips, juce::Component& from)
    {
        auto* under = juce::Desktop::getInstance().findComponentAt (e.getScreenPosition());
        while (under != nullptr && (under == &from || dynamic_cast<ClipDropTarget*> (under) == nullptr))
            under = under == &from ? nullptr : under->getParentComponent();
        if (under != over.getComponent())
            leave();
        over = under;
        if (auto* target = dynamic_cast<ClipDropTarget*> (under))
            takes = target->clipsOver (clips, position = under->getLocalPoint (nullptr, e.getScreenPosition()));
        return under != nullptr;
    }

    /** Lets go: true if they were over another panel, dropped there or not. */
    bool drop (const juce::Array<te::Clip*>& clips)
    {
        auto* target = dynamic_cast<ClipDropTarget*> (over.getComponent());
        if (target != nullptr && takes)
            target->dropClips (clips, position);
        leave();
        return target != nullptr;
    }

    void leave()
    {
        if (auto* target = dynamic_cast<ClipDropTarget*> (over.getComponent()))
            target->clipsGone();
        over = nullptr;
        takes = false;
    }

private:
    juce::Component::SafePointer<juce::Component> over;
    juce::Point<int> position;
    bool takes = false;
};
} // namespace wwd
