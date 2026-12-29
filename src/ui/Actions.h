#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <map>

namespace wwd
{
/** A named action (docs/systems/actions.md): what a menu item, a shortcut, a right-click item, a button and the command
    palette all run. `id` is stable forever ("edit.delete"): saved shortcuts, MIDI mappings and scripts name it. */
struct ActionInfo
{
    juce::String id, name, category, description;
    juce::Array<juce::KeyPress> keys;   // default shortcuts (DRAFT)
};

/** Every action, by category in menu order. */
const std::vector<ActionInfo>& allActions();
const ActionInfo* findAction (const juce::String& id);

/** What an action does in one place: run it; whether it can run now (none: always); for a toggle, whether it's on;
    and a name for now (a workspace tab's), if not the action's own. */
struct ActionHandler
{
    std::function<void()> run;
    std::function<bool()> enabled, ticked;
    std::function<juce::String()> name;
};

/** Somewhere actions are handled: the app, or a panel's view (Reaper's sections). */
class ActionScope
{
public:
    virtual ~ActionScope() = default;
    ActionHandler& handle (const juce::String& id, std::function<void()> run, std::function<bool()> enabled = nullptr,
                           std::function<bool()> ticked = nullptr);
    const ActionHandler* handlerFor (const juce::String& id) const;
    /** Handles `id` here by asking `to`, which may be null for now: what another place does, reachable from here too.
        `first` runs before it (showing its panel). */
    void forward (const juce::String& id, std::function<const ActionScope*()> to, std::function<void()> first = nullptr);

private:
    std::map<juce::String, ActionHandler> handlers;
};

/** Runs actions: the focused panel's handler, else the app's (actions.md "Who runs it"). */
class Actions
{
public:
    explicit Actions (ActionScope& app) : app (app) {}

    /** The focused panel's scope, or null. */
    std::function<ActionScope*()> focused;
    /** An action's shortcut as menus show it (the key mappings', which a later editor changes). */
    std::function<juce::String (const juce::String& id)> shortcutOf;
    /** The keys that run an action now (a held tool key is told apart by them, midi-tools.md). */
    std::function<juce::Array<juce::KeyPress> (const juce::String& id)> keysOf;
    /** After any action runs (menus' ticks and greying follow). */
    std::function<void()> onRun;

    /** The handler `id` runs from `in`: in's own, else the app's; null if neither has one. */
    const ActionHandler* handlerFor (const juce::String& id, ActionScope* in) const;
    const ActionHandler* handlerFor (const juce::String& id) const { return handlerFor (id, focusedScope()); }
    bool isEnabled (const juce::String& id, ActionScope* in) const;
    bool isEnabled (const juce::String& id) const { return isEnabled (id, focusedScope()); }
    bool isTicked (const juce::String& id, ActionScope* in) const;
    bool isTicked (const juce::String& id) const { return isTicked (id, focusedScope()); }
    juce::String nameOf (const juce::String& id, ActionScope* in) const;
    juce::String nameOf (const juce::String& id) const { return nameOf (id, focusedScope()); }

    /** Runs `id` from `in` if it can run; false if it can't. It becomes the most recently used. */
    bool run (const juce::String& id, ActionScope* in);
    bool run (const juce::String& id) { return run (id, focusedScope()); }

    /** A menu item for `id` as run from `in`: its name (or `label`, where a submenu says the rest), shortcut, tick and
        greying. */
    void addTo (juce::PopupMenu&, const juce::String& id, ActionScope* in, const juce::String& label = {}, std::unique_ptr<juce::Drawable> icon = nullptr);

    /** Most recently run first (the palette's order), at most `recentCount`. */
    juce::StringArray recent;
    static constexpr int recentCount = 8;   // DRAFT

private:
    ActionScope& app;
    ActionScope* focusedScope() const { return focused != nullptr ? focused() : nullptr; }
};

/** The palette's search (actions.md "Command palette"): every action matching `text`, best first: the name starts
    with it, then a word of the name does, then the text is in "category name", then its letters are, in order; ties
    go to the more recently used, then by name. Empty text: every action, the recently used first. */
std::vector<const ActionInfo*> searchActions (const juce::String& text, const juce::StringArray& recent);
} // namespace wwd
