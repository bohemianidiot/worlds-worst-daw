#pragma once

#include "engine/Song.h"
#include "Actions.h"
#include "StyleMenu.h"
#include "SoundDrop.h"
#include "Selection.h"
#include "engine/Editing.h"
#include "engine/Automation.h"
#include "GridMenu.h"
#include "TimelineRuler.h"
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
                              public DrawsElements,
                              private SongWatcher::Listener,
                              private juce::ChangeListener
{
public:
    /** The clip, playhead or track lane under a point (the style editor's tiers). */
    const char* elementAt (juce::Point<int>) const override;

    /** Clicking a header selects its track, adding a track selects it, clicking a clip selects it (all in `selection`). */
    ArrangementView (te::Edit&, Selection&, SongWatcher&, Actions&, ClipClipboard&);
    ~ArrangementView() override;

    /** The headers read their tracks again (arming one can disarm the others: Arm track). */
    void refreshHeaders();

    /** Scrolls so a track's rows (its clips and open lanes, or Main's) are in view, as far as they fit. Lanes that open
        (the A toggle, Show automation) are shown this way. */
    void scrollToShow (te::Track&);

    /** Removes the selected clips, if any, as one undo step. */
    void deleteSelection();

    /** `time` on the song's grid at the current zoom (docs/systems/editing.md, 7.5); unchanged while Alt is held. */
    te::TimePosition snapped (te::TimePosition time) const;

    /** A MIDI clip is to be edited (a double-click, a new clip, Enter): a beat clip in the Beat view, any other in the
        Notes panel. A new beat track comes with no clip: then it's the track, and the clip is null. */
    std::function<void (te::Track&, te::Clip*)> onOpenClip;

    /** Enter or double-click in the browser: the sound as a clip at the playhead on the selected track, if that takes
        sounds. */
    void loadSound (const juce::File&);

    /** File ▸ Import audio file: the sounds as clips at the playhead, end to end, on the selected track if it takes
        sounds, otherwise on a new audio track. */
    void importSounds (const juce::Array<juce::File>&);

    /** The ruler's Sections, Markers and Tempo rows over the bar numbers (timeline.md). */
    TimelineRuler& getTimeline() { return timeline; }

    /** A dropped sound that couldn't be used, in plain words for the status strip. */
    std::function<void (const juce::String&)> onNotice;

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

private:
    class TrackHeader;
    class MainHeader;
    class LaneHeader;

    /** The rows under the ruler, top to bottom: each track's clips and then its open lanes, then Main's row and its
        lanes. `y` is from the top of the rows, before scrolling. */
    struct Row
    {
        te::Track::Ptr track;
        te::AutomatableParameter::Ptr lane;   // null: the track's own row
        int y = 0, height = 0;
    };
    std::vector<Row> rows;
    juce::StringArray laneRows;                // the lanes shown at the last change: a new one is scrolled to
    juce::Array<te::EditItemID> knownTracks;   // tracks with a row at the last change (new ones don't scroll)
    std::vector<int> trackTops;   // each audio track's row (unscrolled y), by its index in te::getAudioTracks
    int tracksBottom = 0;         // under the last track and its lanes: where a new track goes
    int rowsBottom = 0;
    void layoutRows();
    int rowTop (const Row& r) const { return lanesArea().getY() - scrollY + r.y; }
    const Row* laneAt (int y) const;
    juce::Rectangle<int> laneArea (const Row&) const;   // where a lane's values are drawn
    float laneY (const Row&, float laneValue) const;
    float laneValueAt (const Row&, float y) const;
    int pointAt (const Row&, juce::Point<int>) const;     // -1: none
    int segmentAt (const Row&, juce::Point<int>) const;   // the point before the segment under the mouse; -1: none
    void paintLane (juce::Graphics&, const Row&);
    void laneMouseDown (const juce::MouseEvent&, const Row&);
    void deletePoints();
    void showLaneMenu (te::AutomatableParameter&, int point);   // right-click on a lane: the point's actions, or the lane's

    /** Right-click on a clip (selected first): Loop clips, Loop playback over the selection, Export MIDI file (MIDI
        clips), New chance roll (a MIDI clip with a note under 100%), all actions. */
    void showClipMenu (te::Clip&);

    /** A beat clip's notes as a dot per note, one dot row per sound row (repeats included). */
    void drawBeats (juce::Graphics&, te::MidiClip&, juce::Rectangle<int> area);
    enum class Drag { none, ruler, loopNew, loopStart, loopEnd, move, trimStart, trimEnd, gain, box, fadeIn, fadeOut, crossfade, newClip,
                      points, segment, curve, pointBox };
    /** A new empty clip at `x` on `track` (clips.md "Making clips"): made, selected and edited; a drag after the
        double-click stretches it (Drag::newClip). */
    te::Clip* makeClip (te::AudioTrack&, int x);

    /** What a press in the ruler at x does: an end of the loop band moves that end, anything else the playhead. */
    Drag rulerDragAt (int x) const;

    te::Edit& edit;
    Selection& selection;
    SongWatcher& watcher;
    Actions& actions;
    ClipClipboard& clipboard;
    TimelineRuler timeline;         // the rows over the bar numbers, across the top
    void addActions();
    juce::Component headerColumn;   // clips the headers below the ruler
    std::vector<std::unique_ptr<TrackHeader>> headers;
    std::unique_ptr<MainHeader> mainHeader;
    std::vector<std::unique_ptr<LaneHeader>> laneHeaders;
    juce::TextButton addTrack { "+ Track" };
    juce::TextButton gridButton;   // over the headers, beside the ruler: shows and sets the grid
    void showGridMenu();
    std::map<te::EditItemID, std::unique_ptr<te::SmartThumbnail>> thumbnails;

    double viewStart = 0.0;         // seconds at the left edge of the lanes
    double pixelsPerSecond = 0.0;   // set from the theme on first layout
    int scrollY = 0;
    float playheadX = -1.0f;
    te::EditItemID dragClip;        // the clip being moved or trimmed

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
    bool soundsOver (const juce::Array<juce::File>&, juce::Point<int>) override;
    void soundsGone() override;
    void dropSounds (const juce::Array<juce::File>&, juce::Point<int>) override;
    void drop (te::AudioTrack*, te::TimePosition, const juce::Array<juce::File>&);

    Drag drag = Drag::none;
    te::ClipPosition dragFrom;          // the clip under the mouse, as the drag began
    std::vector<ClipFrom> movedFrom;    // every selected clip, as a move began
    int dragTrackFrom = 0;
    float gainFrom = 0.0f;
    te::EditItemID crossfadeLeft;       // the clip before the join whose crossfade is dragged
    double joinFrom = 0.0;              // where that join was, in seconds
    double dragMouseFrom = 0.0;
    juce::Rectangle<int> box;           // the selection box being drawn
    juce::Array<te::Clip*> boxKeeps;    // clips selected before a Ctrl box began
    te::EditItemID hovered;             // the clip under the mouse: only it shows its fade handles

    // Automation drags: the lane, its points as the drag began, the points moving and the one under the mouse.
    te::AutomatableParameter::Ptr dragLane;
    AutomationPoints pointsFrom;
    juce::Array<int> pointsDragged, pointBoxKeeps;
    int pointUnder = -1;
    float curveFrom = 0.0f;
    float laneDragged = 0.0f;   // a lane drag's value change so far, in lane units
    int laneDragY = 0;
    AutomationClipboard pointClipboard;

    /** Where a clip's gain line sits in its bounds: 0 dB a fifth down, -48 dB (and silence) at the bottom (DRAFT). */
    static float gainY (juce::Rectangle<int> clipArea, float db);
    static float gainAt (juce::Rectangle<int> clipArea, float y);
    void selectInBox();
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
    juce::Rectangle<int> clipBounds (te::Clip&, int trackIndex) const;
    te::Clip* clipAt (juce::Point<int>, Drag& mode) const;
    te::SmartThumbnail* thumbnailFor (te::WaveAudioClip&);
    void clampScroll();
    void rebuildHeaders();
    void updatePlayhead();

    void songChanged() override;
    void frame() override { if (isShowing()) updatePlayhead(); }
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ArrangementView)
};
} // namespace wwd
