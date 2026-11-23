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
    return largest;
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
