#pragma once

#include "NoteAdjust.h"
#include "NoteDrives.h"

namespace wwd
{
/** Adjustments as layers on a MIDI clip's notes (properties-portal.md "Adjustments as layers"): each is on some of the
    clip's notes, stays tweakable, and gives them back when it goes. The notes in the clip are the result, so what's drawn is
    what plays, exports and shows in the other panels; each keeps what it was under the layers on its own state. No UI here.
    Every edit joins the caller's undo step, and one undo brings notes and layers back together. */

/** An adjustment's controls by name ("timing", "timing.unit"). A switch is 0 or 1, a chooser its index, a length its
    amount with its unit beside it under `<name>.unit`. */
using LayerValues = std::map<juce::String, double>;

struct NoteLayer
{
    int id = 0;                             // in its clip
    juce::String kind;                      // "quantize", "humanize", "velocity", "length", "transpose", "reverse", "mirror"
    LayerValues values;                     // every control's
    juce::int64 seed = 0;                   // Humanize's roll
    double gridStep = 0.25;                 // beats: the grid in use when it was last tweaked, so a zoom never moves notes
    bool on = true;
    std::optional<GrooveSettings> groove;   // the clip's, that Quantize with *Groove on top* off took off
    std::vector<NoteDrive> drives;          // the sources that move its amounts, note by note

    bool operator== (const NoteLayer&) const = default;
};

/** The clip's layers, in the order they work: each on what the ones before it made. */
std::vector<NoteLayer> layersOf (const te::MidiClip&);
/** The notes a layer is on. */
std::set<NoteId> notesIn (te::MidiClip&, int layer);

/** Puts a layer last, on these notes; returns its id. */
int addLayer (te::MidiClip&, NoteLayer, const std::set<NoteId>&);
/** The layer with its id becomes this one. */
void changeLayer (te::MidiClip&, const NoteLayer&);
/** Takes a layer off: its notes are as they'd be without it. */
void removeLayer (te::MidiClip&, int layer);
/** Moves a layer to just before another (0: last). */
void moveLayer (te::MidiClip&, int layer, int before);
/** Puts a layer on these notes instead of the ones it was on. */
void setLayerNotes (te::MidiClip&, int layer, const std::set<NoteId>&);
/** The layers `makePermanent` takes: the layer and those before it that it stands on (which share notes with it). */
std::set<int> standsOn (te::MidiClip&, int layer);
/** The notes stay as they are, and the layer goes, with those it stands on. Where sources move them, as they are in this pass
    of the clip's loop. */
void makePermanent (te::MidiClip&, int layer, int pass = 0);
/** The same for every layer of the clip. */
void makeAllPermanent (te::MidiClip&, int pass = 0);

/** Runs the layers over their notes again. A note changed since they last did (by hand, in any panel) is moved under them by
    as much. ClipNotes calls it after each of its edits. A layer whose notes are all gone goes too. */
void updateNotes (te::MidiClip&);

/** Everything written in a clip, spread to `k` times its distance from the content's start and then put `later` beats on:
    notes with their pitch lines, what they were under their adjustments, and controllers. The adjustments aren't run again. */
void spreadContent (te::MidiClip&, double k, double later);

/** A clip's note three ways: as it was written, as its adjustments leave it (what the clip holds), and as it plays in a pass of
    the loop, moved by sources and the groove too. In the clip's content beats, all three. */
struct NoteStages
{
    Note written, adjusted, playing;
    bool layered = false;   // an adjustment is on it
};
/** The clip's notes, in their order, in a pass. `changed`: written ones as they'd be after an edit (a drag under way); `added`:
    ones not in the clip yet, after the others. */
std::vector<NoteStages> stagesOf (te::MidiClip&, int pass, const std::vector<Note>& changed = {}, const std::vector<Note>& added = {});
/** Sets notes to these as written; what's on them works on them again. So a drag may write them again and again. */
void rewrite (te::MidiClip&, const std::vector<Note>& written);

/** The passes of its loop a clip plays (1: it doesn't loop), and whether a note can play differently from one to another. */
int passesOf (te::MidiClip&);
bool passesDiffer (te::MidiClip&);

/** What a note in a layer carries of itself, so a copy of it (a loop's passes) can be told; empty for one in none. */
juce::String layerRecordOf (const te::MidiNote&);

//==============================================================================
// Each kind's options from its controls.

double valueOf (const LayerValues&, const juce::String& name, double otherwise = 0.0);
TimeValue timeOf (const LayerValues&, const juce::String& name);

/** The grids a chooser lists between its first choice (none of its own) and Custom. Presets and songs keep the index: add at
    the end only. */
using GridList = std::vector<const char*>;
extern const GridList quantizeGrids, accentGrids;
/** What a grid chooser named `name` has, with its typed division under `<name>.division`. */
std::optional<Grid> gridChosen (const LayerValues&, const juce::String& name, const GridList&);

QuantizeOptions quantizeFrom (const LayerValues&);
HumanizeOptions humanizeFrom (const LayerValues&);
VelocityOptions velocityFrom (const LayerValues&);
LengthOptions lengthFrom (const LayerValues&);
/** `song`: the song's scale. */
TransposeOptions transposeFrom (const LayerValues&, ScaleChoice song);
ReverseOptions reverseFrom (const LayerValues&);
MirrorOptions mirrorFrom (const LayerValues&, ScaleChoice song);

/** What a layer makes of some notes, on or off. `keys`: a number for each, for Humanize's rolls. `moved`: with sources moving its
    amounts, each note's own values for them. */
std::vector<Note> adjusted (const NoteLayer&, const std::vector<Note>&, const NotePlace&, ScaleChoice song, const std::vector<int>& keys,
                            const std::vector<LayerValues>& moved = {});
} // namespace wwd
