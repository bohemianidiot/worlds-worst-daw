#pragma once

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
    };

    TimelineRuler (te::Edit&, Selection&, SongWatcher&, Actions&, ActionScope& arrangement, View);
    ~TimelineRuler() override;

    /** The rows shown, each size.rulerRow tall. */
    int preferredHeight() const;

    /** Opens the tempo field on the tempo change starting at `time` (Add tempo change). */
    void editTempo (te::TimePosition);
    /** Opens the signature list on the signature change starting at `time` (Add time-signature change). */
    void editSignature (te::TimePosition);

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

    std::optional<RulerRow> rowAt (int y) const;
    juce::Rectangle<int> rowArea (RulerRow) const;   // the row right of the corner; empty if hidden
    int left() const;                                 // where time starts: the track headers' width

    /** A tag in the Tempo row: a tempo or a signature change, where it's drawn and what it says. */
    struct Tag
    {
        bool tempo = true;     // else a signature change
        int index = 0;         // in the tempo sequence's tempos or signatures
        juce::Rectangle<float> area;
        juce::String text;
    };
    std::vector<Tag> tags() const;
    std::optional<Tag> tagAt (juce::Point<int>) const;
    void showTempoMenu (const juce::MouseEvent&);
    void showRowsMenu (juce::PopupMenu&);

    /** The one text field: a tempo typed in, or a name. Enter applies, Esc or clicking away cancels. */
    juce::TextEditor field;
    std::function<void (const juce::String&)> onField;
    void openField (juce::Rectangle<int> over, const juce::String& text, std::function<void (const juce::String&)> apply);

    std::optional<Tag> dragged;   // a tempo or signature tag being moved
    bool dragBegun = false;

    void songChanged() override { repaint(); }
    void changeListenerCallback (juce::ChangeBroadcaster*) override { repaint(); }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TimelineRuler)
};
} // namespace wwd
