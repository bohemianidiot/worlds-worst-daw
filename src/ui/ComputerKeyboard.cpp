#include "ComputerKeyboard.h"
#include "engine/Notes.h"

namespace wwd
{
ComputerKeyboard::ComputerKeyboard (std::function<te::MidiInputDevice*()> d, std::function<void (const juce::String&)> s)
    : device (std::move (d)), shown (std::move (s)) {}

ComputerKeyboard::~ComputerKeyboard() { releaseAll(); }

void ComputerKeyboard::setEnabled (bool on, bool quiet)
{
    if (on == enabled)
        return;
    enabled = on;
    if (! on)
        releaseAll();
    else if (! quiet)
        say (true);
}

void ComputerKeyboard::say (bool full) const
{
    if (shown == nullptr)
        return;
    if (! full)
        shown ("Octave starts at " + pitchName (computerKeys::noteFor (0, octave)) + ", velocity " + juce::String (velocity) + ".");
    else
        shown ("Computer keyboard on: A to ; play notes (the row above is the black keys), Z and X move the octave (now " + pitchName (computerKeys::noteFor (0, octave)) + "), C and V the velocity (now " + juce::String (velocity) + ").");
}

bool ComputerKeyboard::keyPressed (const juce::KeyPress& key, juce::Component*)
{
    const auto mods = key.getModifiers();
    if (! enabled || mods.isCtrlDown() || mods.isCommandDown() || mods.isAltDown())
        return false;
    const auto c = key.getTextCharacter();
    if (! computerKeys::isTaken (c))
        return false;
    if (const auto control = computerKeys::controlOf (c); control != computerKeys::Control::none)
    {
        octave = computerKeys::octaveAfter (octave, control);
        velocity = computerKeys::velocityAfter (velocity, control);
        say (false);
        return true;
    }
    const auto semitone = computerKeys::semitoneOf (c);
    if (! semitone)
        return true;   // no note, and no shortcut either: a missed key mustn't change the tool
    const auto code = juce::CharacterFunctions::toUpperCase (c);
    if (held.contains ((int) code))
        return true;   // a held key repeating
    const auto note = computerKeys::noteFor (*semitone, octave);
    auto* input = device();
    if (note < 0 || input == nullptr)
        return true;
    held[(int) code] = note;
    input->keyboardState.noteOn (1, note, (float) velocity / 127.0f);
    startTimer (15);   // the key's lifting is found by looking, which also covers losing focus while one is down
    return true;
}

bool ComputerKeyboard::keyStateChanged (bool, juce::Component*)
{
    if (! held.empty())
        releaseLifted();
    return false;
}

void ComputerKeyboard::releaseLifted()
{
    const auto away = ! juce::Process::isForegroundProcess();
    for (auto it = held.begin(); it != held.end();)
    {
        if (away || ! juce::KeyPress::isKeyCurrentlyDown (it->first))
        {
            if (auto* input = device())
                input->keyboardState.noteOff (1, it->second, 0.0f);
            it = held.erase (it);
        }
        else
            ++it;
    }
    if (held.empty())
        stopTimer();
}

void ComputerKeyboard::releaseAll()
{
    stopTimer();
    if (auto* input = device != nullptr ? device() : nullptr)
        for (const auto& [code, note] : held)
            input->keyboardState.noteOff (1, note, 0.0f);
    held.clear();
}
} // namespace wwd
