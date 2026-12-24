#pragma once

namespace juce { class File; }

/** Plays and records a jam in a song of its own at `song` until something kills the process, as a crash would. What
    `--jam=<song file>` runs: RecoveryTest starts it, kills it mid-jam and opens what's left. Never returns by itself
    for a minute, so a test that dies can't leave it running. */
int playJamUntilKilled (const juce::File& song);
