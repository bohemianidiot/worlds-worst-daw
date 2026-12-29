#pragma once

#include "AudioEngine.h"

namespace wwd
{
/** Takes (docs/systems/takes.md): every pass recorded over the same stretch is kept in a take lane under its track,
    silent, and the track plays pieces chosen from them. A lane is part of the track's saved state and holds clips' own
    state, so audio and MIDI takes work alike; choosing a piece copies it onto the track as an ordinary clip. No UI
    here. Edits join the caller's undo step. */
namespace takes
{
/** One lane under a track: a name, an id, and its clips. */
using Lane = juce::ValueTree;

std::vector<Lane> lanesOf (te::Track&);
Lane laneWithID (te::Track&, const juce::String& id);
juce::String idOf (const Lane&);
juce::String nameOf (const Lane&);
void rename (const Lane&, const juce::String&, juce::UndoManager*);
/** Deletes the lane; what the track plays from it stays, and so do its files. */
void remove (te::Track&, Lane);

/** Whether a track's lanes show in the arrangement. Not an undo step. */
bool isShown (te::Track&);
void setShown (te::Track&, bool);

/** A clip in a lane: where it lies in the song, its state, and an audio take's file. */
struct Piece
{
    juce::ValueTree state;
    te::TimeRange range;
    te::TimeDuration offset;
    bool isMidi = false;
};
std::vector<Piece> piecesOf (const Lane&);
juce::File fileOf (te::Edit&, const Piece&);
/** An audio or MIDI clip's state as a piece. */
Piece pieceOf (const juce::ValueTree& clipState);

/** Keeps a copy of a clip in a lane: the first lane below every one that already has something there. Returns it. */
Lane keep (te::Track&, const juce::ValueTree& clipState);

/** Plays `range` of a lane on the track, replacing what's there: a piece touching one already playing from the same
    take joins it, and audio pieces from different takes get a short crossfade where they meet. Returns the clips. */
juce::Array<te::Clip*> use (te::Track&, const Lane&, te::TimeRange range);
/** The whole lane. */
juce::Array<te::Clip*> useAll (te::Track&, const Lane&);

/** Plays all of the take `step` along (1: the next, -1: the one before, round the end) from the one that plays most now.
    Returns it. */
Lane useNext (te::Track&, int step);

/** The parts of a lane that the track plays now. */
std::vector<te::TimeRange> playing (te::Track&, const Lane&);

/** One long recording made round `loop`, cut into the state of one clip per pass, each at the loop's place. A scrap at
    the end (under half a second, or a tenth of the loop) is left out unless it's all there is. */
std::vector<juce::ValueTree> splitIntoPasses (te::Clip&, te::TimeRange loop);

/** A recording begun in the count-in, trimmed to where the take starts, or to where the playing began if that was earlier:
    a pickup. A pickup is a note over earlySeconds before the start, or a sound above a quiet room (DRAFT, -36 dBFS). What
    is trimmed from audio is still under the clip's edge. */
void trimCountIn (te::Clip&, te::TimePosition start);
inline constexpr double earlySeconds = 0.15;   // played this much before the start still counts, at the start

/** The same for a recording Tracktion stopped by itself (a device unplugged, say) and cut up its own way: a file, or a
    note list, per time round, kept inside the clip. Empty if it didn't. */
std::vector<juce::ValueTree> passesInside (te::Clip&, te::TimeRange loop);

/** Whether a lane holds what a clip plays (then replacing the clip loses nothing). */
bool holds (te::Track&, const juce::ValueTree& clipState);
} // namespace takes
} // namespace wwd
