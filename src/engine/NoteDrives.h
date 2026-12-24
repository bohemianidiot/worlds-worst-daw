#pragma once

#include "Groove.h"
#include "Modulation.h"
#include "SourceReading.h"

namespace wwd
{
/** Note amounts moved by sources (docs/systems/modulation.md "Note amounts"): an LFO on Velocity's Add, a macro on the groove's
    Amount. A driven amount is read once for each note, where the note starts in the song. The clip's own notes hold what the
    adjustments make undriven; what a source adds is worked out here, for playing, drawing and exporting alike. No UI here.
    Every edit joins the caller's undo step. */

/** A source moving an amount, by a share of the amount's whole travel (-1 to 1). */
struct NoteDrive
{
    juce::String source, amount;   // the source's id, and the amount's name in its adjustment ("timing")
    float by = firstAmount;

    bool operator== (const NoteDrive&) const = default;
};

/** An amount a source can move: the travel its share is of, in each unit it can be in (a plain number has one). */
struct NoteAmount
{
    juce::String kind, name;   // the adjustment's ("groove" for the clip's groove), and its own
    const char* label;         // "Velocity: Add"
    std::vector<TimeTravel> travels;
    bool whole;
};
const std::vector<NoteAmount>& noteAmounts();
/** Nothing for one no source can move: switches, lists, grids. */
const NoteAmount* noteAmount (const juce::String& kind, const juce::String& name);
/** A setting moved by `share` of its travel: kept to the travel, or to the setting when that was typed past it. */
double driven (const NoteAmount&, double setting, TimeUnit, double share);

/** What moves the clip's groove (an adjustment keeps its own: NoteLayer::drives). */
std::vector<NoteDrive> grooveDrivesOf (const te::MidiClip&);
void setGrooveDrives (te::MidiClip&, const std::vector<NoteDrive>&);
/** Written on a tree: a layer's, or the clip's. */
std::vector<NoteDrive> drivesIn (const juce::ValueTree&);
void writeDrives (juce::ValueTree, const std::vector<NoteDrive>&, juce::UndoManager*);
/** Whether anything moves an amount of the clip's. */
bool hasDrives (const te::MidiClip&);
/** Whether a tree is a drive, or an adjustment that has one: playback restarts when either changes, as the notes the clip
    holds needn't. */
bool isDriveTree (const juce::ValueTree&);
bool isDrivenTree (const juce::ValueTree&);

/** One amount of one clip that a source moves. */
struct DrivenAmount { te::MidiClip::Ptr clip; int layer; NoteDrive drive; };   // layer 0: the clip's groove
/** "Velocity: Add"; empty for an amount this version doesn't know. */
juce::String nameOf (const DrivenAmount&);
/** Whether a source can move a clip's note amounts: one of its track's or of Main's, as for a knob, and not a Follower (it
    hears sound, which comes after the notes). */
bool canDrive (const ModSource&, te::MidiClip&);
/** What moves an adjustment's amounts (layer 0: the groove's). */
std::vector<NoteDrive> drivesOn (const te::MidiClip&, int layer);
/** How far a source moves an amount of an adjustment (layer 0: the groove); nothing: no more. */
void setDrive (te::MidiClip&, int layer, const juce::String& source, const juce::String& amount, std::optional<float> by);
/** The same in a list of drives. */
void setDrive (std::vector<NoteDrive>&, const juce::String& source, const juce::String& amount, std::optional<float> by);
/** Everything a source moves in the clips that can play, on tracks and in cells. */
std::vector<DrivenAmount> notesDrivenBy (te::Edit&, const juce::String& source);
/** Takes a source off every note amount it moves, or puts another in its place, also in clips that are kept but don't play
    (takes, what's under a freeze, other variations); `unless`: but not in this track's. */
void letGoOfNotes (te::Edit&, const juce::String& source, const te::Track* unless = nullptr);
void passNotes (te::Edit&, const juce::String& from, const juce::String& to);
/** Whether it moves notes on any other track, kept clips included. */
bool drivesNotesOffTrack (te::Edit&, const juce::String& source, const te::Track&);
/** The sources named in a clip's or a track's saved state. */
std::set<juce::String> drivingSources (const juce::ValueTree&);
/** Takes drives out of a saved clip or track going where their sources aren't; `comes`: but for those of sources that do. */
void dropDrives (juce::ValueTree, const std::function<bool (const juce::String& source)>& comes = {});
/** Those whose source this song doesn't have (any more). For a clip kept aside for a while: copied, or played in a jam. */
void dropLostDrives (juce::ValueTree, te::Edit&);

/** Where a clip's notes read their sources. In the arrangement each pass of a loop has its own place in the song; a clip that
    keeps its own time (a cell, or one written from a jam) starts its loop at the song's start, every pass alike, with
    controls as they're set. */
class ClipMoments
{
public:
    explicit ClipMoments (te::MidiClip&);
    /** A note `beat` of the clip's content, in a pass of its loop. */
    NoteMoment at (double beat, int pass, int key, int velocity) const;
    bool ownTime() const { return own; }

private:
    const te::Edit& edit;
    bool own;
    double offset, loop;
};
bool keepsOwnTime (te::MidiClip&);
bool isOwnTimeProperty (const juce::Identifier&);
void setKeepsOwnTime (te::MidiClip&, bool);

/** What a driven amount adds to some notes: notes starting together (a chord) read the source once, at the first one. */
class DriveReader
{
public:
    DriveReader (te::MidiClip& clip, int passNumber) : moments (clip), reading (clip.edit), pass (passNumber) {}
    /** Each note's setting for each drive: `set` is called with the note, the amount and where it's moved to. */
    void read (const std::vector<Note>&, const juce::String& kind, const std::vector<NoteDrive>&, const std::function<TimeValue (const juce::String& amount)>& setting,
               const std::function<void (size_t note, const juce::String& amount, double value)>& set);

    const ClipMoments moments;
    int pass;

private:
    SourceReading reading;
};

/** The clip's notes in a pass of its loop, as its sources have them (before the groove): each with the note it is. Only for
    notes that differ from what the clip holds. */
std::map<const te::MidiNote*, Note> drivenNotes (te::MidiClip&, DriveReader&);
/** The groove each of these notes plays through, when sources move it; none: the clip's as set. `notes` are as the adjustments
    leave them, their starts in the clip's content. */
std::vector<GrooveSettings> drivenGroove (te::MidiClip&, const std::vector<Note>&, DriveReader&);

/** The same for a copy of the clip's notes that plays: Tracktion's looped one (every pass, counted from the loop's start) or the
    clip's own list. */
class DrivenCopy
{
public:
    DrivenCopy (te::MidiClip&, const te::MidiList& copied);
    /** The copy as it plays: its start (in the copy's beats), length, pitch and velocity; as it is when nothing moves it. */
    Note note (const te::MidiNote&);
    /** The groove for a note of the copy, already moved. */
    std::vector<GrooveSettings> groove (const std::vector<Note>& moved);
    bool any() const { return drives; }

private:
    struct Change { Note was, now; };
    using Changes = std::map<juce::String, Change>;   // by the note's own record of itself, which its copies carry
    te::MidiClip& clip;
    bool drives, looped;
    double loopStart, loop;
    std::map<int, std::unique_ptr<DriveReader>> readers;
    std::map<int, Changes> passes;

    int passOf (double beat) const;
    DriveReader& reader (int pass);
};

/** Tells when what the song's drives read has been turned: notes are worked out before they play, so playback is then prepared
    again (SongWatcher asks, ten times a second). It compares the controls behind them: how they're set, their lanes, what moves
    them and by how much, and the tempo. What a playing lane or a source does to a control isn't a change. Message thread. */
class DriveWatcher final : private juce::ValueTree::Listener
{
public:
    explicit DriveWatcher (te::Edit&);
    ~DriveWatcher() override;
    /** Whether any differs from the last time this was asked. */
    bool changed();

private:
    te::Edit& edit;
    juce::ValueTree state;
    std::optional<std::set<juce::String>> sources;   // the ones that drive notes that can play; none: to be looked up again
    bool ownTime = false;   // any in a clip that keeps its own time
    std::vector<double> last;

    std::vector<double> look() const;
    void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override;
    void valueTreeChildAdded (juce::ValueTree&, juce::ValueTree&) override;
    void valueTreeChildRemoved (juce::ValueTree&, juce::ValueTree&, int) override;
};
} // namespace wwd
