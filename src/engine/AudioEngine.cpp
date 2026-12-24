#include "AudioEngine.h"
#include "Clips.h"
#include "Devices.h"
#include "Preview.h"

namespace wwd
{
//==============================================================================
AppPropertyStorage::AppPropertyStorage (juce::File f)
    : PropertyStorage (appName), folder (std::move (f))
{
    folder.createDirectory();
}

namespace
{
constexpr const char* stopNames[] { "returnToPlayStart", "stayWhereStopped", "returnToStart" };   // by StopBehaviour
}

StopBehaviour AppPropertyStorage::getStopBehaviour()
{
    const auto value = getPropertiesFile().getValue ("stopBehaviour");
    for (int i = 0; i < (int) std::size (stopNames); ++i)
        if (value == stopNames[i])
            return (StopBehaviour) i;
    return StopBehaviour::returnToPlayStart;
}

void AppPropertyStorage::setStopBehaviour (StopBehaviour b)
{
    getPropertiesFile().setValue ("stopBehaviour", stopNames[(int) b]);
}

bool AppPropertyStorage::getComputerKeyboard()              { return getPropertiesFile().getBoolValue ("computerKeyboard", false); }
void AppPropertyStorage::setComputerKeyboard (bool on)      { getPropertiesFile().setValue ("computerKeyboard", on); }
bool AppPropertyStorage::getBoxToNotes()                    { return getPropertiesFile().getBoolValue ("boxToNotes", false); }
void AppPropertyStorage::setBoxToNotes (bool on)            { getPropertiesFile().setValue ("boxToNotes", on); }

int AppPropertyStorage::getLaneTallest()                    { return juce::jlimit (2, 8, getPropertiesFile().getIntValue ("laneTallest", 4)); }
void AppPropertyStorage::setLaneTallest (int times)         { getPropertiesFile().setValue ("laneTallest", times); }

DeviceId AppPropertyStorage::getWantedDevice()
{
    auto& props = getPropertiesFile();
    return { props.getValue ("wantedDeviceType"), props.getValue ("wantedDeviceName") };
}

void AppPropertyStorage::setWantedDevice (const DeviceId& d)
{
    auto& props = getPropertiesFile();
    props.setValue ("wantedDeviceType", d.type);
    props.setValue ("wantedDeviceName", d.name);
}

juce::String AppPropertyStorage::getThemeName()          { return getPropertiesFile().getValue ("theme", "Graphite"); }
void AppPropertyStorage::setThemeName (const juce::String& n) { getPropertiesFile().setValue ("theme", n); }

static float clampUiScale (double s) { return (float) juce::jlimit (0.75, 2.0, s); }
float AppPropertyStorage::getUiScale()                    { return clampUiScale (getPropertiesFile().getDoubleValue ("uiScale", 1.0)); }
void AppPropertyStorage::setUiScale (float s)             { getPropertiesFile().setValue ("uiScale", clampUiScale (s)); }


int AppPropertyStorage::getStripWidth (int fallback)     { return getPropertiesFile().getIntValue ("stripWidth", fallback); }
void AppPropertyStorage::setStripWidth (int w)            { getPropertiesFile().setValue ("stripWidth", w); }

juce::Point<int> AppPropertyStorage::getCellSize (juce::Point<int> fallback)
{
    return { getPropertiesFile().getIntValue ("cellWidth", fallback.x), getPropertiesFile().getIntValue ("cellHeight", fallback.y) };
}
void AppPropertyStorage::setCellSize (juce::Point<int> size)
{
    getPropertiesFile().setValue ("cellWidth", size.x);
    getPropertiesFile().setValue ("cellHeight", size.y);
}

juce::StringArray AppPropertyStorage::getRecentActions()
{
    return juce::StringArray::fromTokens (getPropertiesFile().getValue ("recentActions"), " ", "");
}
void AppPropertyStorage::setRecentActions (const juce::StringArray& ids) { getPropertiesFile().setValue ("recentActions", ids.joinIntoString (" ")); }
juce::String AppPropertyStorage::getPortalState (const juce::String& name) { return getPropertiesFile().getValue ("portal." + name); }
void AppPropertyStorage::setPortalState (const juce::String& name, const juce::String& v) { getPropertiesFile().setValue ("portal." + name, v); }
juce::String AppPropertyStorage::getWindowState()          { return getPropertiesFile().getValue ("windowState"); }
void AppPropertyStorage::setWindowState (const juce::String& s) { getPropertiesFile().setValue ("windowState", s); }

juce::String AppPropertyStorage::getFontChoice()          { return getPropertiesFile().getValue ("font", "theme"); }
void AppPropertyStorage::setFontChoice (const juce::String& f) { getPropertiesFile().setValue ("font", f); }

static const char* browserShownKey (bool forSamples)   { return forSamples ? "browserShownSamples" : "browserShownOther"; }
bool AppPropertyStorage::getBrowserShown (bool forSamples) { return getPropertiesFile().getBoolValue (browserShownKey (forSamples), forSamples); }
void AppPropertyStorage::setBrowserShown (bool forSamples, bool shown) { getPropertiesFile().setValue (browserShownKey (forSamples), shown); }
bool AppPropertyStorage::getPreviewOn()                   { return getPropertiesFile().getBoolValue ("previewOn", true); }
void AppPropertyStorage::setPreviewOn (bool on)           { getPropertiesFile().setValue ("previewOn", on); }
juce::StringArray AppPropertyStorage::getRecentSongs()    { return juce::StringArray::fromLines (getPropertiesFile().getValue ("recentSongs")); }
void AppPropertyStorage::addRecentSong (const juce::File& file)
{
    constexpr int most = 10;   // DRAFT
    auto songs = getRecentSongs();
    songs.removeEmptyStrings();
    songs.removeString (file.getFullPathName());
    songs.insert (0, file.getFullPathName());
    songs.removeRange (most, songs.size());
    getPropertiesFile().setValue ("recentSongs", songs.joinIntoString ("\n"));
}
bool AppPropertyStorage::getKeepWorkspaces()              { return getPropertiesFile().getBoolValue ("keepWorkspaces", true); }
void AppPropertyStorage::setKeepWorkspaces (bool on)      { getPropertiesFile().setValue ("keepWorkspaces", on); }
bool AppPropertyStorage::getPlayheadSnaps()               { return getPropertiesFile().getBoolValue ("playheadSnaps", true); }
void AppPropertyStorage::setPlayheadSnaps (bool on)       { getPropertiesFile().setValue ("playheadSnaps", on); }
PlayFrom AppPropertyStorage::getPlayFrom()                { return (PlayFrom) juce::jlimit (0, 2, getPropertiesFile().getIntValue ("playFrom", 0)); }
void AppPropertyStorage::setPlayFrom (PlayFrom from)      { getPropertiesFile().setValue ("playFrom", (int) from); }
bool AppPropertyStorage::getOfferSampleRate()             { return getPropertiesFile().getBoolValue ("offerSampleRate", true); }
void AppPropertyStorage::setOfferSampleRate (bool on)     { getPropertiesFile().setValue ("offerSampleRate", on); }
bool AppPropertyStorage::getBeatFirstRowAtTop()           { return getPropertiesFile().getBoolValue ("beatFirstRowAtTop", true); }
void AppPropertyStorage::setBeatFirstRowAtTop (bool on)   { getPropertiesFile().setValue ("beatFirstRowAtTop", on); }
bool AppPropertyStorage::getBeatShowNotes()               { return getPropertiesFile().getBoolValue ("beatShowNotes", true); }
void AppPropertyStorage::setBeatShowNotes (bool on)       { getPropertiesFile().setValue ("beatShowNotes", on); }
juce::String AppPropertyStorage::getShortcuts()           { return getPropertiesFile().getValue ("shortcuts"); }
void AppPropertyStorage::setShortcuts (const juce::String& s) { getPropertiesFile().setValue ("shortcuts", s); }
juce::String AppPropertyStorage::getMidiMap()             { return getPropertiesFile().getValue ("midiMap"); }
void AppPropertyStorage::setMidiMap (const juce::String& s) { getPropertiesFile().setValue ("midiMap", s); }
bool AppPropertyStorage::getKnobsWait()                   { return getPropertiesFile().getBoolValue ("knobsWait", true); }
void AppPropertyStorage::setKnobsWait (bool on)           { getPropertiesFile().setValue ("knobsWait", on); }
bool AppPropertyStorage::getPreviewSync()                 { return getPropertiesFile().getBoolValue ("previewSync", true); }
void AppPropertyStorage::setPreviewSync (bool on)         { getPropertiesFile().setValue ("previewSync", on); }
static float clampPreviewGain (double db) { return juce::jlimit (Preview::minGainDb, Preview::maxGainDb, (float) db); }
float AppPropertyStorage::getPreviewGainDb()              { return clampPreviewGain (getPropertiesFile().getDoubleValue ("previewGain", Preview::defaultGainDb)); }
void AppPropertyStorage::setPreviewGainDb (float db)      { getPropertiesFile().setValue ("previewGain", clampPreviewGain (db)); }

//==============================================================================
DeviceId pickDevice (const std::vector<DeviceId>& available)
{
    const auto first = [&] (auto&& matches) -> DeviceId
    {
        auto it = std::find_if (available.begin(), available.end(), matches);
        return it != available.end() ? *it : DeviceId {};
    };

    for (auto d : { first ([] (const DeviceId& d) { return d.type == "ASIO" && (d.name.containsIgnoreCase ("Focusrite")
                                                                                || d.name.containsIgnoreCase ("Steinberg")); }),
                    first ([] (const DeviceId& d) { return d.type == "ASIO"; }),
                    first ([] (const DeviceId& d) { return d.type == "Windows Audio" || d.type == "CoreAudio"; }) })
        if (d.name.isNotEmpty())
            return d;

    return {};
}

DeviceChange classifyDeviceChange (const DeviceId& wanted, bool lost, const DeviceId& fallback,
                                   const DeviceId& requested, bool running, bool wantedListed)
{
    if (requested.name.isEmpty())   // the user picked no device
        return wanted.name.isEmpty() && ! lost ? DeviceChange::none : DeviceChange::chosen;

    if (lost)
    {
        if (requested == wanted)
            return running ? DeviceChange::returned : DeviceChange::none;   // a failed retry isn't news

        // Another running device that isn't our fallback: the user picked it.
        return running && requested != fallback ? DeviceChange::chosen : DeviceChange::none;
    }

    if (requested == wanted)
        return running ? DeviceChange::none : DeviceChange::lost;

    // Something else is selected. If the wanted device is still listed, the user switched; if it
    // vanished, JUCE switched for us because it was unplugged. (No wanted device yet: take what opened.)
    return wantedListed || wanted.name.isEmpty() ? DeviceChange::chosen : DeviceChange::lost;
}

//==============================================================================
namespace
{
/** Plugins are scanned in a child process (this exe again), so a crashing plugin can't take the app down. */
struct AppBehaviour final : te::EngineBehaviour
{
    bool canScanPluginsOutOfProcess() override { return true; }
    te::EditLimits getEditLimits() override    { return editLimits(); }
    bool enableReadAheadForTimeStretchNodes() override { return true; }   // stretching is done ahead, off the audio thread (time-and-pitch.md)
    bool enableExperimentalAutomation() override { return true; }   // per-track Touch, Latch, Write (automation.md 9.2)
    juce::MidiMessageSequence createPlaybackMidiSequence (const te::MidiList& list, te::MidiClip& clip, te::MidiList::TimeBase tb, bool mpe) override
    {
        return playbackSequence (list, clip, tb, mpe);   // docs/systems/clips.md, beat.md
    }
};
} // namespace

TakesOutliveDevice::TakesOutliveDevice (te::Engine& e) : engine (e)
{
    engine.getDeviceManager().deviceManager.addAudioCallback (this);   // after Tracktion's own, so it's told first
}

TakesOutliveDevice::~TakesOutliveDevice() { engine.getDeviceManager().deviceManager.removeAudioCallback (this); }

void TakesOutliveDevice::audioDeviceAboutToStart (juce::AudioIODevice*)
{
    // Now, not later: Tracktion has asked for a message of its own to do its part in.
    if (! juce::MessageManager::getInstance()->isThisTheMessageThread())
    {
        juce::MessageManager::callAsync ([self = juce::WeakReference<TakesOutliveDevice> (this)] { if (self != nullptr) self->audioDeviceAboutToStart (nullptr); });
        return;
    }
    for (auto* transport : te::TransportControl::getAllActiveTransports (engine))
        if (transport->isRecording())
            transport->stop (false, false);
}

void TakesOutliveDevice::audioDeviceIOCallbackWithContext (const float* const*, int, float* const* out, int numOut, int numSamples, const juce::AudioIODeviceCallbackContext&)
{
    for (int i = 0; i < numOut; ++i)   // JUCE adds what each callback leaves here
        if (out[i] != nullptr)
            juce::FloatVectorOperations::clear (out[i], numSamples);
}

AudioEngine::AudioEngine (std::unique_ptr<AppPropertyStorage> s, std::unique_ptr<te::UIBehaviour> ui)
    : storage (*s), engine (std::move (s), std::move (ui), std::make_unique<AppBehaviour>()), wanted (storage.getWantedDevice())
{
    auto& adm = getDeviceManager();
    engine.getDeviceManager().setMidiDeviceScanIntervalSeconds (midiScanSeconds);   // saved as off if the app died mid-take (Recorder)

    if (wanted.name.isEmpty())   // first launch
    {
        setWanted (openFirstWorking (listDevices()));
    }
    else if (! (requestedDevice() == wanted && isRunning()))
    {
        // Tracktion reopened its last device, or JUCE fell back to a default; insist on the chosen one.
        openDevice (wanted);

        if (! isRunning())
            handleLoss();
    }

    registerStockDevices (engine);
    knownDevices = listDevices();
    adm.addChangeListener (this);
    engine.getDeviceManager().addChangeListener (this);   // the input list, rebuilt when the device changes
    configureInputs();

    for (auto* type : adm.getAvailableDeviceTypes())
        type->addListener (this);

    // Delivered asynchronously, once the UI has connected onNotice.
    adm.sendChangeMessage();
}

AudioEngine::~AudioEngine()
{
    auto& adm = getDeviceManager();
    adm.removeChangeListener (this);
    engine.getDeviceManager().removeChangeListener (this);

    for (auto* type : adm.getAvailableDeviceTypes())
        type->removeListener (this);
}

std::vector<DeviceId> AudioEngine::listDevices()
{
    std::vector<DeviceId> devices;

    for (auto* type : getDeviceManager().getAvailableDeviceTypes())
    {
        auto names = type->getDeviceNames (false);
        names.move (juce::jmax (0, type->getDefaultDeviceIndex (false)), 0);

        for (auto& name : names)
            devices.push_back ({ type->getTypeName(), name });
    }

    return devices;
}

bool AudioEngine::isListed (const DeviceId& d)
{
    for (auto* type : getDeviceManager().getAvailableDeviceTypes())
        if (type->getTypeName() == d.type)
            return type->getDeviceNames (false).contains (d.name);

    return false;
}

DeviceId AudioEngine::requestedDevice()
{
    auto& adm = getDeviceManager();
    return { adm.getCurrentAudioDeviceType(), adm.getAudioDeviceSetup().outputDeviceName };
}

bool AudioEngine::isRunning()
{
    auto* device = getDeviceManager().getCurrentAudioDevice();
    return device != nullptr && device->isOpen();
}

void AudioEngine::openDevice (const DeviceId& d)
{
    auto& adm = getDeviceManager();
    adm.setCurrentAudioDeviceType (d.type, true);

    auto setup = adm.getAudioDeviceSetup();
    setup.outputDeviceName = d.name;

    // Drivers like ASIO open input and output as one device.
    if (auto* type = adm.getCurrentDeviceTypeObject(); type != nullptr && ! type->hasSeparateInputsAndOutputs())
        setup.inputDeviceName = d.name;

    adm.setAudioDeviceSetup (setup, true);
}

DeviceId AudioEngine::openFirstWorking (std::vector<DeviceId> candidates)
{
    for (;;)
    {
        auto pick = pickDevice (candidates);

        if (pick.name.isEmpty())
        {
            getDeviceManager().closeAudioDevice();
            return {};
        }

        openDevice (pick);

        if (isRunning())
            return pick;

        std::erase (candidates, pick);
    }
}

void AudioEngine::setWanted (const DeviceId& d)
{
    wanted = d;
    lost = false;
    fallback = {};
    storage.setWantedDevice (d);
}

void AudioEngine::handleLoss()
{
    te::TransportControl::stopAllTransports (engine, false, false);

    auto others = listDevices();
    std::erase (others, wanted);
    lost = true;
    fallback = openFirstWorking (others);

    pendingNotice = wanted.name + " disconnected; "
                    + (fallback.name.isNotEmpty() ? "using " + fallback.name : juce::String ("no audio device available"));
}

void AudioEngine::configureInputs()
{
    // Each call changes only what differs, so the change broadcasts it causes end here.
    auto& dm = engine.getDeviceManager();
    const juce::String mask ("%projectdir%/assets/%track%");

    // Splitting a pair rebuilds the device list on the spot, so fetch devices again after each change.
    for (int i = 0; i < dm.getNumWaveInDevices(); ++i)
        if (auto* input = dm.getWaveInDevice (i); input != nullptr && input->isStereoPair())
            input->setStereoPair (false);

    for (int i = 0; i < dm.getNumWaveInDevices(); ++i)
    {
        if (auto* input = dm.getWaveInDevice (i))
        {
            input->setEnabled (true);
            if (input->getFilenameMask() != mask)
                input->setFilenameMask (mask);
            if (input->getMonitorMode() == te::InputDevice::MonitorMode::automatic)
                input->setMonitorMode (te::InputDevice::MonitorMode::off);
        }
    }

    // The computer keyboard's own MIDI input, so a machine with no controller (a laptop) can still play and record.
    if (computerKeyboardInput() == nullptr)
        [[maybe_unused]] const auto made = dm.createVirtualMidiDevice (computerKeyboardName);

    // MIDI inputs: all enabled, with automatic monitoring (an armed MIDI track plays from the keys; I forces it on).
    // Each take makes its own clip rather than merging into one underneath, so it overwrites like audio does.
    for (auto& midi : dm.getMidiInDevices())
    {
        if (midi == nullptr)
            continue;
        if (! midi->isEnabled())
            midi->setEnabled (true);
        if (midi->getMonitorMode() == te::InputDevice::MonitorMode::off)
            midi->setMonitorMode (te::InputDevice::MonitorMode::automatic);
        midi->mergeRecordings = false;
    }

    dm.dispatchPendingUpdates();   // apply the changes now, before a song looks at the inputs
}

te::MidiInputDevice* AudioEngine::computerKeyboardInput()
{
    for (auto& midi : engine.getDeviceManager().getMidiInDevices())
        if (midi != nullptr && midi->getName() == computerKeyboardName)
            return midi.get();
    return nullptr;
}

void AudioEngine::changeListenerCallback (juce::ChangeBroadcaster* source)
{
    if (source == &engine.getDeviceManager())
    {
        configureInputs();
        return;
    }

    const auto requested = requestedDevice();

    switch (classifyDeviceChange (wanted, lost, fallback, requested, isRunning(), isListed (wanted)))
    {
        case DeviceChange::none:        break;
        case DeviceChange::chosen:      setWanted (requested); break;
        case DeviceChange::lost:        handleLoss(); break;
        case DeviceChange::returned:    setWanted (wanted); pendingNotice = wanted.name + " reconnected"; break;
    }

    if (pendingNotice.isNotEmpty() && onNotice != nullptr)
    {
        onNotice (pendingNotice);
        pendingNotice.clear();
    }
}

void AudioEngine::audioDeviceListChanged()
{
    // Retry only when hardware really came or went: a failing driver's own reset requests
    // also land here, and retrying on those would interrupt the fallback every time.
    auto devices = listDevices();

    if (lost && devices != knownDevices)
        startTimer (1000);   // give a freshly plugged-in interface's driver a moment

    knownDevices = std::move (devices);
}

void AudioEngine::timerCallback()
{
    stopTimer();
    openDevice (wanted);

    if (isRunning())
        return;

    if (fallback.name.isNotEmpty())
        openDevice (fallback);
    else
        getDeviceManager().closeAudioDevice();
}
} // namespace wwd
