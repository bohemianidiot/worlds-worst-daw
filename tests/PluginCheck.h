#pragma once

namespace juce { class File; }

/** Roadmap 10.4: loads every plugin in one VST3 file as the app does, plays through it, opens its editor (never shown),
    and checks its settings survive saving and opening. Prints a line per plugin; returns the process's exit code. Run by
    tools/plugin-check.ps1, a process a file, since a plugin can crash or hang. */
int checkPluginFile (const juce::File&);

/** Lets the message thread work for that long, as many times as wanted (tests/platform). */
void pumpMessages (int milliseconds);
