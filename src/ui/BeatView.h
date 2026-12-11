#pragma once

#include "engine/Beat.h"
#include "SoundDrop.h"
#include "Selection.h"
#include "engine/Song.h"
#include "theme/ThemeLookAndFeel.h"

namespace wwd
{
/** The Beat view (see docs/systems/beat.md): the selected beat track's current pattern, one row per Sampler with
    a mute button, its name over its waveform and 16 steps, the step under the playhead lit. The header holds the
    pattern picker, Swing and the edit modes: Steps, or a per-step Velocity, Pitch or Chance. While it shows, the song's
    loop repeats the pattern clip being edited.
    Sounds dropped on a row (from the browser or Explorer) replace its sound; below the rows they add rows. It reads the song on every
    change and every frame (SongWatcher), like the other views, so it follows every change, undo included. */
class BeatView final : public juce::Component,
                       public SoundDropTarget,
                       private SongWatcher::Listener,
                       private juce::ChangeListener
{
public:
    /** Shows the selected track: a beat track's rows, anything else the hint. While the view shows it borrows the
        song's loop for the edited clip (Song::borrowLoop), so saving never writes it. */
    BeatView (Song&, Selection&, SongWatcher&);
    ~BeatView() override;

    /** Shows a pattern clip's pattern, with Loop on that clip (a double-click on the clip). Select the clip's track
        first. */
    void showClip (te::Clip&);

    /** A row was picked: the device panel shows its Sampler. */
    std::function<void (te::Plugin*)> onRowSelected;

    /** A row's "Edit in piano roll" (8.3): the row is selected here; show its pattern in the Notes panel. */
    std::function<void (te::Track&)> onEditRow;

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
    te::Track::Ptr track;
    juce::Label title, hint, swingLabel;
    juce::Slider swing;
    juce::TextButton patternButton, addRowButton { "+ Row" };
    std::array<juce::TextButton, 4> modeButtons { juce::TextButton ("Steps"), juce::TextButton ("Velocity"),
                                                  juce::TextButton ("Pitch"), juce::TextButton ("Chance") };
    juce::Viewport viewport;
    juce::Component content;
    std::vector<std::unique_ptr<Row>> rows;
    te::EditItemID loopClip;              // the pattern clip being edited

    int playingStep = -1;
    int stepSize = 0, stepGap = 0;        // grown from the theme's sizes to fill the view's width (layoutRows)
    std::optional<StepValue> mode;        // what a step edits: nothing (Steps: on/off) or one of its values
    int dropRow = -1;                     // while sounds are dragged over: the row they'd replace, rows.size() for
                                          // "below the rows", -1 for nowhere

    bool showsBeatTrack() const { return track != nullptr && isBeatTrack (*track); }
    te::Clip* editedClip();
    void setTrack (te::Track*);
    void updateLoop();
    void changeListenerCallback (juce::ChangeBroadcaster*) override { setTrack (selection.getTrack()); }
    void selectRow (int index);
    void showPatternMenu();
    void askPatternName();
    void layoutRows();
    int rowAt (int y);
    /** Reads the song: rows or cards for what's there, and their values. */
    void refresh();
    void songChanged() override { refresh(); }
    void frame() override { if (isShowing()) refresh(); }

    bool wantsSounds (const juce::Array<juce::File>&) override { return showsBeatTrack(); }
    bool soundsOver (const juce::Array<juce::File>&, juce::Point<int>) override;
    void soundsGone() override;
    void dropSounds (const juce::Array<juce::File>&, juce::Point<int>) override;
    /** Puts `files` on row `row` (rows.size(): new rows), as one undo step. */
    void dropOnRow (const juce::Array<juce::File>&, int row);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BeatView)
};
} // namespace wwd
