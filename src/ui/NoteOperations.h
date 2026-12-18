#pragma once

#include "engine/Notes.h"
#include "Actions.h"
#include "GrooveButton.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace wwd
{
/** The Notes panel's operations panel (midi-tools.md "Note operations: one side panel", 9.7): a column of five
    sections, one open at a time (Groove, Quantize, Humanize, Velocity, Length). An operation's sliders preview on the
    notes as they were when the preview began, and change them for real as they move (so they play as heard); Apply, Enter
    or doing anything else keeps it as one undo step, Discard, Esc or Ctrl+Z (in the Notes panel) puts the notes back, and each sets the sliders back to neutral. Groove is the clip's live setting: its sliders change the clip as they move. */
class NoteOperations final : public juce::Component
{
public:
    /** What the panel needs from the Notes panel. */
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
    };

    enum class Section { groove, quantize, humanize, velocity, length };

    NoteOperations (te::Edit&, Actions&, ActionScope&, Host);
    ~NoteOperations() override;

    void open (Section);
    /** Folds the open section (all closed is allowed); a preview showing is kept. */
    void close();
    bool isOpen() const { return expanded; }
    /** Sets the open section's `index`th slider, as a drag on it would (a preview, or the groove changing). */
    void setAmount (int index, double value);
    double amount (int index) const;
    /** Keeps the preview as one undo step (Apply, Enter) and sets the sliders back to neutral. */
    void applyNow();
    /** Keeps a preview, if one is showing (anything else done in the Notes panel, a click outside the section, does this). */
    void leave();
    /** Puts the notes back and the sliders to neutral. */
    void discard();
    bool isPreviewing() const { return previewing; }
    /** Reads the clip's groove again; a preview whose notes changed from outside is dropped. */
    void refresh (const std::vector<Note>& notesNow);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:

    struct Amount
    {
        juce::String name;
        double min, max, step, neutral;
        std::function<juce::String (double)> text;
    };
    struct Part
    {
        juce::String name;
        std::vector<Amount> amounts;
        std::function<std::vector<Note> (const std::vector<Note>&, const std::vector<double>&)> op;   // null: Groove
        std::vector<const char*> buttons;   // actions run at once (Fixed length, ...)
    };

    te::Edit& edit;
    Actions& actions;
    ActionScope& scope;
    Host host;
    std::vector<Part> parts;
    Section shown = Section::groove;
    bool expanded = true;                            // the shown section is open (false: every section folded)

    class Header;
    juce::OwnedArray<Header> headers;
    juce::OwnedArray<juce::Slider> sliders;          // the open section's
    juce::OwnedArray<juce::TextButton> extras;       // its action buttons
    juce::TextButton apply, discardButton;           // Commit and From this clip in Groove
    GrooveButton templateButton;
    juce::Rectangle<int> pickerLabel;                // "Groove", left of the picker
    /** The sections, scrolled with the wheel when the panel is too short for them (Apply and Discard stay below). */
    class Body;
    std::unique_ptr<Body> body;
    int scroll = 0;
    int openTop = 0;                                 // the open section's header, from the top unscrolled
    int openEnd = 0;                                 // the open section's last control's bottom, unscrolled
    int shownHeight = 0;                             // the body's height at the last layout
    bool revealOpen = false;                         // a section just opened: scroll to it

    bool previewing = false;
    std::vector<Note> base;                          // the notes when the preview began
    std::vector<Note> written;                       // what the preview last wrote into the clip
    juce::int64 seed = 0;

    const Part& part() const { return parts[(size_t) shown]; }
    std::vector<double> values() const;
    void build();
    void moved();
    void neutral();
    juce::Rectangle<int> labelOf (const juce::Slider&) const;
    /** Lays the sections out in the body, `scroll` pixels up; returns how tall they are. */
    int layOut();
    void paintLabels (juce::Graphics&) const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NoteOperations)
};
} // namespace wwd
