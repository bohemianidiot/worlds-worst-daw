#pragma once

#include "engine/AppSettings.h"
#include "engine/Beat.h"
#include "engine/Presets.h"
#include "Actions.h"
#include "GrooveButton.h"
#include "ClipDrag.h"
#include "EmptyState.h"
#include "SoundDrop.h"
#include "engine/Slicing.h"
#include "Selection.h"
#include "PropertiesBeside.h"
#include "engine/Song.h"
#include "theme/ThemeLookAndFeel.h"

namespace wwd
{
/** The Beat view (see docs/systems/beat.md): the beat clip being edited (clips.md's edit target), one row per Sampler
    from the first (lowest note) down, or as the piano roll does from the highest, each with a mute button, its name over its waveform and the clip's steps, the step under the playhead lit. The header holds the track and clip name, Length, Groove and the edit
    modes: Steps, or a per-note Velocity, Pitch or Chance. While it shows, the song's loop repeats the clip.
    With no beat clip being edited it shows the selected beat track's rows, so sounds can be loaded, and a hint; with no
    beat track, a button that makes one.
    Sounds dropped on a row (from the browser or Explorer) and clips (from the arrangement or a cell) replace its sound;
    past the rows they add rows. It reads the
    song on every change and every frame (SongWatcher), like the other views, so it follows every change, undo included.
    It handles the Beat actions on the selected row, and with focus Delete clears that row's steps (actions.md). */
class BeatView final : public juce::Component,
                       public ActionScope,
                       public PropertiesBeside,
                       public SoundDropTarget,
                       public ClipDropTarget,
                       private SongWatcher::Listener,
                       private juce::ChangeListener
{
public:
    /** While the view shows it borrows the song's loop for the edited clip (Song::borrowLoop), so saving never writes it. */
    BeatView (Song&, AppPropertyStorage&, Selection&, SongWatcher&, Actions&);
    ~BeatView() override;

    /** A row was picked: the device panel shows its Sampler. */
    std::function<void (te::Plugin*)> onRowSelected;

    /** A row's "Edit in piano roll": show the clip in the Notes panel. */
    std::function<void (te::Clip&)> onEditRow;

    /** "Show its channel": the row's bus, for the Devices panel. */
    std::function<void (te::Track&)> onShowTrack;

    /** Something went wrong (a file that isn't audio), in plain words for the status strip. */
    std::function<void (const juce::String&)> onNotice;

    /** Set by the app: the sounds of clips dropped here. */
    ClipSoundsOf soundsOfClips;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override;
    void visibilityChanged() override;

    /** Enter or double-click in the browser: the sound replaces the selected row's (or makes the first row). */
    void loadSound (const juce::File&);

    /** Every row's: the user's, or as the steps need. */
    int rowHeight() const;
    /** How many rows show whole, and whether every step does without scrolling sideways (workspaces.md "Tests"). */
    int wholeRowsShown() const;
    bool stepsFit() const;

    /** While it shows, the song's loop is borrowed for the edited clip. */
    void updateLoop();

private:
    class Row;
    class RowEdge;

    Song& song;
    te::Edit& edit;
    AppPropertyStorage& storage;
    Selection& selection;
    SongWatcher& watcher;
    Actions& actions;
    te::Track::Ptr track;
    juce::Label title, hint;
    EmptyState empty;   // with no beat track
    GrooveButton groove { [this] { return clip(); }, actions, *this };
    juce::TextButton lengthButton, stepSizeButton, addRowButton { "+ Row" };
    std::array<juce::TextButton, 4> modeButtons { juce::TextButton ("Steps"), juce::TextButton ("Velocity"),
                                                  juce::TextButton ("Pitch"), juce::TextButton ("Chance") };
    std::array<juce::TextButton, maxVariations> variationButtons { juce::TextButton ("A"), juce::TextButton ("B"), juce::TextButton ("C"), juce::TextButton ("D") };
    juce::Viewport viewport;
    juce::Component content;
    std::vector<std::unique_ptr<Row>> rows;   // top first

    int playingStep = -1;
    int stepCount = 16;                   // the clip's steps (16 with no clip)
    int beatSteps = 4;                    // how many make a beat: a group
    int nameWidth = 0, stepSize = 0, stepGap = 0;   // fitted to the view's width (layoutRows)
    std::optional<StepValue> mode;        // what a step edits: nothing (Steps: on/off) or one of its values
    bool showNotes = storage.get (settings::beatShowNotes);        // each row's note beside its name
    bool firstAtTop = storage.get (settings::beatFirstRowAtTop);   // rows run from the lowest note down, + Row under them; else as the piano roll
    SettingsWatcher settingsWatcher { storage, { &settings::beatShowNotes, &settings::beatFirstRowAtTop, &settings::beatRowHeight }, [this]
    {
        showNotes = storage.get (settings::beatShowNotes);
        firstAtTop = storage.get (settings::beatFirstRowAtTop);
        refresh();
        resized();
        repaint();
        refreshProperties();
    } };
    int dropRow = -1;                     // while sounds are dragged over: the row they'd replace, rows.size() for
                                          // "new rows above", -1 for nowhere
    int moveTo = -1, moveFrom = -1;       // while a row's name is dragged: the place it would go (else -1), and its own

    /** The beat clip being edited, or none. */
    te::MidiClip* clip() const;
    bool showsBeatTrack() const { return track != nullptr && isBeatTrack (*track); }
    // Properties (BeatPortal.cpp)
    PortalDescription describe();
    PortalBlock describeRow();
    SamplerPlugin* selectedSampler() const;
    bool hasSubject() const override { return showsBeatTrack(); }

    /** The clip's notes under 100% are drawn again. */
    void rollChance();
    void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); refreshProperties(); }
    void selectRow (int index);
    /** The selected row's place in `rows` (-1: none shows). */
    int selectedIndex() const;
    void addActions();
    /** The clip being edited, or with none a new one at the playhead's bar (joins the undo step); edit it once it's as wanted. */
    /** With none open: the one picked on this track, or at the playhead's bar. */
    te::MidiClip* clipToOpen() const;
    te::MidiClip* clipOrNew();
    void showLengthMenu();
    void showStepSizeMenu();
    void askLength();
    /** One change to the clip being edited, as an undo step. */
    void change (const std::function<void (te::MidiClip&)>&);
    /** A row's place in rowsOf's order (lowest note first) from its place here, or the other way about. */
    int placeOf (int index) const { return firstAtTop ? index : (int) rows.size() - 1 - index; }
    void layoutRows();
    int rowAt (int y);
    /** Reads the song: rows for what's there, and their values. */
    void refresh();
    void songChanged() override { refresh(); refreshProperties(); }
    void frame() override { if (isShowing()) { refresh(); propertiesPanel().poll(); } }

    bool wantsSounds (const juce::Array<juce::File>&) override { return showsBeatTrack(); }
    bool takesFile (const juce::File& file) const override { return isSampleFile (file) || (showsBeatTrack() && takesPreset (*track, file)); }
    bool soundsOver (const juce::Array<juce::File>&, juce::Point<int>) override;
    void soundsGone() override;
    void dropSounds (const juce::Array<juce::File>&, juce::Point<int>) override;
    /** Puts `files` on row `row` (rows.size(): new rows), as one undo step. */
    void dropOnRow (const juce::Array<juce::File>&, int row);
    SamplerPlugin* samplerAt (int row) const;   // nullptr past the rows

    bool clipsOver (const juce::Array<te::Clip*>&, juce::Point<int> position) override { return showsBeatTrack() && soundsOver ({}, position); }
    void clipsGone() override { soundsGone(); }
    void dropClips (const juce::Array<te::Clip*>&, juce::Point<int>) override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BeatView)
};
} // namespace wwd
