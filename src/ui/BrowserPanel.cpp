#include "BrowserPanel.h"
#include "theme/ThemeText.h"
#include "StyleMenu.h"
#include "SoundDrop.h"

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

void paintRowName (juce::Graphics& g, const Theme& t, const juce::String& name, juce::Colour colour, bool selected,
                   int width, int height)
{
    if (selected)
    {
        g.setColour (t.roles.surfaceHighlight);
        g.fillRect (0, 0, width, height);
    }
    if (t.partsOf ("browser/list").listDividers)
    {
        g.setColour (t.roles.divider);
        g.fillRect (0, height - t.line, width, t.line);
    }
    g.setColour (colour);
    ThemeText::draw (g, t, TextStyle::list, name, { (float) (width - t.space.xs), (float) height }, juce::Justification::centredLeft);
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
        paintRowName (g, t, file.getFileName(), t.roles.browserSound, isSelected(), width, height);
    }

    void itemClicked (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            panel.showSoundMenu (file);
        else if (! e.mods.isCommandDown() && ! e.mods.isShiftDown())
            panel.soundSelected (file);
    }

    void itemDoubleClicked (const juce::MouseEvent&) override { panel.load (file); }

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
};

//==============================================================================
/** A folder in the tree. Opening it lists it on the browser thread (showing "Loading..." the first time); it lists
    again each time it opens, so files added outside the app show up. */
class BrowserPanel::FolderItem final : public juce::TreeViewItem
{
public:
    FolderItem (BrowserPanel& p, juce::File f, bool isPlace) : panel (p), folder (std::move (f)), place (isPlace) {}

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
        paintRowName (g, t, folder.getFileName(), t.roles.browserFolder, isSelected(), width, height);
    }

    void paintOpenCloseButton (juce::Graphics& g, const juce::Rectangle<float>& area, juce::Colour, bool) override
    {
        const auto& t = ThemeLookAndFeel::theme (panel);
        const auto size = area.getHeight() * 0.22f;
        const auto c = area.getCentre();
        juce::Path arrow;
        if (isOpen())
            arrow.addTriangle (c.x - size, c.y - size * 0.6f, c.x + size, c.y - size * 0.6f, c.x, c.y + size * 0.8f);
        else
            arrow.addTriangle (c.x - size * 0.6f, c.y - size, c.x - size * 0.6f, c.y + size, c.x + size * 0.8f, c.y);
        g.setColour (t.roles.textFaint);
        g.fillPath (arrow);
    }

    void itemClicked (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            panel.showFolderMenu (folder);
    }

    /** Lists the folder again (Refresh). */
    void list()
    {
        if (getNumSubItems() == 0)
            addSubItem (new MessageItem (panel, juce::String (juce::CharPointer_UTF8 ("Loading\xe2\x80\xa6"))));   // DRAFT wording

        browserThread().addJob ([folder = folder, token = std::weak_ptr<bool> (alive), this]
        {
            auto entries = listFolder (folder);
            juce::MessageManager::callAsync ([token, this, entries = std::move (entries)]
            {
                if (! token.expired())
                    fill (entries);
            });
        });
    }

private:
    BrowserPanel& panel;
    juce::File folder;
    bool place;   // the tree's (hidden) root
    std::shared_ptr<bool> alive = std::make_shared<bool> (true);   // listings that land after the item has gone do nothing

    void fill (const std::vector<BrowserEntry>& entries)
    {
        if (panel.revealing.getParentDirectory() == folder)   // found or gone: either way, the reveal ends here
            juce::MessageManager::callAsync ([p = juce::Component::SafePointer<BrowserPanel> (&panel)] { if (p != nullptr) p->revealing = juce::File(); });
        clearSubItems();
        for (const auto& entry : entries)
        {
            if (entry.isFolder)
            {
                auto* item = new FolderItem (panel, entry.file, false);
                addSubItem (item);
                if (panel.isFolderOpen (entry.file))
                    item->setOpen (true);
            }
            else
            {
                auto* item = new SoundItem (panel, entry.file);
                addSubItem (item);
                if (entry.file == panel.revealing)
                {
                    item->setSelected (true, true);
                    if (auto* view = getOwnerView())
                        view->scrollToKeepItemVisible (item);
                }
            }
        }
        if (entries.empty())
            addSubItem (new MessageItem (panel, place && panel.places.isMissing (folder) ? "Missing" : "Empty"));   // DRAFT wording
    }
};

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
        const auto* before = getSelectedItem (0);
        const bool handled = TreeView::keyPressed (key);
        if (auto* sound = dynamic_cast<SoundItem*> (getSelectedItem (0)); sound != nullptr && sound != before)
            panel.soundSelected (sound->getFile());
        return handled;
    }

private:
    BrowserPanel& panel;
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
        return t.space.xs + (folders.isEmpty() ? 2 * t.size.browserRow : folders.size() * t.size.browserRow)
               + t.space.xs + t.size.row + t.space.s;
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto& folders = panel.places.getFolders();
        auto area = getLocalBounds().reduced (t.space.s, 0).withTrimmedTop (t.space.xs);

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
            const bool selected = folder == panel.shownPlace;
            if (selected)
            {
                g.setColour (t.roles.surfaceHighlight);
                g.fillRoundedRectangle (row.toFloat(), (float) t.radius.s);
            }

            row.reduce (t.space.s, 0);
            if (panel.places.isMissing (folder))
            {
                g.setColour (t.roles.stateWarning);
                ThemeText::draw (g, t, TextStyle::list, "Missing", row.toFloat(), juce::Justification::centredRight);   // DRAFT wording
                row.removeFromRight (juce::roundToInt (ThemeText::width (t, TextStyle::list, "Missing")) + t.space.s);
            }
            g.setColour (t.roles.textPrimary);
            ThemeText::draw (g, t, TextStyle::list, folder.getFileName(), row.toFloat(), juce::Justification::centredLeft);
        }
    }

    void resized() override
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        add.setBounds (getLocalBounds().reduced (t.space.s, 0).removeFromBottom (t.size.row + t.space.s).withTrimmedBottom (t.space.s));
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto index = placeAt (e.y);
        if (index < 0)
            return;

        const auto folder = panel.places.getFolders()[index];
        panel.showPlace (folder);
        if (! e.mods.isPopupMenu())
            return;

        auto& list = panel.places;
        juce::PopupMenu menu;   // DRAFT wording
        menu.addItem ("Move up", index > 0, false, [&list, index] { list.move (index, -1); });
        menu.addItem ("Move down", index < list.getFolders().size() - 1, false, [&list, index] { list.move (index, 1); });
        menu.addItem ("Remove from places", [&list, index] { list.remove (index); });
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

    int placeAt (int y) const
    {
        const auto& t = ThemeLookAndFeel::theme (*this);
        const auto index = (y - t.space.xs) / std::max (1, t.size.browserRow);
        return y >= t.space.xs && index < panel.places.getFolders().size() ? index : -1;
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
        previewSwitch.setToggleState (storage.getPreviewOn(), juce::dontSendNotification);
        previewSwitch.setTooltip ("Play sounds as you select them.");
        previewSwitch.onClick = [this]
        {
            storage.setPreviewOn (previewSwitch.getToggleState());
            if (! previewSwitch.getToggleState())
                preview.stop();
        };

        volume.setRange (Preview::minGainDb, Preview::maxGainDb, 0.1);
        volume.setValue (storage.getPreviewGainDb(), juce::dontSendNotification);
        volume.setDoubleClickReturnValue (true, Preview::defaultGainDb);
        volume.onValueChange = [this]
        {
            storage.setPreviewGainDb ((float) volume.getValue());
            preview.setGainDb ((float) volume.getValue());
            updateVolumeTip();
        };
        preview.setGainDb ((float) volume.getValue());
        updateVolumeTip();

        addAndMakeVisible (previewSwitch);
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
        previewSwitch.setBounds (area.removeFromRight (switchWidth).withSizeKeepingCentre (switchWidth, t.size.row));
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
    juce::ToggleButton previewSwitch { "Preview" };
    Dial volume;
    juce::Rectangle<int> info, wave;
    double shownPosition = -1.0;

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
            g.fillAll (t.roles.surfaceHighlight);
        auto area = juce::Rectangle<int> (w, h).reduced (t.space.s, 0);
        g.setColour (t.roles.browserSound);
        ThemeText::draw (g, t, TextStyle::list, r.file.getFileName(), area.removeFromTop (t.size.browserRow).toFloat(), juce::Justification::centredLeft);
        g.setColour (t.roles.browserPath);
        ThemeText::draw (g, t, TextStyle::small, r.place.getFileName() + (r.folder.isEmpty() ? juce::String() : dot + r.folder.replace ("/", dot)),
                         area.toFloat(), juce::Justification::topLeft);
    }

    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override { if (isRow (row)) panel.load (found.shown[(size_t) row].file); }
    void returnKeyPressed (int row) override                                 { if (isRow (row)) panel.load (found.shown[(size_t) row].file); }

    juce::var getDragSourceDescription (const juce::SparseSet<int>& rows) override
    {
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
            if (! e.mods.isCommandDown() && ! e.mods.isShiftDown())
                panel.soundSelected (r.file);
            return;
        }
        juce::PopupMenu menu;   // DRAFT wording
        menu.addItem ("Show in folder", [p = &panel, r] { p->showInFolder (r.file, r.place); });
        menu.addItem ("Show in Explorer", [file = r.file] { file.revealToUser(); });
        styleMenu::show (std::move (menu));
    }
};

//==============================================================================
BrowserPanel::BrowserPanel (Places& p, Preview& pr, AppPropertyStorage& s)
    : places (p), preview (pr), storage (s),
      placeList (std::make_unique<PlaceList> (*this)), tree (std::make_unique<Tree> (*this)),
      strip (std::make_unique<PreviewStrip> (preview, storage)), results (std::make_unique<ResultList> (*this))
{
    searchBox.onTextChange = [this] { runSearch(); };
    searchBox.onEscapeKey = [this] { searchBox.clear(); runSearch(); };
    clearSearch.onClick = [this] { searchBox.clear(); runSearch(); };
    clearSearch.setTooltip ("Clear the search");
    soundIndex.onNotice = [this] (const juce::String& message) { if (onNotice != nullptr) onNotice (message); };

    addAndMakeVisible (searchBox);
    addChildComponent (clearSearch);
    addAndMakeVisible (*placeList);
    addAndMakeVisible (*tree);
    addChildComponent (*results);
    addAndMakeVisible (*strip);
    places.addChangeListener (this);
    soundIndex.addChangeListener (this);
    soundIndex.update (places);
    width = storage.getBrowserWidth (ThemeLookAndFeel::theme (*this).size.browserWidth);
    showPlace (places.getFolders()[0]);
    timerCallback();
    startTimer (500);
    ThemeLookAndFeel::setZone (*this, Zone::browser);
}

BrowserPanel::~BrowserPanel()
{
    places.removeChangeListener (this);
    soundIndex.removeChangeListener (this);
    tree->setRootItem (nullptr);
}

int BrowserPanel::getWantedWidth() const
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    return juce::jlimit (t.size.browserWidthMin, t.size.browserWidthMax, width);
}

void BrowserPanel::paint (juce::Graphics& g)
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    paintPanel (g, *this, t, getLocalBounds().toFloat());
    paintDivider (g, *this, t, getLocalBounds().toFloat(), Side::right);
}

void BrowserPanel::resized()
{
    const auto& t = ThemeLookAndFeel::theme (*this);
    auto area = getLocalBounds().withTrimmedRight (t.size.edgeGrab);
    strip->setBounds (area.removeFromBottom (t.size.browserPreview));
    auto top = area.removeFromTop (t.size.row + 2 * t.space.s).reduced (t.space.s);
    if (clearSearch.isVisible())
        clearSearch.setBounds (top.removeFromRight (top.getHeight()));
    searchBox.setBounds (top);
    placeList->setBounds (area.removeFromTop (placeList->getIdealHeight()));
    tree->setBounds (area);
    results->setBounds (area);
    tree->setIndentSize (t.size.browserIndent);
}

void BrowserPanel::lookAndFeelChanged()
{
    resized();
    repaint();
}

bool BrowserPanel::overEdge (int x) const
{
    return x >= getWidth() - ThemeLookAndFeel::theme (*this).size.edgeGrab;
}

void BrowserPanel::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (overEdge (e.x) ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
}

void BrowserPanel::mouseDown (const juce::MouseEvent&)
{
    widthAtDragStart = getWantedWidth();
}

void BrowserPanel::mouseDrag (const juce::MouseEvent& e)
{
    if (! overEdge (e.getMouseDownX()))
        return;
    width = widthAtDragStart + e.getDistanceFromDragStartX();
    width = getWantedWidth();
    storage.setBrowserWidth (width);
    if (onWidthChanged != nullptr)
        onWidthChanged();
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
    preview.show (file, storage.getPreviewOn());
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

void BrowserPanel::showPlace (const juce::File& folder)
{
    if (folder == shownPlace && root != nullptr)
        return;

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
    menu.addItem ("Show in Explorer", [file] { file.revealToUser(); });
    styleMenu::show (std::move (menu));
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
    const auto& folders = places.getFolders();
    showPlace (folders.contains (shownPlace) ? shownPlace : folders[0]);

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
        places.checkMissing();   // a missing place may come back
}
} // namespace wwd
