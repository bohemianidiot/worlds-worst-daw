#pragma once

#include "DragFeel.h"
#include "EmptyState.h"
#include "engine/AppSettings.h"
#include "engine/NoteLines.h"
#include "engine/Notes.h"
#include "InnerDock.h"
#include "LaneStack.h"
#include "NotesLayout.h"
#include "Tools.h"
#include "Actions.h"
#include "GridMenu.h"
#include "NoteSelection.h"
#include "NoteAdjustments.h"
#include "NoteToolOptions.h"
#include "Portal.h"
#include "Panel.h"
#include "Selection.h"
#include "StyleMenu.h"
#include "theme/ThemeLookAndFeel.h"

namespace wwd
{
/** The Notes panel, the piano roll (docs/systems/notes.md): the tool row, the grid button over the keys, the ruler
    (named), the keyboard strip, the note grid, the lane stack and Properties, on whatever NoteSource the selection shows. The
    Pointer is the smart tool (click selects, double-click draws, drag moves or trims); the others are midi-tools.md's,
    tapped to switch or held to borrow. Every gesture draws a preview and commits once, as one undo step. With focus,
    the Edit actions act on the one selection: the selected notes and their span (midi-tools.md 9.6, actions.md). */
class NotesView final : public juce::Component,
                        public ActionScope,
                        public juce::SettableTooltipClient,
                        public DrawsElements,
                        public PanelMenu,
                        public InnerLayoutOwner,
                        private SongWatcher::Listener,
                        private juce::ChangeListener
{
public:
    /** How many pitches' rows show whole (workspaces.md "Tests"). */
    int wholeRowsShown() const { return gridArea().getHeight() / rowHeight(); }
    NotesView (te::Edit&, Selection&, SongWatcher&, Actions&, ToolOptions&);
    ~NotesView() override;

    /** What the Edit actions do here while this panel has focus. */
    void deleteSelection();
    void selectAll();
    void copy();
    void cut() { copy(); deleteSelection(); }
    void paste();
    void duplicate();
    /** Quantize (Q): the selected notes' starts, or all of them, by the song's amount (8.2). */
    void quantize();
    void glue();
    /** Selects every note on the selected notes' pitches (notes.selectSamePitch), or the others (notes.invertSelection). */
    void selectSamePitch();
    void invertSelection();

    /** Note operations (midi-tools.md 9.4b), on the selected notes or all of them, each one undo step. Those with
        amounts live in the adjustment tabs (properties-portal.md), where each stays on its notes; these act at once. */
    void fixedLengthOperation();
    void removeOverlapsOperation();
    void quantizeEnds();
    void humanizeNow();
    /** Properties' adjustment tabs (the snapshot sets their controls). */
    NoteAdjustments& getAdjustments() { return *adjustments; }
    /** The lanes under or over the notes (the snapshot selects one). */
    LaneStack& getLanes() { return *laneStack; }
    void muteNotes();
    /** Crop to clip (notes.md "Outside the clip"): notes outside what plays go, those across its edges are cut. */
    void cropToClip();
    /** Where a selection's box goes: out to the grid (default) or to the notes' own edges (9.11 e; the app's `boxToNotes`). */
    bool alignToNotes() const { return settingOf (edit.engine, settings::notesBoxToNotes); }

    using Tool = wwd::Tool;
    void setTool (Tool t) { toolSet.set (t); }
    const ToolSet& getTools() const { return toolSet; }
    /** A time selection (a ruler drag): the notes it catches become the selection, and the span is pinned. */
    void selectTime (NoteSpan);

    /** The notes marked where they were written: the ones in view that play elsewhere, in the grid or (`inLane`) in the
        velocity lane; only the selected ones' and those pointed at when there are too many, or by the setting. */
    std::vector<const NoteStages*> marks (bool inLane) const;
    /** Shows the pass under the playhead, each frame; not while you're at the notes. */
    void followPass();
    int shownPass() const { return pass; }
    /** The notes as shown now, a drag's changes in them, and where one is drawn. */
    const std::vector<NoteStages>& shownStages() const { return stages; }
    juce::Rectangle<float> noteBounds (const Note&) const;
    /** Zooms and scrolls to these beats of the clip, across the grid. */
    void showBeats (juce::Range<double>);
    /** The beats across a number of pixels at this zoom. */
    double beatsIn (float pixels) const { return pixels / pixelsPerBeat; }
    static constexpr size_t mostMarks = 300;   // DRAFT

    const char* elementAt (juce::Point<int>) const override;
    /** The Properties panel down its side (properties-portal.md): shown or hidden (P, the header's button, which shows
        while a clip is open). */
    bool hasProperties() const override { return source != nullptr; }
    bool propertiesShown() const override { return now.propertiesShown && ! now.propertiesFolded; }
    void showProperties (bool) override;
    /** Where the tool row, the lanes and Properties sit inside the panel, kept with the workspace. */
    juce::String innerLayout() const override { return layout.toString(); }
    void setInnerLayout (const juce::String&) override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;
    bool keyStateChanged (bool) override { toolSet.keysChanged(); return false; }

private:
    enum class Drag { none, draw, move, resizeEnd, resizeStart, box, velocity, velocityLine, velocityErase, keys, ruler, loopMove, loopStart, loopEnd,
                      paint, split, erase, spanStart, spanEnd, velocityDraw, clipStart, clipEnd, playhead, line };
    class ToolStrip;

    te::Edit& edit;
    Selection& selection;
    SongWatcher& watcher;
    Actions& actions;
    std::unique_ptr<NoteSource> source;
    juce::String shownKey;              // what `source` shows, to keep the view when the selection doesn't change it
    std::vector<Note> notes;            // the source's notes, as of the last song change
    /** The same notes in the same order as written, adjusted and playing in the pass shown, with a drag's preview; then a
        painted run (properties-portal.md "Written and playing"). */
    std::vector<NoteStages> stages;
    void stage();
    /** The pass of the clip's loop that's shown, of how many (1: they're all alike). It follows the playhead, but never while
        you're at the notes. */
    int pass = 0, passes = 1;
    static constexpr int menuFrames = 10;
    int sinceMenu = menuFrames;   // frames since a menu was open
    /** The notes in another pass, for the loop's repeats; found when drawn. */
    const std::vector<NoteStages>& stagesIn (int pass) const;
    mutable std::map<int, std::vector<NoteStages>> repeats;
    std::set<NoteId> selected;

    /** Another clip's note, drawn faintly behind these (8.2), in this source's beats. The colour is found when
        painting, so a theme change reaches it. */
    struct Ghost { Note note; int colourIndex; bool picked; };
    std::vector<Ghost> ghosts;

    EmptyState empty;   // with no clip open
    /** The MIDI clip its button would open: the one selected, or at the playhead's bar on the selected track (nullptr: none). */
    te::MidiClip* clipToOpen() const;
    void refreshEmpty();
    void startEditing();
    juce::TextButton gridButton;
    /** The Velocity or Release lane a drag is in. */
    int stalkKind = lanes::velocity;
    juce::Rectangle<int> stalkArea() const { return laneStack->areaOf (stalkKind); }
    void addStalkItems (juce::PopupMenu&, int kind);   // a stalk lane's own right-click items
    AppPropertyStorage* appStorage() const;
    /** A note's value in the Velocity or Release lane. */
    static int laneValueOf (const Note&, int kind);
    static void setLaneValue (Note&, int kind, int value);
    /** The written note that plays this value in a stalk lane, or as near it as 1 to 127 written gets. */
    static Note playingAt (const NoteStages&, int kind, int value);
    static int stalkDefault (int kind);
    ToolSet toolSet { *this, actions, {
        { Tool::pointer, "notes.pointerTool", "Selects, moves and trims notes; drag the ruler to select bars. Its options are in Properties" },
        { Tool::draw, "notes.drawTool", "A click places a note; " + commandKey() + "-drag paints a run of them. Its options are in Properties" },
        { Tool::split, "notes.splitTool", "A line shows where a click cuts a note in two; Alt cuts anywhere, off the grid; Shift cuts every note at that point; a click cuts the note nearest the pointer, no need to hit it. Its options are in Properties" },
        { Tool::erase, "notes.eraseTool", "Click or drag across notes to delete them. Its options are in Properties" },
        { Tool::line, "notes.lineTool", "Press on a note and drag to bend its pitch along a line; double-click adds a point to the line; Alt goes between semitones and off the grid. Its options are in Properties" } } };
    std::unique_ptr<ToolStrip> toolStrip;
    /** The lanes under (or over) the notes: Velocity, Release and the clip's controllers. */
    std::unique_ptr<LaneStack> laneStack;
    /** The edited MIDI clip whose controllers show and ranges carry; null for a beat clip (its rows' Samplers). */
    te::MidiClip* controllerClip() const;
    /** A Draw drag in the velocity lane: the mouse's (beat, value) samples, shaped by the pen. */
    CurvePoints velocityPath;
    juce::int64 penSeed = 0;

    static constexpr int clickSlop = 3;           // pixels a press may move and still be a click
    static constexpr int defaultVelocity = 100;   // DRAFT: what Reset and Erase put a velocity back to
    /** The tools' options (Properties' Now), shared with the other windows. */
    ToolOptions& toolOptions;
    NoteToolOptions& tools { toolOptions.options };
    /** An app setting, read and changed (settings.md). */
    template <typename T> T setting (const AppSetting<T>& s) const { return settingOf (edit.engine, s); }
    std::unique_ptr<SettingsWatcher> followWatcher;     // choosing how it follows starts it again after a scroll by hand
    std::unique_ptr<SettingsWatcher> settingsWatcher;   // draws again when one it shows by changes
    /** The grid step (Snap on or off) and tempo at a beat, for a length in any unit. */
    TimeScale timeScaleAt (double beat) const;
    /** Where the clip's notes sit, and the grid's step, for the note transforms. */
    NotePlace notePlace() const;
    /** A new note's length and velocity by the Draw tool's options; `index`th of a run, so a run's random stays put. */
    double newNoteLength (double beat) const;
    int newNoteVelocity (int index = 0) const;
    int lastVelocity = defaultVelocity;           // the last note clicked, drawn or changed: *Last used*

    /** The span's pin (session state): a time selection, or a span an edit set; it holds while `selected` is the
        notes it was made with. */
    SpanPin pin;
    SpanPin pinFrom;                    // the selection when a gesture began: what its undo step goes back to
    bool stretchPinned = false;         // whether the span was pinned when a stretch began
    /** The selection's span: the pin's, else the selected notes' out to the grid (following a drag's preview). */
    NoteSpan span() const;
    SpanPin snapshot() const { return { span(), selected, shownKey }; }
    void clearSpan() { pin = {}; }
    /** Pins `s` to the selection as it is now; given `before`, as part of the undo step being built. */
    void pinSpan (NoteSpan s, const SpanPin* before = nullptr);
    void restorePin (const SpanPin&);
    /** The box round several selected notes, or a time selection's zone; empty for one note or none. */
    juce::Rectangle<float> spanZone() const;
    /** spanStart or spanEnd when `p` is on a stretch handle (in the ruler, on the box or a time selection's edges). */
    Drag spanEdgeAt (juce::Point<int>) const;
    /** A time selection's points follow its notes when they move in time. */
    void moveTimePoints (const NoteSpan& from, double beats);

    double viewStart = 0.0;             // beats at the left edge of the grid, in the source's beats
    double pixelsPerBeat = 0.0;
    double rowZoom = 1.0;               // row height = size.notes.row x this
    int scrollY = 0;                    // pixels from the top of pitch 127
    float playheadX = -1.0f;
    double lastLength = 0.0;            // what a new note's length is: the last drawn or resized (0: a grid step)
    double drawnLength = 0.0;           // a note being drawn: its length, set by the drag or the wheel
    /** The key that lights: the pitch being drawn, clicked, dragged or played on the keys (-1: none). */
    int litPitch() const;

    Drag drag = Drag::none;
    juce::Point<int> dragFrom;
    std::vector<NoteStages> dragged;    // the notes a drag changes, as they were when it began
    Note anchor;                        // the note under the mouse when it began, as written
    std::vector<Note> preview;          // those notes, as written, if the drag ended now
    std::set<NoteId> boxKeeps;          // selected before an adding box began
    NoteId takesOut = 0;                // a selected note pressed with an adding key: out of the selection unless it's dragged
    juce::Rectangle<int> box;
    int lastAuditioned = -1;
    std::vector<Note> adding;           // a painted run, before it's added
    std::set<NoteId> erasing;           // notes an Erase drag has crossed
    double splitBeat = 0.0;
    /** Split's hover line (9.11 f, Premiere's razor): where a click would cut, and the vertical extent it cuts across. */
    struct SplitHover
    {
        struct Line { double beat; float top, bottom; bool operator== (const Line&) const = default; };
        std::vector<Line> lines;
        bool operator== (const SplitHover&) const = default;
    } splitHover;
    void updateSplitHover();
    /** Where a Split click at `p` cuts: on the grid, or off it by the option or Alt (which flips it). */
    double splitBeatAt (juce::Point<int> p) const;
    /** The notes a Split click at `beat` cuts: every note crossing it (`all`: the option, or Shift), the selected ones,
        or the one nearest `p` (and every selected one, when it is selected). */
    std::vector<NoteStages> splitTargets (juce::Point<int> p, double beat, bool all) const;
    bool cutsEvery (bool shift) const { return shift || tools.cuts == NoteToolOptions::Cuts::every; }
    /** The cut itself: in two at the place along the note that plays at `beat`, or into pieces, the later pieces' velocity by the
        option. `changed` are as written, `added` as they are in the clip. */
    NoteEdit splitEdit (const std::vector<NoteStages>&, double beat) const;
    /** What the Erase tool takes. */
    bool erasesNotes() const { return tools.erases != NoteToolOptions::Erases::points; }
    bool erasesLanes() const { return tools.erases != NoteToolOptions::Erases::notes; }
    // Pitch lines (note-lines.md): drawn on every note that has one, edited with the Pitch line tool as any curve lane is.
    CurveLaneEditor lines;
    NoteId lineNote = 0;                // the note whose line was last pressed (0: none), and its selected points
    juce::Array<int> linePoints;
    static inline bool lineCopied = false;   // whether the last copy here was of a line's points
    std::shared_ptr<const NoteLane> laneOf (NoteId) const;
    LaneGeometry lineGeometry (const NoteStages&) const;
    const NoteStages* findNote (NoteId) const;
    bool hasLines() const;
    /** With the Pitch line tool, the note a press at `p` is about: one whose line is there (`onLine`), else the one there. */
    const NoteStages* lineTarget (juce::Point<int> p, bool& onLine) const;
    /** The Pitch line tool's press in the grid; false: the press is another's (a menu, a box over notes). */
    bool pressLine (const juce::MouseEvent&);
    void clearLine() { lineNote = 0; linePoints.clear(); }
    void paintLines (juce::Graphics&) const;
    void glide();

    double movedBeats = 0.0;            // how far a move drag has moved its notes, for a pinned span to follow

    static inline std::vector<Note> clipboard;   // copied notes, from the span's start; app-wide
    static inline double clipboardLength = 0.0;  // the copied span's length
    static inline ControllerClipboard controllerClipboard;   // a time selection's points, copied with its notes

    // Areas.
    /** The panel cut up by `layout`: the tool row, Properties, and between them the edit area: the corner over the keys
        (the grid button), the ruler, the keys, the notes, and the lane stack with its headers. Found once, in resized. */
    struct Areas { juce::Rectangle<int> tools, properties, edit, corner, ruler, keys, grid, lanes; };
    Areas areas;
    Areas areasFor (const NotesLayout&) const;
    juce::Rectangle<int> rulerArea() const   { return areas.ruler; }
    juce::Rectangle<int> keysArea() const    { return areas.keys; }
    juce::Rectangle<int> gridArea() const    { return areas.grid; }
    /** Everything that shares the ruler's time: the ruler, the notes and the lanes. */
    juce::Rectangle<int> timeArea() const    { return areas.edit.withLeft (areas.ruler.getX()); }
    NotesLayout layout;
    NotesLayout now;   // `layout` in the room there is (NotesLayout::withRoom)
    void showNow();    // folds the parts as `now` has them
    bool shownToolsFolded = false;
    InnerDock dock;
    /** The user moved, sized or folded a part: laid out again and kept with the workspace. */
    void changeLayout (const std::function<void (NotesLayout&)>&);
    void applyLayout();
    void dragPart (NotesLayout::Part, const juce::MouseEvent&);
    void dropPart (NotesLayout::Part);
    /** The loop brace: the lower half of the ruler over the loop (clips.md); empty when the clip doesn't loop. */
    juce::Rectangle<float> braceArea() const;
    Drag braceDragAt (juce::Point<int>) const;
    juce::Range<double> loopFrom;   // the loop when a brace drag began
    /** clipStart or clipEnd when `p` is on the clip's start or end in the ruler (its upper half when a loop brace shows). */
    Drag clipEdgeAt (juce::Point<int>) const;
    /** The playhead line, grabbable within a few pixels in the ruler and over empty grid (9.9 l). */
    bool playheadAt (juce::Point<int>) const;
    /** Moves the song's playhead to a beat of this clip (snapped to the grid, the clip's start and bar 1 attract; Alt is free). */
    void dragPlayheadTo (double beat, bool free);
    double playheadBeat() const;   // in the source's beats; a cell's own
    te::ClipPosition clipFrom;      // where the clip was when an edge drag began

    int rowHeight() const;
    /** The pitches with a row, highest first: all of them, or, folded to the scale, the scale's and any holding a note. */
    std::vector<int> rows;
    void findRows();
    int rowIndex (int pitch) const;          // its row, or the next one down that shows
    bool hasRow (int pitch) const;
    /** *Draw in the scale*: pitches moved onto the song's scale (fitToScale's `towards`), or left as they are. */
    int onScale (int pitch, int towards = 0) const;
    std::vector<Note> onScale (std::vector<Note>, int towards) const;
    int drawnPitch (int y) const { return onScale (yToPitch (y)); }
    /** The rows shown: the source's pitches (a beat clip's rows, or MIDI 0-127). */
    int lowestPitch() const;
    int highestPitch() const;
    bool namedLanes() const;                 // a beat clip: rows are named lanes, not keys
    juce::String rowName (int pitch) const;  // "C4", or a beat row's name
    float beatToX (double beat) const;
    double xToBeat (float x) const;
    float pitchToY (int pitch) const;
    int yToPitch (int y) const;
    void clampScroll();

    /** The grid step in beats at the current zoom (0: Snap is off), whatever the modifier keys. */
    double zoomStep() const;
    /** The grid's value there, Snap on or off: what Quantize and lengths in grid steps use. */
    double valueStep() const;
    /** The step a gesture snaps to: zoomStep, or 0 while Alt is held (beat rows always keep theirs). */
    double gridStep() const;
    /** A beat snapped to the nearest grid line, or the earlier one. */
    double snap (double beat, bool floor = false) const { return snapTo (beat, gridStep(), floor); }
    double snapTo (double beat, double step, bool floor = false) const;
    double minLength() const;

    bool isErasing (const NoteStages& s) const { return erasing.contains (s.adjusted.id); }
    /** The note that plays there (its mark can't be clicked). */
    const NoteStages* noteAt (juce::Point<int>, Drag& mode) const;
    std::vector<Note> selectedNotes() const;
    std::vector<NoteStages> selectedStages() const;
    static std::vector<Note> writtenOf (const std::vector<NoteStages>&);
    std::vector<Note> selectedWritten() const { return writtenOf (selectedStages()); }
    /** What of a note plays otherwise than it's written: "plays F#3, 1.3.1"; empty: nothing. */
    juce::String playsText (const NoteStages&) const;
    /** An edit of the notes as adjusted; what's on them works on it again. */
    void commit (const std::vector<Note>& changed);
    /** Notes as they're now written. */
    void saveWritten (const std::vector<Note>&);
    /** Starts an undo step. */
    void begin();
    std::set<NoteId> litNotes;             // the notes of the adjustment the mouse is on in Properties
    void audition (int pitch, int velocity = 100);
    void moveSelection (double beats, int semitones);
    void applyEdit (const NoteEdit&);
    /** What an operation acts on: the selected notes, or all of them (notes.md's Quantize rule). */
    std::vector<Note> targets() const;
    /** The adjustment tabs (properties-portal.md), shown in `portal`; they outlive it. */
    std::unique_ptr<NoteAdjustments> adjustments;
    /** The Properties panel: the tool's options and the selection, the panel's settings, and the adjustments. */
    std::unique_ptr<Portal> portal;
    PortalDescription describePortal();   // NotesPortal.cpp, with its parts
    std::vector<PortalBlock> describeNow();
    PortalBlock describeSelection();
    PortalBlock describeTimeSelection();
    PortalBlock describeBeatRows();
    PortalBlock describeRecording();
    PortalBlock describeLane();
    PortalBlock describeQuickActions();
    /** Quantize while recording with its grid and strength, as rows under ids starting `prefix` (in Settings and in Tool). */
    std::vector<PortalRow> recordRows (const juce::String& prefix);
    int stretchAround = 0;   // Properties' Stretch holds the time selection's start (0), middle (1) or end (2); the session's
    bool wasRecording = false;
    std::vector<PortalBlock> describeSettings();
    te::MidiClip* shownClip() const;         // the clip being edited (null: none)
    void showTrackMenu (juce::Component&);   // the tracks other clips' notes come from
    void hearKey (int pitch);                // a press on the keys, heard or not by the option
    /** Opens an adjustment tab in Properties (showing them); Ctrl-click's "alone" is the panel's own. */
    void openAdjustment (const juce::String& tab);
    /** An operation without amounts: the targets changed at once, as one undo step. */
    void operateNow (const std::function<std::vector<Note> (const std::vector<Note>&)>& op);
    void pressNote (NoteId, const juce::ModifierKeys&);
    void drawNote (const juce::MouseEvent&);   // a double-click on empty grid

    void showSource();
    void zoomToFit();
    void refresh();
    void findGhosts();
    /** The key that plays a Sampler's sample as recorded (its Root key), on a track or row with one; -1: none. */
    int rootKey() const;
    void showMenu();
    void addPanelMenu (juce::PopupMenu&) override;
    void updatePlayhead();
    /** Scrolls with playback by the option, inside the clip, until a scroll by hand (then until the next Play). */
    void followPlayhead (double beat);
    bool wasPlaying = false, followHeld = false;
    ScrollDirection scrollDirection;

    void songChanged() override
    {
        const auto timeHeld = pin.span.wholeTime && pin.holds (selected, shownKey);
        showSource();
        refresh();
        if (timeHeld)   // after an undo or any outside change, a time selection's notes are what's in it now
            selectTime (pin.span);
    }
    void focusLost (FocusChangeType) override { toolSet.stopBorrowing(); }
    void frame() override { if (isShowing()) { updatePlayhead(); followPass(); updateSplitHover(); portal->poll(); } }
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NotesView)
};
} // namespace wwd
