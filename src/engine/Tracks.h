#pragma once

#include "Mixer.h"

namespace wwd
{
/** Organising tracks (docs/systems/tracks.md): groups, order, folding and height. A group is a bus (Mixer.h) its tracks
    play into, so its fader, devices, sends, solo and stems are a bus's; what's added is that its tracks sit under it
    and fold away. No UI here. */

/** The group a track is in, or nullptr. */
te::AudioTrack* groupOf (te::Track&);
bool isGroup (te::Track&);
/** The tracks straight inside a group, in order; and everything inside it, groups within it included. */
juce::Array<te::AudioTrack*> membersOf (te::Track& group);
juce::Array<te::AudioTrack*> everythingIn (te::Track& group);
/** How many groups a track is inside. */
int groupDepth (te::Track&);

/** Folded groups hide what's in them, in the arrangement and the mixer. Not an undo step. */
bool isFolded (te::Track& group);
void setFolded (te::Track& group, bool);
bool isHiddenByFold (te::Track&);

/** Puts tracks in a new group ("Group N"), in the first one's place, and sends their sound through it. Tracks that
    already went to another bus keep going there. Joins the caller's undo step, as do the rest here. */
te::AudioTrack* groupTracks (te::Edit&, const juce::Array<te::Track*>&);
/** Takes a group apart: its tracks stay where they are and play into whatever it played into. */
void ungroup (te::Track& group);

/** Moves tracks (a group takes what's in it along), keeping their order, to just before `before` (nullptr: the end) and
    into `group` (nullptr: none). One entering or leaving a group has its output moved with it, unless it went elsewhere. */
void moveTracks (te::Edit&, const juce::Array<te::Track*>&, te::AudioTrack* before, te::AudioTrack* group);

/** One place up (-1) or down (1) among the tracks beside them in the same group. */
void nudgeTracks (te::Edit&, const juce::Array<te::Track*>&, int direction);

/** Deletes tracks; a group's own tracks stay, ungrouped. Nothing is left pointing at one that's gone (deleteTrack). */
void deleteTracks (te::Edit&, const juce::Array<te::Track*>&);

/** Picks a colour for several tracks at once; a group's goes to everything in it. -1: nobody's pick any more, so the
    theme decides. Joins the caller's undo step. */
void setColours (const juce::Array<te::Track*>&, int index);

/** A track's row in the arrangement, in pixels at 100%; 0: the theme's. Saved with the song, not an undo step. */
int trackHeight (te::Track&);
void setTrackHeight (te::Track&, int);
/** The same for its automation and take lanes. */
int laneHeight (te::Track&);
void setLaneHeight (te::Track&, int);
} // namespace wwd
