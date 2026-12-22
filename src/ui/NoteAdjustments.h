#pragma once

#include "engine/Groove.h"
#include "engine/NoteAdjust.h"
#include "Actions.h"
#include "Portal.h"

namespace wwd
{
/** The Notes panel's adjustment tabs (properties-portal.md "Adjustment tabs"): Groove, Quantize, Humanize, Velocity,
    Length, Transpose, Reverse and Mirror, as tabs of its Properties panel (described in NoteAdjustmentTabs.cpp). Each tab
    has **amounts**, which change the notes, and **options**, which say how. An amount moved from neutral changes the notes
    for real, at once, from the notes as they were when the preview began (so they play as heard); Apply, Enter or touching
    another tab keeps it as one undo step, Discard, Esc or Ctrl+Z (in the Notes panel) puts the notes back, and each sets
    the tab's amounts back to neutral. Options stay as set until the tab's reset, and are saved for you. Groove is the
    clip's live setting: its controls change the clip as they move, each drag one undo step, with Commit where the others
    have Apply. */
class NoteAdjustments final
{
public:
    /** What the tabs need from the Notes panel. */
    struct Host
    {
        std::function<std::vector<Note>()> targets;                                   // the selected notes, or all
        std::function<void (const std::vector<Note>& from, const std::vector<Note>& to)> preview;   // writes `to` into the clip, live
        std::function<void()> begin;                                                  // the first preview: opens the undo step
        std::function<void()> keep;                                                   // closes the undo step: what was written stays
        std::function<void()> revert;                                                 // undoes everything since begin
        std::function<NotePlace()> place;                                             // where the notes sit, and the grid in use
        std::function<te::MidiClip*()> clip;                                          // the groove's; may be null
        std::function<juce::String()> actsOn;                                         // "12 notes", "whole clip"
    };

    /** `storage`: where the options are kept (none: for the session). */
    NoteAdjustments (te::Edit&, Actions&, ActionScope&, Host, AppPropertyStorage* storage);
    ~NoteAdjustments();

    /** The tabs, for the Properties panel: their rows read and write this object, which outlives the panel. */
    std::vector<PortalTab> tabs();
    /** Called after anything here changes (the panel shows it). */
    std::function<void()> onChanged;

    /** Sets a tab's value by name ("velocity", "add"), as a drag on its control would; a length by its amount, in its unit. */
    void setValue (const juce::String& tab, const juce::String& name, double value);
    double value (const juce::String& tab, const juce::String& name) const;
    /** Keeps the preview as one undo step (Apply, Enter) and sets that tab's amounts back to neutral. */
    void applyNow();
    /** Keeps a preview, if one is showing (anything else done in the Notes panel does this). */
    void leave();
    /** Puts the notes back and the tab's amounts to neutral. */
    void discard();
    bool isPreviewing() const { return previewing; }
    /** The tab whose preview shows (empty: none). */
    juce::String previewTab() const { return previewing ? active : juce::String(); }
    /** Reads the clip's groove again; a preview whose notes changed from outside is dropped. */
    void refresh (const std::vector<Note>& notesNow);

    /** The Quantize tab's options, for Q (its amounts at 0: Q has its own strength). */
    QuantizeOptions quantizeOptions() const;
    /** The same as saved, for Q where there's no Notes panel (the arrangement). */
    static QuantizeOptions quantizeOptions (AppPropertyStorage*);
    /** The Humanize tab's options, for Humanize now (its amounts at 0: that has its own). */
    HumanizeOptions humanizeOptions() const;
    /** What *From this clip* takes. */
    GrooveTake grooveTake() const;

private:
    /** Every control's value by its full name ("notes.adjust.humanize.timing": what M13 drives and a preset keeps). A
        switch is 0 or 1, a chooser its index, a length its amount, with its unit beside it under `<name>.unit`. */
    using Values = std::map<juce::String, double>;
    struct Adjustment
    {
        juce::String id, name;
        std::vector<PortalRow> rows;
        juce::StringArray amounts, options;                                           // full names
        std::function<std::vector<Note> (const std::vector<Note>&)> op;               // null: Groove
    };

    te::Edit& edit;
    Actions& actions;
    ActionScope& scope;
    Host host;
    AppPropertyStorage* storage;
    std::vector<Adjustment> adjustments;
    Values values, defaults;

    bool previewing = false;
    juce::String active;                             // the tab the preview is in
    std::vector<Note> base;                          // the notes when the preview began
    std::vector<Note> written;                       // what the preview last wrote into the clip
    GrooveSettings baseGroove;                       // the clip's groove then (Quantize can take it off)
    juce::int64 seed = 0;

    class Builder;
    void describe();
    void describeGroove();
    void describeQuantize();
    void describeHumanize();
    void describeVelocity();
    void describeLength();
    void describeTranspose();
    void describeReverse();
    void describeMirror();

    double num (const char* name) const;             // "humanize.lean"
    int whole (const char* name) const { return juce::roundToInt (num (name)); }
    bool on (const char* name) const   { return num (name) > 0.5; }
    TimeValue time (const char* name) const;
    ScaleChoice songScale() const;
    juce::String songScaleName() const;
    TimeScale scaleHere() const;                     // for switching a length's unit: at the first of the notes

    const Adjustment* find (const juce::String& id) const;
    /** One change, of one or more values, as a control makes it. */
    void set (const juce::String& tab, const Values&);
    void moved (const Adjustment&);
    void readGroove();
    void writeGroove();
    void neutral (const juce::String& tab);
    void reset (const juce::String& tab);
    void store() const;
    static Values stored (AppPropertyStorage*);
    void changed() { if (onChanged) onChanged(); }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NoteAdjustments)
};
} // namespace wwd
