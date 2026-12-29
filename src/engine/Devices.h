#pragma once

#include "AudioEngine.h"

namespace wwd
{
/** Whose a plugin is (docs/systems/devices.md, "Plugin roles"), stored on it as our property `role`:
    - device: yours, shown in the device panel (stock devices, instruments, hosted plugins);
    - rack: what puts a rack's chains side by side (RackChains.h), never shown as a card;
    - mixer: the strip's own, shown on the strip (Volume & Pan, Level Meter, the Aux Send and Aux Return that make
      sends and buses, Main's loudness meter).
    Our code sets it when it adds a plugin. One without it (the fader and meter Tracktion gives a new track, or any
    plugin in a song from before 9.0) takes it from its type; opening a song writes those down. */
enum class PluginRole { device, mixer, rack };
PluginRole roleOf (te::Plugin&);
void setRole (te::Plugin&, PluginRole);
void ensurePluginRoles (te::Edit&);

/** A track's devices, in chain order: its plugins whose role is device. The master track's are the Main strip's
    mastering chain. */
juce::Array<te::Plugin*> deviceChain (te::Track&);

/** The hosted plugins found by the scanner (VST3), by name. Instruments put Vital first (DRAFT). */
juce::Array<juce::PluginDescription> availablePlugins (te::Engine&);
juce::Array<juce::PluginDescription> availableInstruments (te::Engine&);

/** Adds a device (undoable; the caller starts the undo step): MIDI effects first, then the instrument, an effect
    after the last device (on a bus with no devices, after its Aux Return). */
te::Plugin* insertDevice (te::Track&, te::Plugin::Ptr);

/** A new hosted plugin for `edit`, not yet on a track. */
te::Plugin::Ptr createHosted (te::Edit&, const juce::PluginDescription&);

/** insertDevice for a hosted plugin. */
te::Plugin* insertPlugin (te::Track&, const juce::PluginDescription&);

/** The stock devices, for the + Device menu. registerStockDevices makes them known to an engine. */
enum class DeviceKind { instrument, midiEffect, effect };
struct StockDevice { const char* type; const char* name; const char* category; DeviceKind kind; };
const std::vector<StockDevice>& stockDevices();
te::Plugin::Ptr createStock (te::Edit&, const juce::String& type);
void registerStockDevices (te::Engine&);

/** Room for a beat track's 32 rows, the mixer's own devices and effects (Tracktion's default
    is 16 devices per track). Every EngineBehaviour returns these. */
te::EditLimits editLimits();

/** A plugin that makes sound from MIDI. Remembered in the song, so a missing instrument still counts. */
bool isInstrument (te::Plugin&);

/** A third-party plugin (as opposed to a stock device). */
bool isHosted (te::Plugin&);

/** The plugins this computer doesn't have, each with the tracks it's on: "Vital, on Lead and Bass". A frozen track's
    aren't counted: it plays from its file. */
juce::StringArray missingPlugins (te::Edit&);

/** Writes what a save needs from a device or a source into its state, outside undo (so Redo stays): what a hosted
    plugin says its settings are, and the hand-set values of controls that something moves. A plugin that isn't loaded
    keeps what's written. Asks a hosted plugin for everything, which can take a while. */
void collectState (te::Plugin&);
void collectMovedControls (te::AutomatableEditItem&);
/** Turns a hosted plugin to the settings in `state`, as collectState wrote them. */
void restoreState (te::ExternalPlugin&, const juce::ValueTree& state);

/** Until it's saved, a hosted plugin's settings are only in the plugin. This collects them as a device or its track
    leaves the song, by hand or by undo, so bringing it back brings them back. One per Song. */
class RemovedDevices final : private juce::ValueTree::Listener
{
public:
    explicit RemovedDevices (te::Edit& e) : edit (e) { edit.state.addListener (this); }
    ~RemovedDevices() override                       { edit.state.removeListener (this); }

private:
    te::Edit& edit;
    void collect (const juce::ValueTree&);
    void valueTreeChildRemoved (juce::ValueTree&, juce::ValueTree& child, int) override { collect (child); }
    JUCE_DECLARE_NON_COPYABLE (RemovedDevices)
};

/** The knobs a device card shows: every parameter of a stock device, the pinned ones of a hosted plugin
    (in pinning order). Pins save with the song. */
juce::Array<te::AutomatableParameter*> shownParameters (te::Plugin&);
bool isPinned (te::AutomatableParameter&);

/** Learn a control by touching it, as MIDI learn does: while on, the next of `controls` moved (a knob or fader of
    ours, a control in a plugin's own window) goes to `learnt`, and learning ends. A hosted plugin's control counts
    when it's grabbed, since a hosted plugin also reports values on its own (presets, its window opening); ours also
    when set (a wheel, a typed value). Automation playing never counts. Used by Automate a control (automation.md)
    and a card's + (devices.md). One per song, so starting one ends the last; `purpose` says which is waiting (""
    when off). Listeners hear each start and stop. Nothing is saved.
    **Map to...** (modulation.md) waits for a click on a control of ours instead (MapSpot), or a grab in a plugin's window. */
class ControlLearn final : public juce::ChangeBroadcaster,
                           private te::AutomatableParameter::Listener
{
public:
    using Learnt = std::function<void (te::AutomatableParameter&)>;
    static constexpr const char* automate = "automate";   // Automate a control's purpose; a card's + uses "pin <itemID>" 
    static constexpr const char* mapTo = "map ";       // Map to...'s, before its source's id
    explicit ControlLearn (te::Edit&);
    ~ControlLearn() override;
    /** The song's (none: a song opened without one, as an export's copy is). */
    static ControlLearn* of (te::Edit&);

    void start (const juce::String& purpose, const juce::Array<te::AutomatableParameter*>& controls, Learnt learnt);
    /** Watches these too, from now on: a plugin that came while it waits. */
    void watch (const juce::Array<te::AutomatableParameter*>& more);
    void stop();
    juce::String getPurpose() const { return purpose; }
    /** While Map to... waits: the id of the source to connect; else empty. */
    juce::String mapping() const { return purpose.startsWith (mapTo) ? purpose.substring ((int) juce::String (mapTo).length()) : juce::String(); }
    /** Ends Map to..., if it's waiting (Esc). */
    bool cancelMapping();
    /** A click on a control while Map to... waits; `another`: it goes on waiting for the next. */
    void choose (te::AutomatableParameter&, bool another);

private:
    te::Edit& edit;
    juce::String purpose;
    juce::ReferenceCountedArray<te::AutomatableParameter> watched;
    Learnt learnt;
    void heard (te::AutomatableParameter&);   // from any thread: learns on the message thread
    void learn (te::AutomatableParameter&);
    void curveHasChanged (te::AutomatableParameter&) override {}
    void parameterChangeGestureBegin (te::AutomatableParameter&) override;
    void parameterChanged (te::AutomatableParameter&, float) override;
    JUCE_DECLARE_WEAK_REFERENCEABLE (ControlLearn)
};

/** On/off, or one of two choices: its control is a button a click flips. */
bool hasTwoStates (te::AutomatableParameter&);
/** The names a parameter picks from (Sine, Triangle; 1/8, 1/4), its control a menu; none if it counts or measures something. */
juce::StringArray choicesOf (te::AutomatableParameter&);
/** What a parameter does, as its control's tooltip: a stock device's plain-words description, else "<name>." */
juce::String parameterTooltip (te::AutomatableParameter&);
void setPinned (te::AutomatableParameter&, bool pinned);

/** Gives a parameter a value in the caller's undo step (a preset); undoing it brings the old value back, even one never
    touched before. */
void setValue (te::AutomatableParameter&, float value);

/** One move of a parameter from the UI, as one undo step: a drag (begin, set..., end), or a set on its own (a wheel
    move, a double-click reset). Values are normalised 0..1. */
class ParameterGesture
{
public:
    explicit ParameterGesture (te::AutomatableParameter& p) : param (p) {}
    ~ParameterGesture() { if (dragging) end(); }   // its control went away mid-drag

    /** `newStep` false: this drag joins the undo step a gesture on another parameter just began (an EQ handle moves
        frequency and gain as one move). */
    void begin (bool newStep = true);
    void set (float normalised);
    void end();

private:
    te::AutomatableParameter& param;
    const te::AutomatableParameter::Ptr keep { &param };
    bool dragging = false;
    JUCE_DECLARE_NON_COPYABLE (ParameterGesture)
};

/** Bypass and remove, each one undo step (`newStep` false: part of the caller's). */
void setDeviceOn (te::Plugin&, bool on);
void removeDevice (te::Plugin&, bool newStep = true);
} // namespace wwd
