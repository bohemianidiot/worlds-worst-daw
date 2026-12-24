#include "engine/AppSettings.h"
#include "engine/AudioEngine.h"
#include "TestEngine.h"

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

const DevicePreferenceTest devicePreferenceTest;
const DeviceChangeTest deviceChangeTest;
const SettingsRoundTripTest settingsRoundTripTest;
} // namespace
