#pragma once

#include "engine/CellRecorder.h"
#include "engine/Timeline.h"
#include "Actions.h"
#include "Selection.h"
#include "StyleMenu.h"

namespace wwd
{
/** The ruler's rows over the arrangement's bar numbers (docs/systems/timeline.md "The ruler's rows"): Sections, Markers
    and Tempo, each shown or hidden per song. It spans the arrangement's width: the corner over the track headers names
    each row, and the rest shares the arrangement's zoom and scroll through `View`. Wheel events go on to the
    arrangement. */
class TimelineRuler final : public juce::Component,
                            public juce::SettableTooltipClient,
                            public DrawsElements,
                            private SongWatcher::Listener,
                            private juce::ChangeListener
{
public:
    /** The arrangement's time axis, in this component's coordinates (both start at the arrangement's left edge). */
    struct View
    {
        std::function<float (double seconds)> timeToX;
        std::function<double (float x)> xToTime;
        std::function<te::TimePosition (te::TimePosition)> snapped;   // the grid, Alt for free
        std::function<bool()> movesMusic;   // whether a dragged section takes its music (settings::sectionsMoveMusic)
        std::function<std::pair<int, bool>()> newSection;   // a new one's bars, and whether it's numbered (settings)
    };

    TimelineRuler (te::Edit&, Selection&, SongWatcher&, Actions&, ActionScope& arrangement, View);
    ~TimelineRuler() override;

    /** The rows shown, each size.rulerRow tall. */
    int preferredHeight() const;
    /** Adding the first of each to its row at a time, and which rows show: the bar numbers' menu, where an empty row is folded. */
    void addRowItems (juce::PopupMenu&, te::TimePosition);

    /** Add tempo change / Add time-signature change at `time`: the change, then its field or list. The change and the
        value picked are one undo step; Esc, clicking away or closing the list takes the change away again. */
    void addTempo (te::TimePosition);
    void addSignature (te::TimePosition);
    /** Opens the name field on a marker or section (Rename, double-click). */
    void rename (te::Clip&);
    /** A new section at `time`, or over `range`, as the settings ask (length, name), selected; its name field opens when
        it's numbered. False where there's no room. */
    bool addSectionAt (std::optional<te::TimePosition> time, std::optional<te::TimeRange> range = {});
    /** Shows or hides one of the rows, from the menu or Properties; what was selected in a hidden one is let go of. */
    void setRowShown (RulerRow, bool);
    /** Delete / Edit the selected tempo or signature change (not the first). */
    void deleteChange (bool tempo, double beat);
    void editChange (bool tempo, double beat);

    /** A marker's flag was clicked: the playhead goes there as a marker key would take it (Main: the transport). */
    std::function<void (te::TimePosition)> onJump;

    const char* elementAt (juce::Point<int>) const override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;

private:
    te::Edit& edit;
    Selection& selection;
    SongWatcher& watcher;
    Actions& actions;
    ActionScope& arrangement;   // where the arrangement's actions (Delete, Rename) run from
    View view;

    std::optional<RulerRow> rowAt (juce::Point<int>) const;   // none in the corner
    void reveal (RulerRow);   // it has something new: shown, if it was hidden
    void addSectionItem (juce::PopupMenu&, te::TimePosition);
    void addMarkerItem (juce::PopupMenu&, te::TimePosition);
    void addTempoItems (juce::PopupMenu&, te::TimePosition);
    juce::Rectangle<int> rowArea (RulerRow) const;   // the row right of the corner; empty if hidden
    int left() const;                                 // where time starts: the track headers' width
    /** While recording, nothing that moves time under the clips (tempo, signatures, section moves); names, colours,
        markers and new sections are fine. */
    bool recording() const { return isAnythingRecording (edit); }
    juce::String keyFor (const juce::String& actionId) const;   // its shortcut and a space, as menus show it; or nothing

    /** A tag in the Tempo row: a tempo or a signature change, where it's drawn and what it says. */
    struct Tag
    {
        bool tempo = true;     // else a signature change
        int index = 0;         // in the tempo sequence's tempos or signatures
        juce::Rectangle<float> area;
        juce::String text;
        bool joined = false;   // shares the line of the tempo tag before it, reading as one tag
    };
    std::vector<Tag> tags() const;
    double beatOfTag (const Tag&) const;
    std::optional<Tag> tagAt (juce::Point<int>) const;
    void showTempoMenu (const juce::MouseEvent&);
    void editTempo (te::TimePosition, bool added = false);       // the field on the change in effect at `time`
    void editSignature (te::TimePosition, bool added = false);   // the x/4 list on it
    void undoAdd();                                              // cancelled: the change just added goes

    /** A marker's flag in the Markers row: its number, then its name. */
    struct Flag
    {
        te::MarkerClip* marker = nullptr;
        juce::Rectangle<float> area;
        juce::String text;
    };
    std::vector<Flag> flags() const;
    te::MarkerClip* markerAt (juce::Point<int>) const;
    void showMarkerMenu (const juce::MouseEvent&);

    /** A section's block in the Sections row, and the part of it under the mouse. */
    enum class SectionPart { body, name, start, end };
    juce::Rectangle<float> blockOf (const te::ArrangerClip&) const;
    std::pair<te::ArrangerClip*, SectionPart> sectionAt (juce::Point<int>) const;
    void showSectionMenu (const juce::MouseEvent&);
    te::TimePosition timeAt (int x) const;   // the song's time under x, never before 0
    void showColourMenu (te::Clip&, juce::PopupMenu&);
    void showRowsMenu (juce::PopupMenu&);
    void addHere (juce::PopupMenu&, const juce::String& name, const char* action, std::function<void()> run);   // with that action's key

    /** The one text field: a tempo typed in, or a name. Enter applies and Esc cancels; clicking away keeps a name and
        cancels a tempo. */
    juce::TextEditor field;
    std::function<void (const juce::String&)> onField;
    std::function<void()> onFieldCancel;
    bool fieldCommitsOnClickAway = false;   // a name commits when you click away; a tempo is cancelled (timeline.md)
    void openField (juce::Rectangle<int> over, const juce::String& text, std::function<void (const juce::String&)> apply,
                    std::function<void()> cancel, TextStyle, bool commitOnClickAway);

    std::optional<Tag> dragged;   // a tempo or signature tag being moved
    te::Clip::Ptr draggedItem;    // or a marker or a section
    double dragOffset = 0.0;      // seconds from the item's start to where it was grabbed
    bool dragBegun = false;
    enum class SectionDrag { none, move, start, end, draw } sectionDrag = SectionDrag::none;
    te::TimePosition drawFrom;                 // where a new section's drag began
    std::optional<te::TimeRange> drawn;        // the bars it covers so far
    std::optional<te::TimePosition> dropAt;    // where a moved section will go, while dragging
    bool copying = false;                      // this section drag will copy (Alt), so it shows as a copy
    bool dropOnRelease = false;                 // a Ctrl- or Shift-click on a selected section takes it out, if let go without a drag
    bool narrowOnRelease = false;               // a plain click on one of several selects it alone, if let go without a drag
    std::vector<te::ArrangerClip*> movingSections() const;   // what a section drag carries

    void songChanged() override { repaint(); }
    void changeListenerCallback (juce::ChangeBroadcaster*) override { repaint(); }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TimelineRuler)
};
} // namespace wwd
