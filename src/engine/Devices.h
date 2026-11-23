#pragma once

#include "AudioEngine.h"

namespace wwd
{
/** A track's devices, in chain order: its plugins, without the mixer's own Volume & Pan and Level Meter. */
juce::Array<te::Plugin*> deviceChain (te::AudioTrack&);

/** The hosted plugins found by the scanner (VST3), by name. Instruments put Vital first (DRAFT). */
juce::Array<juce::PluginDescription> availablePlugins (te::Engine&);
juce::Array<juce::PluginDescription> availableInstruments (te::Engine&);

/** Adds a device (undoable; the caller starts the undo step): an instrument at the start of the chain, an effect
    after the last device. */
te::Plugin* insertDevice (te::AudioTrack&, te::Plugin::Ptr);

/** insertDevice for a hosted plugin. */
te::Plugin* insertPlugin (te::AudioTrack&, const juce::PluginDescription&);

/** The stock devices, for the + Device menu. registerStockDevices makes them known to an engine. */
struct StockDevice { const char* type; const char* name; };
std::vector<StockDevice> stockDevices();
void registerStockDevices (te::Engine&);

/** A plugin that makes sound from MIDI. Remembered in the song, so a missing instrument still counts. */
bool isInstrument (te::Plugin&);

/** A third-party plugin (as opposed to a stock device). */
bool isHosted (te::Plugin&);

/** The knobs a device card shows: every parameter of a stock device, the pinned ones of a hosted plugin
    (in pinning order). Pins save with the song. */
juce::Array<te::AutomatableParameter*> shownParameters (te::Plugin&);
bool isPinned (te::AutomatableParameter&);
void setPinned (te::AutomatableParameter&, bool pinned);

/** Bypass and remove, each one undo step. */
void setDeviceOn (te::Plugin&, bool on);
void removeDevice (te::Plugin&);
} // namespace wwd
