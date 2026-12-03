#include "Browser.h"
#include "Sampler.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

namespace wwd
{
namespace
{
const char* placesKey = "browserPlaces";

bool isHiddenOrSystem (const juce::File& file)
{
    const auto attributes = GetFileAttributesW (file.getFullPathName().toWideCharPointer());
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)) != 0;
}
} // namespace

Places::Places (AppPropertyStorage& s) : storage (s)
{
    for (const auto& line : juce::StringArray::fromLines (storage.getPropertiesFile().getValue (placesKey)))
        if (line.trim().isNotEmpty())
            folders.addIfNotAlreadyThere (juce::File (line.trim()));
    checkMissing();
}

void Places::add (const juce::File& folder)
{
    if (folders.addIfNotAlreadyThere (folder))
        save();
}

void Places::remove (int index)
{
    if (juce::isPositiveAndBelow (index, folders.size()))
    {
        folders.remove (index);
        save();
    }
}

void Places::move (int index, int delta)
{
    const auto to = index + delta;
    if (juce::isPositiveAndBelow (index, folders.size()) && juce::isPositiveAndBelow (to, folders.size()))
    {
        folders.swap (index, to);
        save();
    }
}

void Places::checkMissing()
{
    browserThread().addJob ([folders = folders, token = std::weak_ptr<bool> (alive), this]
    {
        std::set<juce::File> gone;
        for (const auto& folder : folders)
            if (! folder.isDirectory())
                gone.insert (folder);
        juce::MessageManager::callAsync ([token, this, gone = std::move (gone)]
        {
            if (! token.expired() && gone != missing)
            {
                missing = gone;
                sendChangeMessage();
            }
        });
    });
}

void Places::save()
{
    juce::StringArray lines;
    for (const auto& folder : folders)
        lines.add (folder.getFullPathName());
    storage.getPropertiesFile().setValue (placesKey, lines.joinIntoString ("\n"));
    sendChangeMessage();
    checkMissing();
}

std::vector<BrowserEntry> listFolder (const juce::File& folder)
{
    std::vector<BrowserEntry> folders, sounds;
    for (const auto& entry : juce::RangedDirectoryIterator (folder, false, "*", juce::File::findFilesAndDirectories))
    {
        const auto& file = entry.getFile();
        if (isHiddenOrSystem (file))
            continue;
        if (entry.isDirectory())
            folders.push_back ({ file, true });
        else if (isSampleFile (file))
            sounds.push_back ({ file, false });
    }

    const auto byName = [] (const BrowserEntry& a, const BrowserEntry& b)
    {
        return a.file.getFileName().compareNatural (b.file.getFileName()) < 0;
    };
    std::sort (folders.begin(), folders.end(), byName);
    std::sort (sounds.begin(), sounds.end(), byName);
    folders.insert (folders.end(), sounds.begin(), sounds.end());
    return folders;
}

juce::ThreadPool& browserThread()
{
    static juce::ThreadPool pool { juce::ThreadPoolOptions{}.withThreadName ("Browser").withNumberOfThreads (1) };
    return pool;
}
} // namespace wwd
