#include "Join.h"
#include "Beat.h"
#include "Bounce.h"
#include "Clips.h"
#include "Controllers.h"
#include "Editing.h"
#include "Mixer.h"
#include "Notes.h"
#include "Session.h"
#include "Song.h"

namespace wwd
{
namespace
{
void addIfWorthIt (std::vector<ClipJoin>& joins, ClipJoin join)
{
    if (isFrozen (*join.track) || join.clips.isEmpty())
        return;
    if (join.isAudio() && std::all_of (join.clips.begin(), join.clips.end(), [] (auto* clip) { return clip->isMuted(); }))
        return;
    joins.push_back (std::move (join));
}

/** Takes the clips away for the one that replaces them; of a selected stretch, only what's inside it. */
void clearFor (const ClipJoin& join)
{
    if (join.isTime)
        return clearRange ({ join.track.get() }, join.range);
    for (auto* clip : join.clips)
        clip->removeFromParent();
}

/** The clip's name and colour go to the one that replaces it. */
void takeLook (te::Clip& made, const juce::String& name, int colour)
{
    made.setName (name);
    setOwnColour (made, colour);
}
} // namespace

bool ClipJoin::hasItsFiles() const
{
    return std::all_of (clips.begin(), clips.end(), [] (auto* clip)
    {
        auto* audio = dynamic_cast<te::WaveAudioClip*> (clip);
        return audio == nullptr || audio->getOriginalFile().existsAsFile();
    });
}

bool ClipJoin::isAudio() const { return dynamic_cast<te::AudioClipBase*> (clips.getFirst().get()) != nullptr; }

std::vector<ClipJoin> joinsOf (const juce::Array<te::Clip*>& chosen)
{
    std::vector<ClipJoin> joins;
    if (chosen.isEmpty())
        return joins;
    for (auto* track : te::getAudioTracks (chosen.getFirst()->edit))
    {
        ClipJoin join { track, {}, {} };
        int count = 0;
        for (auto* clip : track->getClips())
            if (chosen.contains (clip) && ! isCell (*clip))
                join.range = count++ == 0 ? clip->getEditTimeRange() : join.range.getUnionWith (clip->getEditTimeRange());
        if (count < 2)
            continue;
        for (auto* clip : track->getClips())   // not one it only overlaps in a crossfade
            if (join.range.contains (clip->getEditTimeRange()))
                join.clips.add (clip);
        addIfWorthIt (joins, std::move (join));
    }
    return joins;
}

std::vector<ClipJoin> joinsOf (const juce::Array<te::Track*>& tracks, te::TimeRange time)
{
    std::vector<ClipJoin> joins;
    for (auto* t : tracks)
        if (auto* track = dynamic_cast<te::AudioTrack*> (t))
        {
            ClipJoin join { track, time, {}, true };
            for (auto* clip : track->getClips())
                if (clip->getEditTimeRange().getIntersectionWith (time).getLength().inSeconds() > 0.001)   // not one that only touches it
                    join.clips.add (clip);
            addIfWorthIt (joins, std::move (join));
        }
    return joins;
}

te::MidiClip* joinMidi (const ClipJoin& join)
{
    auto& track = *join.track;
    const auto& tempo = track.edit.tempoSequence;
    const auto from = tempo.toBeats (join.range.getStart()).inBeats(), to = tempo.toBeats (join.range.getEnd()).inBeats();
    const auto name = join.clips.getFirst()->getName();
    const auto colour = ownColour (*join.clips.getFirst());

    std::vector<Note> notes;
    std::map<int, CurvePoints> lanes;
    for (auto* clip : join.clips)
        if (auto* midi = dynamic_cast<te::MidiClip*> (clip))
        {
            for (auto note : notesAsPlayed (*midi, { from, to }))
            {
                note.muted = note.muted || midi->isMuted();
                notes.push_back (std::move (note));
            }
            if (! midi->isMuted())
                for (auto& [kind, points] : controllersAsPlayed (*midi, { from, to }))
                    lanes[kind].insert (lanes[kind].end(), points.begin(), points.end());
        }

    std::optional<int> steps;
    if (auto* first = dynamic_cast<te::MidiClip*> (join.clips.getFirst().get()); first != nullptr && isBeatTrack (track))
        steps = stepsPerBeat (*first);

    clearFor (join);
    auto made = track.insertMIDIClip (name, join.range, nullptr);
    if (made == nullptr)
        return nullptr;
    setLooping (*made, false);
    takeLook (*made, name, colour);
    ClipNotes written (*made);
    for (const auto& note : notes)
        written.add (note);
    for (const auto& [kind, points] : lanes)
    {
        const ControllerLane lane (*made, kind);
        for (const auto& point : points)
            lane.add (point);
    }
    if (steps.has_value())
        setStepsPerBeat (*made, *steps);
    return made.get();
}

JoinRender::JoinRender (std::vector<ClipJoin> wanted) : joins (std::move (wanted))
{
    static juce::WavAudioFormat wav;
    juce::Array<juce::File> taken;
    for (const auto& join : joins)
    {
        auto& edit = join.track->edit;
        te::Renderer::Parameters p (edit);
        p.audioFormat = &wav;
        p.bitDepth = 32;
        p.canRenderInMono = false;
        p.checkNodesForAudio = false;
        p.usePlugins = false;
        p.tracksToDo.setBit (te::getAllTracks (edit).indexOf (join.track.get()));
        p.time = join.range;
        p.sampleRateForAudio = 0.0;
        for (auto* clip : join.clips)
        {
            p.allowedClips.add (clip);
            if (auto* audio = dynamic_cast<te::WaveAudioClip*> (clip))
                p.sampleRateForAudio = std::max (p.sampleRateForAudio, te::AudioFile (edit.engine, audio->getOriginalFile()).getSampleRate());
        }
        p.destFile = newAssetFile (edit, join.clips.getFirst()->getName() + " joined", taken);
        renders.push_back (p);
        join.track->setMute (false);   // Tracktion's; the user's own is untouched, as in TrackRender
    }
}

JoinRender::~JoinRender()
{
    if (! joins.empty())
        updateAudibility (joins.front().track->edit);
}

juce::Array<te::Clip*> JoinRender::place()
{
    juce::Array<te::Clip*> made;
    for (size_t i = 0; i < joins.size(); ++i)
    {
        const auto& join = joins[i];
        const auto name = join.clips.getFirst()->getName();
        const auto colour = ownColour (*join.clips.getFirst());
        clearFor (join);
        if (auto clip = te::insertWaveClip (*join.track, name, renders[i].destFile, { join.range, {} }, te::DeleteExistingClips::no))
        {
            takeLook (*clip, name, colour);
            made.add (clip.get());
        }
    }
    return made;
}
} // namespace wwd
