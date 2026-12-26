#include "AudioEngine.h"
#include "CellRecorder.h"
#include "Clips.h"
#include "Devices.h"

namespace wwd
{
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
    explicit AppBehaviour (bool h) : hardware (h) {}
    const bool hardware;
    bool autoInitialiseDeviceManager() override { return hardware; }
    bool addSystemAudioIODeviceTypes() override { return hardware; }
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
        if (isAnythingRecording (transport->edit))
            transport->stop (false, false);
}

void TakesOutliveDevice::audioDeviceIOCallbackWithContext (const float* const*, int, float* const* out, int numOut, int numSamples, const juce::AudioIODeviceCallbackContext&)
{
    for (int i = 0; i < numOut; ++i)   // JUCE adds what each callback leaves here
        if (out[i] != nullptr)
            juce::FloatVectorOperations::clear (out[i], numSamples);
}

AudioEngine::AudioEngine (std::unique_ptr<AppPropertyStorage> s, std::unique_ptr<te::UIBehaviour> ui, bool hardware)
    : storage (*s), engine (std::move (s), std::move (ui), std::make_unique<AppBehaviour> (hardware)), wanted (storage.getWantedDevice())
{
    auto& adm = getDeviceManager();
    if (! hardware)
        engine.getDeviceManager().getHostedAudioDeviceInterface();   // while there is one, Tracktion leaves the machine's MIDI ports alone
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
    stopTimer();   // there's nothing to go back to
    goingBack = false;
    te::TransportControl::stopAllTransports (engine, false, false);

    auto others = listDevices();
    std::erase (others, wanted);
    lost = true;
    fallback = openFirstWorking (others);

    pendingNotice = wanted.name + " disconnected; "
                    + (fallback.name.isNotEmpty() ? "using " + fallback.name : juce::String ("no audio device available"));
}

/** Whether what's set doesn't run because it wouldn't open (or JUCE is restarting it), not because it was unplugged. */
bool AudioEngine::canGoBack()
{
    auto& adm = getDeviceManager();
    // JUCE forgets both names when a device won't open, as if none had been chosen. What was chosen is in its settings.
    if (const auto chosen = adm.createStateXml(); chosen != nullptr && chosen->getStringAttribute ("audioOutputDeviceName").isEmpty())
        return false;
    for (auto* type : adm.getAvailableDeviceTypes())
        if (type->getTypeName() == workedType)
            return isListed ({ workedType, worked.outputDeviceName })
                   && (type->hasSeparateInputsAndOutputs() || requestedDevice() != DeviceId { workedType, worked.outputDeviceName });   // an unplugged ASIO device stays listed
    return false;
}

void AudioEngine::goBack()
{
    if (isRunning() || ! canGoBack())
        return;   // it was only restarting, or something else has been chosen since

    auto& adm = getDeviceManager();
    auto setup = worked;
    adm.closeAudioDevice();
    adm.setCurrentAudioDeviceType (workedType, true);
    auto* type = adm.getCurrentDeviceTypeObject();
    const auto inputGone = type != nullptr && setup.inputDeviceName.isNotEmpty() && ! type->getDeviceNames (true).contains (setup.inputDeviceName);
    if (inputGone)
        setup.inputDeviceName = type->getDeviceNames (true)[type->getDefaultDeviceIndex (true)];
    adm.setAudioDeviceSetup (setup, true);

    if (! isRunning())
    {
        if (! lost)
            handleLoss();
        return;
    }
    pendingNotice = inputGone ? worked.inputDeviceName + " disconnected; recording from " + (setup.inputDeviceName.isNotEmpty() ? setup.inputDeviceName : juce::String ("nothing"))
                              : "Those devices wouldn't open together. Still on " + setup.outputDeviceName
                                    + (setup.inputDeviceName.isNotEmpty() && setup.inputDeviceName != setup.outputDeviceName ? " and " + setup.inputDeviceName : juce::String());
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
    if (isRunning())
    {
        workedType = requested.type;
        worked = getDeviceManager().getAudioDeviceSetup();
    }
    else if (canGoBack() && (! lost || requested.name.isEmpty()))   // while lost, a pick that wouldn't open; a failed retry keeps its name
    {
        goingBack = true;
        if (! isTimerRunning())
            startTimer (500);   // JUCE restarts a device that changed by itself, closed for a moment
        return;
    }

    switch (classifyDeviceChange (wanted, lost, fallback, requested, isRunning(), isListed (wanted)))
    {
        case DeviceChange::none:        break;
        case DeviceChange::chosen:      setWanted (requested); break;
        case DeviceChange::lost:        handleLoss(); break;
        case DeviceChange::returned:    setWanted (wanted); pendingNotice = wanted.name + " reconnected"; break;
    }

    sendNotice();
}

void AudioEngine::sendNotice()
{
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
    if (std::exchange (goingBack, false))
    {
        goBack();
        return sendNotice();
    }
    openDevice (wanted);

    if (isRunning())
        return;

    if (fallback.name.isNotEmpty())
        openDevice (fallback);
    else
        getDeviceManager().closeAudioDevice();
}
} // namespace wwd
