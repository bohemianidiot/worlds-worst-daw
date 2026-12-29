#pragma once

#include "Knob.h"
#include "engine/Browser.h"
#include "engine/Preview.h"
#include "engine/SongParts.h"
#include <set>

#include "Panel.h"

namespace wwd
{
/** The sample browser (see docs/systems/browser.md): the search box, the places, the selected place's folder tree (or
    the search results), and the preview strip. It belongs to the window, not the song, so it survives song changes. Its width is the
    docking layout's (docking.md), like any panel's. */
class BrowserPanel final : public juce::Component,
                           public PanelMenu,
                           private juce::ChangeListener,
                           private juce::Timer
{
public:
    BrowserPanel (te::Engine&, Places&, Preview&, AppPropertyStorage&);
    ~BrowserPanel() override;

    void resized() override;
    void lookAndFeelChanged() override;
    bool keyPressed (const juce::KeyPress&) override;   // F5: Refresh; Esc: stop the preview

    /** Ctrl+F: puts the cursor in the search box. */
    void focusSearch();

    /** The open song's assets folder, for *This song*. */
    std::function<juce::File()> songSounds;

    /** The two places that aren't folders, at the top of the list. */
    enum class Special { none, thisSong, favourites };

    class FolderItem;
    class SoundItem;
    class SongItem;
    class PartItem;

    /** A sound was clicked or arrowed onto: show it, and play it if Preview is on. */
    void soundSelected (const juce::File&);

    /** Enter or a double-click on a sound: load it where you're working. */
    std::function<void (const juce::File&)> onLoad;
    void load (const juce::File& file) { if (onLoad != nullptr) onLoad (file); }

    /** A track, clip or whole song from the tree's right-click, a double-click or Enter: into the open song. */
    std::function<void (const SongPart&)> onLoadPart;
    /** Opens a song in place of the open one. */
    std::function<void (const juce::File&)> onOpenSong;
    /** A device or chain of another song as a preset, made when it's first dragged or loaded; none, with a notice, if it can't be. */
    juce::File presetFor (const SongPart&);

    /** Lists what's in a folder under a row (`except`: the song whose folder it is). */
    void addEntries (juce::TreeViewItem&, const juce::File& folder, const std::vector<BrowserEntry>&, const juce::File& except = {});

    /** Folders, and songs, remember being open while the app runs. */
    void setFolderOpen (const juce::File&, bool);
    bool isFolderOpen (const juce::File& f) const { return openFolders.contains (f); }

    /** Asks for a folder (Windows' folder picker) and adds it to the places. `then` gets the folder. */
    static void chooseFolder (std::unique_ptr<juce::FileChooser>&, Places&, std::function<void (const juce::File&)> then = {});

    /** Clears the search and opens the tree at a sound or song. */
    void showInFolder (const juce::File& sound, const juce::File& place);

    /** Reads the shown place again: a song was saved into it. */
    void refresh();

    void addPanelMenu (juce::PopupMenu&) override;

    /** Right-click menus. */
    void showFolderMenu (const juce::File&);
    void showSoundMenu (const juce::File&);

    /** Called with a short message for the status strip. */
    std::function<void (const juce::String&)> onNotice;

private:
    class PlaceList;
    class Tree;
    class PreviewStrip;
    class ResultList;
    class DownKey;

    te::Engine& engine;
    Places& places;
    Preview& preview;
    AppPropertyStorage& storage;
    std::unique_ptr<PlaceList> placeList;
    juce::Viewport placeView;   // the places scroll, so the tree keeps its room
    std::unique_ptr<Tree> tree;
    std::unique_ptr<PreviewStrip> strip;
    SoundIndex soundIndex;
    juce::TextEditor searchBox;
    juce::TextButton clearSearch { juce::String (juce::CharPointer_UTF8 ("\xe2\x9c\x95")) };
    std::unique_ptr<ResultList> results;
    std::unique_ptr<DownKey> searchKeys;
    int ticks = 0;
    std::unique_ptr<FolderItem> root;
    juce::File shownPlace;
    Special shownSpecial = Special::none;
    juce::File revealing;   // the sound to select once its folder has listed (Show in folder)
    bool shownPlaceWasMissing = false;
    std::set<juce::File> openFolders;   // in every place, while the app runs
    std::unique_ptr<juce::FileChooser> chooser;
    juce::File partsFolder;   // presets made from other songs' devices, gone with the panel

    void showPlace (const juce::File&);
    void showPlace (Special);
    /** What the shown special place lists, as a job for browserThread(). */
    std::function<std::vector<BrowserEntry>()> specialListing() const;
    bool isFavourite (const juce::File& file) const { return places.isFavourite (file); }
    void toggleFavourite (const juce::File& file) { places.setFavourite (file, ! places.isFavourite (file)); }
    void addFavouriteItem (juce::PopupMenu&, const juce::File&);
    int starWidth() const;
    void runSearch();
    void changeListenerCallback (juce::ChangeBroadcaster*) override;   // the places or the index changed
    void timerCallback() override;                                     // indexing progress; missing places

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BrowserPanel)
};
} // namespace wwd
