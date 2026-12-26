#include "engine/AppSettings.h"
#include "engine/AudioEngine.h"
#include "TestEngine.h"
#include "platform/Platform.h"

#include <set>
#include <thread>

#if JUCE_MAC
 #include <CoreAudio/CoreAudio.h>
#endif

void pumpMessages (int milliseconds);

namespace
{
using wwd::DeviceChange;
using wwd::DeviceId;

const DeviceId scarlett { "ASIO", "Focusrite USB ASIO" };
const DeviceId ur44c { "ASIO", "Yamaha Steinberg USB ASIO" };
const DeviceId otherAsio { "ASIO", "ASIO4ALL v2" };
const DeviceId realtek { "Windows Audio", "Speakers (Realtek(R) Audio)" };
const DeviceId monitor { "Windows Audio", "LG Monitor (NVIDIA High Definition Audio)" };

class DevicePreferenceTest final : public juce::UnitTest
{
public:
    DevicePreferenceTest() : UnitTest ("Audio engine: device preference", "WorldsWorstDAW") {}

    void runTest() override
    {
        beginTest ("Scarlett ASIO beats Windows Audio");
        expect (wwd::pickDevice ({ realtek, scarlett }) == scarlett);

        beginTest ("UR44C ASIO is picked");
        expect (wwd::pickDevice ({ otherAsio, ur44c }) == ur44c);

        beginTest ("Unknown ASIO beats Windows Audio");
        expect (wwd::pickDevice ({ realtek, otherAsio }) == otherAsio);

        beginTest ("Windows Audio only: the default output (listed first)");
        expect (wwd::pickDevice ({ realtek, monitor }) == realtek);

        beginTest ("Nothing available");
        expect (wwd::pickDevice ({}) == DeviceId {});
        expect (wwd::pickDevice ({ { "DirectSound", "Primary Sound Driver" } }) == DeviceId {});
    }
};

class DeviceChangeTest final : public juce::UnitTest
{
public:
    DeviceChangeTest() : UnitTest ("Audio engine: device loss and return", "WorldsWorstDAW") {}

    void runTest() override
    {
        const auto classify = wwd::classifyDeviceChange;
        const bool lost = true, notLost = false;

        beginTest ("Wanted device running: nothing to do");
        expect (classify (scarlett, notLost, {}, scarlett, true, true) == DeviceChange::none);

        beginTest ("ASIO device stops running but stays listed: lost");
        expect (classify (scarlett, notLost, {}, scarlett, false, true) == DeviceChange::lost);

        beginTest ("Windows Audio device vanishes and JUCE opens another: lost");
        expect (classify (monitor, notLost, {}, realtek, true, false) == DeviceChange::lost);

        beginTest ("User picks another device in Audio Settings: chosen");
        expect (classify (scarlett, notLost, {}, realtek, true, true) == DeviceChange::chosen);

        beginTest ("User picks no device: chosen");
        expect (classify (scarlett, notLost, {}, {}, false, true) == DeviceChange::chosen);
        expect (classify (scarlett, lost, realtek, {}, false, true) == DeviceChange::chosen);

        beginTest ("On the fallback: nothing to do");
        expect (classify (scarlett, lost, realtek, realtek, true, true) == DeviceChange::none);

        beginTest ("A failed retry of the wanted device is not a new loss");
        expect (classify (scarlett, lost, realtek, scarlett, false, true) == DeviceChange::none);

        beginTest ("Wanted device running again: returned");
        expect (classify (scarlett, lost, realtek, scarlett, true, true) == DeviceChange::returned);

        beginTest ("User picks a third device while on the fallback: chosen");
        expect (classify (scarlett, lost, realtek, monitor, true, true) == DeviceChange::chosen);

        beginTest ("Lost with no fallback open: wait, don't loop");
        expect (classify (monitor, lost, {}, realtek, false, false) == DeviceChange::none);
        expect (classify (scarlett, lost, {}, scarlett, false, true) == DeviceChange::none);

        beginTest ("Lost with no fallback, then the wanted device returns");
        expect (classify (scarlett, lost, {}, scarlett, true, true) == DeviceChange::returned);

        beginTest ("No device wanted yet: whatever opens is chosen");
        expect (classify ({}, notLost, {}, realtek, true, false) == DeviceChange::chosen);
        expect (classify ({}, notLost, {}, {}, false, false) == DeviceChange::none);
    }
};

class SettingsRoundTripTest final : public juce::UnitTest
{
public:
    SettingsRoundTripTest() : UnitTest ("Audio engine: settings round trip", "WorldsWorstDAW") {}

    void runTest() override
    {
        const auto folder = wwd::test::scratchFolder ("settings-test");

        for (auto behaviour : { wwd::StopBehaviour::stayWhereStopped, wwd::StopBehaviour::returnToPlayStart })
        {
            beginTest ("Stop behaviour and wanted device survive a restart");
            {
                wwd::AppPropertyStorage storage (folder);
                storage.set (wwd::settings::stopBehaviour, behaviour);
                storage.setWantedDevice (scarlett);
                storage.flushSettingsToDisk();
            }

            wwd::AppPropertyStorage reloaded (folder);
            expect (reloaded.get (wwd::settings::stopBehaviour) == behaviour);
            expect (reloaded.getWantedDevice() == scarlett);
        }

        beginTest ("Open recent: the last ten songs, newest first, one of each, kept across a restart");
        {
            const auto at = [&] (int n) { return folder.getChildFile ("Song " + juce::String (n) + ".wwdsong"); };
            {
                wwd::AppPropertyStorage storage (folder);
                for (int i = 0; i < 12; ++i)
                    storage.addRecentSong (at (i));
                storage.addRecentSong (at (5));
                storage.flushSettingsToDisk();
            }
            const auto songs = wwd::AppPropertyStorage (folder).getRecentSongs();
            expectEquals (songs.size(), 10);
            expectEquals (songs[0], at (5).getFullPathName());
            expectEquals (songs[1], at (11).getFullPathName());
            expectEquals ((int) std::count (songs.begin(), songs.end(), at (5).getFullPathName()), 1);
            expect (! songs.contains (at (1).getFullPathName()), "the oldest dropped off");
        }

        expect (folder.deleteRecursively());
    }
};

/** Speakers, a microphone that opens beside them, and a headset whose microphone has no sample rate in common with them. */
struct PretendDevices final : juce::AudioIODeviceType
{
    struct Device final : juce::AudioIODevice
    {
        Device (const juce::String& name, bool sharesRate) : AudioIODevice (name, "Pretend"), shares (sharesRate) {}
        juce::StringArray getOutputChannelNames() override { return { "L", "R" }; }
        juce::StringArray getInputChannelNames() override { return { "Mic" }; }
        juce::Array<double> getAvailableSampleRates() override { return shares ? juce::Array<double> { 48000.0 } : juce::Array<double>(); }
        juce::Array<int> getAvailableBufferSizes() override { return { 512 }; }
        int getDefaultBufferSize() override { return 512; }
        juce::String open (const juce::BigInteger& in, const juce::BigInteger& out, double, int) override { ins = in; outs = out; opened = true; return {}; }
        void close() override { opened = false; }
        bool isOpen() override { return opened; }
        void start (juce::AudioIODeviceCallback* c) override { callback = c; if (c != nullptr) c->audioDeviceAboutToStart (this); }
        void stop() override { if (auto* c = std::exchange (callback, nullptr)) c->audioDeviceStopped(); }
        bool isPlaying() override { return callback != nullptr; }
        juce::String getLastError() override { return shares ? juce::String() : juce::String ("no common sample rate"); }
        int getCurrentBufferSizeSamples() override { return 512; }
        double getCurrentSampleRate() override { return 48000.0; }
        int getCurrentBitDepth() override { return 24; }
        juce::BigInteger getActiveOutputChannels() const override { return outs; }
        juce::BigInteger getActiveInputChannels() const override { return ins; }
        int getOutputLatencyInSamples() override { return 0; }
        int getInputLatencyInSamples() override { return 0; }

        const bool shares;
        bool opened = false;
        juce::BigInteger ins, outs;
        juce::AudioIODeviceCallback* callback = nullptr;
    };

    PretendDevices() : AudioIODeviceType ("Pretend") {}
    void scanForDevices() override {}
    juce::StringArray getDeviceNames (bool inputs) const override { return inputs ? microphones : juce::StringArray { "Speakers", "Headset" }; }
    int getDefaultDeviceIndex (bool) const override { return 0; }
    int getIndexOfDevice (juce::AudioIODevice*, bool) const override { return 0; }
    bool hasSeparateInputsAndOutputs() const override { return true; }
    juce::AudioIODevice* createDevice (const juce::String& out, const juce::String& in) override { return new Device (out, in != "Headset" || out == "Headset"); }

    juce::StringArray microphones { "Microphone", "Headset" };
};

class DevicesThatWontOpenTest final : public juce::UnitTest
{
public:
    DevicesThatWontOpenTest() : UnitTest ("Audio engine: devices that won't open, and changes to one", "WorldsWorstDAW") {}

    void runTest() override
    {
        const auto folder = wwd::test::scratchFolder ("devices-test");
        {
            wwd::AudioEngine audio (std::make_unique<wwd::AppPropertyStorage> (folder), nullptr, false);
            auto& adm = audio.getDeviceManager();
            auto pretend = std::make_unique<PretendDevices>();
            auto& devices = *pretend;
            adm.addAudioDeviceType (std::move (pretend));
            juce::String notice;
            audio.onNotice = [&] (const juce::String& n) { notice = n; };
            const auto running = [&] { auto* d = adm.getCurrentAudioDevice(); return d != nullptr && d->isOpen(); };
            const auto set = [&] (const char* out, const char* in)
            {
                auto setup = adm.getAudioDeviceSetup();
                setup.outputDeviceName = out;
                setup.inputDeviceName = in;
                const auto error = adm.setAudioDeviceSetup (setup, true);
                pumpMessages (900);
                return error;
            };

            beginTest ("An input that has no sample rate in common with the output: stays on the devices that worked, and says so");
            adm.setCurrentAudioDeviceType ("Pretend", true);
            expect (set ("Speakers", "Microphone").isEmpty() && running());
            notice.clear();
            expect (set ("Speakers", "Headset").isNotEmpty());
            expect (running());
            expectEquals (adm.getAudioDeviceSetup().outputDeviceName, juce::String ("Speakers"));
            expectEquals (adm.getAudioDeviceSetup().inputDeviceName, juce::String ("Microphone"));
            expectEquals (notice, juce::String ("Those devices wouldn't open together. Still on Speakers and Microphone"));

            beginTest ("One that opens is used, with nothing said");
            notice.clear();
            expect (set ("Headset", "Headset").isEmpty() && running());
            expectEquals (adm.getAudioDeviceSetup().inputDeviceName, juce::String ("Headset"));
            expect (notice.isEmpty(), notice);

            beginTest ("No device at all is a choice too");
            expect (set ("", "").isEmpty());
            expect (! running());
            expect (notice.isEmpty(), notice);

            beginTest ("The input is unplugged: the same output goes on, with the usual input");
            expect (set ("Speakers", "Microphone").isEmpty());
            devices.microphones = { "Built-in" };
            adm.closeAudioDevice();
            adm.sendChangeMessage();
            pumpMessages (900);
            expect (running());
            expectEquals (adm.getAudioDeviceSetup().outputDeviceName, juce::String ("Speakers"));
            expectEquals (notice, juce::String ("Microphone disconnected; recording from Built-in"));
        }
        folder.deleteRecursively();

       #if JUCE_MAC
        beginTest ("A change to a device reaches JUCE on the message thread only, and never a listener that has gone");
        {
            // Calls the functions JUCE's devices call: the build gives them our names (DeviceChanges_mac.mm).
            struct Device { int heard = 0; };
            static std::set<void*> alive;
            static int wrongThread, gone;
            alive.clear();
            wrongThread = gone = 0;
            const AudioObjectPropertyListenerProc heard = [] (AudioObjectID, UInt32, const AudioObjectPropertyAddress*, void* client) -> OSStatus
            {
                if (! juce::MessageManager::getInstance()->isThisTheMessageThread())
                    ++wrongThread;
                else if (alive.contains (client))
                    ++static_cast<Device*> (client)->heard;
                else
                    ++gone;
                return noErr;
            };
            const AudioObjectPropertyAddress all { kAudioObjectPropertySelectorWildcard, kAudioObjectPropertyScopeWildcard, kAudioObjectPropertyElementWildcard };

            std::atomic<bool> stop { false };
            std::thread coreAudio ([&]
            {
                while (! stop)
                {
                    wwd::platform::pretendDevicesChanged();
                    juce::Thread::sleep (1);
                }
            });
            int told = 0;
            for (int i = 0; i < 100; ++i)
            {
                auto device = std::make_unique<Device>();
                alive.insert (device.get());
                expect (AudioObjectAddPropertyListener (kAudioObjectSystemObject, &all, heard, device.get()) == noErr);
                pumpMessages (5);
                told += device->heard;
                juce::Thread::sleep (2);   // some are on their way as it goes
                expect (AudioObjectRemovePropertyListener (kAudioObjectSystemObject, &all, heard, device.get()) == noErr);
                alive.erase (device.get());
            }
            stop = true;
            coreAudio.join();
            pumpMessages (100);
            expect (told > 0);
            expectEquals (wrongThread, 0);
            expectEquals (gone, 0);
        }
       #endif
    }
};

const DevicePreferenceTest devicePreferenceTest;
const DevicesThatWontOpenTest devicesThatWontOpenTest;
const DeviceChangeTest deviceChangeTest;
const SettingsRoundTripTest settingsRoundTripTest;
} // namespace
