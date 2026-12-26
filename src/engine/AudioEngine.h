#pragma once

#include "Settings.h"

namespace wwd
{
/** What the computer keyboard's MIDI input is called (docs/systems/computer-keyboard.md). */
constexpr const char* computerKeyboardName = "Computer keyboard";

/** How often new and unplugged MIDI devices are looked for. Not while recording: finding one makes Tracktion rebuild its
    inputs, which throws the take away (Recorder). */
constexpr int midiScanSeconds = 4;

/** The first-launch preference order: a Focusrite or Steinberg ASIO driver, then any ASIO driver,
    then the system's default output (Windows Audio, or CoreAudio on macOS). `available` lists each type's default device first.
    Returns an empty DeviceId if nothing fits. */
DeviceId pickDevice (const std::vector<DeviceId>& available);

enum class DeviceChange
{
    none,       // nothing to do
    chosen,     // the user picked another device (or none)
    lost,       // the wanted device went away
    returned    // the wanted device is running again after a loss
};

/** Decides what a device change broadcast means.
    wanted:       the device the user chose.
    lost:         whether `wanted` has been lost (we're on `fallback`, or on nothing if none would open).
    fallback:     the device we switched to after the loss (empty if none opened).
    requested:    the device the AudioDeviceManager is set to now.
    running:      whether `requested` is actually open.
    wantedListed: whether its driver type still lists `wanted`. (ASIO drivers stay listed when unplugged.) */
DeviceChange classifyDeviceChange (const DeviceId& wanted, bool lost, const DeviceId& fallback,
                                   const DeviceId& requested, bool running, bool wantedListed);

/** Owns the Tracktion Engine and keeps an audio device open: picks one on first launch,
    falls back when the device is lost, and switches back when it returns. */
/** Ends a recording, keeping its takes, as an audio device starts: another one after an unplug, or the same with other
    settings. Tracktion then makes its inputs again, and would delete whatever they were recording. */
class TakesOutliveDevice final : private juce::AudioIODeviceCallback
{
public:
    explicit TakesOutliveDevice (te::Engine&);
    ~TakesOutliveDevice() override;

private:
    te::Engine& engine;
    void audioDeviceAboutToStart (juce::AudioIODevice*) override;
    void audioDeviceStopped() override {}
    void audioDeviceIOCallbackWithContext (const float* const*, int, float* const* out, int numOut, int numSamples, const juce::AudioIODeviceCallbackContext&) override;
    JUCE_DECLARE_WEAK_REFERENCEABLE (TakesOutliveDevice)
    JUCE_DECLARE_NON_COPYABLE (TakesOutliveDevice)
};

class AudioEngine final : private juce::ChangeListener,
                          private juce::AudioIODeviceType::Listener,
                          private juce::Timer
{
public:
    /** `ui` is the app's UI hooks for Tracktion (plugin windows, the open song). Without `hardware` it opens no audio
        or MIDI device, so a run that only checks the app never takes one from a copy that's in use. */
    AudioEngine (std::unique_ptr<AppPropertyStorage>, std::unique_ptr<te::UIBehaviour> ui, bool hardware = true);
    ~AudioEngine() override;

    te::Engine& getEngine()                         { return engine; }
    AppPropertyStorage& getStorage()                { return storage; }
    juce::AudioDeviceManager& getDeviceManager()    { return engine.getDeviceManager().deviceManager; }

    /** Makes every audio input mono and enabled, recording into the open song's assets/ folder, with monitoring off
        until a track's I is on. Runs again whenever the input list changes; call it before opening a song so the
        song sees the inputs. */
    void configureInputs();
    /** The "Computer keyboard" MIDI input (always listed; only the app's key listener plays into it), or null before it's made. */
    te::MidiInputDevice* computerKeyboardInput();

    /** Called on the message thread with a short, non-blocking message for the user. */
    std::function<void (const juce::String&)> onNotice;

private:
    AppPropertyStorage& storage;   // owned by the engine
    te::Engine engine;
    TakesOutliveDevice takesOutliveDevice { engine };
    DeviceId wanted, fallback;
    bool lost = false, goingBack = false;   // goingBack: what the timer is for
    juce::String workedType;              // the setup that last ran, to go back to when another won't open
    juce::AudioDeviceManager::AudioDeviceSetup worked;
    std::vector<DeviceId> knownDevices;   // retry the wanted device only when this list changes
    juce::String pendingNotice;           // sent after the next broadcast, once the UI is connected

    std::vector<DeviceId> listDevices();
    bool isListed (const DeviceId&);
    DeviceId requestedDevice();
    bool isRunning();
    void openDevice (const DeviceId&);
    DeviceId openFirstWorking (std::vector<DeviceId> candidates);
    void setWanted (const DeviceId&);
    void handleLoss();
    bool canGoBack();
    void goBack();
    void sendNotice();

    void changeListenerCallback (juce::ChangeBroadcaster*) override;   // AudioDeviceManager or input list changed
    void audioDeviceListChanged() override;                            // hardware plugged or unplugged
    void timerCallback() override;                                     // retry the wanted device, or go back to what worked

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioEngine)
};
} // namespace wwd
