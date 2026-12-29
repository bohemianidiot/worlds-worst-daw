#pragma once

#include "Actions.h"

namespace wwd
{
/** A key as the app names it. On a Mac, the keys a MacBook hasn't got say how to press them: "home (Fn+Left)". */
juce::String keyText (const juce::KeyPress&);

/** The keys that run each action (docs/systems/actions.md "The shortcut editor"): the defaults, and what the user changed.
    Kept by the action's id, so a new action in the list moves nothing, and a changed default reaches everyone who hadn't
    changed that action. Says when it changes. */
class Shortcuts final : public juce::ChangeBroadcaster
{
public:
    juce::Array<juce::KeyPress> keysOf (const juce::String& id) const;
    /** The action a key runs, or an empty string. */
    juce::String ownerOf (const juce::KeyPress&) const;
    bool isChanged (const juce::String& id) const { return changed.contains (id); }
    bool anyChanged() const { return ! changed.empty(); }

    /** Gives an action a key, instead of its others or beside them. A key runs one action: whichever had it loses it, and
        its id is returned (empty: none did). */
    juce::String assign (const juce::String& id, const juce::KeyPress&, bool beside);
    void removeKey (const juce::String& id, const juce::KeyPress&);
    /** Its default keys again, taken back from any action given them since. */
    void reset (const juce::String& id);
    void resetAll();

    /** A key an action can have: not Esc (it always backs out) and not a modifier by itself. */
    static bool canUse (const juce::KeyPress&);

    juce::String toText() const;             // only what the user changed
    void fromText (const juce::String&);     // actions it doesn't know are left out

private:
    std::map<juce::String, juce::Array<juce::KeyPress>> changed;

    void set (const juce::String& id, juce::Array<juce::KeyPress>);
};
} // namespace wwd
