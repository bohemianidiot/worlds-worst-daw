#include "Mixer.h"

namespace wwd
{
void ensureMainChain (te::Edit& edit)
{
    auto& list = edit.getMasterPluginList();
    if (list.findFirstPluginOfType<te::VolumeAndPanPlugin>() == nullptr)
        list.insertPlugin (te::VolumeAndPanPlugin::create(), -1);
    if (list.findFirstPluginOfType<te::LevelMeterPlugin>() == nullptr)
        list.insertPlugin (te::LevelMeterPlugin::create(), -1);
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

juce::String displayName (te::Track& track)
{
    return track.isMasterTrack() ? juce::String ("Main") : track.getName();
}

void rename (te::Track& track, const juce::String& name)
{
    track.edit.getUndoManager().beginNewTransaction();
    track.setName (name);
}
} // namespace wwd
