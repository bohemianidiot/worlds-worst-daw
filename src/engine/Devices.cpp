#include "Devices.h"
#include "UtilityPlugin.h"

namespace wwd
{
namespace
{
const juce::Identifier instrumentID ("instrument"), pinnedID ("pinned");   // our properties on a PLUGIN

/** Pinned parameter IDs, saved as pinned="12|47|103". */
juce::StringArray pinnedIDs (te::Plugin& plugin)
{
    return juce::StringArray::fromTokens (plugin.state[pinnedID].toString(), "|", {});
}
} // namespace

juce::Array<te::Plugin*> deviceChain (te::AudioTrack& track)
{
    juce::Array<te::Plugin*> chain;
    for (auto* plugin : track.pluginList)
        if (dynamic_cast<te::VolumeAndPanPlugin*> (plugin) == nullptr && dynamic_cast<te::LevelMeterPlugin*> (plugin) == nullptr)
            chain.add (plugin);
    return chain;
}

juce::Array<juce::PluginDescription> availablePlugins (te::Engine& engine)
{
    auto plugins = engine.getPluginManager().knownPluginList.getTypes();
    plugins.removeIf ([] (const auto& d) { return d.pluginFormatName != "VST3"; });
    std::sort (plugins.begin(), plugins.end(), [] (auto& a, auto& b) { return a.name.compareIgnoreCase (b.name) < 0; });
    return plugins;
}

juce::Array<juce::PluginDescription> availableInstruments (te::Engine& engine)
{
    auto instruments = availablePlugins (engine);
    instruments.removeIf ([] (const auto& d) { return ! d.isInstrument; });
    std::stable_partition (instruments.begin(), instruments.end(), [] (auto& d) { return d.name == "Vital"; });
    return instruments;
}

te::Plugin* insertDevice (te::AudioTrack& track, te::Plugin::Ptr plugin)
{
    if (plugin == nullptr)
        return nullptr;

    // Effects go after the last device, ahead of the mixer's Volume & Pan and Level Meter.
    const auto chain = deviceChain (track);
    const auto index = isInstrument (*plugin) || chain.isEmpty() ? 0 : track.pluginList.indexOf (chain.getLast()) + 1;
    track.pluginList.insertPlugin (plugin, index, nullptr);
    return plugin.get();
}

te::Plugin* insertPlugin (te::AudioTrack& track, const juce::PluginDescription& description)
{
    auto plugin = track.edit.getPluginCache().createNewPlugin (te::ExternalPlugin::xmlTypeName, description);
    if (plugin != nullptr && description.isInstrument)
        plugin->state.setProperty (instrumentID, true, nullptr);   // Tracktion doesn't save it, and a missing plugin can't say
    return insertDevice (track, plugin);
}

std::vector<StockDevice> stockDevices()
{
    return { { UtilityPlugin::xmlTypeName, UtilityPlugin::getPluginName() } };
}

void registerStockDevices (te::Engine& engine)
{
    engine.getPluginManager().createBuiltInType<UtilityPlugin>();
}

bool isInstrument (te::Plugin& plugin)
{
    return plugin.isSynth() || (bool) plugin.state[instrumentID];
}

bool isHosted (te::Plugin& plugin)
{
    return dynamic_cast<te::ExternalPlugin*> (&plugin) != nullptr;
}

juce::Array<te::AutomatableParameter*> shownParameters (te::Plugin& plugin)
{
    if (! isHosted (plugin))
        return plugin.getAutomatableParameters();

    juce::Array<te::AutomatableParameter*> pinned;
    for (const auto& id : pinnedIDs (plugin))
        if (auto param = plugin.getAutomatableParameterByID (id))
            pinned.add (param.get());
    return pinned;
}

bool isPinned (te::AutomatableParameter& param)
{
    return param.getPlugin() != nullptr && pinnedIDs (*param.getPlugin()).contains (param.paramID);
}

void setPinned (te::AutomatableParameter& param, bool pinned)
{
    auto* plugin = param.getPlugin();
    if (plugin == nullptr || isPinned (param) == pinned)
        return;

    auto ids = pinnedIDs (*plugin);
    if (pinned)
        ids.add (param.paramID);
    else
        ids.removeString (param.paramID);
    plugin->state.setProperty (pinnedID, ids.joinIntoString ("|"), &plugin->edit.getUndoManager());
}

void setDeviceOn (te::Plugin& plugin, bool on)
{
    plugin.edit.getUndoManager().beginNewTransaction();
    plugin.setEnabled (on);
}

void removeDevice (te::Plugin& plugin)
{
    plugin.edit.getUndoManager().beginNewTransaction();
    plugin.deleteFromParent();
}
} // namespace wwd
