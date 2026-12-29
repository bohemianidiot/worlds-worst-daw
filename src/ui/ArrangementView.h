#pragma once

#include "engine/AppSettings.h"
#include "InlineName.h"
#include "DragFeel.h"
#include "engine/Slicing.h"
#include "engine/Song.h"
#include "Actions.h"
#include "ClipDrag.h"
#include "PropertiesBeside.h"
#include "SoundDrop.h"
#include "Selection.h"
#include "engine/SongPiece.h"
#include "engine/Join.h"
#include "engine/Automation.h"
#include "engine/Takes.h"
#include "engine/Tracks.h"
#include "CurveLaneEditor.h"
#include "GridMenu.h"
#include "TimelineRuler.h"
#include "Tools.h"
#include "theme/ThemeLookAndFeel.h"

namespace wwd
{
/** The main canvas: track headers on the left, the ruler and track lanes with their clips on the right, and the
    playhead. Clips are selected, moved, trimmed and deleted here (see docs/systems/arrangement.md). Sounds dropped on an
    audio lane (from the browser or Explorer) become clips there; under the last track, a new track (browser.md).
    A track's automation lanes open as rows under it, and Main's at the bottom (automation.md); points are drawn,
    selected, moved, curved and deleted there.
    With focus, the Edit actions (Delete, Select all, Cut, Copy, Paste, Duplicate) act on the selected points if there
    are any, otherwise on clips, and Rename track on the selected track's header (actions.md). */
class ArrangementView final : public juce::Component,
                              public ActionScope,
                              public juce::SettableTooltipClient,
                              public SoundDropTarget,
                              public ClipDropTarget,
                              public DrawsElements,
                              public PropertiesBeside,
                              private SongWatcher::Listener,
                              private juce::ChangeListener
{
public:
    /** How many audio tracks, from the top, show whole without scrolling (workspaces.md "Tests"). */
    int wholeTracksShown() const;
    /** The clip, playhead or track lane under a point (the style editor's tiers). */
    const char* elementAt (juce::Point<int>) const override;

    /** Clicking a header selects its track, adding a track selects it, clicking a clip selects it (all in `selection`). */
    ArrangementView (te::Edit&, AppPropertyStorage&, Selection&, SongWatcher&, Actions&, SongPiece&, ToolOptions&);
    ~ArrangementView() override;

    /** The headers read their tracks again (arming one can disarm the others: Arm track). */
    void refreshHeaders();

    /** Scrolls so a track's rows (its clips and open lanes, or Main's) are in view, as far as they fit. Lanes that open
        (the A toggle, Show automation) are shown this way. */
    void scrollToShow (te::Track&);
    /** Of the selected clips, the one pressed last (its menu is about it), else the first; null if none is. */
    te::Clip* chosenClip() const;

    /** Removes the selected clips, if any, as one undo step. */
    void deleteSelection (bool newStep = true);

    /** `time` on the song's grid at the current zoom (docs/systems/editing.md, 7.5); unchanged while Alt is held. */
    te::TimePosition snapped (te::TimePosition time) const;
    /** Whether a click that places the playhead snaps to the grid (a setting). */
    std::function<bool()> clicksSnap;

    /** A MIDI clip is to be edited (a double-click, a new clip, Enter): a beat clip in the Beat view, any other in the
        Notes panel. A new beat track comes with no clip: then it's the track, and the clip is null. */
    std::function<void (te::Track&, te::Clip*)> onOpenClip;

    /** Enter or double-click in the browser: the sound as a clip at the playhead on the selected track, if that takes
        sounds. */
    void loadSound (const juce::File&);
    /** A part of another song, from the browser: tracks at the end, a clip at the playhead on the selected track if it
        fits there, else on one of its own. */
    void loadSongPart (const SongPart&);

    /** File ▸ Import audio file: the sounds as clips at the playhead, end to end, on the selected track if it takes
        sounds, otherwise on a new audio track. */
    void importSounds (const juce::Array<juce::File>&);

    /** The ruler's Sections, Markers and Tempo rows over the bar numbers (timeline.md). */
    TimelineRuler& getTimeline() { return timeline; }

    /** A dropped sound that couldn't be used, in plain words for the status strip. */
    std::function<void (const juce::String&)> onNotice;
    /** Audio to join (Join.h): the app renders it, puts the new clips in as an undo step and gives them to `then`. */
    std::function<void (std::vector<ClipJoin>, std::function<void (juce::Array<te::Clip*>)> then)> onJoin;
    std::function<void (const juce::Array<juce::File>&)> onSoundsAdded;   // files that came in as audio clips

    void paint (juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;
    bool keyStateChanged (bool) override { tools.keysChanged(); return false; }
    void focusLost (FocusChangeType) override { tools.stopBorrowing(); }

    /** Its tools (tools.md): the Pointer does what the gestures here always did, the others act on the tracks' clips. */
    ToolSet& getTools() { return tools; }

private:
    class TrackHeader;
    class MainHeader;
    class LaneHeader;
    class TakeHeader;

    /** The rows under the ruler, top to bottom: each track's clips, then its take lanes and open automation lanes,
        then Main's row and its lanes. `y` is from the top of the rows, before scrolling. */
    struct Row
    {
        te::Track::Ptr track;
        te::AutomatableParameter::Ptr lane;   // an automation lane's
        int y = 0, height = 0;
        takes::Lane take;                     // a take lane's
        bool isTrack() const { return lane == nullptr && ! take.isValid(); }   // the track's own row
    };
    std::vector<Row> rows;
    const Row* takeAt (int y) const;
    /** Take lanes (takes.md): the swipe that picks a part of one, and drawing them. */
    juce::String swipedTake;                   // its id, while swiping
    te::TimeRange swiped;
    void drawTake (juce::Graphics&, const Row&);
    void useTake (const Row&, std::optional<te::TimeRange> part);   // none: all of it
    void showTakeMenu (te::Track&, const takes::Lane&);
    void renameTake (const Selection::Take&);
    juce::StringArray laneRows;                // the lanes shown at the last change: a new one is scrolled to
    juce::Array<te::EditItemID> knownTracks;   // tracks with a row at the last change (new ones don't scroll)
    /** Dragging a header (tracks.md): its bottom edge sets the row's height, anywhere else moves the selected tracks (or
        the lane). Kept here, as the headers are rebuilt when tracks move. Points are in this view. */
    struct HeaderDrag
    {
        enum class Kind { none, pressed, height, move } kind = Kind::none;
        te::Track::Ptr track;
        te::AutomatableParameter::Ptr lane;   // none: the track itself
        int fromY = 0, heightFrom = 0;
        bool upward = false;                  // Main's while it's pinned: it hangs from the bottom, so its top edge moves
        int lineY = -1, indent = 0;           // where it would land, while moving
        te::AudioTrack::Ptr before, group;    // a track's: before this one, in this group
        int laneIndex = -1;                   // a lane's: its place among its track's
    } headerDrag;
    void headerDown (te::Track&, te::AutomatableParameter* lane, const juce::MouseEvent&);
    void headerDragged (const juce::MouseEvent&);
    void headerUp();
    bool onRowEdge (te::Track&, te::AutomatableParameter* lane, juce::Point<int>) const;
    void findTrackDrop (int y);
    void findLaneDrop (int y);
    void paintOverChildren (juce::Graphics&) override;
    int heightOf (te::Track&) const;
    int laneHeightOf (te::Track&) const;
    int trackPixels (int index) const { return index >= 0 && index < (int) trackHeights.size() ? trackHeights[(size_t) index] : 0; }
    std::vector<int> trackHeights;   // each audio track's own row; 0: hidden in a folded group
    std::vector<int> trackTops;   // each audio track's row (unscrolled y), by its index in te::getAudioTracks
    int tracksBottom = 0;         // under the last track and its lanes: where a new track goes
    int rowsBottom = 0;
    void layoutRows();
    /** Where the rows start that stay along the bottom while the rest scroll: Main's, unless the song says not. When they'd
        leave the tracks too little room (NotesLayout::mainShare), its lanes scroll with the tracks. */
    int pinnedTop = 0;
    bool isMainPinned() const { return pinnedTop < rowsBottom; }
    bool isPinned (const Row& r) const { return r.track->isMasterTrack() && r.y >= pinnedTop && isMainPinned(); }
    int rowTop (const Row& r) const { return isPinned (r) ? getHeight() - rowsBottom + r.y : lanesArea().getY() - scrollY + r.y; }
    /** Where a row can be seen: the tracks' part of the lanes, or Main's strip under it. */
    juce::Rectangle<int> areaOf (const Row& r) const { return isPinned (r) ? lanesArea().withTop (tracksArea().getBottom()) : tracksArea(); }
    juce::Rectangle<int> tracksArea() const { return lanesArea().withTrimmedBottom (rowsBottom - pinnedTop); }
    bool isInRow (const Row& r, int y) const { return y >= std::max (rowTop (r), areaOf (r).getY()) && y < std::min (rowTop (r) + r.height, areaOf (r).getBottom()); }
    /** Under every row that scrolls: where a new track goes. */
    int underTracks() const { return pinnedTop; }
    bool isUnderTracks (int y) const { return y >= tracksArea().getY() - scrollY + underTracks() && y < tracksArea().getBottom(); }
    const Row* laneAt (int y) const;
    juce::Rectangle<int> laneArea (const Row&) const;   // where a lane's values are drawn
    LaneGeometry geometryOf (const Row&) const;
    const Row* rowFor (const CurveLane&) const;
    /** The lanes' painter and gestures, shared with the Notes panel's controller lanes (automation.md, midi-tools.md). */
    CurveLaneEditor curves;
    /** The selected lane, as the editor takes it (null: none). */
    std::unique_ptr<ParameterLane> selectedLane() const;

    /** Right-click on a clip (selected first): Repeat clips, Loop playback, Export MIDI file (MIDI
        clips), New chance roll (a MIDI clip with a note under 100%), all actions. */
    void showClipMenu (te::Clip&);

    /** A beat clip's notes as a dot per note, one dot row per sound row (repeats included). */
    void drawBeats (juce::Graphics&, te::MidiClip&, juce::Rectangle<int> area, juce::Colour on);
    /** A click or drag puts the playhead at `seconds`: on the grid, if clicks snap. */
    void placePlayhead (double seconds);
    enum class Drag { none, ruler, loopNew, loopStart, loopEnd, move, trimStart, trimEnd, gain, box, range, fadeIn, fadeOut, crossfade, newClip, take, mute, erase, draw, slip, stretchStart, stretchEnd };
    /** A new empty clip at `x` on `track` (clips.md "Making clips"): made, selected and edited; a drag after the
        double-click stretches it (Drag::newClip). */
    te::Clip* makeClip (te::AudioTrack&, int x);

    /** What a press in the ruler at x does: an end of the loop band moves that end, anything else the playhead. */
    Drag rulerDragAt (int x) const;

    te::Edit& edit;
    AppPropertyStorage& storage;
    Selection& selection;
    SongWatcher& watcher;
    Actions& actions;
    SongPiece& clipboard;
    TimelineRuler timeline;         // the rows over the bar numbers, across the top
    void addActions();
    juce::Component headerColumn, mainColumn;   // clip the headers below the ruler: the tracks', and Main's while it's pinned
    std::vector<std::unique_ptr<TrackHeader>> headers;
    std::unique_ptr<MainHeader> mainHeader;
    std::vector<std::unique_ptr<LaneHeader>> laneHeaders;
    std::vector<std::unique_ptr<TakeHeader>> takeHeaders;
    juce::TextButton addTrack { "+ Track" };
    juce::TextButton gridButton;   // over the headers, beside the ruler: shows and sets the grid
    void showGridMenu();
    ToolSet tools { *this, actions, {
        { Tool::pointer, "notes.pointerTool", "Selects, moves and trims clips; drag empty space to select a stretch of time. Its options are in Properties", { "tool.slip", "tool.stretch" } },
        { Tool::slip, "tool.slip", "Drag inside a clip to move what it plays; its edges stay. With several selected, they go together; Alt moves off the grid" },
        { Tool::stretch, "tool.stretch", "Drag either end of a clip: a sound plays slower or faster at its own pitch, and notes spread out. Alt goes off the grid. Its options are in Properties" },
        { Tool::range, "tool.range", "Drag anywhere, over clips too, to select a stretch of time on the tracks you cross; double-click a clip for exactly its length" },
        { Tool::draw, "notes.drawTool", "Drag out an empty clip on a MIDI or beat track (a click makes one bar), or draw values on an automation lane. Its options are in Properties" },
        { Tool::split, "notes.splitTool", "A line shows where a click cuts a clip in two; Alt cuts anywhere, off the grid; Shift cuts every track. Its options are in Properties" },
        { Tool::mute, "tool.mute", "Click or drag across clips to silence them; they stay, drawn faint. The same again brings them back" },
        { Tool::erase, "notes.eraseTool", "Click or drag across clips to delete them; on an automation lane, across points" } } };
    ToolOptions& toolOptions;
    ToolRow toolRow { tools };   // beside the grid button
    /** A press with a tool other than the Pointer, on the tracks. */
    void pressTool (const juce::MouseEvent&);
    /** The clips a stroke of a tool crosses, but frozen tracks' (it says so). */
    juce::ReferenceCountedArray<te::Clip> clipsAlong (juce::Point<int> from, juce::Point<int> to);
    /** Erase: they go. */
    void eraseAlong (juce::Point<int> from, juce::Point<int> to);
    /** Silences what the stroke crosses, or brings it back: whichever its first clip needed. */
    void muteAlong (juce::Point<int> from, juce::Point<int> to);
    std::optional<bool> muting;
    /** Slip: a drag from here moves what the clip plays, and every selected clip's with it if it's one of them. */
    void beginSlip (te::Clip&);
    void slipTo (double delta);
    juce::ReferenceCountedArray<te::Clip> slipping;
    te::TimeDuration slipped;   // so far
    /** What a drag has come to ("2.0.000  50% speed"), beside the mouse while it lasts. */
    void showReadout (const juce::String&, juce::Point<int> mouse);
    juce::String readout;
    juce::Point<int> readoutAt;
    /** The empty space on `track` around `time`, which no clip covers: from the clip before to the one after. */
    te::TimeRange spaceAt (te::AudioTrack&, te::TimePosition time) const;
    te::EditItemID drawnOn;   // the track a Draw drag was pressed on, and the space there
    te::TimeRange drawnIn;
    /** Draw: an empty clip from the press to the mouse, on the grid. */
    void drawClipTo (const juce::MouseEvent&);
    bool onClip (juce::Point<int>) const;
    /** Mutes a selected stretch of time, or the selected clips. */
    void muteSelection();
    void joinSelection();
    /** The clips a Split click there cuts: the one under it, or every track's at that time. Frozen tracks' are among
        them, to be told about, not cut. */
    juce::Array<te::Clip*> splitTargets (juce::Point<int>, te::TimePosition, juce::ModifierKeys) const;
    /** Where that click would cut: a line down each clip, while Split is in hand. Worked out each frame, as
        the view, the song and the keys held can all change under a still mouse. */
    std::vector<juce::Rectangle<float>> splitLines;
    void updateSplitHover();
    juce::Point<int> strokeTo;
    void say (const juce::String& notice) const { if (onNotice != nullptr) onNotice (notice); }
    void sayFrozen() const { say ("This track is frozen: unfreeze it to change its clips."); }
    std::map<te::EditItemID, std::unique_ptr<te::SmartThumbnail>> thumbnails;
    std::map<juce::String, std::unique_ptr<te::SmartThumbnail>> takeThumbnails;   // by file: passes of one recording share it

    double viewStart = 0.0;         // seconds at the left edge of the lanes
    double pixelsPerSecond = 0.0;   // set from the theme on first layout
    int scrollY = 0;
    ScrollDirection scrollDirection;
    float playheadX = -1.0f;
    te::EditItemID dragClip;        // the clip pressed last: being moved or trimmed, or its menu is open

    /** Sounds dragged over the lanes: where they'd go (`track` == the track count: a new track under the rest). */
    struct SoundsOver
    {
        juce::Array<juce::File> files;
        double length = 0.0;    // all of them end to end, in seconds
        int track = -1;         // -1: they wouldn't drop here
        te::TimePosition start;
    };
    SoundsOver soundsHover;

    bool takesFile (const juce::File&) const override;   // sounds, and MIDI files for MIDI lanes (8.3)
    bool wantsSounds (const juce::Array<juce::File>&) override { return true; }
    /** Puts a preset on a track (nullptr: a new one), as one undo step. */
    void loadPreset (te::Track*, const juce::File&);
    bool soundsOver (const juce::Array<juce::File>&, juce::Point<int>) override;
    void soundsGone() override;
    void dropSounds (const juce::Array<juce::File>&, juce::Point<int>) override;
    bool wantsSongPart (const SongPart&) override { return true; }
    bool songPartOver (const SongPart&, juce::Point<int>) override;
    void dropSongPart (const SongPart&, juce::Point<int>) override;
    /** Brings it in as one undo step (nullptr: a clip on a track of its own). */
    void bring (const SongPart&, te::AudioTrack*, te::TimePosition);
    void drop (te::AudioTrack*, te::TimePosition, const juce::Array<juce::File>&);
    /** Clips dragged from the Session grid, copied in end to end on the lane they're over (session.md). */
    bool clipsOver (const juce::Array<te::Clip*>&, juce::Point<int>) override;
    void clipsGone() override { soundsGone(); }
    void dropClips (const juce::Array<te::Clip*>&, juce::Point<int>) override;
    ClipDrag outside;   // the selected clips, over another panel
    /** The Back to arrangement button on the lane of a track that's playing its cells; empty for any other. */
    juce::Rectangle<int> backArea (int trackIndex) const;
    te::AudioTrack* backAt (juce::Point<int>) const;

    Drag drag = Drag::none;
    te::ClipPosition dragFrom;          // the clip under the mouse, as the drag began
    std::vector<ClipFrom> movedFrom;    // every selected clip, as a move began
    int dragTrackFrom = 0;
    float gainFrom = 0.0f;
    te::AudioFadeCurve::Type fadeFrom = te::AudioFadeCurve::convex;   // the dragged fade's shape when the drag began
    te::EditItemID crossfadeLeft;       // the clip before the join whose crossfade is dragged
    double joinFrom = 0.0;              // where that join was, in seconds
    double dragMouseFrom = 0.0;
    int rangeFromY = 0;
    juce::Rectangle<int> box;           // the selection box being drawn
    juce::Array<te::EditItemID> boxKeeps;   // clips selected before an adding box began
    te::EditItemID narrowsTo;           // one of several selected clips pressed: it alone, unless they're dragged
    te::EditItemID takesOut;            // a selected clip pressed with an adding key: out of the selection unless it's dragged
    te::EditItemID hovered;             // the clip under the mouse: only it shows its fade handles


    /** Where a clip's gain line sits in its bounds: 0 dB a fifth down, -48 dB (and silence) at the bottom (DRAFT). */
    static float gainY (juce::Rectangle<int> clipArea, float db);
    static float gainAt (juce::Rectangle<int> clipArea, float y);
    void selectInBox();
    /** The time and tracks from where a drag over empty space began to here (selection.md: a time range), snapped. */
    void selectRangeTo (juce::Point<int>);
    /** That time on those tracks, with the clips it touches. */
    void selectTime (te::TimeRange, const juce::Array<te::Track*>&);

    // Properties (ArrangementPortal.cpp)
    PortalDescription describe();
    PortalBlock describeTime();
    PortalBlock describeTimelineItem();
    PortalBlock describeTempoMark();
    PortalBlock describeSong();
    PortalRow trackHeightRow();
    juce::Array<te::Clip*> timelineClips() const;             // the selected clips, but for the Session grid's
    std::optional<te::TimeRange> selectedTime() const;        // the selected stretch, if it's one and not just the cursor
    double gridStep() const;                                  // in beats
    const void* tempoShown = nullptr;                         // the tempo and metre marks Properties read, at the playhead
    bool recordingShown = false;
    SettingsWatcher settingsWatcher { storage, { &settings::arrangementFollow, &settings::sectionsMoveMusic, &settings::markerLines, &settings::sectionShading, &settings::splitEveryTrack, &settings::upperHalfSelects }, [this] { refreshProperties(); repaint(); } };
    const void* metreShown = nullptr;
    /** Paste, and what follows it: at the edit cursor or range if there is one, else at the playhead. */
    void pasteClips();
    /** Where an audio clip's handles sit (x): its fade-in and fade-out squares' centres, and the join with the clip
        before it, if it has one. Hit-testing and drawing both use this. */
    struct Handles
    {
        float fadeIn = 0.0f, fadeOut = 0.0f;
        te::AudioClipBase* left = nullptr;
        float join = 0.0f;
    };
    Handles handlesOf (te::AudioClipBase&) const;
    /** An audio clip's fade curves and, when it's hovered, its fade handles. (Join handles are drawn after every clip.) */
    void drawFades (juce::Graphics&, te::AudioClipBase&, juce::Rectangle<int> clipArea);

    juce::Rectangle<int> rulerArea() const;
    juce::Rectangle<int> lanesArea() const;
    float timeToX (double seconds) const;
    double xToTime (float x) const;
    int trackTop (int index) const;
    te::AudioTrack* trackAt (int y) const;
    InlineName nameEditor;
    juce::Rectangle<int> clipBounds (te::Clip&, int trackIndex) const;
    te::Clip* clipAt (juce::Point<int>, Drag& mode) const;
    te::SmartThumbnail* thumbnailFor (te::WaveAudioClip&);
    void clampScroll();
    void rebuildHeaders();
    void updatePlayhead();

    void songChanged() override;
    void frame() override { if (isShowing()) { updatePlayhead(); updateSplitHover(); } }
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ArrangementView)
};
} // namespace wwd
