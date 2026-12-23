#include "Bounce.h"
#include "Automation.h"
#include "RowChannels.h"
#include "Modulation.h"
#include "Beat.h"
#include "ClipTime.h"
#include "Devices.h"
#include "Editing.h"
#include "Mixer.h"
#include "Sampler.h"
#include "Song.h"
#include "Tracks.h"

namespace wwd
{
namespace
{
const juce::Identifier frozenID ("WWDFROZEN"), deviceID ("DEVICE"), wasOnID ("on"), frozenClipID ("frozenClip"), startBeatID ("startBeat"), endBeatID ("endBeat");

te::WaveAudioClip::Ptr insert (te::AudioTrack& track, const juce::String& name, const juce::File& file, te::TimePosition start)
{
    const auto length = te::TimeDuration::fromSeconds (te::AudioFile (track.edit.engine, file).getLength());
    if (length <= te::TimeDuration())
        return {};
    return te::insertWaveClip (track, name, file, { { start, length }, {} }, te::DeleteExistingClips::no);
}

/** Its level or pan is automated or modulated. */
bool faderMoves (te::Track& track)
{
    auto* fader = faderOf (track);
    return fader != nullptr && (isAutomated (*fader->volParam) || isAutomated (*fader->panParam) || fader->volParam->hasActiveModifierAssignments() || fader->panParam->hasActiveModifierAssignments());
}
} // namespace

bool canBounce (te::Track& track)
{
    auto* audio = dynamic_cast<te::AudioTrack*> (&track);
    return audio != nullptr && ! isBus (track) && ! audio->getClips().isEmpty()
        && ! hasRowChannels (track);   // those rows sound elsewhere: the file would be missing them
}

bool isFrozen (te::Track& track) { return track.state.getChildWithName (frozenID).isValid(); }

TrackRender::TrackRender (te::Edit& e, const juce::Array<te::Track*>& wanted, std::optional<te::TimeRange> part, double sampleRate, bool withMoves) : edit (e)
{
    static juce::WavAudioFormat wav;
    const auto all = te::getAllTracks (edit);
    const auto folder = songFolder (edit).getChildFile ("assets");
    juce::Array<juce::File> taken;
    for (auto* t : wanted)
    {
        if (! canBounce (*t))
            continue;
        const auto clips = static_cast<te::AudioTrack&> (*t).getClips();
        if (part.has_value() && std::none_of (clips.begin(), clips.end(), [&part] (auto* clip) { return clip->getEditTimeRange().overlaps (*part); }))
            continue;   // nothing of it in that stretch
        auto& track = static_cast<te::AudioTrack&> (*t);
        tracks.add (&track);

        te::Renderer::Parameters p (edit);
        p.audioFormat = &wav;
        p.bitDepth = 32;
        p.sampleRateForAudio = sampleRate;
        p.canRenderInMono = false;
        p.checkNodesForAudio = false;
        p.useMasterPlugins = false;
        p.tracksToDo.setBit (all.indexOf (&track));
        auto time = track.getClips()[0]->getEditTimeRange();
        for (auto* clip : track.getClips())
            time = time.getUnionWith (clip->getEditTimeRange());
        p.time = part.value_or (time);
        if (! part.has_value())
        {
            const auto rings = ringOut (track.pluginList.getPlugins());
            p.time = p.time.withEnd (p.time.getEnd() + rings.gaps);
            p.endAllowance = rings.most;
        }
        const auto name = juce::File::createLegalFileName (track.getName() + " bounced");
        auto file = folder.getChildFile (name + ".wav");
        for (int n = 2; file.exists() || taken.contains (file); ++n)
            file = folder.getChildFile (name + " " + juce::String (n) + ".wav");
        taken.add (file);
        p.destFile = file;
        renders.push_back (p);

        for (auto* plugin : track.pluginList)
            if (roleOf (*plugin) == PluginRole::mixer && plugin->isEnabled() && ! (withMoves && plugin == faderOf (track) && faderMoves (track)))
            {
                plugin->state.setProperty (te::IDs::enabled, false, nullptr);   // never part of the user's undo
                silenced.add (plugin);
            }
        track.setMute (false);   // Tracktion's; the user's own is untouched, and updateAudibility() waits for the render
    }
}

TrackRender::~TrackRender()
{
    for (auto* plugin : silenced)
        plugin->state.removeProperty (te::IDs::enabled, nullptr);   // on is the default
    updateAudibility (edit);
}

te::AudioTrack* placeBounce (te::AudioTrack& from, const juce::File& file, te::TimePosition start, std::optional<te::TimeRange> part)
{
    auto& edit = from.edit;
    const auto all = te::getAudioTracks (edit);
    auto* next = all[all.indexOf (&from) + 1];   // nullptr: the end
    auto* track = addAudioTrack (edit);
    if (track == nullptr || insert (*track, from.getName(), file, start) == nullptr)
        return track;
    track->setName (from.getName() + " bounced");
    copyColour (*track, from);
    moveTracks (edit, { track }, next, groupOf (from));
    routeTo (*track, outputOf (from));
    if (! faderMoves (from))   // else it's in the file
    {
        faderOf (*track)->setVolumeDb (te::volumeFaderPositionToDB (baseValue (*faderOf (from)->volParam)));
        faderOf (*track)->setPan (baseValue (*faderOf (from)->panParam));
    }
    if (isSoloed (from))   // or its muted source would be all that's let through
        toggleSolo (*track);
    for (auto* send : sendsOf (from))   // or its reverb would go with the muted source
    {
        auto state = send->state.createCopy();
        state.removeProperty (te::IDs::id, nullptr);
        for (auto type : { te::IDs::AUTOMATIONCURVE, te::IDs::MODIFIERASSIGNMENTS })
            for (auto child = state.getChildWithName (type); child.isValid(); child = state.getChildWithName (type))
                state.removeChild (child, nullptr);
        track->pluginList.insertPlugin (state, track->pluginList.indexOf (isPreFader (*send) ? static_cast<te::Plugin*> (faderOf (*track)) : meterOf (*track)));
    }
    if (part.has_value())
        clearRange ({ &from }, *part);
    else
        setMuted (from, true, &edit.getUndoManager());
    return track;
}

void freeze (te::AudioTrack& track, const juce::File& file, te::TimePosition start)
{
    if (isFrozen (track))
        return;
    auto* um = &track.edit.getUndoManager();
    juce::ValueTree kept (frozenID);
    juce::ReferenceCountedArray<te::Clip> clips;
    for (auto* clip : track.getClips())
        clips.add (clip);
    setArmed (track, false);
    auto rendered = insert (track, track.getName() + " (frozen)", file, start);
    if (rendered == nullptr)
        return;
    rendered->state.setProperty (frozenClipID, true, um);
    for (auto* clip : clips)
    {
        auto state = clip->state.createCopy();
        const auto& tempo = track.edit.tempoSequence;   // in beats, so a tempo change meanwhile doesn't leave it behind
        state.setProperty (startBeatID, tempo.toBeats (clip->getPosition().getStart()).inBeats(), nullptr);
        state.setProperty (endBeatID, tempo.toBeats (clip->getPosition().getEnd()).inBeats(), nullptr);
        kept.appendChild (state, nullptr);
        clip->removeFromParent();
    }
    for (auto* plugin : deviceChain (track))
    {
        juce::ValueTree device (deviceID);
        plugin->itemID.setProperty (device, te::IDs::id, nullptr);
        device.setProperty (wasOnID, plugin->isEnabled(), nullptr);
        kept.appendChild (device, nullptr);
        plugin->setEnabled (false);
    }
    track.state.appendChild (kept, um);
}

void unfreeze (te::AudioTrack& track)
{
    auto kept = track.state.getChildWithName (frozenID);
    if (! kept.isValid())
        return;
    track.state.removeChild (kept, &track.edit.getUndoManager());
    juce::ReferenceCountedArray<te::Clip> rendered;
    for (auto* clip : track.getClips())
        if (clip->state[frozenClipID])
            rendered.add (clip);
    for (auto* clip : rendered)
        clip->removeFromParent();
    for (const auto& child : kept)
    {
        if (! child.hasType (deviceID))
        {
            auto state = child.createCopy();
            const auto from = track.edit.tempoSequence.toTime (te::BeatPosition::fromBeats ((double) child[startBeatID]));
            if (std::abs ((from - te::TimePosition::fromSeconds ((double) child[te::IDs::start])).inSeconds()) > 1.0e-6)
                state.setProperty (te::IDs::start, from.inSeconds(), nullptr);
            state.removeProperty (startBeatID, nullptr);
            state.removeProperty (endBeatID, nullptr);
            auto* clip = te::insertClipWithState (track, state);
            if (clip != nullptr)
                keepBeats (*clip, te::BeatDuration::fromBeats ((double) child[endBeatID] - (double) child[startBeatID]));
            continue;
        }
        for (auto* plugin : deviceChain (track))
            if (plugin->itemID == te::EditItemID::fromProperty (child, te::IDs::id))
                plugin->setEnabled (child[wasOnID]);
    }
}
} // namespace wwd
