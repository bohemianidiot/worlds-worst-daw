#pragma once

#include "AudioEngine.h"

namespace wwd
{
/** Whose a plugin is (docs/systems/devices.md, "Plugin roles"), stored on it as our property `role`:
    - device: yours, shown in the device panel (stock devices, instruments, hosted plugins);
    - mixer: the strip's own, shown on the strip (Volume & Pan, Level Meter, the Aux Send and Aux Return that make
      sends and buses, Main's loudness meter);
    - hidden: a track's machinery, shown nowhere (a beat track's pattern player).
    Our code sets it when it adds a plugin. One without it (the fader and meter Tracktion gives a new track, or any
    plugin in a song from before 9.0) takes it from its type; opening a song writes those down. */
enum class PluginRole { device, mixer, hidden };
PluginRole roleOf (te::Plugin&);
void setRole (te::Plugin&, PluginRole);
void ensurePluginRoles (te::Edit&);

/** A track's devices, in chain order: its plugins whose role is device. The master track's are the Main strip's
    mastering chain. */
juce::Array<te::Plugin*> deviceChain (te::Track&);

/** The hosted plugins found by the scanner (VST3), by name. Instruments put Vital first (DRAFT). */
juce::Array<juce::PluginDescription> availablePlugins (te::Engine&);
juce::Array<juce::PluginDescription> availableInstruments (te::Engine&);

/** Adds a device (undoable; the caller starts the undo step): an instrument at the start of the chain, an effect
    after the last device (on a bus with no devices, after its Aux Return). */
te::Plugin* insertDevice (te::Track&, te::Plugin::Ptr);

/** A new hosted plugin for `edit`, not yet on a track. */
te::Plugin::Ptr createHosted (te::Edit&, const juce::PluginDescription&);

/** insertDevice for a hosted plugin. */
te::Plugin* insertPlugin (te::Track&, const juce::PluginDescription&);

/** The stock devices, for the + Device menu. registerStockDevices makes them known to an engine. */
struct StockDevice { const char* type; const char* name; };
std::vector<StockDevice> stockDevices();
void registerStockDevices (te::Engine&);

/** Room for a beat track's 16 rows plus its hidden player, the mixer's own devices and effects (Tracktion's default
    is 16 devices per track). Every EngineBehaviour returns these. */
te::EditLimits editLimits();

/** A plugin that makes sound from MIDI. Remembered in the song, so a missing instrument still counts. */
bool isInstrument (te::Plugin&);

/** A third-party plugin (as opposed to a stock device). */
bool isHosted (te::Plugin&);

/** The knobs a device card shows: every parameter of a stock device, the pinned ones of a hosted plugin
    (in pinning order). Pins save with the song. */
juce::Array<te::AutomatableParameter*> shownParameters (te::Plugin&);
bool isPinned (te::AutomatableParameter&);

/** What a parameter does, as its control's tooltip: a stock device's plain-words description, else "<name>." */
juce::String parameterTooltip (te::AutomatableParameter&);
void setPinned (te::AutomatableParameter&, bool pinned);

/** One move of a parameter from the UI, as one undo step: a drag (begin, set..., end), or a set on its own (a wheel
    move, a double-click reset). Values are normalised 0..1. */
class ParameterGesture
{
public:
    explicit ParameterGesture (te::AutomatableParameter& p) : param (p) {}

    /** `newStep` false: this drag joins the undo step a gesture on another parameter just began (an EQ handle moves
        frequency and gain as one move). */
    void begin (bool newStep = true);
    void set (float normalised);
    void end();

private:
    te::AutomatableParameter& param;
    bool dragging = false;
};

/** Bypass and remove, each one undo step. */
void setDeviceOn (te::Plugin&, bool on);
void removeDevice (te::Plugin&);
} // namespace wwd
