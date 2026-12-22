#pragma once

#include "engine/AudioEngine.h"
#include "engine/ComputerKeys.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace wwd
{
/** The computer keyboard as a MIDI keyboard (docs/systems/computer-keyboard.md): while on, plain letter keys that nobody
    typed into a field play notes into the "Computer keyboard" input, ahead of the shortcuts. On a window as a key listener. */
class ComputerKeyboard final : public juce::KeyListener,
                               private juce::Timer
{
public:
    /** `device` finds the input the notes go to (null: none yet). `shown` says what changed, for the user. */
    ComputerKeyboard (std::function<te::MidiInputDevice*()> device, std::function<void (const juce::String&)> shown);
    ~ComputerKeyboard() override;

    /** `quiet`: don't say so (as it was left at launch). */
    void setEnabled (bool, bool quiet = false);
    bool isEnabled() const { return enabled; }

    bool keyPressed (const juce::KeyPress&, juce::Component*) override;
    bool keyStateChanged (bool, juce::Component*) override;

private:
    std::function<te::MidiInputDevice*()> device;
    std::function<void (const juce::String&)> shown;
    bool enabled = false;
    int octave = 0, velocity = computerKeys::defaultVelocity;
    std::map<int, int> held;   // key code -> the note it started

    void timerCallback() override { releaseLifted(); }
    void releaseLifted();
    void releaseAll();
    void say (bool full) const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ComputerKeyboard)
};
} // namespace wwd
