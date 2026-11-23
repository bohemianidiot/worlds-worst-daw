#include "PluginScanner.h"

namespace wwd
{
namespace
{
juce::AudioPluginFormat* vst3Format (te::Engine& engine)
{
    auto& formats = engine.getPluginManager().pluginFormatManager;
    for (int i = 0; i < formats.getNumFormats(); ++i)
        if (formats.getFormat (i)->getName() == "VST3")
            return formats.getFormat (i);
    return nullptr;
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
    if (busy || vst3Format (engine) == nullptr)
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

juce::Array<juce::PluginDescription> PluginScanner::getPlugins()
{
    auto plugins = getList().getTypes();
    plugins.removeIf ([] (const auto& d) { return d.pluginFormatName != "VST3"; });
    std::sort (plugins.begin(), plugins.end(), [] (auto& a, auto& b) { return a.name.compareIgnoreCase (b.name) < 0; });
    return plugins;
}

void PluginScanner::run()
{
    auto& format = *vst3Format (engine);
    const auto folders = format.getDefaultLocationsToSearch();   // C:\Program Files\Common Files\VST3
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

    busy = false;
    setStatus ({});
}
} // namespace wwd
