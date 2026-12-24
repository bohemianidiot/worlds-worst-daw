#pragma once

#include "Portal.h"
#include "engine/AudioEngine.h"

namespace wwd
{
/** A device's own parameters as rows of Properties (beat.md "Properties"), so automation, MIDI learn and modulation see
    the ones they'd see on the device: a row shows where the control is set (not where a source moves it to), a change is
    one gesture and one undo step, and its right-click is the control's own menu (showParameterMenu). */

using ParameterOf = std::function<te::AutomatableParameter*()>;   // the one it's about now; nullptr: none

/** Typed text as a place along the control's travel, 0 to 1; nothing if there's no number in it. It's read as the
    control spells its values: "50" on one that says "40%" is 50%, "1.2k" on one in Hz is 1200, and a number alone is in
    the unit showing now. A control that says words or note names takes its plain number. */
std::optional<double> parseParameter (te::AutomatableParameter&, const juce::String& typed);

/** A number, dragged as its knob turns, and typed in its own units. `steps`: how many its travel has (0: smooth);
    `neutral`: its default, 0 to 1 along the travel. */
PortalRow parameterRow (const juce::String& id, const juce::String& label, const juce::String& tip, ParameterOf, int steps, double neutral);
/** A chooser of its whole-numbered values, by name; a switch between its two. */
PortalRow parameterChoice (const juce::String& id, const juce::String& label, const juce::String& tip, juce::StringArray names, ParameterOf);
PortalRow parameterSwitch (const juce::String& id, const juce::String& label, const juce::String& tip, ParameterOf);
} // namespace wwd
