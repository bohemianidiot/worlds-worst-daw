#pragma once

#include <tracktion_engine/tracktion_engine.h>

namespace wwd
{
namespace te = tracktion;

enum class PlayFrom { playhead, beat, bar };   // exactly at it, or on the beat or bar line before it

enum class StopBehaviour
{
    returnToPlayStart,   // DRAFT default
    stayWhereStopped,
    returnToStart        // Stop always goes to the song's start (Stephen's playtest of 9.0c)
};

/** What the computer keyboard's MIDI input is called (docs/systems/computer-keyboard.md). */
constexpr const char* computerKeyboardName = "Computer keyboard";

/** An output device as JUCE names it: driver type ("ASIO", "Windows Audio", ...) and device name. */
struct DeviceId
{
    juce::String type, name;
    bool operator== (const DeviceId&) const = default;
};

/** App-wide settings in Settings.xml. Tracktion's DeviceManager keeps the device setup here;
    our own preferences sit beside it. */
/** How often new and unplugged MIDI devices are looked for. Not while recording: finding one makes Tracktion rebuild its
    inputs, which throws the take away (Recorder). */
constexpr int midiScanSeconds = 4;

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

    /** The Notes panel's selection box (midi-tools.md 9.9 h): out to the grid (default) or to the notes' own edges. */
    bool getBoxToNotes();
    void setBoxToNotes (bool);

    /** The computer keyboard played as a MIDI keyboard (docs/systems/computer-keyboard.md); off until switched on. */
    bool getComputerKeyboard();
    void setComputerKeyboard (bool);

    /** The tallest a Notes panel lane can be, in times the theme's lane height (2, 3, 4, 6 or 8; default 4). */
    int getLaneTallest();
    void setLaneTallest (int);

    /** The mixer's strip width in logical px, set by its zoom bar; `fallback` (the theme's width) until it's moved. */
    int getStripWidth (int fallback);
    void setStripWidth (int);

    /** The Session grid's cells, in logical px; `fallback` (the theme's) until a column or a scene is dragged. */
    juce::Point<int> getCellSize (juce::Point<int> fallback);
    void setCellSize (juce::Point<int>);

    /** "theme" (use the theme's ui font) or a font family name. */
    juce::String getFontChoice();
    void setFontChoice (const juce::String&);

    /** The sample browser (see docs/systems/browser.md): shown or hidden for sample work (default shown) and for
        everything else (default hidden), and the preview switch and level. */
    bool getBrowserShown (bool forSamples);
    void setBrowserShown (bool forSamples, bool);
    bool getPreviewOn();
    void setPreviewOn (bool);
    /** Whether a dropped sound at another sample rate than the interface's offers to switch (default on). */
    /** The songs opened or saved last, newest first (File > Open recent). */
    juce::StringArray getRecentSongs();
    void addRecentSong (const juce::File&);
    /** Whether the workspace tabs open as they were left, or as their presets have them. */
    bool getKeepWorkspaces();
    void setKeepWorkspaces (bool);
    /** Whether a click that places the playhead puts it on the grid (Alt: anywhere), and where Play starts from. */
    bool getPlayheadSnaps();
    void setPlayheadSnaps (bool);
    PlayFrom getPlayFrom();
    void setPlayFrom (PlayFrom);
    bool getOfferSampleRate();
    void setOfferSampleRate (bool);
    bool getBeatFirstRowAtTop();   // default on: rows run as a channel rack does; off: as the piano roll
    void setBeatFirstRowAtTop (bool);
    bool getBeatShowNotes();       // default on
    void setBeatShowNotes (bool);
    juce::String getShortcuts();   // Shortcuts::toText: what the user changed
    void setShortcuts (const juce::String&);
    juce::String getMidiMap();     // MidiMap::toText
    void setMidiMap (const juce::String&);
    bool getKnobsWait();           // default on (MidiMap::waits)
    void setKnobsWait (bool);
    bool getPreviewSync();      // default on
    void setPreviewSync (bool);
    float getPreviewGainDb();   // within Preview's range, Preview::defaultGainDb until set
    void setPreviewGainDb (float);

    /** The main window's size, place and maximised state when the app last closed, as JUCE's window-state string;
        empty until the app has closed once (it then opens maximised). */
    juce::String getWindowState();
    void setWindowState (const juce::String&);

    /** A Properties panel's layout, presets and slider ranges (properties-portal.md: yours, the same in every song), by
        name under the panel's key, e.g. "notes.order". Empty until set. */
    juce::String getPortalState (const juce::String& name);
    void setPortalState (const juce::String& name, const juce::String&);

    /** The command palette's recently run actions, by id, most recent first (actions.md). */
    juce::StringArray getRecentActions();
    void setRecentActions (const juce::StringArray&);

private:
    juce::File folder;
};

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
    /** `ui` is the app's UI hooks for Tracktion (plugin windows, the open song). */
    AudioEngine (std::unique_ptr<AppPropertyStorage>, std::unique_ptr<te::UIBehaviour> ui);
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
    bool lost = false;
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

    void changeListenerCallback (juce::ChangeBroadcaster*) override;   // AudioDeviceManager or input list changed
    void audioDeviceListChanged() override;                            // hardware plugged or unplugged
    void timerCallback() override;                                     // retry the wanted device

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioEngine)
};
} // namespace wwd
