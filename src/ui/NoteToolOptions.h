#pragma once

#include "engine/Controllers.h"
#include "engine/TimeValue.h"

namespace wwd
{
class AppPropertyStorage;

/** The Notes panel's tools' options (properties-portal.md "Now": the tool's block): what a click does with each tool.
    Saved for you, the same in every song (app settings). */
struct NoteToolOptions
{
    // Pointer
    bool hearMoves = true;               // a note sounds as it's clicked or moved

    // Draw
    PenShape pen = PenShape::free;       // in the lanes
    TimeValue penStep { 1.0, TimeUnit::gridSteps };   // how wide the stepped shapes' steps, and a painted run's, are
    enum class Length { lastDrawn, gridStep, fixed } newLength = Length::lastDrawn;
    TimeValue fixedLength { 0.25, TimeUnit::noteValue };
    enum class Velocity { fixed, lastUsed, random } newVelocity = Velocity::fixed;
    int velocity = 100, velocityLow = 80, velocityHigh = 110;   // DRAFT
    bool paintRuns = true;               // Ctrl-drag lays a run of notes

    // Split
    enum class Cuts { nearest, every, selected } cuts = Cuts::nearest;
    bool offGrid = false;                // Alt flips it for one cut
    bool pieces = false;                 // a click chops the note into pieces of `pieceLength`, instead of in two
    TimeValue pieceLength { 1.0, TimeUnit::gridSteps };
    bool keepVelocity = true;            // else the second piece (and the rest) take `secondVelocity`
    int secondVelocity = 80;             // DRAFT

    // Erase
    enum class Erases { both, notes, points } erases = Erases::both;
    bool onePitch = false;               // a drag erases only notes on the pitch it started on

    // Pitch line
    bool lineSnaps = true;               // points land on whole semitones; Alt frees them
    TimeValue glide { 1.0, TimeUnit::gridSteps };   // how long *Glide into the next note* takes (DRAFT)

    static constexpr double penStepsMin = 0.25, penStepsMax = 8.0;   // grid steps
    static constexpr double penNoteMin = 1.0 / 16.0, penNoteMax = 4.0;   // beats: a 1/64 to a whole note
    static constexpr double shortest = 1.0 / 32.0;   // beats, a 1/128: no typed length makes notes or steps finer than this
    /** The pen's step in beats where the grid's is `grid` (0: the grid is off, a 1/16). */
    double penStepBeats (double grid) const;
    /** The wheel while drawing: the pen's step half or twice as wide (`free`: a quarter of that). */
    void wheelPenStep (double direction, bool free);

    juce::String toString() const;
    static NoteToolOptions fromString (const juce::String&);
    static NoteToolOptions load (AppPropertyStorage*);
    void save (AppPropertyStorage*) const;

    bool operator== (const NoteToolOptions&) const = default;
};

/** The Settings tab's View rows (properties-portal.md "The Settings tab"): how the panel shows any clip. Saved for you (app
    settings). The tallest a lane can be is AppPropertyStorage's own. */
struct NoteViewOptions
{
    bool otherClips = false;             // DRAFT: off (Stephen, 2026-12-17: too much behind the notes)
    int otherClipsStrength = 0;          // percent; 0: as the theme has it
    enum class From { everyTrack, thisTrack, picked } from = From::everyTrack;   // the picked tracks are the song's (NotesSettings)
    enum class Follow { off, page, smooth } follow = Follow::off;   // DRAFT
    bool velocityAsStrength = true;      // soft notes faint
    bool hearKeys = true;
    bool velocityLane = true, dataLanes = true;   // the lanes a clip opens with until its own are chosen
    int bendSnap = 3;                    // DRAFT: pitch bend drawn this close to centre (percent of the lane) goes there; 0: off

    static constexpr int strongest = 50;

    juce::String toString() const;
    static NoteViewOptions fromString (const juce::String&);
    static NoteViewOptions load (AppPropertyStorage*);
    void save (AppPropertyStorage*) const;

    bool operator== (const NoteViewOptions&) const = default;
};
} // namespace wwd
