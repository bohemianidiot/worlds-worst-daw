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
const juce::Identifier frozenID ("WWDFROZEN"), deviceID ("DEVICE"), wasOnID ("on"), frozenClipID ("frozenClip");

te::WaveAudioClip::Ptr insert (te::AudioTrack& track, const juce::String& name, const juce::File& file, te::TimePosition start)
{
    const auto length = te::TimeDuration::fromSeconds (te::AudioFile (track.edit.engine, file).getLength());
    if (length <= te::TimeDuration())
        return {};
    return te::insertWaveClip (track, name, file, { { start, length }, {} }, te::DeleteExistingClips::no);
}

/** Something on the track moves its level or pan, which the new track hasn't got. (Automation it can have.) */
bool faderIsModulated (te::Track& track)
{
    auto* fader = faderOf (track);
    return fader != nullptr && (fader->volParam->hasActiveModifierAssignments() || fader->panParam->hasActiveModifierAssignments());
}

/** Sets a control as another of its kind is, automation and all. */
void copyControl (te::AutomatableParameter& to, te::AutomatableParameter& from)
{
    setValue (to, baseValue (from));
    auto& curve = from.getCurve();
    for (int i = 0; i < curve.getNumPoints(); ++i)
    {
        const auto point = curve.getPoint (i);
        to.getCurve().addPoint (point.time, point.value, point.curve);
    }
    if (curve.bypass.get())
        to.getCurve().bypass = true;
}
} // namespace

bool canBounce (te::Track& track)
{
    auto* audio = dynamic_cast<te::AudioTrack*> (&track);
    return audio != nullptr && ! isBus (track) && ! audio->getClips().isEmpty()
        && ! hasRowChannels (track);   // those rows sound elsewhere: the file would be missing them
}

bool isFrozen (te::Track& track) { return track.state.getChildWithName (frozenID).isValid(); }

TrackRender::TrackRender (te::Edit& e, const juce::Array<te::Track*>& wanted, std::optional<te::TimeRange> part, double sampleRate, bool withModulation) : edit (e)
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
            p.endAllowance = ringOut (track.pluginList.getPlugins());
        const auto name = juce::File::createLegalFileName (track.getName() + " bounced");
        auto file = folder.getChildFile (name + ".wav");
        for (int n = 2; file.exists() || taken.contains (file); ++n)
            file = folder.getChildFile (name + " " + juce::String (n) + ".wav");
        taken.add (file);
        p.destFile = file;
        renders.push_back (p);

        for (auto* plugin : track.pluginList)
            if (roleOf (*plugin) == PluginRole::mixer && plugin->isEnabled() && ! (withModulation && plugin == faderOf (track) && faderIsModulated (track)))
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
    if (! faderIsModulated (from))   // else it's in the file
    {
        copyControl (*faderOf (*track)->volParam, *faderOf (from)->volParam);
        copyControl (*faderOf (*track)->panParam, *faderOf (from)->panParam);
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
        kept.appendChild (clip->state.createCopy(), nullptr);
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

std::vector<juce::ValueTree> clipsUnderFreeze (te::Track& track)
{
    std::vector<juce::ValueTree> clips;
    for (const auto& child : track.state.getChildWithName (frozenID))
        if (! child.hasType (deviceID))
            clips.push_back (child);
    return clips;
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
            te::insertClipWithState (track, child.createCopy());
            continue;
        }
        for (auto* plugin : deviceChain (track))
            if (plugin->itemID == te::EditItemID::fromProperty (child, te::IDs::id))
                plugin->setEnabled (child[wasOnID]);
    }
}
} // namespace wwd
