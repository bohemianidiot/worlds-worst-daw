#include "Browser.h"
#include "MidiFiles.h"
#include "Presets.h"
#include "SongParts.h"

namespace wwd
{
namespace
{
const char* placesKey = "browserPlaces";
const char* favouritesKey = "browserFavourites";

void sortByName (std::vector<BrowserEntry>& entries)
{
    std::sort (entries.begin(), entries.end(), [] (const BrowserEntry& a, const BrowserEntry& b)
    {
        return a.file.getFileName().compareNatural (b.file.getFileName()) < 0;
    });
}
} // namespace

Places::Places (AppPropertyStorage& s, const juce::Array<juce::File>& builtIn) : storage (s), folders (builtIn), numBuiltIn (builtIn.size())
{
    for (const auto& line : juce::StringArray::fromLines (storage.getPropertiesFile().getValue (placesKey)))
        if (line.trim().isNotEmpty())
            folders.addIfNotAlreadyThere (juce::File (line.trim()));
    for (const auto& line : juce::StringArray::fromLines (storage.getPropertiesFile().getValue (favouritesKey)))
        if (line.trim().isNotEmpty())
            favourites.addIfNotAlreadyThere (juce::File (line.trim()));
    checkMissing();
}

juce::String Places::nameOf (const juce::File& folder) { return folder == Song::defaultFolder() ? juce::String ("Songs") : folder.getFileName(); }

void Places::add (const juce::File& folder)
{
    if (folders.addIfNotAlreadyThere (folder))
        save();
}

void Places::remove (int index)
{
    if (juce::isPositiveAndBelow (index, folders.size()) && ! isBuiltIn (index))
    {
        folders.remove (index);
        save();
    }
}

void Places::move (int index, int delta)
{
    const auto to = index + delta;
    if (juce::isPositiveAndBelow (index, folders.size()) && juce::isPositiveAndBelow (to, folders.size()) && ! isBuiltIn (index) && ! isBuiltIn (to))
    {
        folders.swap (index, to);
        save();
    }
}

void Places::setFavourite (const juce::File& file, bool kept)
{
    if (kept == favourites.contains (file))
        return;
    if (kept)
        favourites.add (file);
    else
        favourites.removeFirstMatchingValue (file);
    juce::StringArray lines;
    for (const auto& f : favourites)
        lines.add (f.getFullPathName());
    storage.getPropertiesFile().setValue (favouritesKey, lines.joinIntoString ("\n"));
    sendChangeMessage();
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
    for (int i = numBuiltIn; i < folders.size(); ++i)
        lines.add (folders[i].getFullPathName());
    storage.getPropertiesFile().setValue (placesKey, lines.joinIntoString ("\n"));
    sendChangeMessage();
    checkMissing();
}

bool isBrowserFile (const juce::File& file) { return isSampleFile (file) || isPresetFile (file) || isMidiFile (file) || isSongFile (file); }

std::vector<BrowserEntry> listFolder (const juce::File& folder)
{
    std::vector<BrowserEntry> folders, sounds;
    for (const auto& entry : juce::RangedDirectoryIterator (folder, false, "*", juce::File::findFilesAndDirectories))
    {
        const auto& file = entry.getFile();
        if (entry.isHidden())
            continue;
        if (entry.isDirectory())
        {
            const auto song = file.getChildFile (file.getFileName() + Song::extension);
            folders.push_back (song.existsAsFile() ? BrowserEntry { song, false } : BrowserEntry { file, true });
        }
        else if (isBrowserFile (file))
            sounds.push_back ({ file, false });
    }

    sortByName (folders);
    sortByName (sounds);
    folders.insert (folders.end(), sounds.begin(), sounds.end());
    return folders;
}

std::vector<BrowserEntry> soundsIn (const juce::File& folder)
{
    std::vector<BrowserEntry> sounds;
    for (const auto& entry : juce::RangedDirectoryIterator (folder, true, "*", juce::File::findFiles))
        if (! entry.isHidden() && isSampleFile (entry.getFile()))
            sounds.push_back ({ entry.getFile(), false });
    sortByName (sounds);
    return sounds;
}

std::vector<BrowserEntry> keptFiles (const juce::Array<juce::File>& files)
{
    std::vector<BrowserEntry> kept;
    for (const auto& file : files)
        if (file.existsAsFile())
            kept.push_back ({ file, false });
    sortByName (kept);
    return kept;
}

juce::ThreadPool& browserThread()
{
    static juce::ThreadPool pool { juce::ThreadPoolOptions{}.withThreadName ("Browser").withNumberOfThreads (1) };
    return pool;
}

//==============================================================================
PlaceIndex indexPlace (const juce::File& place, std::atomic<int>* counted, int cap, const std::atomic<bool>* stop)
{
    PlaceIndex index { place, {}, false, ! place.isDirectory() };
    std::vector<juce::File> folders { place };
    while (! folders.empty() && ! index.capped && ! (stop != nullptr && stop->load()))
    {
        const auto folder = folders.back();
        folders.pop_back();
        for (const auto& entry : juce::RangedDirectoryIterator (folder, false, "*", juce::File::findFilesAndDirectories))
        {
            const auto& file = entry.getFile();
            if (entry.isHidden())
                continue;
            if (entry.isDirectory())
                folders.push_back (file);
            else if (isBrowserFile (file))
            {
                if ((int) index.sounds.size() >= cap)
                {
                    index.capped = true;
                    break;
                }
                const auto path = file.getRelativePathFrom (place).replaceCharacter ('\\', '/');
                index.sounds.push_back ({ path, path.toLowerCase() });
                if (counted != nullptr)
                    ++*counted;
            }
        }
    }
    return index;
}

SearchResults search (const std::vector<std::shared_ptr<const PlaceIndex>>& indexes, const juce::String& query, int limit)
{
    juce::StringArray words;
    words.addTokens (query.toLowerCase(), " ", "");
    words.removeEmptyStrings();

    struct Match { const PlaceIndex* index; const PlaceIndex::Sound* sound; juce::String name; bool startsWithWord; };
    std::vector<Match> matches;
    for (const auto& index : indexes)
        for (const auto& sound : index->sounds)
            if (! words.isEmpty() && std::all_of (words.begin(), words.end(), [&] (const auto& w) { return sound.text.contains (w); }))
            {
                const auto name = sound.text.fromLastOccurrenceOf ("/", false, false);
                matches.push_back ({ index.get(), &sound, name,
                                     std::any_of (words.begin(), words.end(), [&] (const auto& w) { return name.startsWith (w); }) });
            }

    std::sort (matches.begin(), matches.end(), [] (const Match& a, const Match& b)
    {
        if (a.startsWithWord != b.startsWithWord)
            return a.startsWithWord;
        return a.name.compareNatural (b.name) < 0;
    });

    SearchResults results;
    results.total = (int) matches.size();
    for (int i = 0; i < std::min (limit, results.total); ++i)
    {
        const auto& m = matches[(size_t) i];
        results.shown.push_back ({ m.index->place.getChildFile (m.sound->path), m.index->place,
                                   m.sound->path.containsChar ('/') ? m.sound->path.upToLastOccurrenceOf ("/", false, false)
                                                                    : juce::String() });
    }
    return results;
}

//==============================================================================
namespace
{
/** Walks never wait behind folder listings, nor listings behind a walk. */
juce::ThreadPool& indexThread()
{
    static juce::ThreadPool pool { juce::ThreadPoolOptions{}.withThreadName ("Browser index").withNumberOfThreads (1) };
    return pool;
}
} // namespace

struct SoundIndex::Building
{
    std::atomic<int> pending { 0 }, counted { 0 };
    std::atomic<bool> stopped { false };   // the index has gone: walks give up
    // Message thread only. Generations only go up, so a build still running for a place removed and added again
    // is stale too.
    int lastGeneration = 0;
    std::map<juce::File, int> wanted;      // the build each place is waiting for, until it lands
};

SoundIndex::SoundIndex() : building (std::make_shared<Building>()) {}

SoundIndex::~SoundIndex()
{
    building->stopped = true;
}

bool SoundIndex::isBuilding (const juce::File& place) const { return building->wanted.contains (place); }

void SoundIndex::update (const Places& places)
{
    const auto& folders = places.getFolders();
    bool dropped = false;
    for (auto it = indexes.begin(); it != indexes.end();)
        if (folders.contains (it->first))
            ++it;
        else
        {
            it = indexes.erase (it);
            dropped = true;
        }
    std::erase_if (building->wanted, [&] (const auto& w) { return ! folders.contains (w.first); });

    for (const auto& place : folders)
    {
        const auto it = indexes.find (place);
        const bool cameBack = it != indexes.end() && it->second->missing && ! places.isMissing (place);
        if ((it == indexes.end() || cameBack) && ! isBuilding (place))
            build (place);
    }
    if (dropped)
        sendChangeMessage();
}

void SoundIndex::refresh (const Places& places)
{
    for (const auto& place : places.getFolders())
        if (! isBuilding (place))
            build (place);
}

void SoundIndex::build (const juce::File& place)
{
    const auto generation = building->wanted[place] = ++building->lastGeneration;
    if (building->pending++ == 0)
        building->counted = 0;

    indexThread().addJob ([s = building, token = std::weak_ptr<bool> (alive), place, generation, this]
    {
        auto index = std::make_shared<const PlaceIndex> (indexPlace (place, &s->counted, 200000, &s->stopped));
        juce::MessageManager::callAsync ([s, token, place, generation, index, this]
        {
            if (token.expired())
                return;   // the index has gone
            --s->pending;
            const auto it = s->wanted.find (place);
            if (it == s->wanted.end() || it->second != generation)
                return;   // removed since
            s->wanted.erase (it);
            indexes[place] = index;
            if (index->capped && onNotice != nullptr)
                onNotice ("Search covers the first 200,000 sounds in " + place.getFileName() + ".");   // DRAFT wording
            sendChangeMessage();
        });
    });
}

SearchResults SoundIndex::search (const juce::String& query, int limit) const
{
    std::vector<std::shared_ptr<const PlaceIndex>> all;
    for (const auto& [place, index] : indexes)
        all.push_back (index);
    return wwd::search (all, query, limit);
}

int SoundIndex::getIndexing() const
{
    return building->pending > 0 ? building->counted.load() : -1;
}
} // namespace wwd
