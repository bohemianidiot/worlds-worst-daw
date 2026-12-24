#pragma once

#include "engine/NoteLayers.h"
#include "Actions.h"
#include "Portal.h"

namespace wwd
{
/** Before a control's full name: "notes.adjust.humanize.timing" (what M13 drives and a preset keeps). */
inline const juce::String adjustPrefix { "notes.adjust." };

/** The Notes panel's adjustments (properties-portal.md "Adjustments as layers"): Quantize, Velocity, Groove, Humanize, Length,
    Transpose, Reverse and Mirror, as tabs of its Properties panel (described in NoteAdjustmentTabs.cpp). Each kind has a
    **resting** one, at neutral, that does nothing until one of its **amounts** is moved; that puts it on the selected notes (or
    all of them) as a layer of the clip (NoteLayers.h), and from then on it's a tab of its own that reads and writes that
    layer. **Options** say how; the last ones used are where the next one starts, and are saved for you. Groove is the clip's
    live setting, not a layer: its controls change the clip as they move. Every drag, typed value or choice is one undo step. */
class NoteAdjustments final
{
public:
    /** What the tabs need from the Notes panel. */
    struct Host
    {
        std::function<std::vector<Note>()> targets;                  // the selected notes, or all
        std::function<std::set<NoteId>()> selection;                 // the selected notes, or none
        std::function<void()> notesChanged;                          // a layer changed the clip's notes
        std::function<NotePlace()> place;                            // where the notes sit, and the grid in use
        std::function<te::MidiClip*()> clip;                         // the one shown; may be null
        std::function<juce::String()> actsOn;                        // what a resting one would act on: "12 notes", "whole clip"
        std::function<void (const std::set<NoteId>&)> light;         // the notes of the one the mouse is on (none: no more)
        std::function<std::optional<NoteMoment>()> now;              // the playhead in the clip, for what sources give there
        std::function<int()> pass = [] { return 0; };                // the pass of its loop the notes are shown in
    };

    /** `storage`: where the options are kept (none: for the session). */
    NoteAdjustments (te::Edit&, Actions&, ActionScope&, Host, AppPropertyStorage* storage);
    ~NoteAdjustments();

    /** The tabs, for the Properties panel: the layers on the selected notes (nothing selected: all of the clip's) in the order
        they work, then the resting one of each kind. Their rows read and write this object, which outlives the panel. */
    std::vector<PortalTab> tabs();
    /** Called when `tabs` has others to list (after a drag, if one is going on), and after anything here changes. */
    std::function<void()> onTabsChanged, onChanged;

    /** One change to a tab's value by name ("velocity", "add"), as a control would make it, in its own undo step; a length by its
        amount, in its unit. `tab`: a tab's id, or a kind: the first one showing, else the resting one. */
    void setValue (const juce::String& tab, const juce::String& name, double value);
    double value (const juce::String& tab, const juce::String& name) const;
    /** How far a source moves an amount (none: no more), as part of the caller's undo step; on a resting tab this puts it on the
        notes, as a first tweak does. */
    void setDrive (const juce::String& tab, const juce::String& amount, const juce::String& source, std::optional<float> by);
    /** Every control to where it starts and the notes back as they were under it; it rests again. One undo step. */
    void reset (const juce::String& tab);
    /** The id of a kind's first layer showing (empty: none). */
    juce::String placedTab (const juce::String& kind) const;
    /** One at work, dragged to before another (empty: last). One undo step. */
    void move (const juce::String& tab, const juce::String& before);
    /** Reads the clip's layers and groove, and what's selected, again. */
    void refresh();

    /** Quantize's options as last used, for Q (its amounts at 0: Q has its own strength). */
    QuantizeOptions quantizeOptions() const;
    /** The same as saved, for Q where there's no Notes panel (the arrangement). */
    static QuantizeOptions quantizeOptions (AppPropertyStorage*);
    /** Humanize's options as last used, for Humanize now (its amounts at 0: that has its own). */
    HumanizeOptions humanizeOptions() const;
    /** What *From this clip* takes. */
    GrooveTake grooveTake() const;

private:
    /** What a kind's controls are: their names, which are amounts and which options, and where each starts. */
    struct Kind
    {
        juce::String id, name;
        juce::StringArray amounts, options;
        LayerValues defaults;
        bool isGroove() const { return id == "groove"; }
    };
    /** One tab: a layer of the clip, or a resting one (`layer` 0). */
    struct Tab
    {
        juce::String id, kind;
        int layer = 0;
        bool on = true;
        LayerValues values;
        std::vector<NoteDrive> drives;
    };

    te::Edit& edit;
    Actions& actions;
    ActionScope& scope;
    Host host;
    AppPropertyStorage* storage;
    std::vector<Kind> kinds;                         // in the order the Add menu lists them
    std::map<juce::String, LayerValues> lastUsed;    // each kind's options, only those that were ever changed
    std::vector<Tab> resting, placed;                // one of each kind; the clip's layers that show
    std::map<int, juce::String> tabOfLayer;          // a tab stays itself when its first tweak makes it a layer, and when it's reset
    te::EditItemID clipShown;                        // whose layers `tabOfLayer` names
    juce::StringArray again;                         // kinds added once more beside one at work
    juce::StringArray listed;                        // the tabs the panel was last told of
    int tabsMade = 0;
    juce::String newTabId (const juce::String& kind) { return kind + "~" + juce::String (++tabsMade); }   // never one another tab had
    bool dragging = false;

    class Builder;
    std::vector<PortalRow> rowsOf (const juce::String& kind, const juce::String& tab);   // NoteAdjustmentTabs.cpp
    std::vector<PortalRow> withSources (std::vector<PortalRow>, const juce::String& kind, const juce::String& tab);
    std::optional<PortalRow::Moved> movedNow (const juce::String& tab, const NoteAmount&) const;
    juce::PopupMenu sourceMenu (const juce::String& tab, const juce::String& amount);
    void describeGroove (Builder&);
    void describeQuantize (Builder&);
    void describeHumanize (Builder&);
    void describeVelocity (Builder&);
    void describeLength (Builder&);
    void describeTranspose (Builder&);
    void describeReverse (Builder&);
    void describeMirror (Builder&);

    ScaleChoice songScale() const;
    juce::String songScaleName() const;
    TimeScale scaleHere() const;                     // for switching a length's unit: at the first of the notes

    const Kind& kindOf (const juce::String& id) const;
    const Tab* find (const juce::String& tab) const;
    /** A tab's values; one that has gone (its controls go a moment later) has none. */
    const LayerValues& valuesOfTab (const juce::String& tab) const;
    Tab* find (const juce::String& tab) { return const_cast<Tab*> (std::as_const (*this).find (tab)); }
    Tab& restingOf (const juce::String& kind);
    bool isCovered (const juce::String& kind) const;
    bool isNeutral (const Tab&) const;
    std::set<NoteId> notesOf (const juce::String& tab) const;

    const std::vector<NoteDrive>& drivesOf (const juce::String& tab) const;
    void placeOnNotes (Tab&);                        // a resting one, as a layer
    /** One change, of one or more values, as a control makes it. */
    void set (const juce::String& tab, const LayerValues&);
    /** Changes a tab's layer in the clip. */
    void changeLayerOf (const juce::String& tab, const std::function<void (NoteLayer&)>&);
    void rest (Tab&);                                // its amounts at neutral, its options as last used
    void newRoll (const juce::String& tab);
    void startStep();
    void dragEnds();
    void readGroove();
    void writeGroove();
    PortalTab describe (const Tab&);
    juce::StringArray listing() const;
    void listAnew();
    void store() const;
    static std::map<juce::String, LayerValues> stored (AppPropertyStorage*);
    void changed() { if (onChanged) onChanged(); }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NoteAdjustments)
};
} // namespace wwd
