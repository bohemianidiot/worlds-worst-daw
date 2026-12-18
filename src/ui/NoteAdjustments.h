#pragma once

#include "engine/Notes.h"
#include "Actions.h"
#include "Portal.h"

namespace wwd
{
/** The Notes panel's adjustment tabs (properties-portal.md "Adjustment tabs"; midi-tools.md's operations): Groove,
    Quantize, Humanize, Velocity and Length, as tabs of its Properties panel. A control moved from neutral changes the
    notes for real, at once, from the notes as they were when the preview began (so they play as heard); Apply, Enter or
    moving another tab's control keeps it as one undo step, Discard, Esc or Ctrl+Z (in the Notes panel) puts the notes
    back, and each sets the tab's controls back to neutral. Groove is the clip's live setting: its controls change the
    clip as they move, each drag one undo step, with Commit where the others have Apply. */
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
        std::function<double()> gridStep;                                             // beats; never 0
        std::function<double()> songOffset;
        std::function<te::MidiClip*()> clip;                                          // the groove's; may be null
        std::function<juce::String()> actsOn;                                         // "12 notes", "whole clip"
    };

    NoteAdjustments (te::Edit&, Actions&, ActionScope&, Host);
    ~NoteAdjustments();

    /** The tabs, for the Properties panel: their rows read and write this object, which outlives the panel. */
    std::vector<PortalTab> tabs();
    /** Called after anything here changes (the panel shows it). */
    std::function<void()> onChanged;

    /** Sets tab `tab`'s `index`th control (in the order the tab lists its sliders), as a drag on it would. */
    void setAmount (const juce::String& tab, int index, double value);
    double amount (const juce::String& tab, int index) const;
    /** Keeps the preview as one undo step (Apply, Enter) and sets that tab's controls back to neutral. */
    void applyNow();
    /** Keeps a preview, if one is showing (anything else done in the Notes panel does this). */
    void leave();
    /** Puts the notes back and the tab's controls to neutral. */
    void discard();
    bool isPreviewing() const { return previewing; }
    /** The tab whose preview shows (empty: none). */
    juce::String previewTab() const { return previewing ? active : juce::String(); }
    /** Reads the clip's groove again; a preview whose notes changed from outside is dropped. */
    void refresh (const std::vector<Note>& notesNow);

private:
    struct Amount
    {
        juce::String id, name;
        double min, max, step, neutral;
        std::function<juce::String (double)> text;
        juce::String tip;
    };
    struct Adjustment
    {
        juce::String id, name;
        std::vector<Amount> amounts;
        std::function<std::vector<Note> (const std::vector<Note>&, const std::vector<double>&)> op;   // null: Groove
        std::vector<const char*> buttons;   // actions run at once (Fixed length, ...)
    };

    te::Edit& edit;
    Actions& actions;
    ActionScope& scope;
    Host host;
    std::vector<Adjustment> adjustments;
    std::map<juce::String, double> values;           // each amount's, by id (Groove's read from the clip)

    bool previewing = false;
    juce::String active;                             // the tab the preview is in
    std::vector<Note> base;                          // the notes when the preview began
    std::vector<Note> written;                       // what the preview last wrote into the clip
    juce::int64 seed = 0;

    const Adjustment* find (const juce::String& id) const;
    std::vector<double> valuesOf (const Adjustment&) const;
    void set (const Adjustment&, const Amount&, double);
    void moved (const Adjustment&);
    void neutral (const juce::String& tab);
    void changed() { if (onChanged) onChanged(); }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NoteAdjustments)
};
} // namespace wwd
