#pragma once

#include "engine/Beat.h"
#include "SoundDrop.h"
#include "theme/ThemeLookAndFeel.h"

namespace wwd
{
/** The Beat view (see docs/systems/beat.md): the selected beat track's current pattern, one row per Sampler with
    a mute button, its name over its waveform and 16 steps, the step under the playhead lit. The header holds the
    pattern picker, Swing and the edit modes: Steps, or a per-step Velocity, Pitch or Chance. While it shows, the song's
    loop repeats the pattern clip being edited.
    Sounds dropped on a row (from the browser or Explorer) replace its sound; below the rows they add rows. It polls the song at 30 Hz
    like the other views, so it follows every change, undo included. */
class BeatView final : public juce::Component,
                       public SoundDropTarget,
                       private juce::Timer
{
public:
    explicit BeatView (te::Edit&);
    ~BeatView() override;

    /** The selected track: a beat track shows its rows, anything else the hint. */
    void setTrack (te::Track*);

    /** Shows a pattern clip's pattern, with Loop on that clip (a double-click on the clip). Call after setTrack with
        the clip's track (selecting it does that). */
    void showClip (te::Clip&);

    /** While the view shows it borrows the song's loop for the edited clip. A save holds one of these, so the file gets
        the song's own loop; the view borrows it again afterwards. */
    class SongLoopForSaving
    {
    public:
        explicit SongLoopForSaving (BeatView&);
        ~SongLoopForSaving();
    private:
        BeatView& view;
        bool wasOn;
    };

    /** A row was picked: the device panel shows its Sampler. */
    std::function<void (te::Plugin*)> onRowSelected;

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

    te::Edit& edit;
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

    /** The song's loop, put aside while the view shows (it loops the edited clip instead) and given back when hidden. */
    struct SongLoop { te::TimeRange range; bool on; };
    std::optional<SongLoop> songLoop;
    bool turnLoopOn = false;              // on once a clip to loop is there (the view may open before one is)
    int playingStep = -1;
    int stepSize = 0, stepGap = 0;        // grown from the theme's sizes to fill the view's width (layoutRows)
    std::optional<StepValue> mode;        // what a step edits: nothing (Steps: on/off) or one of its values
    int dropRow = -1;                     // while sounds are dragged over: the row they'd replace, rows.size() for
                                          // "below the rows", -1 for nowhere

    bool showsBeatTrack() const { return track != nullptr && isBeatTrack (*track); }
    te::Clip* editedClip();
    void borrowLoop (bool on);
    void updateLoop();
    void returnSongLoop();
    void selectRow (int index);
    void showPatternMenu();
    void askPatternName();
    void layoutRows();
    int rowAt (int y);
    void timerCallback() override;

    bool wantsSounds (const juce::Array<juce::File>&) override { return showsBeatTrack(); }
    bool soundsOver (const juce::Array<juce::File>&, juce::Point<int>) override;
    void soundsGone() override;
    void dropSounds (const juce::Array<juce::File>&, juce::Point<int>) override;
    /** Puts `files` on row `row` (rows.size(): new rows), as one undo step. */
    void dropOnRow (const juce::Array<juce::File>&, int row);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BeatView)
};
} // namespace wwd
