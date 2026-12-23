#pragma once

#include "engine/Beat.h"
#include "engine/Presets.h"
#include "Actions.h"
#include "GrooveButton.h"
#include "SoundDrop.h"
#include "Selection.h"
#include "engine/Song.h"
#include "theme/ThemeLookAndFeel.h"

namespace wwd
{
/** The Beat view (see docs/systems/beat.md): the beat clip being edited (clips.md's edit target), one row per Sampler
    from the highest note down, each with a mute button, its name over its waveform and the clip's steps (the loop's
    16ths), the step under the playhead lit. The header holds the track and clip name, Length, Groove and the edit
    modes: Steps, or a per-note Velocity, Pitch or Chance. While it shows, the song's loop repeats the clip.
    With no beat clip being edited it shows the selected beat track's rows, so sounds can be loaded, and a hint.
    Sounds dropped on a row (from the browser or Explorer) replace its sound; above the rows they add rows. It reads the
    song on every change and every frame (SongWatcher), like the other views, so it follows every change, undo included.
    It handles the Beat actions on the selected row, and with focus Delete clears that row's steps (actions.md). */
class BeatView final : public juce::Component,
                       public ActionScope,
                       public SoundDropTarget,
                       private SongWatcher::Listener,
                       private juce::ChangeListener
{
public:
    /** While the view shows it borrows the song's loop for the edited clip (Song::borrowLoop), so saving never writes it. */
    BeatView (Song&, Selection&, SongWatcher&, Actions&);
    ~BeatView() override;

    /** A row was picked: the device panel shows its Sampler. */
    std::function<void (te::Plugin*)> onRowSelected;

    /** A row's "Edit in piano roll": show the clip in the Notes panel. */
    std::function<void (te::Clip&)> onEditRow;

    /** Something went wrong (a file that isn't audio), in plain words for the status strip. */
    std::function<void (const juce::String&)> onNotice;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override;
    void visibilityChanged() override;

    /** Enter or double-click in the browser: the sound replaces the selected row's (or makes the first row). */
    void loadSound (const juce::File&);

private:
    class Row;

    Song& song;
    te::Edit& edit;
    Selection& selection;
    SongWatcher& watcher;
    Actions& actions;
    te::Track::Ptr track;
    juce::Label title, hint;
    GrooveButton groove { [this] { return clip(); }, actions, *this };
    juce::TextButton lengthButton, addRowButton { "+ Row" };
    std::array<juce::TextButton, 4> modeButtons { juce::TextButton ("Steps"), juce::TextButton ("Velocity"),
                                                  juce::TextButton ("Pitch"), juce::TextButton ("Chance") };
    juce::Viewport viewport;
    juce::Component content;
    std::vector<std::unique_ptr<Row>> rows;   // top first: the highest note

    int playingStep = -1;
    int stepCount = 16;                   // the clip's steps (16 with no clip)
    int stepSize = 0, stepGap = 0;        // fitted to the view's width (layoutRows)
    std::optional<StepValue> mode;        // what a step edits: nothing (Steps: on/off) or one of its values
    bool showNotes = false;               // each row's note beside its name (a view setting, not saved)
    int dropRow = -1;                     // while sounds are dragged over: the row they'd replace, rows.size() for
                                          // "new rows above", -1 for nowhere
    int moveTo = -1, moveFrom = -1;       // while a row's name is dragged: the place it would go (else -1), and its own

    /** The beat clip being edited, or none. */
    te::MidiClip* clip() const;
    bool showsBeatTrack() const { return track != nullptr && isBeatTrack (*track); }
    void updateLoop();
    void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); }
    void selectRow (int index);
    /** The selected row's place in `rows` (-1: none shows). */
    int selectedIndex() const;
    void addActions();
    void showLengthMenu();
    void layoutRows();
    int rowAt (int y);
    /** Reads the song: rows for what's there, and their values. */
    void refresh();
    void songChanged() override { refresh(); }
    void frame() override { if (isShowing()) refresh(); }

    bool wantsSounds (const juce::Array<juce::File>&) override { return showsBeatTrack(); }
    bool takesFile (const juce::File& file) const override { return isSampleFile (file) || (showsBeatTrack() && takesPreset (*track, file)); }
    bool soundsOver (const juce::Array<juce::File>&, juce::Point<int>) override;
    void soundsGone() override;
    void dropSounds (const juce::Array<juce::File>&, juce::Point<int>) override;
    /** Puts `files` on row `row` (rows.size(): new rows), as one undo step. */
    void dropOnRow (const juce::Array<juce::File>&, int row);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BeatView)
};
} // namespace wwd
