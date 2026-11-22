#pragma once

// Named spacing and sizes, in logical pixels (JUCE scales them for Windows display scaling).
// Theme tokens (roadmap 1.3) replace this file.
namespace wwd::layout
{
inline constexpr int gap = 8;               // space between and around controls
inline constexpr int stripHeight = 32;      // transport strip and status strip
inline constexpr int rowHeight = 24;        // one row of controls or text
inline constexpr int labelWidth = 120;      // caption column in the Audio Settings window
inline constexpr int buttonWidth = 60;      // transport strip: Play/Stop, time signature boxes
inline constexpr int fieldWidth = 120;      // transport strip: BPM, metronome toggle
inline constexpr int wideFieldWidth = 240;  // transport strip: position readout, click volume
inline constexpr int settingsWidth = 520;   // Audio Settings window
inline constexpr int settingsHeight = 640;
} // namespace wwd::layout
