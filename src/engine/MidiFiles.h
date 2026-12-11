#pragma once

#include "AudioEngine.h"

namespace wwd
{
/** Standard MIDI Files in and out (docs/systems/notes.md, 8.3), through juce::MidiFile. */

constexpr int midiFileTicks = 960;   // ticks per quarter note we write

/** Writes a MIDI clip as format 1 at 960 PPQ: a tempo track (the song's tempo and time signature where the clip
    starts), then the clip's notes from its start, named after it; a pattern clip writes what it plays, one track per row
    (named after the row, on its channel). Every track ends where the clip does, so its length comes back on import.
    Returns a problem in plain words, or empty. */
juce::String exportMidiFile (te::MidiClip&, const juce::File&);

struct MidiImport
{
    juce::Array<te::MidiClip*> clips;
    juce::String problem;   // in plain words; empty when it worked
};

/** Each track of the file with notes becomes a MIDI clip at `at` (as long as the track, if it ends after its last
    note; else whole bars), named after the file (and the track): the first on
    `first` (when it's a MIDI track, not a beat track), the rest on new MIDI tracks right below. Notes keep their beats; the file's tempo isn't
    applied. Joins the caller's undo step. Format 2: its first track only. */
MidiImport importMidiFile (te::Edit&, te::AudioTrack* first, const juce::File&, te::TimePosition at);

/** Whether a dropped file looks like a MIDI file (by its extension). */
bool isMidiFile (const juce::File&);
} // namespace wwd
