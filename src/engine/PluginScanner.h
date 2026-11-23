#pragma once

#include "AudioEngine.h"

namespace wwd
{
/** Finds VST3 plugins in the background (see docs/systems/devices.md). Each file is opened in a child process
    (Tracktion's out-of-process scanner), so a crashing plugin can't take the app down. Files that fail are
    blocklisted until retried. The list and blocklist live in Tracktion's known-plugin list, saved in Settings.xml.
    Broadcasts a change (on the message thread) as each file starts and when the scan ends. */
class PluginScanner final : public juce::ChangeBroadcaster,
                            private juce::Thread
{
public:
    /** `deadMansPedal` remembers the file being scanned, so one that crashed the app is tried last next time. */
    PluginScanner (te::Engine&, juce::File deadMansPedal);
    ~PluginScanner() override;

    /** Scans new or changed files; `everything` re-reads every file. Does nothing while a scan runs. */
    void scan (bool everything = false);

    /** Takes a file off the blocklist and scans it again. */
    void retry (const juce::String& file);

    /** Stops the scan. The plugin being scanned (likely one that hangs) is listed as failed, so Retry brings it back. */
    void cancel();

    /** False from the broadcast that ends a scan on. */
    bool isScanning() const { return busy; }

    /** "Scanning plugins: Vital (3/40)" while scanning, otherwise empty. */
    juce::String getStatus() const;

    juce::KnownPluginList& getList();

    /** The VST3 plugins found, by name. */
    juce::Array<juce::PluginDescription> getPlugins();

private:
    te::Engine& engine;
    juce::File deadMansPedal;
    bool rescanEverything = false;
    std::atomic<bool> busy { false };
    mutable juce::CriticalSection statusLock;   // guards status and scanning
    juce::String status;
    bool scanning = false;

    void run() override;
    void setStatus (const juce::String&);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginScanner)
};
} // namespace wwd
