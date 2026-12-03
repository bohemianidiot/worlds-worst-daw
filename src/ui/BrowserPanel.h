#pragma once

#include "Knob.h"
#include "engine/Browser.h"
#include "engine/Preview.h"
#include <set>

namespace wwd
{
/** The sample browser (see docs/systems/browser.md): the places, the selected place's folder tree, and the preview
    strip. It belongs to the window, not the song, so it survives song changes. Its right edge drags to resize it. */
class BrowserPanel final : public juce::Component,
                           private juce::ChangeListener,
                           private juce::Timer
{
public:
    BrowserPanel (Places&, Preview&, AppPropertyStorage&);
    ~BrowserPanel() override;

    /** The width it wants, within the theme's limits. */
    int getWantedWidth() const;
    std::function<void()> onWidthChanged;

    void paint (juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

    class FolderItem;
    class SoundItem;

    /** A sound was clicked or arrowed onto: show it, and play it if Preview is on. */
    void soundSelected (const juce::File&);

    /** Folders remember being open while the app runs. */
    void setFolderOpen (const juce::File&, bool);
    bool isFolderOpen (const juce::File& f) const { return openFolders.contains (f); }

    /** Asks for a folder (Windows' folder picker) and adds it to the places. `then` gets the folder. */
    static void chooseFolder (std::unique_ptr<juce::FileChooser>&, Places&, std::function<void (const juce::File&)> then = {});

    /** Right-click menus. */
    void showFolderMenu (const juce::File&);
    void showSoundMenu (const juce::File&);

private:
    class PlaceList;
    class Tree;
    class PreviewStrip;

    Places& places;
    Preview& preview;
    AppPropertyStorage& storage;
    std::unique_ptr<PlaceList> placeList;
    std::unique_ptr<Tree> tree;
    std::unique_ptr<PreviewStrip> strip;
    std::unique_ptr<FolderItem> root;
    juce::File shownPlace;
    bool shownPlaceWasMissing = false;
    std::set<juce::File> openFolders;   // in every place, while the app runs
    std::unique_ptr<juce::FileChooser> chooser;
    int width = 0, widthAtDragStart = 0;

    void showPlace (const juce::File&);
    bool overEdge (int x) const;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;   // the places changed
    void timerCallback() override;                                     // a missing place may come back

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BrowserPanel)
};
} // namespace wwd
