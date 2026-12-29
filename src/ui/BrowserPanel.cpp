#include "BrowserPanel.h"
#include "theme/ThemeText.h"
#include "StyleMenu.h"
#include "SoundDrop.h"
#include "theme/Icons.h"
#include "engine/AppSettings.h"
#include "engine/Presets.h"

namespace wwd
{
namespace
{
/** 12400 -> "12,400". */
juce::String thousands (int n)
{
    auto text = juce::String (n);
    for (auto i = text.length() - 3; i > 0; i -= 3)
        text = text.substring (0, i) + "," + text.substring (i);
    return text;
}

juce::String formatSeconds (double s)
{
    if (s < 60.0)
        return juce::String (s, 1) + " s";
    const auto whole = juce::roundToInt (s);
    return juce::String (whole / 60) + ":" + juce::String (whole % 60).paddedLeft ('0', 2);
}

juce::String formatRate (double rate)
{
    const auto khz = rate / 1000.0;
    return (std::abs (khz - std::round (khz)) < 0.05 ? juce::String (juce::roundToInt (khz)) : juce::String (khz, 1)) + " kHz";
}

juce::String formatChannels (int n)
{
    return n == 1 ? "mono" : n == 2 ? "stereo" : juce::String (n) + " ch";
}

const juce::String dot (juce::CharPointer_UTF8 (" \xc2\xb7 "));

/** A row that's only a message, like "Loading...". */
class MessageItem final : public juce::TreeViewItem
{
public:
    MessageItem (const BrowserPanel& p, juce::String m) : panel (p), message (std::move (m)) {}
    bool mightContainSubItems() override { return false; }
    bool canBeSelected() const override  { return false; }
    int getItemHeight() const override   { return ThemeLookAndFeel::theme (panel).size.browserRow; }

    void paintItem (juce::Graphics& g, int width, int height) override
    {
        const auto& t = ThemeLookAndFeel::theme (panel);
        g.setColour (t.roles.textFaint);
        ThemeText::draw (g, t, TextStyle::small, message, { (float) width, (float) height }, juce::Justification::centredLeft);
    }

private:
    const BrowserPanel& panel;
    juce::String message;
};

/** The arrow of a row that opens. */
void paintArrow (juce::Graphics& g, const Theme& t, const juce::Rectangle<float>& area, bool open)
{
    const auto size = area.getHeight() * 0.22f;
    const auto c = area.getCentre();
    juce::Path arrow;
    if (open)
        arrow.addTriangle (c.x - size, c.y - size * 0.6f, c.x + size, c.y - size * 0.6f, c.x, c.y + size * 0.8f);
    else
        arrow.addTriangle (c.x - size * 0.6f, c.y - size, c.x - size * 0.6f, c.y + size, c.x + size * 0.8f, c.y);
    g.setColour (t.roles.textFaint);
    g.fillPath (arrow);
}

/** The star at a row's right: filled when kept, an outline on a selected row (browser.md "Keeping and seeing sounds"). */
void paintStar (juce::Graphics& g, const Theme& t, juce::Rectangle<float> area, bool kept, bool selected)
{
    if (! kept && ! selected)
        return;
    auto icon = iconNamed (t, "star");
    if (kept)
        icon.solid.addPath (icon.line);
    g.setColour (kept ? t.roles.accent : t.roles.textFaint);
    paintIcon (g, t, icon, area.withSizeKeepingCentre ((float) t.size.portalIcon, (float) t.size.portalIcon));
}

/** `what`: said dimmer at the right, if there's room. */
void paintRowName (juce::Graphics& g, const Theme& t, const juce::String& name, juce::Colour colour, bool selected,
                   int width, int height, const juce::String& what = {}, int reserve = 0)
{
    if (selected)
        paintRowHighlight (g, t, juce::Rectangle<int> (width, height).toFloat());
    if (t.partsOf ("browser/list").listDividers)
    {
        g.setColour (t.roles.divider);
        g.fillRect (0, height - t.line, width, t.line);
    }
    auto room = (float) (width - t.space.xs - reserve);
    if (const auto wide = ThemeText::width (t, TextStyle::small, what); what.isNotEmpty() && ThemeText::width (t, TextStyle::list, name) + (float) t.space.s + wide < room)
    {
        g.setColour (t.roles.textFaint);
        ThemeText::draw (g, t, TextStyle::small, what, { room, (float) height }, juce::Justification::centredRight);
        room -= wide + (float) t.space.s;
    }
    g.setColour (colour);
    ThemeText::draw (g, t, TextStyle::list, name, { room, (float) height }, juce::Justification::centredLeft);
}
/** A preset goes by its name alone; a sound shows its kind of file too. */
juce::String shownName (const juce::File& file) { return isPresetFile (file) || isSongFile (file) ? file.getFileNameWithoutExtension() : file.getFileName(); }

/** What stands for a song among the open folders: its own folder, or the file for one that has none. */
juce::File songKey (const juce::File& song)
{
    const auto folder = song.getParentDirectory();
    return folder.getFileName() == song.getFileNameWithoutExtension() ? folder : song;
}
} // namespace

//==============================================================================
/** A sound in the tree. Clicking it previews it, double-clicking loads it; right-click for its menu. Drags carry every
    selected sound. */
class BrowserPanel::SoundItem final : public juce::TreeViewItem
{
public:
    SoundItem (BrowserPanel& p, juce::File f) : panel (p), file (std::move (f)) {}

    const juce::File& getFile() const    { return file; }
    bool mightContainSubItems() override { return false; }
    juce::String getUniqueName() const override { return file.getFileName(); }
    int getItemHeight() const override   { return ThemeLookAndFeel::theme (panel).size.browserRow; }

    void paintItem (juce::Graphics& g, int width, int height) override
    {
        const auto& t = ThemeLookAndFeel::theme (panel);
        rowWidth = width;
        rowHeight = height;
        paintRowName (g, t, shownName (file), t.roles.browserSound, isSelected(), width, height, {}, height);
        paintStar (g, t, juce::Rectangle<int> (width - height, 0, height, height).toFloat(), panel.isFavourite (file), isSelected());
    }

    void itemClicked (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            panel.showSoundMenu (file);
        else if (e.x >= rowWidth - rowHeight)
            panel.toggleFavourite (file);
        else if (! e.mods.isCommandDown() && ! e.mods.isShiftDown())
            panel.soundSelected (file);
    }

    void itemDoubleClicked (const juce::MouseEvent& e) override
    {
        if (e.x < rowWidth - rowHeight)
            panel.load (file);
    }

    juce::var getDragSourceDescription() override
    {
        juce::Array<juce::File> files;
        if (auto* view = getOwnerView())   // pressing an item selects it, so it's among them
            for (int i = 0; i < view->getNumSelectedItems(); ++i)
                if (auto* sound = dynamic_cast<SoundItem*> (view->getSelectedItem (i)))
                    files.add (sound->file);
        return SoundDropTarget::soundsDrag (files);
    }

private:
    BrowserPanel& panel;
    juce::File file;
    int rowWidth = 0, rowHeight = 0;   // as last painted: where the star is
};

//==============================================================================
/** A song's track, clip, device or whole chain. Tracks open to what's in them. A clip or track drags into the
    arrangement; a device goes wherever a preset does. */
class BrowserPanel::PartItem final : public juce::TreeViewItem
{
public:
    PartItem (BrowserPanel& p, SongPart what) : panel (p), part (std::move (what)) {}
    PartItem (BrowserPanel& p, const SongListing::Track& track) : PartItem (p, track.part)
    {
        for (const auto& device : track.devices)
            addSubItem (new PartItem (panel, device));
        for (const auto& clip : track.clips)
            addSubItem (new PartItem (panel, clip));
    }

    const SongPart& getPart() const      { return part; }
    bool mightContainSubItems() override { return getNumSubItems() > 0; }
    juce::String getUniqueName() const override { return part.track.toString() + " " + part.item.toString() + " " + juce::String ((int) part.kind); }
    int getItemHeight() const override   { return ThemeLookAndFeel::theme (panel).size.browserRow; }

    void paintItem (juce::Graphics& g, int width, int height) override
    {
        const auto& t = ThemeLookAndFeel::theme (panel);
        const auto isTrack = part.kind == SongPart::Kind::track;
        paintRowName (g, t, part.kind == SongPart::Kind::chain ? "All devices" : part.name,   // DRAFT wording
                      isTrack ? t.roles.browserFolder : t.roles.browserSound, isSelected(), width, height, word());
    }
    void paintOpenCloseButton (juce::Graphics& g, const juce::Rectangle<float>& area, juce::Colour, bool) override
    {
        paintArrow (g, ThemeLookAndFeel::theme (panel), area, isOpen());
    }

    juce::String getTooltip() override
    {
        switch (part.kind)
        {
            case SongPart::Kind::clip:   return "Drag onto a track, or below them all to bring its devices too. Double-click to add it at the playhead.";
            case SongPart::Kind::device: return "Drag onto a track or its devices. Double-click to add it to the selected track.";
            case SongPart::Kind::chain:  return "Every device on the track, in order. Drag onto a track, or below them all to start one.";
            case SongPart::Kind::track:
            case SongPart::Kind::song:   break;
        }
        return "Drag into the arrangement to bring the track with its devices and clips.";
    }

    void itemClicked (const juce::MouseEvent& e) override
    {
        if (! e.mods.isPopupMenu())
            return hear();
        juce::PopupMenu menu;   // DRAFT wording
        menu.addItem ("Add to this song", [item = PartItem::Ref (this)] { if (item != nullptr) item->load(); });
        styleMenu::show (std::move (menu));
    }
    void itemDoubleClicked (const juce::MouseEvent& e) override
    {
        if (part.kind == SongPart::Kind::track)
            TreeViewItem::itemDoubleClicked (e);
        else
            load();
    }

    /** An audio clip's sound; nothing for the rest. */
    void hear() { panel.soundSelected (part.audio); }

    void load()
    {
        if (part.kind == SongPart::Kind::device || part.kind == SongPart::Kind::chain)
        {
            if (const auto file = panel.presetFor (part); file != juce::File())
                panel.load (file);
        }
        else if (panel.onLoadPart != nullptr)
            panel.onLoadPart (part);
    }

    juce::var getDragSourceDescription() override
    {
        if (part.kind != SongPart::Kind::device && part.kind != SongPart::Kind::chain)
            return part.toDrag();
        const auto file = panel.presetFor (part);
        return file == juce::File() ? juce::var() : SoundDropTarget::soundsDrag ({ file });
    }

private:
    using Ref = juce::WeakReference<PartItem>;
    BrowserPanel& panel;
    SongPart part;

    juce::String word() const   // DRAFT wording
    {
        if (part.kind == SongPart::Kind::clip)
            return part.isMidi ? "MIDI clip" : "audio clip";
        if (part.kind != SongPart::Kind::track)
            return part.kind == SongPart::Kind::device ? "device" : juce::String();
        switch (part.trackKind)
        {
            case TrackKind::audio: return "audio track";
            case TrackKind::midi:  return "MIDI track";
            case TrackKind::beat:  return "beat track";
            case TrackKind::bus:   return "bus";
        }
        return {};
    }

    JUCE_DECLARE_WEAK_REFERENCEABLE (PartItem)
};

//==============================================================================
/** A folder in the tree. Opening it lists it on the browser thread (showing "Loading..." the first time); it lists
    again each time it opens, so files added outside the app show up. */
class BrowserPanel::FolderItem final : public juce::TreeViewItem
{
public:
    FolderItem (BrowserPanel& p, juce::File f, bool isPlace, juce::String shown = {})
        : panel (p), folder (std::move (f)), place (isPlace), title (shown.isEmpty() ? folder.getFileName() : std::move (shown)) {}

    const juce::File& getFolder() const  { return folder; }
    bool mightContainSubItems() override { return true; }
    juce::String getUniqueName() const override { return folder.getFileName(); }
    int getItemHeight() const override   { return ThemeLookAndFeel::theme (panel).size.browserRow; }

    void itemOpennessChanged (bool isNowOpen) override
    {
        if (! place)
            panel.setFolderOpen (folder, isNowOpen);
        if (isNowOpen)
            list();
    }

    void paintItem (juce::Graphics& g, int width, int height) override
    {
        const auto& t = ThemeLookAndFeel::theme (panel);
        paintRowName (g, t, title, t.roles.browserFolder, isSelected(), width, height);
    }

    void paintOpenCloseButton (juce::Graphics& g, const juce::Rectangle<float>& area, juce::Colour, bool) override
    {
        paintArrow (g, ThemeLookAndFeel::theme (panel), area, isOpen());
    }

    void itemClicked (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            panel.showFolderMenu (folder);
    }

    /** Lists the folder again (Refresh). `quietly`: only shows it if something came or went. */
    void list (bool quietly = false)
    {
        if (getNumSubItems() == 0)
            addSubItem (new MessageItem (panel, juce::String (juce::CharPointer_UTF8 ("Loading\xe2\x80\xa6"))));   // DRAFT wording

        auto listing = folder == juce::File() ? panel.specialListing() : [f = folder] { return listFolder (f); };
        browserThread().addJob ([listing = std::move (listing), quietly, token = std::weak_ptr<bool> (alive), this]
        {
            auto entries = listing();
            juce::MessageManager::callAsync ([token, this, quietly, entries = std::move (entries)]
            {
                if (token.expired())
                    return;
                std::vector<juce::File> now;
                for (const auto& entry : entries)
                    now.push_back (entry.file);
                if (quietly && now == filled)
                    return;
                filled = std::move (now);
                if (auto* view = getOwnerView(); quietly && view != nullptr)   // the selected sound stays selected
                    if (auto* sound = dynamic_cast<SoundItem*> (view->getSelectedItem (0)))
                        panel.revealing = sound->getFile();
                fill (entries);
            });
        });
    }

private:
    BrowserPanel& panel;
    juce::File folder;
    bool place;   // the tree's (hidden) root
    juce::String title;
    std::vector<juce::File> filled;   // what's shown
    std::shared_ptr<bool> alive = std::make_shared<bool> (true);   // listings that land after the item has gone do nothing

    void fill (const std::vector<BrowserEntry>& entries);
};

//==============================================================================
/** A song in the tree. Opening it lists its tracks, as last saved, and the folders beside it (its recordings and
    sounds). It's read each time it opens. */
class BrowserPanel::SongItem final : public juce::TreeViewItem
{
public:
    SongItem (BrowserPanel& p, juce::File f) : panel (p), file (std::move (f)) {}

    bool mightContainSubItems() override { return true; }
    juce::String getUniqueName() const override { return file.getFileName(); }
    int getItemHeight() const override   { return ThemeLookAndFeel::theme (panel).size.browserRow; }
    juce::String getTooltip() override   { return "Open it to see its tracks, or drag it into the arrangement to bring them all."; }   // DRAFT wording

    void paintItem (juce::Graphics& g, int width, int height) override
    {
        const auto& t = ThemeLookAndFeel::theme (panel);
        rowWidth = width;
        rowHeight = height;
        paintRowName (g, t, shownName (file), t.roles.browserFolder, isSelected(), width, height, "song", height);
        paintStar (g, t, juce::Rectangle<int> (width - height, 0, height, height).toFloat(), panel.isFavourite (file), isSelected());
    }
    void paintOpenCloseButton (juce::Graphics& g, const juce::Rectangle<float>& area, juce::Colour, bool) override
    {
        paintArrow (g, ThemeLookAndFeel::theme (panel), area, isOpen());
    }

    void itemOpennessChanged (bool isNowOpen) override
    {
        panel.setFolderOpen (songKey (file), isNowOpen);
        if (isNowOpen)
            list();
    }

    void itemDoubleClicked (const juce::MouseEvent& e) override
    {
        if (e.x < rowWidth - rowHeight)
            TreeViewItem::itemDoubleClicked (e);
    }

    void itemClicked (const juce::MouseEvent& e) override
    {
        if (! e.mods.isPopupMenu())
        {
            if (e.x >= rowWidth - rowHeight)
                panel.toggleFavourite (file);
            return;
        }
        juce::PopupMenu menu;
        addCommands (menu, panel, file);
        panel.addFavouriteItem (menu, file);
        menu.addSeparator();
        menu.addItem ("Show in Explorer", [f = file] { f.revealToUser(); });
        styleMenu::show (std::move (menu));
    }

    juce::var getDragSourceDescription() override { return whole (file).toDrag(); }

    static SongPart whole (const juce::File& song)
    {
        SongPart part;
        part.song = song;
        part.name = song.getFileNameWithoutExtension();
        return part;
    }

    /** What a song's right-click can do, here and in the search. DRAFT wording. */
    static void addCommands (juce::PopupMenu& menu, BrowserPanel& panel, const juce::File& song)
    {
        menu.addItem ("Add all its tracks to this song", [p = &panel, part = whole (song)] { if (p->onLoadPart != nullptr) p->onLoadPart (part); });
        menu.addItem ("Open this song", [p = &panel, song] { if (p->onOpenSong != nullptr) p->onOpenSong (song); });
    }

private:
    BrowserPanel& panel;
    juce::File file;
    int rowWidth = 0, rowHeight = 0;
    std::shared_ptr<bool> alive = std::make_shared<bool> (true);   // a song read after the item has gone does nothing

    void list()
    {
        if (getNumSubItems() == 0)
            addSubItem (new MessageItem (panel, juce::String (juce::CharPointer_UTF8 ("Loading\xe2\x80\xa6"))));   // DRAFT wording

        browserThread().addJob ([file = file, engine = &panel.engine, token = std::weak_ptr<bool> (alive), this]
        {
            auto state = readSong (*engine, file);
            std::vector<BrowserEntry> beside;
            if (songKey (file) != file)
                beside = listFolder (file.getParentDirectory());
            juce::MessageManager::callAsync ([token, this, state, beside = std::move (beside)]
            {
                if (! token.expired())
                    fill (state, beside);
            });
        });
    }

    void fill (const juce::ValueTree& state, const std::vector<BrowserEntry>& beside)
    {
        const auto listing = listSong (panel.engine, state, file);
        clearSubItems();
        for (const auto& track : listing.tracks)
            addSubItem (new PartItem (panel, track));
        if (listing.tracks.empty())
            addSubItem (new MessageItem (panel, state.isValid() ? "No tracks" : "Can't be read"));   // DRAFT wording
        panel.addEntries (*this, file.getParentDirectory(), beside, file);
    }
};

void BrowserPanel::FolderItem::fill (const std::vector<BrowserEntry>& entries)
{
    clearSubItems();
    panel.addEntries (*this, folder, entries);
    if (entries.empty())
        addSubItem (new MessageItem (panel, panel.shownSpecial == Special::thisSong && place     ? "No sounds in this song yet"   // DRAFT wording
                                           : panel.shownSpecial == Special::favourites && place ? "Star a sound to keep it here"
                                           : place && panel.places.isMissing (folder)           ? "Missing"
                                                                                                : "Empty"));
}

void BrowserPanel::addEntries (juce::TreeViewItem& to, const juce::File& folder, const std::vector<BrowserEntry>& entries, const juce::File& except)
{
    if (revealing.getParentDirectory() == folder || std::any_of (entries.begin(), entries.end(), [this] (auto& e) { return e.file == revealing; }))   // found or gone: either way, the reveal ends here
        juce::MessageManager::callAsync ([p = juce::Component::SafePointer<BrowserPanel> (this)] { if (p != nullptr) p->revealing = juce::File(); });
    for (const auto& entry : entries)
    {
        if (entry.file == except)
            continue;
        const auto isSong = isSongFile (entry.file);
        juce::TreeViewItem* item = nullptr;
        if (entry.isFolder)
            item = new FolderItem (*this, entry.file, false, except != juce::File() && entry.file.getFileName() == "assets" ? "Sounds" : "");   // DRAFT wording
        else if (isSong)
            item = new SongItem (*this, entry.file);
        else
            item = new SoundItem (*this, entry.file);
        to.addSubItem (item);
        if (entry.file == revealing)
        {
            item->setSelected (true, true);
            if (auto* view = to.getOwnerView())
                view->scrollToKeepItemVisible (item);
        }
        if ((entry.isFolder || isSong) && isFolderOpen (isSong ? songKey (entry.file) : entry.file))
            item->setOpen (true);
    }
}

//==============================================================================
/** The tree: Up/Down preview what they land on; Enter loads it. Ctrl/Shift-click selects several sounds to drag. */
class BrowserPanel::Tree final : public juce::TreeView
{
public:
    explicit Tree (BrowserPanel& p) : panel (p)
    {
        setRootItemVisible (false);
        setDefaultOpenness (false);
        setColour (backgroundColourId, juce::Colours::transparentBlack);
        setMultiSelectEnabled (true);
    }

    bool keyPressed (const juce::KeyPress& key) override
    {
        if (auto* sound = dynamic_cast<SoundItem*> (getSelectedItem (0)); sound != nullptr && key == juce::KeyPress::returnKey)
        {
            panel.load (sound->getFile());
            return true;
        }
        if (auto* part = dynamic_cast<PartItem*> (getSelectedItem (0)); part != nullptr && key == juce::KeyPress::returnKey && ! part->mightContainSubItems())
        {
            part->load();
            return true;
        }
        const auto* before = getSelectedItem (0);
        const bool handled = TreeView::keyPressed (key);
        if (auto* sound = dynamic_cast<SoundItem*> (getSelectedItem (0)); sound != nullptr && sound != before)
            panel.soundSelected (sound->getFile());
        else if (auto* part = dynamic_cast<PartItem*> (getSelectedItem (0)); part != nullptr && part != before)
            part->hear();
        return handled;
    }

private:
    BrowserPanel& panel;
};

//==============================================================================
/** Down in the search box, which would otherwise move its cursor. */
class BrowserPanel::DownKey final : public juce::KeyListener
{
public:
    explicit DownKey (std::function<void()> f) : down (std::move (f)) {}
    bool keyPressed (const juce::KeyPress& key, juce::Component*) override
    {
        if (key != juce::KeyPress::downKey)
            return false;
        down();
        return true;
    }

private:
    std::function<void()> down;
};

//==============================================================================
/** The places (named after their folders, path as the tooltip, "Missing" while the folder is gone), then
    "+ Add folder...". */
class BrowserPanel::PlaceList final : public juce::Component,
                                      public juce::TooltipClient
{
public:
    explicit PlaceList (BrowserPanel& p) : panel (p)
    {
        add.onClick = [this] { chooseFolder (panel.chooser, panel.places, [this] (const juce::File& f) { panel.showPlace (f); }); };
        addAndMakeVisible (add);
    }

    int getIdealHeight() const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto& folders = panel.places.getFolders();
        return t.space.xs + (1 + folders.size()) * t.size.browserRow + (folders.isEmpty() ? 2 * t.size.browserRow : 0)
               + t.space.xs + t.size.row + t.space.s;
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto& folders = panel.places.getFolders();
        auto area = getLocalBounds().reduced (t.space.s, 0).withTrimmedTop (t.space.xs);

        auto both = area.removeFromTop (t.size.browserRow);   // side by side: a row saved for the tree
        for (const auto special : { Special::thisSong, Special::favourites })
        {
            auto row = special == Special::thisSong ? both.removeFromLeft (both.getWidth() / 2) : both;
            if (panel.shownSpecial == special)
                paintRowHighlight (g, t, row.toFloat());
            g.setColour (t.roles.textPrimary);
            ThemeText::draw (g, t, TextStyle::list, special == Special::thisSong ? "This song" : "Favourites",   // DRAFT wording
                             row.reduced (t.space.s, 0).toFloat(), juce::Justification::centredLeft);
        }

        if (folders.isEmpty())
        {
            g.setColour (t.roles.textMuted);
            ThemeText::draw (g, t, TextStyle::body, "Add a folder of samples to browse it here",   // DRAFT wording
                             area.removeFromTop (2 * t.size.browserRow).toFloat(), juce::Justification::centredLeft, 2);
            return;
        }

        for (const auto& folder : folders)
        {
            auto row = area.removeFromTop (t.size.browserRow);
            const bool selected = panel.shownSpecial == Special::none && folder == panel.shownPlace;
            if (selected)
                paintRowHighlight (g, t, row.toFloat());

            row.reduce (t.space.s, 0);
            if (panel.places.isMissing (folder))
            {
                g.setColour (t.roles.stateWarning);
                ThemeText::draw (g, t, TextStyle::list, "Missing", row.toFloat(), juce::Justification::centredRight);   // DRAFT wording
                row.removeFromRight (juce::roundToInt (ThemeText::width (t, TextStyle::list, "Missing")) + t.space.s);
            }
            g.setColour (t.roles.textPrimary);
            ThemeText::draw (g, t, TextStyle::list, Places::nameOf (folder), row.toFloat(), juce::Justification::centredLeft);
        }
    }

    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        add.setBounds (getLocalBounds().reduced (t.space.s, 0).removeFromBottom (t.size.row + t.space.s).withTrimmedBottom (t.space.s));
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (rowAt (e.y) == 0)
            return panel.showPlace (e.x < getWidth() / 2 ? Special::thisSong : Special::favourites);
        const auto index = placeAt (e.y);
        if (index < 0)
            return;

        const auto folder = panel.places.getFolders()[index];
        panel.showPlace (folder);
        if (! e.mods.isPopupMenu())
            return;

        auto& list = panel.places;
        juce::PopupMenu menu;   // DRAFT wording
        menu.addItem ("Move up", ! list.isBuiltIn (index - 1) && ! list.isBuiltIn (index), false, [&list, index] { list.move (index, -1); });
        menu.addItem ("Move down", ! list.isBuiltIn (index) && index < list.getFolders().size() - 1, false, [&list, index] { list.move (index, 1); });
        menu.addItem ("Remove from places", ! list.isBuiltIn (index), false, [&list, index] { list.remove (index); });
        menu.addItem ("Refresh", [p = &panel] { p->refresh(); });
        menu.addSeparator();
        menu.addItem ("Show in Explorer", [folder] { folder.startAsProcess(); });
        styleMenu::show (std::move (menu));
    }

    juce::String getTooltip() override
    {
        const auto index = placeAt (getMouseXYRelative().y);
        return index >= 0 ? panel.places.getFolders()[index].getFullPathName() : juce::String();
    }

private:
    BrowserPanel& panel;
    juce::TextButton add { juce::String (juce::CharPointer_UTF8 ("+ Add folder\xe2\x80\xa6")) };

    int rowAt (int y) const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        return y >= t.space.xs ? (y - t.space.xs) / std::max (1, t.size.browserRow) : -1;
    }

    int placeAt (int y) const
    {
        const auto index = rowAt (y) - 1;   // under This song and Favourites
        return index >= 0 && index < panel.places.getFolders().size() ? index : -1;
    }
};

//==============================================================================
/** The shown sound: name, length and format over its waveform, with a line where it's playing; the Preview switch
    and the preview volume. Clicking the waveform plays from there. */
class BrowserPanel::PreviewStrip final : public juce::Component,
                                         private juce::Timer
{
public:
    PreviewStrip (Preview& p, AppPropertyStorage& s) : preview (p), storage (s)
    {
        previewSwitch.setTooltip (settings::previewOn.name);
        previewSwitch.onClick = [this] { storage.set (settings::previewOn, previewSwitch.getToggleState()); };
        syncSwitch.setTooltip (settings::previewSync.help);
        syncSwitch.onClick = [this] { storage.set (settings::previewSync, syncSwitch.getToggleState()); };

        const auto& gain = settings::previewGain;
        volume.setRange (gain.min, gain.max, gain.step);
        volume.setDoubleClickReturnValue (true, gain.usual);
        volume.onValueChange = [this]
        {
            storage.set (settings::previewGain, (float) volume.getValue());
            showSettings();   // at once: it's heard as it turns
        };
        showSettings();

        addAndMakeVisible (previewSwitch);
        addAndMakeVisible (syncSwitch);
        addAndMakeVisible (volume);
        preview.onChanged = [this] { repaint(); };
        startTimerHz (30);
    }

    ~PreviewStrip() override { preview.onChanged = nullptr; }

    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        auto area = getLocalBounds().reduced (t.space.s, t.space.xs);
        info = area.removeFromTop (juce::roundToInt (t.type.sizes.small * 1.5f));
        volume.setBounds (area.removeFromRight (std::min (area.getHeight(), t.size.knob)));
        area.removeFromRight (t.space.xs);
        const auto switchWidth = t.size.switchWidth + t.space.s
                                 + juce::roundToInt (ThemeText::width (t, TextStyle::body, previewSwitch.getButtonText())) + t.space.xs;
        auto switches = area.removeFromRight (switchWidth);
        previewSwitch.setBounds (switches.removeFromTop (switches.getHeight() / 2));
        syncSwitch.setBounds (switches);
        area.removeFromRight (t.space.s);
        wave = area;
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        paintDivider (g, *this, t, getLocalBounds().toFloat(), Side::top);

        const auto* shown = preview.getInfo();
        if (shown == nullptr)
        {
            g.setColour (t.roles.textFaint);
            ThemeText::draw (g, t, TextStyle::small, "Select a sound to hear it", info.toFloat(), juce::Justification::centredLeft);   // DRAFT wording
            return;
        }

        auto text = shown->file.getFileName();
        if (shown->wave != nullptr)
        {
            text += dot + formatSeconds (shown->seconds) + dot + formatRate (shown->rate) + " " + formatChannels (shown->channels);
            if (shown->tempo > 0.0)
                text += dot + juce::String (juce::roundToInt (shown->tempo)) + " BPM";
            if (shown->seconds > shown->decodedSeconds + 0.01)
                text += dot + "Preview: first " + juce::String (juce::roundToInt (Preview::longest)) + " s";
        }
        else
        {
            text += dot + "can't be read";   // DRAFT wording
        }
        g.setColour (t.roles.textMuted);
        ThemeText::draw (g, t, TextStyle::small, text, info.toFloat(), juce::Justification::centredLeft);

        if (shown->wave == nullptr || shown->wave->empty())
            return;

        const auto& bins = *shown->wave;
        const auto area = wave.toFloat();
        const auto binWidth = area.getWidth() / (float) bins.size();
        g.setColour (t.roles.browserWave);
        for (size_t i = 0; i < bins.size(); ++i)
        {
            const auto top = area.getCentreY() - juce::jlimit (0.0f, 1.0f, bins[i].getEnd()) * area.getHeight() / 2;
            const auto bottom = area.getCentreY() - juce::jlimit (-1.0f, 0.0f, bins[i].getStart()) * area.getHeight() / 2;
            g.fillRect (area.getX() + binWidth * (float) i, top, std::max (binWidth, 1.0f), std::max (bottom - top, 1.0f));
        }

        if (const auto at = preview.getPosition(); at >= 0.0 && shown->decodedSeconds > 0.0)
        {
            g.setColour (t.roles.browserPosition);
            const auto x = area.getX() + area.getWidth() * (float) juce::jlimit (0.0, 1.0, at / shown->decodedSeconds);
            g.fillRect (x, area.getY(), (float) t.line, area.getHeight());
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (const auto* shown = preview.getInfo(); shown != nullptr && wave.contains (e.getPosition()) && ! wave.isEmpty())
            preview.playFrom ((double) (e.x - wave.getX()) / wave.getWidth() * shown->decodedSeconds);
    }

private:
    Preview& preview;
    AppPropertyStorage& storage;
    SettingsWatcher watcher { storage, { &settings::previewOn, &settings::previewSync, &settings::previewGain }, [this] { showSettings(); } };
    juce::ToggleButton previewSwitch { "Preview" }, syncSwitch { "Sync" };
    Dial volume;
    juce::Rectangle<int> info, wave;
    double shownPosition = -1.0;
    bool wasOn = true;

    /** The switches and the volume as the settings have them, and the preview to match. */
    void showSettings()
    {
        previewSwitch.setToggleState (storage.get (settings::previewOn), juce::dontSendNotification);
        syncSwitch.setToggleState (storage.get (settings::previewSync), juce::dontSendNotification);
        volume.setValue (storage.get (settings::previewGain), juce::dontSendNotification);
        if (const auto on = previewSwitch.getToggleState(); std::exchange (wasOn, on) && ! on)
            preview.stop();   // as it's turned off; one started by hand plays on
        preview.setSync (syncSwitch.getToggleState());
        preview.setGainDb ((float) volume.getValue());
        updateVolumeTip();
    }

    void updateVolumeTip()
    {
        const auto db = volume.getValue();
        volume.setTooltip ("Preview volume: " + juce::String (db > 0.0 ? "+" : "") + juce::String (db, 1) + " dB");
    }

    void timerCallback() override
    {
        if (const auto at = preview.getPosition(); at != shownPosition)
        {
            shownPosition = at;
            repaint (wave);
        }
    }
};

//==============================================================================
/** Search results: each sound's name, and under it, dimmer, its place and folder. Clicking one previews it, as Up and
    Down do, and Enter or a double-click loads it, the same as in the tree; Ctrl/Shift-click selects several to drag. */
class BrowserPanel::ResultList final : public juce::Component,
                                       private juce::ListBoxModel
{
public:
    explicit ResultList (BrowserPanel& p) : panel (p)
    {
        list.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
        list.setMultipleSelectionEnabled (true);
        list.onKeyMove = [this] { if (const auto row = list.getSelectedRow(); isRow (row)) panel.soundSelected (found.shown[(size_t) row].file); };
        addAndMakeVisible (list);
    }

    /** Down from the search box: onto the first result. */
    void stepIn()
    {
        if (found.shown.empty())
            return;
        list.grabKeyboardFocus();
        list.selectRow (0);
        panel.soundSelected (found.shown.front().file);
    }

    void repaintRows() { list.repaint(); }

    void show (SearchResults r)
    {
        found = std::move (r);
        list.deselectAllRows();
        list.updateContent();
        list.repaint();
        resized();
    }

    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        auto area = getLocalBounds();
        footer = found.total > (int) found.shown.size() ? area.removeFromBottom (t.size.browserRow) : juce::Rectangle<int>();
        list.setBounds (area);
        list.setRowHeight (t.size.browserResult);
    }

    void paint (juce::Graphics& g) override
    {
        if (footer.isEmpty())
            return;
        const auto& t = ThemeLookAndFeel::theme (*this);
        g.setColour (t.roles.textFaint);
        ThemeText::draw (g, t, TextStyle::small, thousands ((int) found.shown.size()) + " of " + thousands (found.total)
                             + juce::String (juce::CharPointer_UTF8 (" \xe2\x80\x94 type more to narrow it")),   // DRAFT wording
                         footer.reduced (t.space.s, 0).toFloat(), juce::Justification::centredLeft);
    }

private:
    /** A list that says when the keys move its selection. */
    struct Keys final : juce::ListBox
    {
        using ListBox::ListBox;
        std::function<void()> onKeyMove;

        bool keyPressed (const juce::KeyPress& key) override
        {
            const auto before = getSelectedRow();
            const bool handled = ListBox::keyPressed (key);
            if (getSelectedRow() != before && onKeyMove != nullptr)
                onKeyMove();
            return handled;
        }
    };

    BrowserPanel& panel;
    Keys list { {}, this };
    SearchResults found;
    juce::Rectangle<int> footer;

    bool isRow (int row) const { return juce::isPositiveAndBelow (row, (int) found.shown.size()); }
    int getNumRows() override  { return (int) found.shown.size(); }

    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
    {
        if (! isRow (row))
            return;
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto& r = found.shown[(size_t) row];
        if (selected)
            paintRowHighlight (g, t, juce::Rectangle<int> (w, h).toFloat());
        auto area = juce::Rectangle<int> (w, h).reduced (t.space.s, 0);
        paintStar (g, t, area.removeFromRight (t.size.browserRow).toFloat(), panel.isFavourite (r.file), selected);
        g.setColour (t.roles.browserSound);
        ThemeText::draw (g, t, TextStyle::list, shownName (r.file), area.removeFromTop (t.size.browserRow).toFloat(), juce::Justification::centredLeft);
        g.setColour (t.roles.browserPath);
        ThemeText::draw (g, t, TextStyle::small, Places::nameOf (r.place) + (r.folder.isEmpty() ? juce::String() : dot + r.folder.replace ("/", dot)),
                         area.toFloat(), juce::Justification::topLeft);
    }

    void listBoxItemDoubleClicked (int row, const juce::MouseEvent& e) override
    {
        if (e.x < list.getVisibleRowWidth() - panel.starWidth())
            load (row);
    }
    void returnKeyPressed (int row) override                                 { load (row); }
    void load (int row)
    {
        if (! isRow (row))
            return;
        const auto r = found.shown[(size_t) row];
        if (isSongFile (r.file))   // its tracks are in the tree
            panel.showInFolder (r.file, r.place);
        else
            panel.load (r.file);
    }

    juce::var getDragSourceDescription (const juce::SparseSet<int>& rows) override
    {
        if (rows.size() == 1 && isRow (rows[0]) && isSongFile (found.shown[(size_t) rows[0]].file))
            return SongItem::whole (found.shown[(size_t) rows[0]].file).toDrag();
        juce::Array<juce::File> files;
        for (int i = 0; i < rows.size(); ++i)
            if (isRow (rows[i]))
                files.add (found.shown[(size_t) rows[i]].file);
        return SoundDropTarget::soundsDrag (files);
    }

    void listBoxItemClicked (int row, const juce::MouseEvent& e) override
    {
        if (! isRow (row))
            return;
        const auto r = found.shown[(size_t) row];
        if (! e.mods.isPopupMenu())
        {
            if (e.x >= list.getVisibleRowWidth() - panel.starWidth())
                panel.toggleFavourite (r.file);
            else if (! e.mods.isCommandDown() && ! e.mods.isShiftDown())
                panel.soundSelected (r.file);
            return;
        }
        juce::PopupMenu menu;   // DRAFT wording
        if (isSongFile (r.file))
            SongItem::addCommands (menu, panel, r.file);
        panel.addFavouriteItem (menu, r.file);
        menu.addItem ("Show in folder", [p = &panel, r] { p->showInFolder (r.file, r.place); });
        menu.addItem ("Show in Explorer", [file = r.file] { file.revealToUser(); });
        styleMenu::show (std::move (menu));
    }
};

//==============================================================================
BrowserPanel::BrowserPanel (te::Engine& e, Places& p, Preview& pr, AppPropertyStorage& s)
    : engine (e), places (p), preview (pr), storage (s),
      placeList (std::make_unique<PlaceList> (*this)), tree (std::make_unique<Tree> (*this)),
      strip (std::make_unique<PreviewStrip> (preview, storage)), results (std::make_unique<ResultList> (*this))
{
    searchBox.onTextChange = [this] { runSearch(); };
    searchBox.onEscapeKey = [this] { searchBox.clear(); runSearch(); };
    searchKeys = std::make_unique<DownKey> ([this] { if (results->isVisible()) results->stepIn(); });
    searchBox.addKeyListener (searchKeys.get());
    clearSearch.onClick = [this] { searchBox.clear(); runSearch(); };
    clearSearch.setTooltip ("Clear the search");
    soundIndex.onNotice = [this] (const juce::String& message) { if (onNotice != nullptr) onNotice (message); };

    addAndMakeVisible (searchBox);
    addChildComponent (clearSearch);
    placeView.setViewedComponent (placeList.get(), false);
    placeView.setScrollBarsShown (true, false);
    addAndMakeVisible (placeView);
    addAndMakeVisible (*tree);
    addChildComponent (*results);
    addAndMakeVisible (*strip);
    places.addChangeListener (this);
    soundIndex.addChangeListener (this);
    soundIndex.update (places);
    showPlace (places.first());
    timerCallback();
    startTimer (500);
}

BrowserPanel::~BrowserPanel()
{
    searchBox.removeKeyListener (searchKeys.get());
    places.removeChangeListener (this);
    soundIndex.removeChangeListener (this);
    tree->setRootItem (nullptr);
    if (partsFolder != juce::File())
        partsFolder.deleteRecursively();
}

juce::File BrowserPanel::presetFor (const SongPart& part)
{
    if (partsFolder == juce::File())
        partsFolder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("WorldsWorstDAW-parts-" + juce::Uuid().toString());
    // A folder for each version of each song's part, so a preset has the part's own name and is made once.
    const auto folder = partsFolder.getChildFile (juce::String::toHexString ((part.song.getFullPathName() + juce::String (part.song.getLastModificationTime().toMilliseconds())).hashCode64()))
                                   .getChildFile (part.track.toString() + "-" + (part.kind == SongPart::Kind::chain ? juce::String ("all") : part.item.toString()));
    if (const auto made = folder.findChildFiles (juce::File::findFiles, false, "*" + juce::String (presetExtension)); ! made.isEmpty())
        return made[0];
    juce::String problem;
    const auto file = presetOf (engine, part, folder, problem);
    if (problem.isNotEmpty() && onNotice != nullptr)
        onNotice (problem);
    return file;
}

void BrowserPanel::resized()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto area = getLocalBounds();
    strip->setBounds (area.removeFromBottom (t.size.browserPreview));
    auto top = area.removeFromTop (t.size.row + 2 * t.space.s).reduced (t.space.s);
    if (clearSearch.isVisible())
        clearSearch.setBounds (top.removeFromRight (top.getHeight()));
    searchBox.setBounds (top);
    // The tree is the panel's main thing: it keeps 60% (the room rule), and the places scroll in what's left.
    const auto ideal = placeList->getIdealHeight();
    placeView.setBounds (area.removeFromTop (std::min (ideal, std::max (2 * t.size.browserRow, area.getHeight() * 2 / 5))));
    placeList->setSize (placeView.getWidth() - (ideal > placeView.getHeight() ? placeView.getScrollBarThickness() : 0), ideal);
    tree->setBounds (area);
    results->setBounds (area);
    tree->setIndentSize (t.size.browserIndent);
}

void BrowserPanel::lookAndFeelChanged()
{
    resized();
    repaint();
}

bool BrowserPanel::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::F5Key)
        refresh();
    else if (key == juce::KeyPress::escapeKey)
        preview.stop();
    else
        return false;
    return true;
}

void BrowserPanel::focusSearch()
{
    searchBox.grabKeyboardFocus();
    searchBox.selectAll();
}

void BrowserPanel::runSearch()
{
    const auto searching = searchBox.getText().trim().isNotEmpty();
    if (searching)
        results->show (soundIndex.search (searchBox.getText()));
    results->setVisible (searching);
    tree->setVisible (! searching);
    clearSearch.setVisible (searchBox.getText().isNotEmpty());
    resized();
}

void BrowserPanel::refresh()
{
    soundIndex.refresh (places);
    if (root != nullptr)
        root->list();
}

void BrowserPanel::showInFolder (const juce::File& sound, const juce::File& place)
{
    searchBox.clear();
    runSearch();
    for (auto folder = sound.getParentDirectory(); folder.isAChildOf (place); folder = folder.getParentDirectory())
        openFolders.insert (folder);
    revealing = sound;
    shownPlace = juce::File();   // list it again, opening the way down to the sound
    showPlace (place);
}

void BrowserPanel::soundSelected (const juce::File& file)
{
    if (! isSampleFile (file))   // a preset or a MIDI file has nothing to play by itself yet
        return preview.stop();
    preview.show (file, storage.get (settings::previewOn));
}

void BrowserPanel::setFolderOpen (const juce::File& folder, bool open)
{
    if (open)
        openFolders.insert (folder);
    else
        openFolders.erase (folder);
}

void BrowserPanel::chooseFolder (std::unique_ptr<juce::FileChooser>& chooser, Places& places,
                                 std::function<void (const juce::File&)> then)
{
    chooser = std::make_unique<juce::FileChooser> ("Add a folder of samples", juce::File());
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                          [&places, then] (const juce::FileChooser& fc)
                          {
                              if (const auto folder = fc.getResult(); folder.isDirectory())
                              {
                                  places.add (folder);
                                  if (then != nullptr)
                                      then (folder);
                              }
                          });
}

int BrowserPanel::starWidth() const { return ThemeLookAndFeel::theme (*this).size.browserRow + ThemeLookAndFeel::theme (*this).space.s; }

std::function<std::vector<BrowserEntry>()> BrowserPanel::specialListing() const
{
    if (shownSpecial == Special::favourites)
        return [kept = places.getFavourites()] { return keptFiles (kept); };
    const auto folder = songSounds != nullptr ? songSounds() : juce::File();
    return [folder] { return folder.isDirectory() ? soundsIn (folder) : std::vector<BrowserEntry>(); };
}

void BrowserPanel::showPlace (Special special)
{
    if (special == shownSpecial && root != nullptr)
        return;

    shownSpecial = special;
    shownPlace = juce::File();
    tree->setRootItem (nullptr);
    root = std::make_unique<FolderItem> (*this, juce::File(), true);
    tree->setRootItem (root.get());
    root->setOpen (true);
    resized();
    placeList->repaint();
}

void BrowserPanel::showPlace (const juce::File& folder)
{
    if (shownSpecial == Special::none && folder == shownPlace && root != nullptr)
        return;

    shownSpecial = Special::none;
    shownPlace = folder;
    tree->setRootItem (nullptr);
    root.reset();
    if (folder != juce::File())
    {
        root = std::make_unique<FolderItem> (*this, folder, true);
        tree->setRootItem (root.get());
        root->setOpen (true);
    }
    resized();
    placeList->repaint();
}

void BrowserPanel::addPanelMenu (juce::PopupMenu& menu)
{
    menu.addItem ("Add folder...", [this] { chooseFolder (chooser, places); });
    menu.addItem ("Refresh", [this] { refresh(); });
}

void BrowserPanel::showFolderMenu (const juce::File& folder)
{
    juce::PopupMenu menu;   // DRAFT wording
    menu.addItem ("Add to places", ! places.getFolders().contains (folder), false, [this, folder] { places.add (folder); });
    menu.addItem ("Show in Explorer", [folder] { folder.startAsProcess(); });
    styleMenu::show (std::move (menu));
}

void BrowserPanel::showSoundMenu (const juce::File& file)
{
    juce::PopupMenu menu;   // DRAFT wording
    addFavouriteItem (menu, file);
    menu.addItem ("Show in Explorer", [file] { file.revealToUser(); });
    styleMenu::show (std::move (menu));
}

void BrowserPanel::addFavouriteItem (juce::PopupMenu& menu, const juce::File& file)
{
    menu.addItem (places.isFavourite (file) ? "Remove from favourites" : "Add to favourites",   // DRAFT wording
                  [p = juce::Component::SafePointer<BrowserPanel> (this), file] { if (p != nullptr) p->toggleFavourite (file); });
}

void BrowserPanel::changeListenerCallback (juce::ChangeBroadcaster* source)
{
    if (source == &soundIndex)
    {
        if (results->isVisible())
            runSearch();
        return;
    }

    soundIndex.update (places);
    results->repaintRows();
    tree->repaint();
    if (shownSpecial != Special::none)
    {
        if (shownSpecial == Special::favourites && root != nullptr)
            root->list (true);
        resized();
        placeList->repaint();
        return;
    }
    const auto& folders = places.getFolders();
    showPlace (folders.contains (shownPlace) ? shownPlace : places.first());

    // A place whose drive was unplugged reads Missing, and lists again when it's back.
    const bool missing = places.isMissing (shownPlace);
    if (root != nullptr && missing != shownPlaceWasMissing)
        root->list();
    shownPlaceWasMissing = missing;
    resized();
    placeList->repaint();
}

void BrowserPanel::timerCallback()
{
    const auto counted = soundIndex.getIndexing();
    const auto hint = counted >= 0 ? juce::String (juce::CharPointer_UTF8 ("Indexing\xe2\x80\xa6 ")) + thousands (counted) + " sounds"
                                   : juce::String ("Search");   // DRAFT wording
    if (const auto spelled = ThemeText::spelled (ThemeLookAndFeel::theme (*this), TextStyle::body, hint); spelled != searchBox.getTextToShowWhenEmpty())
    {
        searchBox.setTextToShowWhenEmpty (spelled, ThemeLookAndFeel::theme (*this).roles.textFaint);
        searchBox.repaint();
    }
    if (++ticks % 4 == 0)
    {
        places.checkMissing();   // a missing place may come back
        if (shownSpecial != Special::none && root != nullptr && isShowing())
            root->list (true);   // a recording, or another song
    }
}
} // namespace wwd
