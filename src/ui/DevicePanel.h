#pragma once

#include "engine/Devices.h"
#include "Selection.h"
#include "theme/ThemeLookAndFeel.h"

namespace wwd
{
/** The strip along the bottom of the window: the selected track's device chain, one card per device, left to right
    (see docs/systems/devices.md). It polls the chain and the parameters at 30 Hz, so it follows every change,
    whoever made it. */
class DevicePanel final : public juce::Component,
                          private juce::Timer,
                          private juce::ChangeListener
{
public:
    /** Shows the selected track's chain. */
    explicit DevicePanel (Selection&);
    ~DevicePanel() override;

    /** Called with a short message for the status strip (a sample that couldn't load). */
    std::function<void (const juce::String&)> onNotice;

    /** Scrolls to a device's card and outlines it (a beat row picked in the Beat view); nullptr for none. */
    void highlight (te::Plugin*);
    te::Plugin* getHighlighted() const { return highlighted.get(); }

    void paint (juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override;

private:
    class Card;
    class InstrumentSlot;

    Selection& selection;
    te::Track::Ptr track;
    te::Plugin::Ptr highlighted;
    juce::Viewport viewport;
    juce::Component content;
    std::vector<std::unique_ptr<Card>> cards;
    juce::Label hint;
    juce::TextButton addDevice { "+ Device" };
    std::unique_ptr<InstrumentSlot> instrumentSlot;   // first on a MIDI track with no instrument

    void showAddMenu();
    /** Sampler, then each instrument plugin. On a MIDI track each one replaces the instrument; on a beat track the
        Sampler is a new row and the plugins are greyed. */
    juce::PopupMenu instrumentMenu();

    void setTrack (te::Track*);
    void changeListenerCallback (juce::ChangeBroadcaster*) override { setTrack (selection.getTrack()); }
    void timerCallback() override;
    void layoutCards();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DevicePanel)
};
} // namespace wwd
