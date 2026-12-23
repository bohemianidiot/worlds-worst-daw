#pragma once

#include "Song.h"

namespace wwd
{
/** Taking things from another song (docs/systems/song-parts.md): its tracks, clips and devices, listed in the browser
    and brought into the open one. The other song is opened as a copy in memory, as last saved: never played, never
    written, its plugins not loaded. Message thread only, except readSong(). */
struct SongPart
{
    enum class Kind { song, track, clip, device, chain };   // chain: every device on a track

    Kind kind = Kind::song;
    juce::File song;
    te::EditItemID track, item;   // item: the clip or device
    juce::String name;
    TrackKind trackKind = TrackKind::audio;   // its track's
    bool isMidi = false;          // a clip's
    double beats = 0.0, seconds = 0.0;   // a clip's length: MIDI keeps its beats at another tempo, audio its seconds
    juce::File audio;             // an audio clip's file

    /** What a drag carries, and back; nothing for any other drag. Devices aren't dragged so: presetOf() makes them a
        preset, which everything that takes presets takes. */
    juce::var toDrag() const;
    static std::optional<SongPart> fromDrag (const juce::var&);
};

struct SongListing
{
    struct Track
    {
        SongPart part;
        std::vector<SongPart> devices, clips;   // the devices after the chain itself, if there are two or more
    };
    std::vector<Track> tracks;
};

bool isSongFile (const juce::File&);

/** Reads the disk: call it on browserThread(). Invalid if it isn't a song. */
juce::ValueTree readSong (te::Engine&, const juce::File&);
SongListing listSong (te::Engine&, const juce::ValueTree&, const juce::File&);

/** Brings a track (a group with what's in it) or every track of a song into `edit`, at the end, with devices, clips,
    automation, modulation, colours and take lanes. Clips and automation stay on their bars; audio keeps its speed.
    Files are copied into the song. What the tracks played into comes only if it's brought too; otherwise they play into
    Main. A frozen track comes unfrozen, and none comes soloed. Joins the caller's undo step, as does bringClip().
    `problem` is set to the first one, in plain words. */
juce::Array<te::AudioTrack*> bringTracks (te::Edit& edit, const SongPart&, juce::String& problem);

/** Brings a clip onto `track` at `time`, replacing what it covers; with no track, onto a new one with the devices it
    had. Returns the clip, or nullptr. */
te::Clip* bringClip (te::Edit& edit, const SongPart&, te::AudioTrack* track, te::TimePosition time, juce::String& problem);

/** Writes a device, or a track's whole chain (a beat track's is a kit), as a preset in `folder`. */
juce::File presetOf (te::Engine&, const SongPart&, const juce::File& folder, juce::String& problem);
} // namespace wwd
