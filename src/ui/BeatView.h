#pragma once

#include "engine/Beat.h"
#include "theme/ThemeLookAndFeel.h"

namespace wwd
{
/** The Beat view (see docs/systems/beat.md): the selected beat track's current pattern, one row per Sampler with
    a mute button, its name and 16 steps, the step under the playhead lit, and Loop to repeat the pattern clip being
    edited. It polls the song at 30 Hz like the other views, so it follows every change, undo included. */
class BeatView final : public juce::Component,
                       private juce::Timer
{
public:
    explicit BeatView (te::Edit&);
    ~BeatView() override;

    /** The selected track: a beat track shows its rows, anything else the hint. */
    void setTrack (te::Track*);

    /** A row was picked: the device panel shows its Sampler. */
    std::function<void (te::Plugin*)> onRowSelected;

    void paint (juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override;
    void visibilityChanged() override;

private:
    class Row;

    te::Edit& edit;
    te::Track::Ptr track;
    juce::Label title, hint;
    juce::TextButton loop { "Loop" }, addRowButton { "+ Row" };
    juce::Viewport viewport;
    juce::Component content;
    std::vector<std::unique_ptr<Row>> rows;
    te::EditItemID loopClip;   // the pattern clip being edited
    int playingStep = -1;

    bool showsBeatTrack() const { return track != nullptr && isBeatTrack (*track); }
    te::Clip* editedClip();
    void updateLoop();
    void selectRow (int index);
    void layoutRows();
    void timerCallback() override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BeatView)
};
} // namespace wwd
