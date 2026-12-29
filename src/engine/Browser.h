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
    /** `builtIn` folders (the stock sounds, the user's presets) come first and can't be moved or removed. */
    explicit Places (AppPropertyStorage&, const juce::Array<juce::File>& builtIn = {});

    bool isBuiltIn (int index) const { return index < numBuiltIn; }
    /** The one to show first: the user's own first folder, or the stock sounds. */
    juce::File first() const { return folders[numBuiltIn < folders.size() ? numBuiltIn : 0]; }

    const juce::Array<juce::File>& getFolders() const { return folders; }
    /** What a place is called: its folder's name, or "Songs" for the one new songs are kept in. */
    static juce::String nameOf (const juce::File& folder);

    /** Adds a folder at the end (a folder already there stays where it is). */
    void add (const juce::File&);
    void remove (int index);
    /** Moves a place up (-1) or down (+1). */
    void move (int index, int delta);

    /** The sounds, presets, MIDI files and songs kept with a star (browser.md "Keeping and seeing sounds"): the app's,
        kept as `browserFavourites`. A change broadcasts, like the places'. */
    const juce::Array<juce::File>& getFavourites() const { return favourites; }
    bool isFavourite (const juce::File& file) const { return favourites.contains (file); }
    void setFavourite (const juce::File&, bool);

    /** Whether a place's folder was gone when last checked. checkMissing() looks again on browserThread() (a slow or
        unplugged drive never blocks the UI) and broadcasts a change if anything came or went. */
    bool isMissing (const juce::File& folder) const { return missing.contains (folder); }
    void checkMissing();

private:
    AppPropertyStorage& storage;
    juce::Array<juce::File> folders, favourites;
    int numBuiltIn = 0;
    std::set<juce::File> missing;
    std::shared_ptr<bool> alive = std::make_shared<bool> (true);   // checks that land after the list has gone do nothing

    void save();
};

/** What the browser lists: sounds a Sampler can load, presets, MIDI files and songs. */
bool isBrowserFile (const juce::File&);

/** One entry in a listed folder. */
struct BrowserEntry
{
    juce::File file;
    bool isFolder = false;
};

/** A folder's subfolders, then its sounds, presets, MIDI files and songs, each A-Z ignoring case. A song's own folder
    is listed as the song (song-parts.md). Hidden and system files and
    folders are skipped. Reads the disk: call it on browserThread(). */
std::vector<BrowserEntry> listFolder (const juce::File&);

/** Every sound under a folder, its subfolders too, A-Z by name ignoring case: the browser's *This song*. Reads the disk:
    call it on browserThread(). */
std::vector<BrowserEntry> soundsIn (const juce::File& folder);

/** The favourites that are there now, A-Z by name; a song kept is listed as the song. Reads the disk: call it on
    browserThread(). */
std::vector<BrowserEntry> keptFiles (const juce::Array<juce::File>&);

/** The background thread for the browser's quick disk work (listing folders, checking places, decoding previews), in
    order. It lives until the app quits. Indexing has its own thread, so a big walk never holds up a listing. */
juce::ThreadPool& browserThread();

//==============================================================================
/** One place's sounds for search: each one's path inside the place and its lower-cased search text (that path). */
struct PlaceIndex
{
    struct Sound
    {
        juce::String path;   // relative, '/' between folders
        juce::String text;   // lower case
    };

    juce::File place;
    std::vector<Sound> sounds;
    bool capped = false;     // it stopped at the cap
    bool missing = false;    // the folder wasn't there
};

/** Walks a place for its sounds, presets and MIDI files, skipping hidden and system files and folders, up to `cap` sounds.
    Adds to `counted` as it goes (for "Indexing... 12,400 sounds"), and gives up between folders once `stop` is set.
    Reads the disk. */
PlaceIndex indexPlace (const juce::File& place, std::atomic<int>* counted = nullptr, int cap = 200000,
                       const std::atomic<bool>* stop = nullptr);

struct SearchResults
{
    struct Result
    {
        juce::File file, place;
        juce::String folder;   // inside the place, '/' between folders; empty at its top
    };
    std::vector<Result> shown;   // the first `limit`
    int total = 0;
};

/** The sounds whose path inside their place holds every word of `query` (in any order, ignoring case): names starting
    with one of the words first, then the rest, each A-Z by name. */
SearchResults search (const std::vector<std::shared_ptr<const PlaceIndex>>&, const juce::String& query, int limit = 500);

/** Every place's index, built in the background and swapped in whole on the message thread, so search never locks or
    touches the disk. Broadcasts a change when an index lands. */
class SoundIndex final : public juce::ChangeBroadcaster
{
public:
    SoundIndex();
    ~SoundIndex() override;

    /** Builds the places not indexed yet (and those indexed while missing that are back), and drops the ones no longer
        listed. */
    void update (const Places&);
    /** Builds every place again (Refresh). */
    void refresh (const Places&);

    SearchResults search (const juce::String& query, int limit = 500) const;

    /** While any place is being indexed: the sounds counted so far; -1 otherwise. */
    int getIndexing() const;

    /** Called on the message thread when a place hits the cap, in plain words. */
    std::function<void (const juce::String&)> onNotice;

private:
    struct Building;
    std::shared_ptr<Building> building;   // also held by builds in progress
    std::map<juce::File, std::shared_ptr<const PlaceIndex>> indexes;
    std::shared_ptr<bool> alive = std::make_shared<bool> (true);   // builds that land after the index has gone do nothing

    bool isBuilding (const juce::File& place) const;
    void build (const juce::File& place);
};
} // namespace wwd
