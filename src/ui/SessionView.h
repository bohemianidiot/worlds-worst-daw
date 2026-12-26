#pragma once

#include "PropertiesBeside.h"
#include "InlineName.h"
#include "engine/CellRecorder.h"
#include "engine/Session.h"
#include "Actions.h"
#include "ClipDrag.h"
#include "DragFeel.h"
#include "Selection.h"
#include "SoundDrop.h"
#include "StyleMenu.h"
#include "theme/ThemeLookAndFeel.h"

namespace wwd
{
class ClipClipboard;

/** The Session grid (docs/systems/session.md): a column per track that has cells (and per group), a row per scene, the
    scenes' own buttons down the right and a stop square under each column. Cells are launched, filled, moved and edited
    here. Rec jam's recorder lives here too, and runs whether or not the panel shows. */
class SessionView final : public juce::Component,
                          public PropertiesBeside,
                          public ActionScope,
                          public juce::SettableTooltipClient,
                          public SoundDropTarget,
                          public ClipDropTarget,
                          public DrawsElements,
                          private juce::ScrollBar::Listener,
                          private SongWatcher::Listener,
                          private juce::ChangeListener
{
public:
    SessionView (te::Edit&, AppPropertyStorage&, Selection&, SongWatcher&, Actions&, ClipClipboard&);
    ~SessionView() override;

    /** As the arrangement's: a MIDI clip is to be edited; and a problem, in plain words. */
    std::function<void (te::Track&, te::Clip*)> onOpenClip;
    std::function<void (const juce::String&)> onNotice;
    std::function<void (const juce::Array<juce::File>&)> onSoundsAdded;   // as the arrangement's

    /** Rec jam: armed, the next Play records what cells play into the arrangement; pressed while playing, it starts there
        and then. Off again, or Stop, and the clips are written; while a take is being recorded, once it has ended. */
    void toggleJam();
    bool isJamOn() const { return jamArmed; }
    /** Writes the jam, if one is on: before the song closes. */
    void finishJam();
    /** The song stopped: a jam being recorded ends (one that's waiting for Play goes on waiting). */
    void songStopped()  { if (jam.isRecording() || jam.isOwed()) finishJam(); }
    /** Where a jam being recorded is kept, so a crash can't lose it (Song::keepJam). */
    void keepJamWith (std::function<void (const juce::ValueTree&)> keeper) { jam.onKeep = std::move (keeper); }
    /** A jam begins or ends: the song's loop is off meanwhile (Song::holdLoopOff). */
    std::function<void (bool)> onJam;

    /** The scene the selected cell (or empty cell) is in, or -1. */
    int selectedScene() const { return chosen.scene; }

    const char* elementAt (juce::Point<int>) const override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    /** What's at a point. */
    struct Place
    {
        enum class Kind { none, cell, head, foot, scene, stopAll, columnEdge, sceneEdge } kind = Kind::none;
        te::AudioTrack::Ptr track;
        int scene = -1;
        bool button = false;   // on a cell's or scene's launch button
    };
    struct Chosen { te::EditItemID track; int scene = -1; };   // the cell last clicked, empty or not

    te::Edit& edit;
    AppPropertyStorage& storage;
    Selection& selection;
    SongWatcher& watcher;
    Actions& actions;
    ClipClipboard& clipboard;
    juce::TextButton jamButton { "Rec jam" }, backButton { "Back to arrangement" };
    juce::ComboBox launch;
    juce::ScrollBar across { false }, down { true };
    InlineName nameEditor;

    juce::Array<te::AudioTrack::Ptr> columns;   // held: a deleted track goes at the next songChanged
    juce::Point<int> cell, scroll;   // a cell's size; how far the grid is scrolled
    ScrollDirection scrollDirection;
    int rows = 0;
    Chosen chosen;
    bool sceneChosen = false;   // its scene's name was the last thing clicked, not a cell or a track
    std::map<te::EditItemID, std::unique_ptr<te::SmartThumbnail>> thumbnails;

    // The pointer
    Place pressed;
    te::EditItemID held;               // the cell whose button is down
    te::EditItemID takesOut;           // a selected cell pressed with an adding key: out of the selection unless it's dragged
    juce::Point<int> sizeFrom;
    bool dragging = false;
    ClipDrag outside;                  // over another panel
    juce::Array<Chosen> landing;       // where what's dragged over would go
    juce::Array<te::EditItemID> dragged;

    /** What each cell in view last showed, so only what changes is drawn again. */
    struct Shown { CellState state = CellState::stopped; bool lit = false; int progress = -1; bool operator== (const Shown&) const = default; };
    std::map<te::EditItemID, Shown> shown;
    Shown showing (te::Clip&) const;
    std::map<std::pair<te::EditItemID, int>, Shown> recordingShown;   // and each cell being recorded into

    JamRecorder jam { edit };
    bool jamArmed = false;
    void runJam();

    juce::Rectangle<int> headArea() const, cellsArea() const, scenesArea() const, footArea() const;
    juce::Rectangle<int> cellBounds (int column, int scene) const;
    juce::Rectangle<int> sceneBounds (int scene) const;
    juce::Rectangle<int> sceneButton (int scene) const;
    juce::Rectangle<int> buttonIn (juce::Rectangle<int> bounds) const;
    Place placeAt (juce::Point<int>) const;
    te::AudioTrack* chosenTrack() const;
    te::Clip* chosenClip() const;
    juce::Array<te::Clip*> selectedCells() const;
    void choose (te::AudioTrack*, int scene);
    void setCell (int juce::Point<int>::* which, int size);   // its width or height (0: the theme's), kept
    void setLaunch (int choice);            // the whole grid's, one of launchChoices

    // Properties (SessionPortal.cpp)
    PortalDescription describe();
    PortalBlock describeLaunch (std::function<bool()> shown);
    PortalBlock describeScene (std::function<bool()> shown);
    void setScroll (juce::Point<int>);
    void layOutGrid();

    void paintCell (juce::Graphics&, te::AudioTrack&, int scene, juce::Rectangle<int>);
    void paintTake (juce::Graphics&, juce::Rectangle<int>, const CellRecorder::Progress&);
    void paintProgress (juce::Graphics&, juce::Rectangle<int> area, float radius, double part, juce::Colour);
    void paintClip (juce::Graphics&, te::Clip&, juce::Rectangle<int>);
    void paintPicture (juce::Graphics&, te::Clip&, juce::Rectangle<int>, juce::Colour);

    void addActions();
    void newClip (te::AudioTrack&, int scene);
    /** An empty cell's button on an armed track: records into it, or ends what's being recorded there. */
    void recordCell (te::AudioTrack&, int scene);
    void removeCells();
    void showCellMenu (te::Clip&);
    void showEmptyMenu (te::AudioTrack&, int scene);
    void showSceneMenu (int scene);
    void showTrackMenu (te::AudioTrack&);
    void renameCell (te::Clip&);
    void editName (juce::Rectangle<int> over, const juce::String& now, std::function<void (const juce::String&)>);
    /** Runs an edit that fills cells as one undo step, then selects what it made and says what went wrong. */
    void fill (std::function<juce::Array<te::Clip*> (juce::String& problem)>);

    /** Where clips would land with the first at `place`: each on its own column as they were side by side, one below the
        other. Empty: they don't fit there. */
    juce::Array<Chosen> landingFor (const juce::Array<te::Clip*>&, const Place&) const;
    void setLanding (juce::Array<Chosen>);

    bool takesFile (const juce::File&) const override;
    bool wantsSounds (const juce::Array<juce::File>&) override { return true; }
    bool soundsOver (const juce::Array<juce::File>&, juce::Point<int>) override;
    void soundsGone() override { setLanding ({}); }
    void dropSounds (const juce::Array<juce::File>&, juce::Point<int>) override;
    bool wantsSongPart (const SongPart& part) override { return part.kind == SongPart::Kind::clip; }
    bool songPartOver (const SongPart&, juce::Point<int>) override;
    void dropSongPart (const SongPart&, juce::Point<int>) override;
    bool clipsOver (const juce::Array<te::Clip*>&, juce::Point<int>) override;
    void clipsGone() override { setLanding ({}); }
    void dropClips (const juce::Array<te::Clip*>&, juce::Point<int>) override;

    void scrollBarMoved (juce::ScrollBar*, double) override;
    void songChanged() override;
    void frame() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SessionView)
};
} // namespace wwd
