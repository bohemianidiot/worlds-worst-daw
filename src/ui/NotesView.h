#pragma once

#include "engine/Notes.h"
#include "GridMenu.h"
#include "Selection.h"
#include "StyleMenu.h"
#include "theme/ThemeLookAndFeel.h"

namespace wwd
{
/** The Notes panel, the piano roll (docs/systems/notes.md): the grid button over the keys, the ruler (named), the keyboard strip, the
    note grid and the velocity lane, on whatever NoteSource the selection shows. One smart tool: click draws, drag
    moves or resizes, right-click deletes, Ctrl-drag boxes. Every gesture draws a preview and commits once, as one undo
    step. */
class NotesView final : public juce::Component,
                        public juce::SettableTooltipClient,
                        public DrawsElements,
                        private SongWatcher::Listener,
                        private juce::ChangeListener
{
public:
    NotesView (te::Edit&, Selection&, SongWatcher&);
    ~NotesView() override;

    /** The commands the Edit menu sends here while this panel has focus. */
    void deleteSelection();
    void selectAll();
    void copy();
    void cut() { copy(); deleteSelection(); }
    void paste();
    void duplicate();
    /** Quantize (Q): the selected notes' starts, or all of them, by the song's amount (8.2). */
    void quantize();

    const char* elementAt (juce::Point<int>) const override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    enum class Drag { none, draw, move, resizeEnd, resizeStart, box, velocity, velocityLine, keys, ruler, loopMove, loopStart, loopEnd };

    te::Edit& edit;
    Selection& selection;
    SongWatcher& watcher;
    std::unique_ptr<NoteSource> source;
    juce::String shownKey;              // what `source` shows, to keep the view when the selection doesn't change it
    std::vector<Note> notes;            // the source's notes, as of the last song change
    std::set<NoteId> selected;

    /** Another clip's note, drawn faintly behind these (8.2), in this source's beats. */
    /** The colour is found when painting, so a theme change reaches it. A ghost is another clip's note, or (for a beat
        row) another row's step: `row` is that row's index, -1 for a clip's. */
    struct Ghost { Note note; te::Clip::Ptr clip; int colourIndex; int row = -1; };
    std::vector<Ghost> ghosts;
    const Ghost* ghostAt (juce::Point<float>) const;

    juce::Label hint;
    juce::TextButton gridButton;

    double viewStart = 0.0;             // beats at the left edge of the grid, in the source's beats
    double pixelsPerBeat = 0.0;
    double rowZoom = 1.0;               // row height = size.notes.row x this
    int scrollY = 0;                    // pixels from the top of pitch 127
    float playheadX = -1.0f;
    double lastLength = 0.0;            // what a new note's length is: the last drawn or resized (0: a grid step)

    Drag drag = Drag::none;
    juce::Point<int> dragFrom;
    std::vector<Note> dragNotes;        // the notes a drag changes, as they were when it began
    Note anchor;                        // the note under the mouse when it began
    std::vector<Note> preview;          // those notes as they'd be if the drag ended now
    std::set<NoteId> boxKeeps;          // selected before a Ctrl box began
    juce::Rectangle<int> box;
    int lastAuditioned = -1;

    static inline std::vector<Note> clipboard;   // copied notes, start from the first one; app-wide

    // Areas.
    juce::Rectangle<int> cornerArea() const;   // above the keys: the grid button
    juce::Rectangle<int> rulerArea() const;
    /** The loop brace: the lower half of the ruler over the loop (clips.md); empty when the clip doesn't loop. */
    juce::Rectangle<float> braceArea() const;
    Drag braceDragAt (juce::Point<int>) const;
    juce::Range<double> loopFrom;   // the loop when a brace drag began
    juce::Rectangle<int> keysArea() const;
    juce::Rectangle<int> gridArea() const;
    juce::Rectangle<int> velocityArea() const;

    int rowHeight() const;
    /** The rows shown: the source's pitches (a beat clip's rows, or MIDI 0-127). */
    int lowestPitch() const;
    int highestPitch() const;
    bool namedLanes() const;                 // a beat clip: rows are named lanes, not keys
    juce::String rowName (int pitch) const;  // "C4", or a beat row's name
    float beatToX (double beat) const;
    double xToBeat (float x) const;
    float pitchToY (int pitch) const;
    int yToPitch (int y) const;
    juce::Rectangle<float> noteBounds (const Note&) const;
    void clampScroll();

    /** The grid step in beats at the current zoom (0: off), whatever the modifier keys (Quantize uses it). */
    double zoomStep() const;
    /** The step a gesture snaps to: zoomStep, or 0 while Alt is held (beat rows always keep theirs). */
    double gridStep() const;
    /** A beat snapped to the nearest grid line, or the earlier one. */
    double snap (double beat, bool floor = false) const;
    double minLength() const;

    /** The notes as drawn now: the source's, with a drag's preview over them. */
    std::vector<Note> shownNotes() const;
    const Note* noteAt (juce::Point<int>, Drag& mode) const;
    std::vector<Note> selectedNotes() const;
    void commit (const std::vector<Note>& changed);
    void begin() { edit.getUndoManager().beginNewTransaction(); }
    void audition (int pitch, int velocity = 100);
    void moveSelection (double beats, int semitones);
    void drawNote (const juce::MouseEvent&);   // a double-click on empty grid

    void showSource();
    void zoomToFit();
    void refresh();
    void findGhosts();
    /** The key that plays a Sampler's sample as recorded (its Root key), on a track or row with one; -1: none. */
    int rootKey() const;
    void showMenu();
    void updatePlayhead();

    void songChanged() override { showSource(); refresh(); }
    void frame() override { if (isShowing()) updatePlayhead(); }
    void changeListenerCallback (juce::ChangeBroadcaster*) override { showSource(); }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NotesView)
};
} // namespace wwd
