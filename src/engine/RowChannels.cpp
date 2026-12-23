#include "RowChannels.h"
#include "Beat.h"
#include "Devices.h"
#include "MidiEffects.h"
#include "Racks.h"
#include "Tracks.h"

namespace wwd
{
const char* RowCutPlugin::xmlTypeName = "wwdRowCut";

namespace
{
const juce::Identifier rowSendID ("wwdRowSend"), gateID ("wwdRowGate");

juce::UndoManager* undoOf (te::Track& track) { return &track.edit.getUndoManager(); }

/** The plugin `steps` after this one in its chain. */
te::Plugin* after (te::Plugin& plugin, int steps)
{
    auto* track = plugin.getOwnerTrack();
    return track != nullptr ? track->pluginList[track->pluginList.indexOf (&plugin) + steps] : nullptr;
}

te::AuxSendPlugin* rowSend (te::Plugin& row)
{
    auto* next = after (row, 1);
    return next != nullptr && isRowSend (*next) ? dynamic_cast<te::AuxSendPlugin*> (next) : nullptr;
}

te::Plugin* rowCut (te::Plugin& row)
{
    for (int i = 1; i <= 2; ++i)
        if (auto* next = after (row, i); dynamic_cast<RowCutPlugin*> (next) != nullptr)
            return static_cast<RowCutPlugin*> (next)->isGate() ? nullptr : next;
        else if (next == nullptr || ! isRowSend (*next))
            break;
    return nullptr;
}

RowCutPlugin* gateOf (te::Track& track)
{
    for (auto* cut : track.pluginList.getPluginsOfType<RowCutPlugin>())
        if (cut->isGate())
            return cut;
    return nullptr;
}

/** A track has a gate while its rows have channels. */
void keepGate (te::Track& track)
{
    auto* gate = gateOf (track);
    if (! hasRowChannels (track))
    {
        if (gate != nullptr)
            gate->deleteFromParent();
        return;
    }
    if (gate != nullptr)
        return;
    auto plugin = track.edit.getPluginCache().createNewPlugin (RowCutPlugin::xmlTypeName, {});
    plugin->state.setProperty (gateID, true, nullptr);
    setRole (*plugin, PluginRole::mixer);
    const auto devices = deviceChain (track);
    auto at = devices.isEmpty() ? 0 : track.pluginList.indexOf (devices.getLast()) + 1;
    while (at < track.pluginList.size() && (isRowSend (*track.pluginList[at]) || dynamic_cast<RowCutPlugin*> (track.pluginList[at]) != nullptr))
        ++at;
    track.pluginList.insertPlugin (plugin, at, nullptr);
}
} // namespace

bool feedsHeardRow (te::Track& track, const juce::Array<te::Track*>& heard)
{
    auto* gate = gateOf (track);
    if (gate == nullptr)
        return false;
    auto feeds = false;
    if (! heard.contains (&track))
        for (auto* send : sendsOf (track))
            feeds = feeds || (isRowSend (*send) && heard.contains (busOf (*send)));
    gate->setClosed (feeds);
    return feeds;
}

bool isRowSend (te::Plugin& plugin) { return (bool) plugin.state[rowSendID]; }

bool hasRowChannels (te::Track& track)
{
    for (auto* send : sendsOf (track))
        if (isRowSend (*send))
            return true;
    return false;
}

juce::Array<te::AuxSendPlugin*> ownSendsOf (te::Track& track)
{
    auto sends = sendsOf (track);
    sends.removeIf ([] (auto* send) { return isRowSend (*send); });
    return sends;
}

bool isRowChannelOfMuted (te::Track& bus)
{
    if (isBus (bus))
        for (auto* track : te::getAudioTracks (bus.edit))
            if (isMuted (*track) && hasRowChannels (*track))
                for (auto* send : sendsOf (*track))
                    if (isRowSend (*send) && busOf (*send) == &bus)
                        return true;
    return false;
}

te::AudioTrack* rowChannel (SamplerPlugin& row)
{
    auto* send = rowSend (row);
    return send != nullptr ? busOf (*send) : nullptr;
}

te::AudioTrack* addRowChannel (SamplerPlugin& row)
{
    auto* track = dynamic_cast<te::AudioTrack*> (row.getOwnerTrack());
    if (track == nullptr || row.getRowNote() < 0)
        return nullptr;
    if (auto* has = rowChannel (row))
        return has;

    auto& edit = row.edit;
    tidyRowChannels (*track);
    if (rackOf (row))   // its sound leaves before the rack's devices, so it isn't in it any more
        putInRack (row, {});
    const auto all = te::getAudioTracks (edit);
    // Under the beat track, and under the channels its other rows have.
    const auto sends = sendsOf (*track);
    const auto isOurs = [&] (te::AudioTrack* t) { return std::any_of (sends.begin(), sends.end(), [&] (auto* s) { return isRowSend (*s) && busOf (*s) == t; }); };
    auto place = all.indexOf (track) + 1;
    while (place < all.size() && all[place] != nullptr && isOurs (all[place]))
        ++place;
    auto* group = groupOf (*track);
    auto* next = all[place];
    auto* bus = addBus (edit);
    bus->setName (row.getSampleName().isNotEmpty() ? row.getSampleName() : "Row " + juce::String (rowsOf (*track).indexOf (&row) + 1));
    setColours ({ bus }, colourIndex (*track));
    moveTracks (edit, { bus }, next != nullptr && groupOf (*next) == group ? next : nullptr, group);
    routeTo (*bus, outputOf (*track));

    {
        const KeepRowChannels keep (*track);
        const auto at = track->pluginList.indexOf (&row) + 1;
        auto plugin = edit.getPluginCache().createNewPlugin (te::AuxSendPlugin::xmlTypeName, {});
        auto& send = dynamic_cast<te::AuxSendPlugin&> (*plugin);
        send.busNumber = bus->pluginList.findFirstPluginOfType<te::AuxReturnPlugin>()->busNumber.get();
        send.setGainDb (0.0f);
        send.state.setProperty (rowSendID, true, nullptr);
        auto cut = edit.getPluginCache().createNewPlugin (RowCutPlugin::xmlTypeName, {});
        for (auto* p : { plugin.get(), cut.get() })
            setRole (*p, PluginRole::mixer);
        track->pluginList.insertPlugin (plugin, at, nullptr);
        track->pluginList.insertPlugin (cut, at + 1, nullptr);
    }
    tidyRowChannels (*track);   // now that it has one, to the front
    return bus;
}

void tidyRowChannels (te::Track& track)
{
    juce::ReferenceCountedArray<te::Plugin> dead;
    for (auto* row : rowsOf (track))
        if (rowChannel (*row) == nullptr)
            for (auto* plugin : std::initializer_list<te::Plugin*> { rowSend (*row), rowCut (*row) })
                if (plugin != nullptr)
                    dead.add (plugin);
    for (auto* plugin : dead)
        plugin->deleteFromParent();
    {
        const KeepRowChannels order (track);
    }
    keepGate (track);
}

void routeRowChannels (te::AudioTrack& track, te::AudioTrack* from, te::AudioTrack* to)
{
    for (auto* row : rowsOf (track))
        if (auto* bus = rowChannel (*row); bus != nullptr && bus != to && outputOf (*bus) == from && (to == nullptr || ! feeds (*to, *bus)))
            routeTo (*bus, to);
}

void removeRowChannel (SamplerPlugin& row)
{
    auto* bus = rowChannel (row);
    te::Plugin::Ptr send = rowSend (row), cut = rowCut (row);
    for (auto& plugin : { send, cut })
        if (plugin != nullptr)
            plugin->deleteFromParent();
    if (auto* track = row.getOwnerTrack())
        tidyRowChannels (*track);   // back among those without, or the next row's send would carry it too
    if (bus == nullptr)
        return;
    for (auto* track : te::getAudioTracks (row.edit))
    {
        if (outputOf (*track) == bus)
            return;
        for (auto* other : sendsOf (*track))
            if (busOf (*other) == bus)
                return;
    }
    deleteTracks (row.edit, { bus });
}

//==============================================================================
KeepRowChannels::KeepRowChannels (te::Track& t) : track (t)
{
    for (auto* row : rowsOf (track))
        if (rowChannel (*row) != nullptr)
            routed.push_back ({ row, rowSend (*row), rowCut (*row) });
    std::sort (routed.begin(), routed.end(), [this] (auto& a, auto& b) { return track.pluginList.indexOf (a.row.get()) < track.pluginList.indexOf (b.row.get()); });
}

KeepRowChannels::~KeepRowChannels()
{
    auto& list = track.pluginList;
    for (auto& r : routed)   // dropped into a rack: its own channel holds its effects instead
        if (list.indexOf (r.row.get()) >= 0 && rackOf (*r.row))
            putInRack (*r.row, {});
    int at = 0;
    while (at < list.size() && (isMidiEffect (*list[at]) || dynamic_cast<te::AuxReturnPlugin*> (list[at]) != nullptr))
        ++at;
    for (auto& r : routed)
    {
        if (list.indexOf (r.row.get()) < 0)
        {
            for (auto& plugin : { r.send, r.cut })
                if (plugin != nullptr && list.indexOf (plugin.get()) >= 0)
                    plugin->deleteFromParent();
            continue;
        }
        for (auto& plugin : { r.row, r.send, r.cut })
        {
            if (plugin == nullptr || list.indexOf (plugin.get()) < 0)
                continue;
            if (auto parent = plugin->state.getParent(); list[at] != plugin.get())   // it's further on: everything before is placed
                parent.moveChild (parent.indexOf (plugin->state), parent.indexOf (list[at]->state), undoOf (track));
            ++at;
        }
    }
}

//==============================================================================
bool RowCutPlugin::isGate() const { return (bool) state[gateID]; }

void RowCutPlugin::check()
{
    if (isGate())
        return;
    auto* track = getOwnerTrack();
    const auto i = track != nullptr ? track->pluginList.indexOf (this) : -1;
    auto* send = i > 0 ? dynamic_cast<te::AuxSendPlugin*> (track->pluginList[i - 1]) : nullptr;
    cuts = send != nullptr && isRowSend (*send) && busOf (*send) != nullptr;
}

void RowCutPlugin::applyToBuffer (const te::PluginRenderContext& fc)
{
    if (cuts && fc.destBuffer != nullptr)
        fc.destBuffer->clear (fc.bufferStartSample, fc.bufferNumSamples);
}
} // namespace wwd
