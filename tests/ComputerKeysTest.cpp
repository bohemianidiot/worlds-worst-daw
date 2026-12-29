#include "engine/ComputerKeys.h"

namespace
{
namespace ck = wwd::computerKeys;

class ComputerKeysTest final : public juce::UnitTest
{
public:
    ComputerKeysTest() : UnitTest ("Computer keyboard as MIDI keyboard (docs/systems/computer-keyboard.md)", "WorldsWorstDAW") {}

    void runTest() override
    {
        beginTest ("The home row is the white keys and the row above the black ones, from middle C");
        {
            const std::vector<std::pair<char, int>> expected {
                { 'A', 60 }, { 'W', 61 }, { 'S', 62 }, { 'E', 63 }, { 'D', 64 }, { 'F', 65 }, { 'T', 66 }, { 'G', 67 },
                { 'Y', 68 }, { 'H', 69 }, { 'U', 70 }, { 'J', 71 }, { 'K', 72 }, { 'O', 73 }, { 'L', 74 }, { 'P', 75 }, { ';', 76 } };
            for (const auto& [key, note] : expected)
            {
                const auto semitone = ck::semitoneOf ((juce::juce_wchar) key);
                expect (semitone.has_value(), juce::String::charToString ((juce::juce_wchar) key));
                expectEquals (ck::noteFor (semitone.value_or (0), 0), note);
            }
            expect (ck::semitoneOf ('a') == ck::semitoneOf ('A'), "case doesn't matter");
            expect (! ck::semitoneOf ('Q') && ! ck::semitoneOf ('1') && ! ck::semitoneOf (' '), "other keys play nothing");
        }

        beginTest ("While on, it takes every key that types something but Space; Enter, Delete and the arrows keep working");
        for (const auto c : { 'a', 'Q', 'n', '1', '?', ';' })
            expect (ck::isTaken ((juce::juce_wchar) c), juce::String::charToString ((juce::juce_wchar) c));
        for (const juce::juce_wchar c : { 0, 8, 9, 13, 27, 32, 127, 0xf702 })   // the last: Left, as a Mac types it
            expect (! ck::isTaken (c), juce::String ((int) c));

        beginTest ("The octave and velocity keys move within their limits, and notes stay on the MIDI range");
        {
            expect (ck::controlOf ('z') == ck::Control::octaveDown && ck::controlOf ('X') == ck::Control::octaveUp);
            expect (ck::controlOf ('c') == ck::Control::softer && ck::controlOf ('V') == ck::Control::louder);
            expect (ck::controlOf ('A') == ck::Control::none);
            int octave = 0;
            for (int i = 0; i < 10; ++i)
                octave = ck::octaveAfter (octave, ck::Control::octaveUp);
            expectEquals (octave, ck::octaveLimit);
            expectEquals (ck::noteFor (0, ck::octaveLimit), 60 + 48);
            expectEquals (ck::noteFor (16, ck::octaveLimit), 124);
            expectEquals (ck::noteFor (0, -ck::octaveLimit), 12);
            expectEquals (ck::noteFor (60, ck::octaveLimit), -1, "past the top: nothing");
            int velocity = ck::defaultVelocity;
            for (int i = 0; i < 20; ++i)
                velocity = ck::velocityAfter (velocity, ck::Control::louder);
            expectEquals (velocity, 127);
            for (int i = 0; i < 20; ++i)
                velocity = ck::velocityAfter (velocity, ck::Control::softer);
            expectEquals (velocity, 1);
        }
    }
};

static ComputerKeysTest computerKeysTest;
} // namespace
