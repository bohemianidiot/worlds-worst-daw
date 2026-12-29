#pragma once

#include <juce_core/juce_core.h>

namespace wwd
{
/** The computer keyboard played as a MIDI keyboard (docs/systems/computer-keyboard.md). Pure, so it's tested without a
    window. The layout is Ableton's and FL's usual one (DRAFT): the home row is the white keys and the row above the
    black ones, two octaves from A to the semicolon. */
namespace computerKeys
{
/** The semitones above the layout's first note (A) that a typed character plays; nothing for other keys. Case is ignored. */
std::optional<int> semitoneOf (juce::juce_wchar);

/** Every key that types something but the space bar: while the keyboard is on, one that plays nothing does nothing, so a
    missed key never changes the tool. Space, Enter, Delete, the arrows and the F keys keep working. */
bool isTaken (juce::juce_wchar);

/** What the four control keys do: Z and X move the octave down and up, C and V the velocity. */
enum class Control { none, octaveDown, octaveUp, softer, louder };
Control controlOf (juce::juce_wchar);

constexpr int firstNote = 60;        // A plays middle C (C4) before the octave moves it
constexpr int octaveLimit = 4;       // octaves either way
constexpr int velocityStep = 16;     // DRAFT
constexpr int defaultVelocity = 100;

/** The note a key plays at an octave offset, or -1 when it falls off the MIDI range. */
int noteFor (int semitone, int octave);
int octaveAfter (int octave, Control);
int velocityAfter (int velocity, Control);
} // namespace computerKeys
} // namespace wwd
