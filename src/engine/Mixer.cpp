#include "Mixer.h"
#include "LoudnessMeter.h"

namespace wwd
{
void ensureMainChain (te::Edit& edit)
{
    auto& list = edit.getMasterPluginList();
    if (list.findFirstPluginOfType<te::VolumeAndPanPlugin>() == nullptr)
        list.insertPlugin (te::VolumeAndPanPlugin::create(), -1);
    if (list.findFirstPluginOfType<te::LevelMeterPlugin>() == nullptr)
        list.insertPlugin (te::LevelMeterPlugin::create(), -1);
    if (loudnessOf (edit) == nullptr)
        list.insertPlugin (edit.getPluginCache().createNewPlugin (LoudnessMeterPlugin::xmlTypeName, {}), -1, nullptr);
}

LoudnessMeterPlugin* loudnessOf (te::Edit& edit)
{
    return edit.getMasterPluginList().findFirstPluginOfType<LoudnessMeterPlugin>();
}

te::Track& mainTrack (te::Edit& edit)
{
    return *edit.getMasterTrack();   // every Edit makes one when it loads
}

te::VolumeAndPanPlugin* faderOf (te::Track& track)
{
    return track.pluginList.findFirstPluginOfType<te::VolumeAndPanPlugin>();
}

te::LevelMeterPlugin* meterOf (te::Track& track)
{
    return track.pluginList.getPluginsOfType<te::LevelMeterPlugin>().getLast();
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

void updateSoloedBuses (te::Edit& edit)
{
    const auto tracks = te::getAudioTracks (edit);
    juce::Array<te::AudioTrack*> heard, kept;   // heard: audible because of solo; kept: buses only a send makes audible

    if (edit.areAnyTracksSolo())
    {
        for (auto* track : tracks)
            if (track->isSolo (true))
                heard.add (track);

        const auto hasSoloedInput = [] (te::AudioTrack& bus)
        {
            for (auto* input : bus.getInputTracks())
                if (input->isSolo (true))
                    return true;
            return false;
        };
        const auto keep = [&] (te::AudioTrack* bus)
        {
            if (bus != nullptr && ! bus->isSolo (true) && ! hasSoloedInput (*bus))
                kept.addIfNotAlreadyThere (bus);
            if (bus != nullptr)
                heard.addIfNotAlreadyThere (bus);
        };

        for (int i = 0; i < heard.size(); ++i)   // grows as buses are reached
        {
            auto* track = heard[i];
            for (auto* send : sendsOf (*track))
                keep (busOf (*send));
            if (kept.contains (track))
                keep (outputOf (*track));   // a kept bus's own output path isn't covered by Tracktion's solo
            else if (auto* out = outputOf (*track))
                heard.addIfNotAlreadyThere (out);
        }
    }

    for (auto* track : tracks)
        if (track->isSoloIsolate (false) != kept.contains (track))
            track->setSoloIsolate (kept.contains (track));
}

void toggleSolo (te::Track& track)
{
    track.setSolo (! track.isSolo (false));
    updateSoloedBuses (track.edit);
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
const juce::Identifier busID ("bus"), colourID ("paletteColour");   // our properties on a TRACK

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
    return (bool) track.state[busID];
}

te::AudioTrack* addBus (te::Edit& edit)
{
    auto& undo = edit.getUndoManager();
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
    bus->state.setProperty (busID, true, &undo);
    bus->setName ("Bus " + juce::String (n));

    auto ret = edit.getPluginCache().createNewPlugin (te::AuxReturnPlugin::xmlTypeName, {});
    dynamic_cast<te::AuxReturnPlugin&> (*ret).busNumber = number;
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
