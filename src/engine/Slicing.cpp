#include "Slicing.h"
#include "Bounce.h"
#include "Clips.h"
#include "Devices.h"
#include "Mixer.h"
#include "Session.h"
#include "Tracks.h"

namespace wwd
{
namespace
{
/** What the clip plays the first time through, as places in its sound (ClipTime.h WarpMark::at). */
juce::Range<double> playedOnce (te::AudioClipBase& clip)
{
    const auto part = playedPlaces (clip);
    return { std::max (0.0, part.getStart()), std::min (clip.getSourceLength().inSeconds(), part.getEnd()) };
}

/** A Sampler set to play `part` of the clip's file (moments of its sound), at the clip's level and pitch. */
void playPart (SamplerPlugin& row, te::AudioClipBase& clip, juce::Range<double> part)
{
    const auto length = clip.getSourceLength().inSeconds();
    const auto transpose = transposeOf (clip);
    setValue (*row.start, (float) (100.0 * part.getStart() / length));
    setValue (*row.end, (float) (100.0 * part.getEnd() / length));
    setValue (*row.volume, clip.getGainDB());
    setValue (*row.tune, (float) std::round (transpose));
    setValue (*row.fineTune, (float) (100.0 * (transpose - std::round (transpose))));
}

RowSound soundOf (const ClipSound& sound)
{
    auto& clip = *sound.clip;
    auto* audio = dynamic_cast<te::WaveAudioClip*> (&clip);
    if (audio == nullptr)   // written as it sounded: all of the file, as it is
        return { importSample (clip.edit, sound.written), clip.getName(), [] (SamplerPlugin& s)
        {
            for (auto& parameter : { s.start, s.volume, s.tune, s.fineTune })
                setValue (*parameter, 0.0f);
            setValue (*s.end, 100.0f);
        } };
    return { importSample (clip.edit, audio->getOriginalFile()), clip.getName(), [audio] (SamplerPlugin& s)
    {
        const auto part = playedOnce (*audio);
        const auto marks = warpMarks (*audio);
        const auto length = audio->getSourceLength().inSeconds();
        if (! part.isEmpty())
            playPart (s, *audio, { soundAtPlace (marks, length, part.getStart()), soundAtPlace (marks, length, part.getEnd()) });
    } };
}
} // namespace

std::vector<double> cutsEvery (te::AudioClipBase& clip, double beats)
{
    std::vector<double> cuts;
    const auto part = playedOnce (clip);
    const auto marks = warpMarks (clip);
    if (beats > 0.0 && ! part.isEmpty())
        for (auto beat = beatOfPlace (clip, part.getStart()) + beats; cuts.size() < 4096; beat += beats)
        {
            const auto place = placeOfBeat (clip, beat);
            if (place >= part.getEnd() - 0.005)
                break;
            cuts.push_back (soundAtPlace (marks, clip.getSourceLength().inSeconds(), place));
        }
    return cuts;
}

te::AudioTrack* sliceToBeat (te::WaveAudioClip& clip, const std::vector<double>& cuts, juce::String& problem)
{
    auto* from = clip.getClipTrack();
    const auto length = clip.getSourceLength().inSeconds();
    const auto part = playedOnce (clip);
    if (from == nullptr || isCell (clip) || part.isEmpty())
        return nullptr;
    auto& edit = clip.edit;

    // Where each piece starts in the sound, and its end.
    const auto marks = warpMarks (clip);
    std::vector<double> edges { soundAtPlace (marks, length, part.getStart()) };
    const auto last = soundAtPlace (marks, length, part.getEnd());
    constexpr auto shortest = 0.01;
    for (const auto cut : cuts)
        if (cut > edges.back() + shortest && cut < last - shortest)
            edges.push_back (cut);
    edges.push_back (last);
    while ((int) edges.size() - 1 > maxRows)
    {
        size_t least = 1;
        for (size_t i = 1; i + 1 < edges.size(); ++i)
            if (edges[i + 1] - edges[i] < edges[least + 1] - edges[least])
                least = i;
        edges.erase (edges.begin() + (int) least);
    }
    const auto pieces = (int) edges.size() - 1;
    if (pieces < 2)
    {
        problem = "There's nowhere to cut this clip that way. Try every beat, or 1/8.";
        return nullptr;
    }
    const auto imported = importSample (edit, clip.getOriginalFile());
    if (imported.error.isNotEmpty())
    {
        problem = imported.error;
        return nullptr;
    }

    auto* track = addBeatTrack (edit);
    track->setName (clip.getName());
    // Just below the clip's own track, in its group.
    const auto all = te::getAudioTracks (edit);
    auto* next = all[all.indexOf (dynamic_cast<te::AudioTrack*> (from)) + 1];
    auto* group = groupOf (*from);
    if (next != track)
        moveTracks (edit, { track }, next != nullptr && groupOf (*next) == group ? next : nullptr, group);
    copyColour (*track, *from);   // joins this undo step
    while (rowsOf (*track).size() > pieces)
        removeRow (*rowsOf (*track).getLast());
    while (rowsOf (*track).size() < pieces)
        addRow (*track);
    const auto rows = rowsOf (*track);
    for (int i = 0; i < pieces; ++i)
    {
        auto& row = *rows[i];
        row.setSample (imported.path, clip.getName() + " " + juce::String (i + 1));
        playPart (row, clip, { edges[(size_t) i], edges[(size_t) i + 1] });
        setValue (*row.noteLength, 1.0f);   // as played: a piece stops where the next starts, however fast the song goes
        setValue (*row.release, 0.005f);
    }

    auto* beat = addClip (*track, clip.getEditTimeRange());
    if (beat == nullptr)
        return track;
    beat->setName (clip.getName());
    const auto startBeat = beatOfPlace (clip, part.getStart());
    const auto beatOf = [&] (double sound) { return beatOfPlace (clip, placeOfSound (marks, length, sound)) - startBeat; };
    const auto whole = beatOf (last);
    beat->setOffset ({});
    if (loops (clip))
        setLoopBeats (*beat, { 0.0, whole });
    else
        setLooping (*beat, false);
    // A looped clip that starts part of the way round its loop starts there in the new one too.
    if (loops (clip))
        beat->setOffset (clip.getPosition().getOffset());
    for (int i = 0; i < pieces; ++i)
    {
        const auto at = beatOf (edges[(size_t) i]), end = beatOf (edges[(size_t) i + 1]);
        beat->getSequence().addNote (rows[i]->getRowNote(), te::BeatPosition::fromBeats (at), te::BeatDuration::fromBeats (end - at), 127, 0, &edit.getUndoManager());
    }
    clip.setMuted (true);
    return track;
}

//==============================================================================
juce::String whyNoSound (te::Clip& clip)
{
    if (dynamic_cast<te::WaveAudioClip*> (&clip) != nullptr)
        return {};   // importSample() says what's wrong with a file
    const auto name = clip.getName().quoted();
    auto* track = clip.getTrack();
    if (dynamic_cast<te::MidiClip*> (&clip) == nullptr || track == nullptr)
        return name + " has no sound to use.";
    if (isCell (clip))
        return "Drag " + name + " to the arrangement first: a MIDI clip in the Session grid can't be written as sound.";
    if (clip.isMuted())
        return name + " is muted, so there's nothing to hear.";
    const auto& devices = track->pluginList;
    if (std::none_of (devices.begin(), devices.end(), [] (auto* p) { return isInstrument (*p); }))
        return track->getName() + " has no instrument, so there's nothing to hear.";
    if (! canBounce (*track))
        return "Some of " + track->getName() + "'s rows have channels of their own, so it can't be written as one sound.";
    return {};
}

juce::String loadClip (SamplerPlugin& sampler, const ClipSound& sound)
{
    const auto found = soundOf (sound);
    if (found.sample.error.isEmpty())
    {
        sampler.setSample (found.sample.path, found.name);
        found.shape (sampler);
    }
    return found.sample.error;
}

juce::String dropClips (te::Track& track, const std::vector<ClipSound>& sounds, SamplerPlugin* onto)
{
    return dropOnRows (track, (int) sounds.size(), [&] (int i) { return soundOf (sounds[(size_t) i]); }, onto);
}
} // namespace wwd
