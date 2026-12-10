#include "PluginScanner.h"

namespace wwd
{
namespace
{
/** The formats the app hosts and can scan for: VST3 everywhere, plus Audio Units on macOS (decisions.md 2026-12-09). */
std::vector<juce::AudioPluginFormat*> scannableFormats (te::Engine& engine)
{
    std::vector<juce::AudioPluginFormat*> found;
    auto& formats = engine.getPluginManager().pluginFormatManager;
    for (int i = 0; i < formats.getNumFormats(); ++i)
        if (const auto name = formats.getFormat (i)->getName(); name == "VST3" || name == "AudioUnit")
            found.push_back (formats.getFormat (i));
    return found;
}
} // namespace

PluginScanner::PluginScanner (te::Engine& e, juce::File pedal)
    : juce::Thread ("Plugin scan"), engine (e), deadMansPedal (std::move (pedal))
{
}

PluginScanner::~PluginScanner()
{
    cancel();
    stopThread (10000);
}

void PluginScanner::scan (bool everything)
{
    if (busy || scannableFormats (engine).empty())
        return;

    waitForThreadToExit (1000);   // the last scan may still be returning after its final broadcast
    busy = true;
    rescanEverything = everything;
    startThread (juce::Thread::Priority::low);
}

void PluginScanner::retry (const juce::String& file)
{
    getList().removeFromBlacklist (file);
    scan();
}

void PluginScanner::cancel()
{
    signalThreadShouldExit();

    // Tracktion's abort flag only clears when a scan ends, so set it only while one is under way.
    const juce::ScopedLock lock (statusLock);
    if (scanning)
        engine.getPluginManager().abortCurrentPluginScan();
}

juce::String PluginScanner::getStatus() const
{
    const juce::ScopedLock lock (statusLock);
    return status;
}

void PluginScanner::setStatus (const juce::String& s)
{
    {
        const juce::ScopedLock lock (statusLock);
        status = s;
    }
    sendChangeMessage();
}

juce::KnownPluginList& PluginScanner::getList()
{
    return engine.getPluginManager().knownPluginList;
}

void PluginScanner::run()
{
    for (auto* format : scannableFormats (engine))
        if (! threadShouldExit())
            scanFormat (*format);

    busy = false;
    setStatus ({});
}

void PluginScanner::scanFormat (juce::AudioPluginFormat& format)
{
    // The folders are the format's standard ones (C:\Program Files\Common Files\VST3); Audio Units are found by the system.
    const auto folders = format.getDefaultLocationsToSearch();
    const auto total = format.searchPathsForPlugins (folders, true, false).size();

    {
        juce::PluginDirectoryScanner scanner (getList(), format, folders, true, deadMansPedal);
        {
            const juce::ScopedLock lock (statusLock);
            scanning = true;
        }
        juce::String name;
        for (int index = 1; ! threadShouldExit(); ++index)
        {
            const auto next = scanner.getNextPluginFileThatWillBeScanned();
            if (next.isEmpty())
                break;
            setStatus ("Scanning plugins: " + juce::File (next).getFileNameWithoutExtension() + " (" + juce::String (index) + "/" + juce::String (total) + ")");
            if (! scanner.scanNextFile (! rescanEverything, name))
                break;
        }

        // A file that loaded but held no plugin failed too.
        for (const auto& file : scanner.getFailedFiles())
            getList().addToBlacklist (file);

        const juce::ScopedLock lock (statusLock);
        scanning = false;   // before the scanner ends the scan
    }
}
} // namespace wwd
