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
/** Whether a clip is as long in beats as it is, whatever the tempo: notes, and a sound that follows the tempo. */
bool lastsInBeats (const te::Clip&);
/** For a clip put somewhere else: as many beats as it had, if it lasts in beats. */
void keepBeats (te::Clip&, te::BeatDuration);
/** On, the clip keeps to the song's tempo, its changes included, at its own pitch; its length becomes as many beats as
    the sound has (a looping clip keeps its ends). Off, it plays at its own speed again. With no known tempo, the sound is
    taken as being at the song's, so nothing changes until the tempo does. A Session cell always follows. Lengthening
    stops at the next clip (what that takes off comes back with a later tempo), unless the caller makes room after. */
void setFollowsTempo (te::AudioClipBase&, bool, bool stopsAtNext = true);

/** The tempo its sound was made at, or 0 if nobody has said. */
double soundTempo (const te::AudioClipBase&);
constexpr juce::Range<double> soundTempos { 20.0, 400.0 };
void setSoundTempo (te::AudioClipBase&, double bpm);
/** The same for a sound nobody knows the tempo of, taken as being at the song's: it still isn't said. */
void assumeSoundTempo (te::AudioClipBase&, double bpm);
/** Whether its file or someone has said its tempo, rather than it being taken as the song's. */
bool isTempoSaid (const te::AudioClipBase&);
/** Moves a clip's end (or its start) to a time by playing the same sound slower or faster, at its own pitch: its tempo is set
    to what fits, within `soundTempos`, and it follows the song's from then on. A loop stretches with it. It takes the room it
    needs: call overwriteUnder on it when the drag ends. */
void stretchSound (te::AudioClipBase&, bool end, te::TimePosition);

/** Semitones up or down, cents after the point; the length stays. */
double transposeOf (const te::AudioClipBase&);
constexpr double mostTranspose = 24.0;
void setTranspose (te::AudioClipBase&, double semitones);

/** Plays what each clip plays now backwards, or forwards again: same place, length and tempo, its loop and warp markers mirrored
    with the sound. The sound the other way round is a file in the song's assets, written first. Returns what went wrong (and
    changes nothing), or empty. */
juce::String setReversed (const juce::Array<te::AudioClipBase*>&, bool);
bool isReversed (const te::AudioClipBase&);
bool canReverse (const te::AudioClipBase&);
/** On a clip's state: the path of its sound's other way round, kept as its source is. Take it off a clip brought to another song. */
inline const juce::Identifier otherWayID ("wwdOtherWay");
juce::File otherWayRound (const te::AudioClipBase&);

/** How it's stretched: Melodic keeps notes smooth, Percussive keeps a drum's attack. */
bool isPercussive (const te::AudioClipBase&);
void setPercussive (te::AudioClipBase&, bool);

/** After an audio clip has come in, or been moved between a cell and the timeline: played the way its settings need. In a
    cell it's made to follow, from the state it had before (`before`: Tracktion's cells rewrite it). */
void settleStretch (te::AudioClipBase&);
void settleInCell (te::AudioClipBase&, const juce::ValueTree& before);

/** Warp markers: each pins a moment of the sound (`sound`) to where it plays (`at`), both in seconds from the file's start
    at the sound's own tempo, so an unmoved marker has them equal. The sound between two markers, or a marker and an end of
    the file, stretches evenly. They only work while the clip follows the tempo, and come back when it does again. */
struct WarpMark { double sound = 0.0, at = 0.0; };
std::vector<WarpMark> warpMarks (const te::AudioClipBase&);
/** Whether it has any, at work or waiting for the clip to follow the tempo again. */
bool hasWarpMarks (const te::AudioClipBase&);
/** Pins a moment of the sound where it plays now, so nothing changes until it's moved. Turns Follow tempo on. Returns its
    index, or an existing one's within 10 ms; -1 outside the sound. */
int addWarpMark (te::AudioClipBase&, double sound);
/** Moves where one plays: not past its neighbours, nor so far that either side is stretched or squeezed over 4 times. */
void moveWarpMark (te::AudioClipBase&, int index, double at);
void removeWarpMark (te::AudioClipBase&, int index);
void clearWarpMarks (te::AudioClipBase&);
/** Where a moment of the sound plays, and the other way about, by these markers. */
double placeOfSound (const std::vector<WarpMark>&, double fileLength, double sound);
double soundAtPlace (const std::vector<WarpMark>&, double fileLength, double at);

/** The song's beat a place falls on (a WarpMark's `at`; the first time round, in a loop), and back. */
double beatOfPlace (const te::AudioClipBase&, double at);
double placeOfBeat (const te::AudioClipBase&, double beat);
/** The places a clip plays: its loop, or from its offset to its end. */
juce::Range<double> playedPlaces (const te::AudioClipBase&);

/** File seconds per song second where the clip starts, markers aside (1 at its own speed). */
double playSpeed (const te::AudioClipBase&);

/** Which parts of its file a clip plays over a stretch of its content, for drawing it: one piece, or one between each two
    markers. `content` is in song seconds from the file's start, as the clip's offset and loop are. */
struct FilePiece { te::TimeRange content, file; };
std::vector<FilePiece> filePieces (const te::AudioClipBase&, te::TimeRange content);
/** How long the clip would be on the timeline if it played its whole file. */
te::TimeDuration wholeLength (te::AudioClipBase&);
} // namespace wwd
