#pragma once

#include "Actions.h"
#include "ColourMenu.h"
#include "Selection.h"
#include "engine/Song.h"
#include "engine/Tracks.h"

namespace wwd
{
/** What a track's header and its mixer strip share (tracks.md): how a click selects, what a button does to several
    selected tracks, and the menu's organising items. */

/** A press on a track: Ctrl (Cmd) adds or takes it away, Shift selects up to it, otherwise it alone. On one of several
    already selected, a right-click keeps them (its menu is for all of them), and so does a plain press (it may be the
    start of a drag): returns false then. Either way tracks are what's picked now, not clips; but a right-click on a track
    in the stretch of time picked keeps the stretch, which its menu can bounce. */
inline bool clickTrack (Selection& selection, te::Track& track, const juce::ModifierKeys& mods)
{
    if (const auto range = selection.getRange(); mods.isPopupMenu() && range.has_value() && ! range->isCursor() && range->tracks.contains (&track))
        return true;
    const auto keeps = selection.isSelected (track) && selection.getTracks().size() > 1;
    if (mods.isPopupMenu())
    {
        if (! keeps)
            selection.selectTrack (&track);
    }
    else if (mods.isCommandDown())
        selection.toggleTrack (track);
    else if (mods.isShiftDown())
        selection.extendTracksTo (track);
    else if (! keeps)
        selection.selectTrack (&track);
    selection.pickTracks();
    return ! keeps || mods.isAnyModifierKeyDown() || mods.isPopupMenu();
}

/** Switches the clicked track's state, and gives the others the same. */
inline void toggleTogether (const juce::Array<te::Track*>& tracks, te::Track& clicked, bool (*is) (te::Track&), void (*toggle) (te::Track&))
{
    const auto to = ! is (clicked);
    for (auto* track : tracks)
        if (is (*track) != to)
            toggle (*track);
}

inline void addOrganiseItems (juce::PopupMenu& menu, Actions& actions, ActionScope* scope, Selection& selection, te::Track& track, const Theme& theme)
{
    const auto choose = [ref = te::makeSafeRef (track), &selection] (int index)
    {
        if (auto* t = ref.get())
        {
            t->edit.getUndoManager().beginNewTransaction();
            setColours (selection.tracksFor (*t), index);
        }
    };
    const auto picked = hasPickedColour (track);
    auto colours = colourMenu (theme, picked ? colourIndex (track) : -1, choose);
    colours.addSeparator();
    colours.addItem ("As the theme colours it", true, ! picked, [choose] { choose (-1); });
    menu.addSubMenu ("Colour", colours);
    for (auto* id : { "track.group", "track.ungroup", "track.soloSafe" })
        actions.addTo (menu, id, scope);
    if (auto* audio = dynamic_cast<te::AudioTrack*> (&track); audio != nullptr && takesSounds (*audio))
        actions.addTo (menu, "track.transposeInput", scope);
}
} // namespace wwd
