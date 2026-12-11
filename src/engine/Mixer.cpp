#include "Mixer.h"
#include "LoudnessMeter.h"
#include "Devices.h"
#include "Song.h"

namespace wwd
{
void ensureMainChain (te::Edit& edit)
{
    auto& list = edit.getMasterPluginList();
    if (faderOf (mainTrack (edit)) == nullptr)
        setRole (*list.insertPlugin (te::VolumeAndPanPlugin::create(), -1), PluginRole::mixer);
    if (meterOf (mainTrack (edit)) == nullptr)
        setRole (*list.insertPlugin (te::LevelMeterPlugin::create(), -1), PluginRole::mixer);
    if (loudnessOf (edit) == nullptr)
    {
        auto loudness = edit.getPluginCache().createNewPlugin (LoudnessMeterPlugin::xmlTypeName, {});
        setRole (*loudness, PluginRole::mixer);
        list.insertPlugin (loudness, -1, nullptr);
    }
}

LoudnessMeterPlugin* loudnessOf (te::Edit& edit)
{
    return edit.getMasterPluginList().findFirstPluginOfType<LoudnessMeterPlugin>();
}

te::Track& mainTrack (te::Edit& edit)
{
    return *edit.getMasterTrack();   // every Edit makes one when it loads
}

namespace
{
/** The strip's own plugins of a type (role mixer), in chain order: a device of the same type is the user's. */
template <typename PluginType>
juce::Array<PluginType*> mixerPlugins (te::Track& track)
{
    juce::Array<PluginType*> found;
    for (auto* plugin : track.pluginList.getPluginsOfType<PluginType>())
        if (roleOf (*plugin) == PluginRole::mixer)
            found.add (plugin);
    return found;
}
} // namespace

te::VolumeAndPanPlugin* faderOf (te::Track& track)
{
    return mixerPlugins<te::VolumeAndPanPlugin> (track).getFirst();
}

te::LevelMeterPlugin* meterOf (te::Track& track)
{
    return mixerPlugins<te::LevelMeterPlugin> (track).getLast();
}

double trackLatency (te::Track& track)
{
    double seconds = 0.0;
    for (auto* plugin : track.pluginList)
        seconds += plugin->getLatencySeconds();   // a bypassed plugin stays in the graph and keeps its delay
    return seconds;
}

double compensatedLatency (te::Edit& edit)
{
    double largest = 0.0;
    for (auto* track : te::getAudioTracks (edit))
        largest = std::max (largest, trackLatency (*track));
    return largest + trackLatency (*edit.getMasterTrack());   // Main's own devices delay everything on top
}

namespace
{
const juce::Identifier mutedID ("muted"), soloedID ("soloed");   // the user's, on a TRACK
const juce::Identifier ownMuteSoloID ("ownMuteSolo");            // on the EDIT: mute and solo are ours (9.0)

juce::Array<te::Track*> mixTracks (te::Edit& edit)
{
    juce::Array<te::Track*> tracks;
    for (auto* track : te::getAudioTracks (edit))
        tracks.add (track);
    return tracks;
}
} // namespace

bool isMuted (te::Track& track)   { return track.state[mutedID]; }
bool isSoloed (te::Track& track)  { return track.state[soloedID]; }

void toggleMute (te::Track& track)
{
    track.state.setProperty (mutedID, ! isMuted (track), nullptr);
    updateAudibility (track.edit);
}

void toggleSolo (te::Track& track)
{
    track.state.setProperty (soloedID, ! isSoloed (track), nullptr);
    updateAudibility (track.edit);
}

juce::Array<te::Track*> heardBySolo (te::Edit& edit)
{
    const auto tracks = mixTracks (edit);
    juce::Array<te::Track*> heard;
    for (auto* track : tracks)
        if (isSoloed (*track))
            heard.add (track);
    if (heard.isEmpty())
        return tracks;

    // Upstream: whatever outputs into a heard bus that was soloed, or into one of its own tracks' buses.
    for (int i = 0; i < heard.size(); ++i)
        for (auto* track : te::getAudioTracks (edit))
            if (outputOf (*track) == heard[i])
                heard.addIfNotAlreadyThere (track);

    // Downstream: outputs and sends, through any number of buses.
    for (int i = 0; i < heard.size(); ++i)
        if (auto* audio = dynamic_cast<te::AudioTrack*> (heard[i]))
        {
            if (auto* out = outputOf (*audio))
                heard.addIfNotAlreadyThere (out);
            for (auto* send : sendsOf (*audio))
                if (auto* bus = busOf (*send))
                    heard.addIfNotAlreadyThere (bus);
        }
    return heard;
}

void updateAudibility (te::Edit& edit)
{
    const auto heard = heardBySolo (edit);
    for (auto* track : mixTracks (edit))
    {
        const bool silent = isMuted (*track) || ! heard.contains (track);
        if (track->isMuted (false) != silent)
            track->setMute (silent);
        if (track->isSolo (false))
            track->setSolo (false);            // never Tracktion's: it would re-derive who's heard its own way
        if (track->isSoloIsolate (false))
            track->setSoloIsolate (false);     // what 4.4's send-bus solo used
    }
}

void adoptMuteAndSolo (te::Edit& edit)
{
    if (edit.state[ownMuteSoloID])
        return;
    for (auto* track : mixTracks (edit))
    {
        track->state.setProperty (mutedID, track->isMuted (false), nullptr);
        track->state.setProperty (soloedID, track->isSolo (false), nullptr);
    }
    edit.state.setProperty (ownMuteSoloID, true, nullptr);
    updateAudibility (edit);
}

AudibilityWatcher::AudibilityWatcher (te::Edit& e) : edit (e)
{
    edit.state.addListener (this);
}

AudibilityWatcher::~AudibilityWatcher()
{
    edit.state.removeListener (this);
}

void AudibilityWatcher::valueTreePropertyChanged (juce::ValueTree& tree, const juce::Identifier& id)
{
    // Its own writes, and the transport's position (written continuously while playing), change nothing here.
    if (id != te::IDs::mute && id != te::IDs::solo && id != te::IDs::soloIsolate && ! tree.hasType (te::IDs::TRANSPORT))
        triggerAsyncUpdate();
}

juce::String displayName (te::Track& track)
{
    return track.isMasterTrack() ? juce::String ("Main") : track.getName();
}

void rename (te::Track& track, const juce::String& name)
{
    track.edit.getUndoManager().beginNewTransaction();
    track.setName (name);
}

//==============================================================================
namespace
{
const juce::Identifier colourID ("paletteColour");   // our properties on a TRACK

te::AuxReturnPlugin* returnOf (te::Track& bus)
{
    return bus.pluginList.findFirstPluginOfType<te::AuxReturnPlugin>();
}

/** The lowest bus number no bus's return uses. */
int freeBusNumber (te::Edit& edit)
{
    std::set<int> used;
    for (auto* track : te::getAudioTracks (edit))
        if (auto* ret = returnOf (*track))
            used.insert (ret->busNumber.get());
    int number = 0;
    while (used.count (number) > 0)
        ++number;
    return number;
}

/** Puts a plugin last among the pre-fader sends (just before the fader) or the post-fader ones (just before the
    meter). */
void placeAroundFader (te::Track& track, te::Plugin::Ptr plugin, bool pre)
{
    if (plugin->getOwnerList() != nullptr)
        plugin->removeFromParent();
    const auto index = track.pluginList.indexOf (pre ? static_cast<te::Plugin*> (faderOf (track)) : meterOf (track));
    track.pluginList.insertPlugin (plugin, index, nullptr);
}

/** feeds(), remembering the tracks already followed, so a loop in a hand-edited song can't recurse forever. */
bool feedsVia (te::Track& from, te::Track& to, std::set<te::Track*>& seen)
{
    if (! seen.insert (&from).second)
        return false;

    juce::Array<te::Track*> next;
    if (auto* audio = dynamic_cast<te::AudioTrack*> (&from))
        if (auto* dest = outputOf (*audio))
            next.add (dest);
    for (auto* send : sendsOf (from))
        next.add (busOf (*send));
    for (auto* plugin : te::getAllPlugins (from.edit, false))
        if (plugin->getSidechainSourceID() == from.itemID)
            next.add (plugin->getOwnerTrack());

    for (auto* track : next)
        if (track != nullptr && (track == &to || feedsVia (*track, to, seen)))
            return true;
    return false;
}
} // namespace

bool isBus (te::Track& track)
{
    return kindOf (track) == TrackKind::bus;
}

te::AudioTrack* addBus (te::Edit& edit)
{
    const auto number = freeBusNumber (edit);
    juce::StringArray names;
    for (auto* track : te::getAudioTracks (edit))
        if (isBus (*track))
            names.add (track->getName());
    int n = 1;
    while (names.contains ("Bus " + juce::String (n)))
        ++n;

    edit.ensureNumberOfAudioTracks (te::getAudioTracks (edit).size() + 1);
    auto* bus = te::getAudioTracks (edit).getLast();
    setKind (*bus, TrackKind::bus);
    bus->setName ("Bus " + juce::String (n));

    auto ret = edit.getPluginCache().createNewPlugin (te::AuxReturnPlugin::xmlTypeName, {});
    dynamic_cast<te::AuxReturnPlugin&> (*ret).busNumber = number;
    setRole (*ret, PluginRole::mixer);
    bus->pluginList.insertPlugin (ret, 0, nullptr);
    ensureTrackColours (edit);
    return bus;
}

void deleteTrack (te::Track& track)
{
    auto& edit = track.edit;
    edit.getUndoManager().beginNewTransaction();
    for (auto* plugin : te::getAllPlugins (edit, false))
        if (plugin->getSidechainSourceID() == track.itemID)
            plugin->setSidechainSourceID ({});
    if (isBus (track))
    {
        for (auto* other : te::getAudioTracks (edit))
        {
            if (outputOf (*other) == &track)
                other->getOutput().setOutputToDefaultDevice (false);
            for (auto* send : sendsOf (*other))
                if (busOf (*send) == &track)
                    send->deleteFromParent();
        }
    }
    edit.deleteTrack (&track);
}

bool feeds (te::Track& from, te::Track& to)
{
    std::set<te::Track*> seen;
    return feedsVia (from, to, seen);
}

juce::Array<te::AudioTrack*> busesFor (te::Track& source)
{
    juce::Array<te::AudioTrack*> buses;
    for (auto* track : te::getAudioTracks (source.edit))
        if (isBus (*track) && track != &source && ! feeds (*track, source))
            buses.add (track);
    return buses;
}

te::AudioTrack* outputOf (te::AudioTrack& track)
{
    return track.getOutput().getDestinationTrack();
}

void setOutput (te::AudioTrack& track, te::AudioTrack* bus)
{
    track.edit.getUndoManager().beginNewTransaction();
    if (bus != nullptr)
        track.getOutput().setOutputToTrack (bus);
    else
        track.getOutput().setOutputToDefaultDevice (false);
}

juce::Array<te::AuxSendPlugin*> sendsOf (te::Track& track)
{
    return track.pluginList.getPluginsOfType<te::AuxSendPlugin>();
}

te::AudioTrack* busOf (te::AuxSendPlugin& send)
{
    for (auto* track : te::getAudioTracks (send.edit))
        if (auto* ret = returnOf (*track); ret != nullptr && isBus (*track) && ret->busNumber.get() == send.getBusNumber())
            return track;
    return nullptr;
}

te::AuxSendPlugin* addSend (te::Track& source, te::AudioTrack& bus)
{
    source.edit.getUndoManager().beginNewTransaction();
    auto plugin = source.edit.getPluginCache().createNewPlugin (te::AuxSendPlugin::xmlTypeName, {});
    auto& send = dynamic_cast<te::AuxSendPlugin&> (*plugin);
    send.busNumber = returnOf (bus)->busNumber.get();
    send.setGainDb (0.0f);
    setRole (send, PluginRole::mixer);
    placeAroundFader (source, plugin, false);
    return &send;
}

bool isPreFader (te::AuxSendPlugin& send)
{
    auto* track = send.getOwnerTrack();
    return track != nullptr && track->pluginList.indexOf (&send) < track->pluginList.indexOf (faderOf (*track));
}

void setPreFader (te::AuxSendPlugin& send, bool pre)
{
    auto* track = send.getOwnerTrack();
    if (track == nullptr || isPreFader (send) == pre)
        return;
    send.edit.getUndoManager().beginNewTransaction();
    placeAroundFader (*track, &send, pre);
}

//==============================================================================
te::Track* sidechainOf (te::Plugin& plugin)
{
    return te::findTrackForID (plugin.edit, plugin.getSidechainSourceID());
}

void setSidechain (te::Plugin& plugin, te::Track* source)
{
    plugin.edit.getUndoManager().beginNewTransaction();
    plugin.setSidechainSourceID (source != nullptr ? source->itemID : te::EditItemID());
    if (source != nullptr && plugin.getNumWires() == 0)
        plugin.guessSidechainRouting();   // 0→0, 1→1, and the source's L/R into inputs 2/3 (0-based)
}

juce::Array<te::AudioTrack*> sidechainSources (te::Plugin& plugin)
{
    juce::Array<te::AudioTrack*> sources;
    auto* own = plugin.getOwnerTrack();
    for (auto* track : te::getAudioTracks (plugin.edit))
        if (own == nullptr || (track != own && ! feeds (*own, *track)))
            sources.add (track);
    return sources;
}

//==============================================================================
int colourIndex (te::Track& track)
{
    return (int) track.state[colourID];
}

void setColourIndex (te::Track& track, int index)
{
    track.edit.getUndoManager().beginNewTransaction();
    track.state.setProperty (colourID, index, &track.edit.getUndoManager());
}

void ensureTrackColours (te::Edit& edit)
{
    const auto tracks = te::getAudioTracks (edit);
    for (int i = 0; i < tracks.size(); ++i)
        if (! tracks[i]->state.hasProperty (colourID))
            tracks[i]->state.setProperty (colourID, i, &edit.getUndoManager());
}
} // namespace wwd
