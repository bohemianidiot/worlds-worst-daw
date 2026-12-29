#pragma once

#include "AudioEngine.h"

namespace wwd
{
/** The clip model (docs/systems/clips.md): every clip, audio, MIDI or beat, is an extent on the timeline showing its
    content from an offset, with a loop on or off. No UI here, so it's tested without a window. Edits join the
    caller's undo step. */

bool loops (const te::Clip&);

/** On: the loop becomes what the clip shows now (nothing moves or changes sound). Off: the extent stays and the clip
    shows its content unrepeated from where the loop started. (Tracktion's own disableLooping shortens the clip to one
    loop, so it isn't used.) Only clips that can loop (MIDI, and audio files Tracktion can loop). */
void setLooping (te::Clip&, bool);

/** A MIDI clip's loop in content beats (empty when it doesn't loop). */
juce::Range<double> loopBeats (const te::MidiClip&);
/** Moves or resizes a looping MIDI clip's loop (at least a 64th long, never before beat 0). */
void setLoopBeats (te::MidiClip&, juce::Range<double>);

/** Where a MIDI clip's content beat 0 sits on the song's timeline, in beats: notes in the loop (or, unlooped, all of
    them) play at this + their beat, in the first repeat. */
double contentOffsetBeats (const te::MidiClip&);
/** The content beats the clip's extent covers, unrepeated: from where it starts playing, as long as the clip. */
juce::Range<double> extentBeats (const te::MidiClip&);

/** A note as it plays: its song beats (repeats of a loop included, cut at the clip's ends), and which repeat. */
struct PlayedNote
{
    double start, end;   // song beats
    int pitch, velocity, repeat;
    const te::MidiNote* note;   // in the looped sequence (Tracktion's getSequenceLooped), as playback rolls chance
};
std::vector<PlayedNote> playedNotes (te::MidiClip&);

/** Whether a note starting before the clip's start that runs into it plays, cut to start there (on, the default), or
    stays silent as one wholly before the start does (off: Live's rule, only notes starting inside play). notes.md
    "Outside the clip"; saved on the clip, joining the caller's undo step. */
bool playsEarlyNotes (const te::MidiClip&);
void setPlaysEarlyNotes (te::MidiClip&, bool);
/** Whether a clip property is the early-notes option (playback restarts when it changes, as for a groove). */
bool isEarlyNotesProperty (const juce::Identifier&);

/** A clip's own colour, an index into the theme's track colours as a track's is (Mixer.h colourIndex); -1: its track's,
    which it follows. Saved on the clip, joining the caller's undo step. */
int ownColour (const te::Clip&);
void setOwnColour (te::Clip&, int index);
/** The colour it shows: its own, else its track's. */
int colourIndex (te::Clip&);

struct Note;
/** What the clip plays inside `song` (song beats), as notes counted from its start, to write into another clip: repeats,
    the groove and what sources move are in them; muted notes come too, and chance stays a chance. */
std::vector<Note> notesAsPlayed (te::MidiClip&, juce::Range<double> song);

/** Song beats where a looped clip's repeats start (after its first), inside the clip; empty unlooped. For audio clips
    too (looping audio). */
std::vector<double> repeatStarts (te::Clip&);

/** A new clip at `time`: the bar it falls in, one bar long (DRAFT). */
te::TimeRange newClipRange (te::Edit&, te::TimePosition);

/** Whether new empty clips can be made on a track: MIDI and beat tracks (audio lanes take recordings and sounds). */
bool takesNewClips (te::Track&);

/** An empty MIDI clip over `range`, named after the track ("Bass 1", the lowest free number), replacing what it covers.
    MIDI tracks' clips start with Loop off, beat tracks' with Loop on over one bar (DRAFT, clips.md). */
te::MidiClip* addClip (te::AudioTrack&, te::TimeRange);

enum class NoteChannels;
/** Every MIDI clip's playback, through our EngineBehaviour (Tracktion's default, plus what clips.md and beat.md add on
    top). `NoteChannels`: which notes play on
    channels of their own (NoteLines.h), else by the track's instrument. Message thread, when the playback graph is built. */
juce::MidiMessageSequence playbackSequence (const te::MidiList&, te::MidiClip&, te::MidiList::TimeBase, bool generateMPE,
                                            std::optional<NoteChannels> = {});
} // namespace wwd
