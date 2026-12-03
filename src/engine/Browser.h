#pragma once

#include "AudioEngine.h"
#include <set>

namespace wwd
{
/** The folders the sample browser shows (see docs/systems/browser.md), in the order they were added. They're the
    app's, not the song's: kept in the preferences as `browserPlaces`, one path per line. Broadcasts a change whenever
    the list changes, so the panel and Settings both follow it. */
class Places final : public juce::ChangeBroadcaster
{
public:
    explicit Places (AppPropertyStorage&);

    const juce::Array<juce::File>& getFolders() const { return folders; }

    /** Adds a folder at the end (a folder already there stays where it is). */
    void add (const juce::File&);
    void remove (int index);
    /** Moves a place up (-1) or down (+1). */
    void move (int index, int delta);

    /** Whether a place's folder was gone when last checked. checkMissing() looks again on browserThread() (a slow or
        unplugged drive never blocks the UI) and broadcasts a change if anything came or went. */
    bool isMissing (const juce::File& folder) const { return missing.contains (folder); }
    void checkMissing();

private:
    AppPropertyStorage& storage;
    juce::Array<juce::File> folders;
    std::set<juce::File> missing;
    std::shared_ptr<bool> alive = std::make_shared<bool> (true);   // checks that land after the list has gone do nothing

    void save();
};

/** One entry in a listed folder. */
struct BrowserEntry
{
    juce::File file;
    bool isFolder = false;
};

/** A folder's subfolders, then the sounds a Sampler can load, each A-Z ignoring case. Hidden and system files and
    folders are skipped. Reads the disk: call it on browserThread(). */
std::vector<BrowserEntry> listFolder (const juce::File&);

/** The one background thread for the browser's disk work (listing folders, building the search index, decoding
    previews), in order. It lives until the app quits. */
juce::ThreadPool& browserThread();
} // namespace wwd
