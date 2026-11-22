#pragma once

#include <tracktion_engine/tracktion_engine.h>

namespace wwd
{
namespace te = tracktion;

enum class StopBehaviour
{
    returnToPlayStart,   // DRAFT default
    stayWhereStopped
};

/** An output device as JUCE names it: driver type ("ASIO", "Windows Audio", ...) and device name. */
struct DeviceId
{
    juce::String type, name;
    bool operator== (const DeviceId&) const = default;
};

/** App-wide settings in Settings.xml. Tracktion's DeviceManager keeps the device setup here;
    our own preferences sit beside it. */
class AppPropertyStorage final : public te::PropertyStorage
{
public:
    static constexpr const char* appName = "WorldsWorstDAW";

    /** Defaults to %APPDATA%\WorldsWorstDAW. Tests pass a temporary folder. */
    explicit AppPropertyStorage (juce::File folder = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                                                         .getChildFile (appName));

    juce::File getAppPrefsFolder() override             { return folder; }
    juce::String getApplicationVersion() override       { return JUCE_APPLICATION_VERSION_STRING; }
    void flushSettingsToDisk() override                 { getPropertiesFile().saveIfNeeded(); }

    StopBehaviour getStopBehaviour();
    void setStopBehaviour (StopBehaviour);

    /** The device the user chose. Kept apart from Tracktion's saved setup, which follows whatever
        device is open, so quitting while on a fallback doesn't forget the interface. */
    DeviceId getWantedDevice();
    void setWantedDevice (const DeviceId&);

    /** Appearance (see docs/systems/theme.md). The theme is a display name, default "Graphite". */
    juce::String getThemeName();
    void setThemeName (const juce::String&);

    /** The app's UI scale on top of Windows scaling, clamped to 0.75-2.0. Default 1.0. */
    float getUiScale();
    void setUiScale (float);

    /** "theme" (use the theme's ui font) or a font family name. */
    juce::String getFontChoice();
    void setFontChoice (const juce::String&);

private:
    juce::File folder;
};

/** The first-launch preference order: a Focusrite or Steinberg ASIO driver, then any ASIO driver,
    then the Windows Audio default output. `available` lists each type's default device first.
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

/** The song settings for now: an in-memory Edit at 120 BPM, 4/4, metronome on at 70%.
    Not saved until project save/load (roadmap 2.2). */
std::unique_ptr<te::Edit> createSong (te::Engine&);

/** Owns the Tracktion Engine and the song's Edit and keeps an audio device open: picks one on first launch,
    falls back when the device is lost, and switches back when it returns. */
class AudioEngine final : private juce::ChangeListener,
                          private juce::AudioIODeviceType::Listener,
                          private juce::Timer
{
public:
    explicit AudioEngine (std::unique_ptr<AppPropertyStorage>);
    ~AudioEngine() override;

    te::Engine& getEngine()                         { return engine; }
    AppPropertyStorage& getStorage()                { return storage; }
    juce::AudioDeviceManager& getDeviceManager()    { return engine.getDeviceManager().deviceManager; }
    te::Edit& getEdit()                             { return *edit; }

    /** Called on the message thread with a short, non-blocking message for the user. */
    std::function<void (const juce::String&)> onNotice;

private:
    AppPropertyStorage& storage;   // owned by the engine
    te::Engine engine;
    DeviceId wanted, fallback;
    bool lost = false;
    std::vector<DeviceId> knownDevices;   // retry the wanted device only when this list changes
    juce::String pendingNotice;           // sent after the next broadcast, once the UI is connected
    std::unique_ptr<te::Edit> edit;       // after `engine`, so it's destroyed first

    std::vector<DeviceId> listDevices();
    bool isListed (const DeviceId&);
    DeviceId requestedDevice();
    bool isRunning();
    void openDevice (const DeviceId&);
    DeviceId openFirstWorking (std::vector<DeviceId> candidates);
    void setWanted (const DeviceId&);
    void handleLoss();

    void changeListenerCallback (juce::ChangeBroadcaster*) override;   // AudioDeviceManager changed
    void audioDeviceListChanged() override;                            // hardware plugged or unplugged
    void timerCallback() override;                                     // retry the wanted device

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioEngine)
};
} // namespace wwd
