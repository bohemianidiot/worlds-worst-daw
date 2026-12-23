#pragma once

#include "engine/Transport.h"
#include "Actions.h"
#include "SongWatcher.h"

namespace wwd
{
/** The top strip: Play/Stop, position, BPM, time signature, metronome toggle and click
    volume. Its buttons run actions (actions.md); a right-click on Play/Stop picks where Stop leaves the playhead. */
class TransportBar final : public juce::Component,
                           private SongWatcher::Listener
{
public:
    TransportBar (te::Edit&, Transport&, SongWatcher&, Actions&);
    ~TransportBar() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override;

private:
    te::Edit& edit;
    Transport& transport;
    SongWatcher& watcher;
    Actions& actions;

    /** A button whose right-click opens a menu instead of clicking it. */
    struct MenuButton final : juce::TextButton
    {
        using TextButton::TextButton;
        std::function<void()> onMenu;
        void mouseDown (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu()) onMenu(); else TextButton::mouseDown (e); }
        void mouseUp (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) TextButton::mouseUp (e); }
    };
    MenuButton playButton { "Play" };
    juce::TextButton recordButton { "Rec" }, loopButton { "Loop" }, punchButton { "Punch" }, overdubButton { "Overdub" };
    juce::TextButton backButton { "Back" };   // to the arrangement; there while any track plays its cells
    juce::Label position;
    juce::Slider bpm, clickVolume;
    juce::ComboBox numerator, denominator, countIn;
    juce::ToggleButton metronome { "Metronome" };

    void frame() override { if (isShowing()) refresh(); }
    void refresh();                 // position and play state, every frame
    void applyTimeSignature();
    void showSignature();   // the signature at the playhead, in the two lists

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TransportBar)
};
} // namespace wwd
