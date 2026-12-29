#pragma once

#include "theme/ThemeLookAndFeel.h"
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

    /** A button whose right-click opens a menu, if it has one, instead of clicking it, and whose tooltip names its
        action's key as it is now. */
    struct MenuButton final : IconTextButton
    {
        using IconTextButton::IconTextButton;
        std::function<void()> onMenu;
        std::function<juce::String()> key;
        juce::String getTooltip() override { return TextButton::getTooltip().replace ("{key}", key != nullptr && key().isNotEmpty() ? " (" + key() + ")" : juce::String()); }
        void mouseDown (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu() && onMenu != nullptr) onMenu(); else TextButton::mouseDown (e); }
        void mouseUp (const juce::MouseEvent& e) override { if (! (e.mods.isPopupMenu() && onMenu != nullptr)) TextButton::mouseUp (e); }
    };
    MenuButton playButton { "Play" }, recordButton { "Rec" }, loopButton { "Loop" };
    juce::TextButton punchButton { "Punch" }, overdubButton { "Overdub" };
    juce::TextButton backButton { "Back" };   // to the arrangement; there while any track plays its cells
    juce::Label position;
    juce::Slider bpm, clickVolume;
    juce::ComboBox numerator, denominator, countIn;
    juce::ToggleButton metronome { "Metronome" };

    juce::TextButton more { juce::String (juce::CharPointer_UTF8 ("\xc2\xbb")) };
    using Parts = std::vector<std::pair<juce::Component*, int>>;   // controls that stay together, and how wide each is
    std::vector<Parts> rest;       // what the bar has no room for
    juce::Component::SafePointer<juce::CallOutBox> popover;
    bool playedCells = false;
    void showRest();
    void closeRest();
    void addBack();

    void frame() override { if (isShowing()) refresh(); }
    void refresh();                 // position and play state, every frame
    void applyTimeSignature();
    void showSignature();   // the signature at the playhead, in the two lists

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TransportBar)
};
} // namespace wwd
