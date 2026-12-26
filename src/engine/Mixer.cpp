#include "Mixer.h"
#include "NoteDrives.h"
#include "RowChannels.h"
#include "Beat.h"
#include "LoudnessMeter.h"
#include "Devices.h"
#include "MixDevices.h"
#include "Tracks.h"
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
const juce::Identifier mutedID ("muted"), soloedID ("soloed"), soloSafeID ("soloSafe");   // the user's, on a TRACK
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
bool isSoloSafe (te::Track& track) { return track.state[soloSafeID]; }

void setSoloSafe (te::Track& track, bool safe)
{
    track.state.setProperty (soloSafeID, safe, nullptr);
    updateAudibility (track.edit);
}

void toggleMute (te::Track& track) { setMuted (track, ! isMuted (track), nullptr); }

void setMuted (te::Track& track, bool muted, juce::UndoManager* undo)
{
    track.state.setProperty (mutedID, muted, undo);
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

    for (auto* track : tracks)   // solo-safe: always heard. After the upstream pass, so its own tracks aren't brought along
        if (isSoloSafe (*track))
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
    if (edit.isRendering())   // a render unmutes what it bounces (Bounce.h)
        return;
    const auto heard = heardBySolo (edit);
    for (auto* track : mixTracks (edit))
    {
        const auto feedsRow = feedsHeardRow (*track, heard);   // always asked: it opens the gate again too
        const bool silent = isMuted (*track) || (! heard.contains (track) && ! feedsRow) || isRowChannelOfMuted (*track);
        if (track->isMuted (false) != silent)
        {
            // Muted devices aren't played, so they'd go on from where they were: an old echo, a chord long let go.
            if (! silent)
                for (auto* plugin : track->pluginList)
                    if (auto* stock = dynamic_cast<StockPlugin*> (plugin))
                        stock->startOver();
            track->setMute (silent);
        }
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
const juce::Identifier outputID ("outputBus");
const juce::Identifier pickedID ("colourPicked"), colourID ("paletteColour");   // our properties on a TRACK
void removeTrack (te::Track&);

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
    track.edit.getUndoManager().beginNewTransaction();
    deleteTracks (track.edit, { &track });
}

void deleteTracks (te::Edit& edit, const juce::Array<te::Track*>& tracks)
{
    juce::ReferenceCountedArray<te::Track> kept;   // one may take another with it (a beat track, its rows' channels)
    for (auto* track : tracks)
        kept.add (track);
    for (auto* track : kept)
        if (track->state.getParent().isValid())
            removeTrack (*track);
}

namespace
{
void removeTrack (te::Track& track)
{
    if (auto* audio = dynamic_cast<te::AudioTrack*> (&track); audio != nullptr && isRecordingOn (*audio))
        return;
    auto& edit = track.edit;
    for (const auto& source : sourcesOf (track))   // what it moves in clips elsewhere
        letGoOfNotes (edit, source.id(), &track);
    for (auto* row : rowsOf (track))   // its rows' channels are part of it
        removeRowChannel (*row);
    // A group's own tracks stay, in the group it was in, and what played into it plays into whatever it did. A plain
    // bus's tracks go to Main.
    auto* parent = groupOf (track);
    auto* onward = isGroup (track) ? outputOf (static_cast<te::AudioTrack&> (track)) : nullptr;
    for (auto* member : membersOf (track))
    {
        if (parent != nullptr)
            parent->itemID.setProperty (member->state, "group", &edit.getUndoManager());
        else
            member->state.removeProperty ("group", &edit.getUndoManager());
    }
    for (auto* plugin : te::getAllPlugins (edit, false))
        if (plugin->getSidechainSourceID() == track.itemID)
            plugin->setSidechainSourceID ({});
    if (isBus (track))
    {
        for (auto* other : te::getAudioTracks (edit))
        {
            if (outputOf (*other) == &track)
                routeTo (*other, onward);
            auto rowsWere = false;
            for (auto* send : sendsOf (*other))
                if (busOf (*send) == &track)
                {
                    rowsWere = rowsWere || isRowSend (*send);
                    send->deleteFromParent();
                }
            if (rowsWere)
                tidyRowChannels (*other);
        }
    }
    edit.deleteTrack (&track);
}
} // namespace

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
    routeTo (track, bus);
}

void routeTo (te::AudioTrack& track, te::AudioTrack* bus)
{
    if (hasRowChannels (track))
        routeRowChannels (track, outputOf (track), bus);
    auto* um = &track.edit.getUndoManager();
    track.getOutput().flushStateToValueTree();   // its number now, or setting the same number again would change nothing
    if (bus != nullptr)
    {
        track.getOutput().setOutputToTrack (bus);
        bus->itemID.setProperty (track.state, outputID, um);
    }
    else
    {
        track.getOutput().setOutputToDefaultDevice (false);
        track.state.removeProperty (outputID, um);
    }
}

void restoreOutputs (te::Edit& edit)
{
    for (auto* track : te::getAudioTracks (edit))
    {
        auto* wanted = track->state.hasProperty (outputID) ? te::findAudioTrackForID (edit, te::EditItemID::fromProperty (track->state, outputID)) : nullptr;
        if (outputOf (*track) == wanted)
            continue;
        auto device = track->state.getChildWithName (te::IDs::OUTPUTDEVICES).getChildWithName (te::IDs::DEVICE);
        device.setProperty (te::IDs::name, juce::String(), nullptr);   // so the same number is read again
        device.setProperty (te::IDs::name, wanted != nullptr ? "track " + juce::String (wanted->getAudioTrackNumber())
                                                             : te::DeviceManager::getDefaultAudioOutDeviceName (false), nullptr);
    }
}

void numberOutputs (te::Edit& edit)
{
    for (auto* track : te::getAudioTracks (edit))
        if (auto* bus = outputOf (*track))
            track->state.getChildWithName (te::IDs::OUTPUTDEVICES).getChildWithName (te::IDs::DEVICE)
                .setProperty (te::IDs::name, "track " + juce::String (bus->getAudioTrackNumber()), nullptr);
}

void adoptOutputs (te::Edit& edit)
{
    for (auto* track : te::getAudioTracks (edit))
        if (auto* bus = outputOf (*track); bus != nullptr && ! track->state.hasProperty (outputID))
            bus->itemID.setProperty (track->state, outputID, nullptr);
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

bool hasPickedColour (te::Track& track)
{
    return track.state[pickedID];
}

void copyColour (te::Track& to, te::Track& from)
{
    auto* um = &to.edit.getUndoManager();
    to.state.setProperty (colourID, colourIndex (from), um);
    if (hasPickedColour (from))
        to.state.setProperty (pickedID, true, um);
    else
        to.state.removeProperty (pickedID, um);
}

void ensureTrackColours (te::Edit& edit)
{
    const auto tracks = te::getAudioTracks (edit);
    for (int i = 0; i < tracks.size(); ++i)
        if (! tracks[i]->state.hasProperty (colourID))
            tracks[i]->state.setProperty (colourID, i, &edit.getUndoManager());
}
} // namespace wwd
