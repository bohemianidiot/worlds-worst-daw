#include "ArrangementView.h"
#include "ArrangementViewHeaders.h"
#include "DragFeel.h"
#include "TrackMenus.h"
#include "LevelMeter.h"
#include "ColourMenu.h"
#include "AudioView.h"
#include "ClipPicture.h"
#include "ClipRows.h"
#include "engine/CellRecorder.h"
#include "engine/AppSettings.h"
#include "engine/Bounce.h"
#include "engine/Clips.h"
#include "engine/MidiFiles.h"
#include "theme/Icons.h"
#include "theme/ThemeText.h"
#include "theme/TrackMark.h"
#include "StyleMenu.h"
#include "StatusBar.h"
#include "engine/Beat.h"
#include "engine/Devices.h"
#include "engine/Presets.h"
#include "engine/Session.h"
#include "AppearanceControls.h"
#include "engine/Mixer.h"
#include "engine/Transport.h"
#include "engine/Automation.h"
#include "theme/PostEffect.h"
#include "theme/RenderCaches.h"

namespace wwd
{
bool ArrangementView::soundsOver (const juce::Array<juce::File>& files, juce::Point<int> position)
{
    if (isPresetFile (files.getFirst()))   // on a track it fits, or below them all to start one
    {
        const auto tracks = te::getAudioTracks (edit);
        const auto below = isUnderTracks (position.y);
        const auto row = below ? tracks.size() : tracks.indexOf (trackAt (position.y));
        const auto info = readPreset (files.getFirst());
        const auto fits = lanesArea().contains (position) && row >= 0
                          && (below ? info.isKit || info.hasInstrument : takesPreset (*tracks[row], files.getFirst()));
        soundsHover.files = files;
        soundsHover.length = xToTime ((float) lanesArea().getRight()) - viewStart;   // the whole lane: it isn't placed in time
        soundsHover.start = te::TimePosition::fromSeconds (std::max (0.0, viewStart));
        if (std::exchange (soundsHover.track, fits ? row : -1) != soundsHover.track)
            repaint();
        return fits;
    }

    if (files != soundsHover.files)   // read their lengths once per drag
    {
        soundsHover.files = files;
        soundsHover.length = 0.0;
        for (const auto& file : files)
            if (! isMidiFile (file))
                soundsHover.length += te::AudioFile (edit.engine, file).getLength();
    }

    // Sounds go on audio lanes and MIDI files on MIDI and beat lanes; either can start a new track.
    const auto anyMidi = std::any_of (files.begin(), files.end(), isMidiFile);
    const auto anySound = ! std::all_of (files.begin(), files.end(), isMidiFile);
    const auto fits = [&] (te::AudioTrack& t) { return (! anySound || takesSounds (t)) && (! anyMidi || takesNewClips (t)); };
    const auto tracks = te::getAudioTracks (edit);
    // Under every row (Main's included): a new track. On a lane or Main's rows: nowhere.
    const auto row = isUnderTracks (position.y) ? tracks.size() : tracks.indexOf (trackAt (position.y));
    auto track = -1;
    if (lanesArea().contains (position) && row >= 0)
        track = row >= tracks.size() || fits (*tracks[row]) ? row : -1;

    const auto at = te::TimePosition::fromSeconds (std::max (0.0, xToTime ((float) position.x)));
    const auto start = snapped (at);
    if (track != soundsHover.track || start != soundsHover.start)
    {
        soundsHover.track = track;
        soundsHover.start = start;
        repaint();
    }
    return track >= 0;
}

bool ArrangementView::clipsOver (const juce::Array<te::Clip*>& clips, juce::Point<int> position)
{
    const auto tracks = te::getAudioTracks (edit);
    auto to = soundsHover;
    to.track = lanesArea().contains (position) ? tracks.indexOf (trackAt (position.y)) : -1;
    if (to.track >= 0 && std::any_of (clips.begin(), clips.end(), [&] (auto* clip) { return ! takesClip (*tracks[to.track], clip->state); }))
        to.track = -1;
    to.start = snapped (te::TimePosition::fromSeconds (std::max (0.0, xToTime ((float) position.x))));
    to.length = 0.0;
    for (auto* clip : clips)
        to.length += clip->getPosition().getLength().inSeconds();
    if (to.track != soundsHover.track || to.start != soundsHover.start || to.length != soundsHover.length)
    {
        soundsHover = to;
        repaint();
    }
    return to.track >= 0;
}

void ArrangementView::dropClips (const juce::Array<te::Clip*>& clips, juce::Point<int>)
{
    auto* track = te::getAudioTracks (edit)[soundsHover.track];
    auto time = soundsHover.start;
    juce::Array<te::Clip*> made;
    for (auto* clip : clips)
        if (auto* copy = copyToTimeline (*clip, *track, time))
        {
            made.add (copy);
            time = copy->getPosition().getEnd();
        }
    selection.selectTrack (track);
    selection.selectClips (made);
}

void ArrangementView::soundsGone()
{
    soundsHover = {};
    repaint();
}

void ArrangementView::dropSounds (const juce::Array<juce::File>& files, juce::Point<int>)
{
    const auto tracks = te::getAudioTracks (edit);
    if (isPresetFile (files.getFirst()))
    {
        loadPreset (soundsHover.track < tracks.size() ? tracks[soundsHover.track] : nullptr, files.getFirst());
        return;
    }
    drop (soundsHover.track < tracks.size() ? tracks[soundsHover.track] : nullptr, soundsHover.start, files);
}

bool ArrangementView::songPartOver (const SongPart& part, juce::Point<int> position)
{
    const auto tracks = te::getAudioTracks (edit);
    auto to = soundsHover;
    to.track = -1;
    if (part.kind != SongPart::Kind::clip)   // tracks go at the end, wherever they're dropped
    {
        to.track = getLocalBounds().contains (position) ? tracks.size() : -1;
        to.start = te::TimePosition::fromSeconds (std::max (0.0, viewStart));
        to.length = xToTime ((float) lanesArea().getRight()) - viewStart;
    }
    else if (lanesArea().contains (position))
    {
        const auto row = isUnderTracks (position.y) ? tracks.size() : tracks.indexOf (trackAt (position.y));
        const auto fits = row == tracks.size() || (row >= 0 && (part.isMidi ? takesNewClips (*tracks[row]) : takesSounds (*tracks[row])));
        to.track = fits ? row : -1;
        to.start = snapped (te::TimePosition::fromSeconds (std::max (0.0, xToTime ((float) position.x))));
        const auto& tempo = edit.tempoSequence;
        to.length = part.isMidi ? (tempo.toTime (tempo.toBeats (to.start) + te::BeatDuration::fromBeats (part.beats)) - to.start).inSeconds() : part.seconds;
    }
    if (to.track != soundsHover.track || to.start != soundsHover.start || to.length != soundsHover.length)
    {
        soundsHover = to;
        repaint();
    }
    return to.track >= 0;
}

void ArrangementView::dropSongPart (const SongPart& part, juce::Point<int>)
{
    bring (part, te::getAudioTracks (edit)[soundsHover.track], soundsHover.start);
}

void ArrangementView::loadSongPart (const SongPart& part)
{
    auto* track = dynamic_cast<te::AudioTrack*> (selection.getTrack());
    const auto fits = track != nullptr && (part.isMidi ? takesNewClips (*track) : takesSounds (*track));
    bring (part, fits ? track : nullptr, edit.getTransport().getPosition());
}

void ArrangementView::bring (const SongPart& part, te::AudioTrack* track, te::TimePosition start)
{
    edit.getUndoManager().beginNewTransaction();
    juce::String problem;
    if (part.kind == SongPart::Kind::clip)
    {
        if (auto* clip = bringClip (edit, part, track, start, problem))
            selection.selectClips ({ clip });
    }
    else if (const auto made = bringTracks (edit, part, problem); ! made.isEmpty())
        selection.selectTrack (made.getFirst());
    if (problem.isNotEmpty() && onNotice != nullptr)
        onNotice (problem);
}

bool ArrangementView::takesFile (const juce::File& file) const
{
    return isSampleFile (file) || isMidiFile (file) || isPresetFile (file);
}

void ArrangementView::loadPreset (te::Track* track, const juce::File& file)
{
    edit.getUndoManager().beginNewTransaction();
    juce::String problem;
    if (track != nullptr)
        problem = dropPreset (*track, file);
    else
        track = addTrackFromPreset (edit, file, problem);
    if (track != nullptr)
        selection.selectTrack (track);
    if (problem.isNotEmpty() && onNotice != nullptr)
        onNotice (problem);
}

void ArrangementView::loadSound (const juce::File& file)
{
    if (isPresetFile (file))
    {
        auto* track = selection.getTrack();
        return loadPreset (track != nullptr && takesPreset (*track, file) ? track : nullptr, file);
    }
    if (isMidiFile (file))
        return importSounds ({ file });
    if (auto* track = dynamic_cast<te::AudioTrack*> (selection.getTrack()); track != nullptr && takesSounds (*track))
        drop (track, edit.getTransport().getPosition(), { file });
}

void ArrangementView::importSounds (const juce::Array<juce::File>& files)
{
    auto* track = dynamic_cast<te::AudioTrack*> (selection.getTrack());
    drop (track != nullptr && takesSounds (*track) ? track : nullptr, edit.getTransport().getPosition(), files);
}

void ArrangementView::drop (te::AudioTrack* track, te::TimePosition start, const juce::Array<juce::File>& files)
{
    const auto count = te::getAudioTracks (edit).size();
    edit.getUndoManager().beginNewTransaction();
    auto sounds = files;
    sounds.removeIf (isMidiFile);
    auto problem = sounds.isEmpty() ? juce::String() : dropAudioClips (edit, track, start, sounds);
    juce::Array<te::Clip*> imported;
    for (const auto& file : files)
        if (isMidiFile (file))
        {
            // The first file's first part goes on the lane it was dropped on; everything else on new tracks.
            const auto result = importMidiFile (edit, imported.isEmpty() ? track : nullptr, file, start);
            for (auto* clip : result.clips)
                imported.add (clip);
            if (problem.isEmpty())
                problem = result.problem;
        }
    if (! imported.isEmpty())
        selection.selectClips (imported);
    if (problem.isNotEmpty() && onNotice != nullptr)
        onNotice (problem);
    if (te::getAudioTracks (edit).size() > count)   // the new track
        selection.selectTrack (te::getAudioTracks (edit).getLast());
    if (onSoundsAdded != nullptr)
        onSoundsAdded (sounds);
}
} // namespace wwd
