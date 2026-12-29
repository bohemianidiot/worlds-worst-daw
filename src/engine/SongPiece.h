#pragma once

#include "Editing.h"
#include "Devices.h"
#include "Racks.h"

namespace wwd
{
/** A piece of the song (docs/systems/editing.md, "One piece of song"): clips, the automation that goes with them,
    points off a lane, or devices. Everything that copies part of a song goes through it: copy, cut, paste, duplicate
    and sections. The app has one as its clipboard, so it pastes into any song. */
class SongPiece
{
public:
    /** A beat row a copied clip plays: its settings and its sample, so the clip sounds the same on another beat track. */
    struct RowSound
    {
        int note = 0;
        std::map<juce::String, float> values;
        juce::File sample;
        juce::String name;
    };

    /** Clips, and with `automation` what their tracks' lanes do under each. */
    void copy (const juce::Array<te::Clip*>&, bool automation = false);
    /** What the tracks play inside a range, automation too (Main's, if it's one of them): clips are cut at its ends.
        Pasted, it takes the range's length, silence included. */
    void copy (const juce::Array<te::Track*>&, te::TimeRange);
    /** How long what's copied is: where the next paste would follow on. */
    te::TimeDuration getLength() const { return length; }
    bool isEmpty() const { return entries.empty() && lines.empty(); }

    /** Copied automation points share it, so Paste means whatever was copied last (editing.md). */
    void copyPoints (const CurveClipboard& copied) { clear(); points = copied; }
    const CurveClipboard& getPoints() const { return points; }

    /** Devices as they're set, without their automation; `rack`: all of that one, which comes too. What moves them comes along. */
    void copy (te::Track&, const juce::Array<te::Plugin*>&, const Rack& rack = {});
    bool hasDevices() const { return ! devices.empty(); }
    bool hasRack() const { return links["racks"].size() > 0; }
    /** Whether the track takes all of the copied devices: an instrument goes on a MIDI track, a Sampler on a beat track
        too, as a row; a MIDI effect where there are notes. */
    bool devicesFit (te::Track&) const;
    /** Adds the copied devices as near after `after` as their order allows, in the rack `into` ("" for none), or with
        no `after` last of their sort. An instrument takes the place of the track's own, effects copied with it straight
        after. A source this track can reach goes on moving the copy; any other is copied to it. */
    juce::Array<te::Plugin*> pasteDevices (te::Track&, te::Plugin* after = nullptr, const juce::String& into = {}) const;

    /** Adds the copied clips with their first one on `firstTrack` at `time`, the rest in the same layout on the tracks
        below, on the same beats from there, replacing what they cover; a clip with no track that takes it is left out. A
        lane goes to the same control of the track it lands on; a track without one goes without, as does one the clip over it can't go on. Audio is copied into
        the song's assets/. Returns the new clips, and in `scenes` how far below the first each one's scene was (-1: not a
        cell). Cells copied from several scenes go one scene after another. `frozenToo`: on the tracks it came from,
        frozen ones take their part as well (a section, whose kept clips go along). */
    juce::Array<te::Clip*> paste (te::Edit&, te::Track& firstTrack, te::TimePosition time, std::vector<int>* scenes = nullptr, bool frozenToo = false) const;

private:
    struct Entry
    {
        juce::ValueTree state;
        int trackOffset = 0;
        te::BeatDuration start, beats, into;   // from the piece's start; its length; how far into its content it begins
        int scene = -1;     // a cell's, counted from the first copied
        juce::File audio;   // an audio clip's source file
        std::vector<RowSound> rows;   // a beat clip's
        std::map<juce::String, juce::String> sources;   // what drives its notes, and which it really is (lastingIdOf)
    };
    /** A stretch of one lane, a point at each end. */
    struct Line
    {
        int trackOffset = 0;     // onMain: Main's
        te::EditItemID owner;    // the device, or the source, it's a control of
        juce::String control, kind;   // kind: which sort of device, a send's bus with it; none for a source's
        int nth = 0;             // which of the track's devices of that kind
        te::BeatDuration start, beats;
        struct Point { te::BeatDuration at; float value, curve; };   // from its start
        std::vector<Point> points;
    };
    struct Device
    {
        juce::ValueTree state;
        DeviceKind kind = DeviceKind::effect;
        juce::File sample;   // a Sampler's
    };
    static constexpr int onMain = std::numeric_limits<int>::min();
    CurveClipboard points;
    std::vector<Entry> entries;
    std::vector<Line> lines;
    std::vector<Device> devices;
    juce::var links;   // their racks, and the sources that move them (describeLinks)
    te::TimeDuration length;
    te::Edit::WeakRef song;   // the one the clips are from: there, they keep the files they play
    void clear();
    void add (te::Clip&, int trackOffset, te::TimeRange part, te::TimePosition from);
    void addLines (te::Track&, int trackOffset, te::TimeRange part, te::TimePosition from);
    static te::AutomatableParameter* controlFor (const Line&, te::Track&);
    void pasteLines (te::Edit&, int top, te::TimePosition, bool frozenToo) const;
    friend void bringAutomation (const std::vector<ClipFrom>&);
};

/** Where dragged devices land on a track: just before `before` (nullptr: last), in the rack `into` ("" for none). */
struct DevicePlace { te::Plugin* before = nullptr; juce::String into; };
/** Whether devices of one track (all of `rack`, if it's given) can go there, on their own track or another (mixer.md
    "Inserts"): where the order of kinds allows, not a rack into itself, no second instrument, and to or from no frozen track. */
bool canPlaceDevices (te::Track& from, const juce::Array<te::Plugin*>&, const Rack& rack, te::Track& to, const DevicePlace&, bool copy);
/** Moves or copies them there, in the caller's undo step. A move keeps their automation; a copy has none. On another
    track they stand as near there as their order allows, and an instrument takes the place of the track's own. Returns
    them as they now are; none, and nothing changed, if they can't all go. */
juce::Array<te::Plugin*> placeDevices (te::Track& from, const juce::Array<te::Plugin*>&, const Rack& rack, te::Track& to, const DevicePlace&, bool copy);

/** Copies the clips to right after the last one ends, keeping their layout, replacing what they cover. Returns the
    copies. */
juce::Array<te::Clip*> duplicateClips (const juce::Array<te::Clip*>&, bool automation = false);

/** Clips have been moved from where they were: what their lanes did there goes along. */
void bringAutomation (const std::vector<ClipFrom>&);

/** Takes the points inside a range off the tracks' lanes, which keep their value on each side of it (a Cut). */
void clearAutomation (const juce::Array<te::Track*>&, te::TimeRange);
/** Gives a lane a point just before a time and one at it, so each side keeps its shape when the other changes. */
void pinAt (te::AutomatableParameter&, te::TimePosition);

/** Copies tracks to below the last of them, a group with what's in it: devices, automation, sends, output, colour, clips
    and takes; without `clips`, the devices and mixer settings alone. A bus's copy has sends of its own. Not solo. */
juce::Array<te::Track*> duplicateTracks (te::Edit&, const juce::Array<te::Track*>&, bool clips);

/** The numbers a song knows its items by, renewed for ones brought into it. */
struct NewIDs
{
    std::map<juce::String, te::EditItemID> items;
    std::set<juce::String> macros;   // whose id is also their control's name; a plugin's control may be called by any number

    juce::String newOne (const juce::String& old) const { const auto found = items.find (old); return found != items.end() ? found->second.toString() : old; }
    void collect (const juce::ValueTree&, te::Edit& into);
    void renumber (juce::ValueTree) const;
};
void dropAutomation (juce::ValueTree);
/** Adds tracks from their states, whose numbers `ids` has: buses get numbers no bus here has, and the sends to them. */
juce::Array<te::AudioTrack*> addTracks (te::Edit&, std::vector<juce::ValueTree>, const NewIDs&, te::Track* after);
} // namespace wwd
