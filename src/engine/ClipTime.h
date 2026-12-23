#pragma once

#include "AudioEngine.h"

namespace wwd
{
/** An audio clip's tempo and pitch, apart (docs/systems/time-and-pitch.md). Edits join the caller's undo step. A clip that
    neither follows the tempo nor is transposed plays straight from its file, untouched. */

/** The tempo in a file's name ("120bpm", "Break 92.5 BPM", "bpm_140"), or 0. */
double tempoInName (const juce::String&);
/** The tempo a sound file says it was made at, in its loop information or else its name; 0 when it doesn't. */
double tempoOfFile (te::Engine&, const juce::File&);

bool followsTempo (const te::Clip&);
/** On, the clip keeps to the song's tempo, its changes included, at its own pitch; its length becomes as many beats as
    the sound has (a looping clip keeps its ends). Off, it plays at its own speed again. With no known tempo, the sound is
    taken as being at the song's, so nothing changes until the tempo does. A Session cell always follows. Lengthening
    stops at the next clip. */
void setFollowsTempo (te::AudioClipBase&, bool);

/** The tempo its sound was made at, or 0 if nobody has said. */
double soundTempo (const te::AudioClipBase&);
constexpr juce::Range<double> soundTempos { 20.0, 400.0 };
void setSoundTempo (te::AudioClipBase&, double bpm);

/** Semitones up or down, cents after the point; the length stays. */
double transposeOf (const te::AudioClipBase&);
constexpr double mostTranspose = 24.0;
void setTranspose (te::AudioClipBase&, double semitones);

/** How it's stretched: Melodic keeps notes smooth, Percussive keeps a drum's attack. */
bool isPercussive (const te::AudioClipBase&);
void setPercussive (te::AudioClipBase&, bool);

/** After an audio clip has come or been moved between a cell and the timeline: played the way its settings need. In a
    cell it's made to follow, from the state it had before (`before`: Tracktion's cells rewrite it). */
void settleStretch (te::AudioClipBase&);
void settleInCell (te::AudioClipBase&, const juce::ValueTree& before);

/** Which part of its file a clip plays from `time` for `length` on the song's timeline, unlooped, for drawing it. In a
    looped clip `time` is counted from where the loop's round starts. */
te::TimeRange fileRange (te::AudioClipBase&, te::TimeRange content);
/** How long the clip would be on the timeline if it played its whole file. */
te::TimeDuration wholeLength (te::AudioClipBase&);
} // namespace wwd
