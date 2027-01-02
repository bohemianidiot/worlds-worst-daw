#pragma once

#include "theme/ThemeLookAndFeel.h"
#include "engine/Transport.h"
#include "Actions.h"
#include "SongWatcher.h"
#include "SongSlider.h"
#include "theme/Icons.h"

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
    struct MenuButton final : IconButton
    {
        using IconButton::IconButton;
        std::function<void()> onMenu;
        std::function<juce::String()> key;
        juce::String getTooltip() override { return TextButton::getTooltip().replace ("{key}", key != nullptr && key().isNotEmpty() ? " (" + key() + ")" : juce::String()); }
        void mouseDown (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu() && onMenu != nullptr) onMenu(); else TextButton::mouseDown (e); }
        void mouseUp (const juce::MouseEvent& e) override { if (! (e.mods.isPopupMenu() && onMenu != nullptr)) TextButton::mouseUp (e); }
    };
    // Icons; the words are what a theme that asks for letters shows.
    MenuButton playButton { "play", "Play" }, recordButton { "record", "Rec" }, loopButton { "loop", "Loop" },
               punchButton { "punch", "Punch" }, overdubButton { "overdub", "Overdub" }, captureButton { "capture", "Capture" },
               metronome { "metronome", "Click" };
    juce::TextButton tapButton { "Tap" }, countButton;   // beside the tempo, and beside the metronome
    juce::TextButton backButton { "Back" };   // to the arrangement; there while any track plays its cells
    juce::Label position;
    SongSlider bpm;
    juce::Slider clickVolume;
    juce::ComboBox metre;   // item id: the beats in a bar, plus 100 in eighths
    int shownTaps = -1;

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
    void showSignature();   // the signature at the playhead, in its list
    void showCountIn();     // the menu of them
    void showCountInState();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TransportBar)
};
} // namespace wwd
