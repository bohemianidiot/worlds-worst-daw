#include "Devices.h"

namespace wwd
{
juce::Array<te::Plugin*> deviceChain (te::AudioTrack& track)
{
    juce::Array<te::Plugin*> chain;
    for (auto* plugin : track.pluginList)
        if (dynamic_cast<te::VolumeAndPanPlugin*> (plugin) == nullptr && dynamic_cast<te::LevelMeterPlugin*> (plugin) == nullptr)
            chain.add (plugin);
    return chain;
}

juce::Array<te::AutomatableParameter*> shownParameters (te::Plugin& plugin)
{
    return plugin.getAutomatableParameters();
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
