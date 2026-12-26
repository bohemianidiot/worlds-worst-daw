// The root CMakeLists.txt renames these two everywhere, so JUCE's Core Audio code calls the pair below; here they're the real ones.
#undef AudioObjectAddPropertyListener
#undef AudioObjectRemovePropertyListener

#include "Platform.h"

#include <CoreAudio/CoreAudio.h>

#include <mutex>
#include <optional>

/*  Core Audio tells of a device's changes on threads of its own, and may still be telling when the listener is taken off.
    JUCE's devices close and restart themselves right there, while the message thread opens, closes or deletes them: a
    device deleted at that moment was used after it was gone (the AirPods crash, audio-engine.md "Devices on the Mac").
    So changes are passed on by the message thread, which also opens and deletes every device, and one meant for a
    listener that has gone by then is dropped. */
namespace
{
struct Listener
{
    juce::pointer_sized_uint id;
    AudioObjectID object;
    AudioObjectPropertyListenerProc proc;
    void* client;
};

struct Listeners
{
    std::mutex lock;
    std::vector<Listener> all;
    juce::pointer_sized_uint lastId = 0;
};

Listeners& listeners()
{
    static auto* made = new Listeners;   // never deleted: Core Audio may call as the app closes
    return *made;
}

OSStatus changed (AudioObjectID object, UInt32 count, const AudioObjectPropertyAddress* addresses, void* id)
{
    // A dropout is told from the audio thread, where nothing may be posted. JUCE only counts them, and the app doesn't show it.
    if (std::all_of (addresses, addresses + count, [] (const AudioObjectPropertyAddress& a) { return a.mSelector == kAudioDeviceProcessorOverload; }))
        return noErr;

    juce::MessageManager::callAsync ([object, what = std::vector<AudioObjectPropertyAddress> (addresses, addresses + count),
                                      id = reinterpret_cast<juce::pointer_sized_uint> (id)]
    {
        const auto listener = [&]() -> std::optional<Listener>
        {
            auto& l = listeners();
            const std::scoped_lock lock (l.lock);
            for (const auto& each : l.all)
                if (each.id == id)
                    return each;
            return {};
        }();
        if (listener.has_value())
            listener->proc (object, (UInt32) what.size(), what.data(), listener->client);
    });
    return noErr;
}
} // namespace

extern "C" OSStatus wwdRemoveDeviceListener (AudioObjectID object, const AudioObjectPropertyAddress* address, AudioObjectPropertyListenerProc proc, void* client)
{
    JUCE_ASSERT_MESSAGE_MANAGER_IS_LOCKED
    juce::pointer_sized_uint id = 0;
    {
        auto& l = listeners();
        const std::scoped_lock lock (l.lock);
        const auto found = std::find_if (l.all.begin(), l.all.end(), [&] (const Listener& each) { return each.object == object && each.proc == proc && each.client == client; });
        if (found == l.all.end())
            return noErr;
        id = found->id;
        l.all.erase (found);
    }
    return AudioObjectRemovePropertyListener (object, address, changed, reinterpret_cast<void*> (id));
}

extern "C" OSStatus wwdAddDeviceListener (AudioObjectID object, const AudioObjectPropertyAddress* address, AudioObjectPropertyListenerProc proc, void* client)
{
    juce::pointer_sized_uint id = 0;
    {
        auto& l = listeners();
        const std::scoped_lock lock (l.lock);
        id = ++l.lastId;
        l.all.push_back ({ id, object, proc, client });
    }
    return AudioObjectAddPropertyListener (object, address, changed, reinterpret_cast<void*> (id));
}

namespace wwd::platform
{
void pretendDevicesChanged()
{
    std::vector<Listener> all;
    {
        auto& l = listeners();
        const std::scoped_lock lock (l.lock);
        all = l.all;
    }
    const AudioObjectPropertyAddress address { kAudioDevicePropertyDeviceHasChanged, kAudioObjectPropertyScopeGlobal, 0 };
    for (const auto& each : all)
        changed (each.object, 1, &address, reinterpret_cast<void*> (each.id));
}
} // namespace wwd::platform
