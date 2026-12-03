#pragma once

#include "engine/Beat.h"
#include "theme/ThemeLookAndFeel.h"

namespace wwd
{
/** The Beat view (see docs/systems/beat.md): the selected beat track's current pattern, one row per Sampler with
    a mute button, its name over its waveform and 16 steps, the step under the playhead lit. The header holds Swing,
    Loop (repeat the pattern clip being edited) and the edit modes: Steps, or a per-step Velocity, Pitch or Chance.
    Audio files dropped on a row replace its sound; dropped below the rows they add rows. It polls the song at 30 Hz
    like the other views, so it follows every change, undo included. */
class BeatView final : public juce::Component,
                       public juce::FileDragAndDropTarget,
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

    /** A row was picked: the device panel shows its Sampler. */
    std::function<void (te::Plugin*)> onRowSelected;

    /** Something went wrong (a file that isn't audio), in plain words for the status strip. */
    std::function<void (const juce::String&)> onNotice;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override;
    void visibilityChanged() override;

    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void fileDragMove (const juce::StringArray&, int x, int y) override;
    void fileDragExit (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int x, int y) override;

private:
    class Row;

    te::Edit& edit;
    te::Track::Ptr track;
    juce::Label title, hint, swingLabel;
    juce::Slider swing;
    juce::TextButton patternButton, loop { "Loop" }, addRowButton { "+ Row" };
    std::array<juce::TextButton, 4> modeButtons { juce::TextButton ("Steps"), juce::TextButton ("Velocity"),
                                                  juce::TextButton ("Pitch"), juce::TextButton ("Chance") };
    juce::Viewport viewport;
    juce::Component content;
    std::vector<std::unique_ptr<Row>> rows;
    te::EditItemID loopClip;              // the pattern clip being edited
    int playingStep = -1;
    std::optional<StepValue> mode;        // what a step edits: nothing (Steps: on/off) or one of its values
    int dropRow = -1;                     // while files are dragged over: the row they'd replace, rows.size() for
                                          // "below the rows", -1 for nowhere

    bool showsBeatTrack() const { return track != nullptr && isBeatTrack (*track); }
    te::Clip* editedClip();
    void updateLoop();
    void selectRow (int index);
    void showPatternMenu();
    void askPatternName();
    void layoutRows();
    int rowAt (int y);
    void timerCallback() override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BeatView)
};
} // namespace wwd
