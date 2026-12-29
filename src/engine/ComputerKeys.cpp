#include "ComputerKeys.h"

namespace wwd::computerKeys
{
std::optional<int> semitoneOf (juce::juce_wchar c)
{
    // A W S E D F T G Y H U J K O L P ; : C C# D D# E F F# G G# A A# B C C# D D# E
    static constexpr const char layout[] = "AWSEDFTGYHUJKOLP;";
    c = juce::CharacterFunctions::toUpperCase (c);
    for (int i = 0; layout[i] != 0; ++i)
        if ((juce::juce_wchar) layout[i] == c)
            return i;
    return std::nullopt;
}

bool isTaken (juce::juce_wchar c) { return c > ' ' && c < 127; }

Control controlOf (juce::juce_wchar c)
{
    switch (juce::CharacterFunctions::toUpperCase (c))
    {
        case 'Z': return Control::octaveDown;
        case 'X': return Control::octaveUp;
        case 'C': return Control::softer;
        case 'V': return Control::louder;
        default:  return Control::none;
    }
}

int noteFor (int semitone, int octave)
{
    const auto note = firstNote + 12 * octave + semitone;
    return note >= 0 && note <= 127 ? note : -1;
}

int octaveAfter (int octave, Control c)
{
    return juce::jlimit (-octaveLimit, octaveLimit, octave + (c == Control::octaveUp ? 1 : c == Control::octaveDown ? -1 : 0));
}

int velocityAfter (int velocity, Control c)
{
    return juce::jlimit (1, 127, velocity + (c == Control::louder ? velocityStep : c == Control::softer ? -velocityStep : 0));
}
} // namespace wwd::computerKeys
