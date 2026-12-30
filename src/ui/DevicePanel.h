#pragma once

#include "ModulationRail.h"
#include "RackHead.h"
#include "ClipDrag.h"
#include "SoundDrop.h"
#include "engine/Slicing.h"
#include "engine/Presets.h"
#include "engine/Devices.h"
#include "engine/SongPiece.h"
#include "Selection.h"
#include "theme/ThemeLookAndFeel.h"

#include "Actions.h"
#include "Panel.h"

namespace wwd
{
/** The strip along the bottom of the window: the selected track's device chain, one card per device, left to right
    (see docs/systems/devices.md). It reads the chain and the parameters on every song change and every frame
    (SongWatcher), so it follows every change, whoever made it. */
class DevicePanel final : public juce::Component,
                          public ActionScope,
                          public SoundDropTarget,
                          public PanelMenu,
                          public MinimumContent,
                          public InnerLayoutOwner,
                          private SongWatcher::Listener,
                          private juce::ChangeListener
{
public:
    /** Shows the selected track's chain; a card's + pins by touch through the song's `learn`. */
    DevicePanel (Selection&, SongWatcher&, ControlLearn& learn, Actions&, SongPiece& clipboard);
    ~DevicePanel() override;

    /** Called with a short message for the status strip (a sample that couldn't load). */
    std::function<void (const juce::String&)> onNotice;

    /** Set by the app: the sounds of clips dropped on a Sampler. */
    ClipSoundsOf soundsOfClips;

    /** No cards: one line, "No devices on Bass · + Device" (theme-adoption.md, DRAFT). */
    bool isEmpty() const { return cards.empty() && racks.empty() && instrumentSlot == nullptr && rail.isEmpty(); }

    void addPanelMenu (juce::PopupMenu&) override;
    /** *Stay on this track* (workspaces.md "Held on Main"): what's picked in the song no longer changes the chain shown.
        On Main it's part of the layout; on another track it lasts while the song is open. */
    std::optional<bool> heldOn() const override { return held; }
    void setHeld (bool) override;
    /** Lets go if it's held on a track other than this one (a mixer strip's device is being shown). */
    void showingTrack (te::Track&);
    juce::Point<int> minimumContent() const override;
    /** How wide the modulation sources' column is. */
    juce::String innerLayout() const override;
    void setInnerLayout (const juce::String&) override;

    /** Scrolls to a device's card and outlines it (a beat row picked in the Beat view); nullptr for none. */
    void highlight (te::Plugin*);
    te::Plugin* getHighlighted() const { return highlighted.get(); }

    /** What the named actions work on: the one device, rack or modulation source outlined, if it's on the track shown.
        A press on its card, its head or its chip picks it. */
    te::Plugin* chosen() const;
    Rack chosenRack() const;
    ModSource chosenSource() const;
    void pickRack (const Rack&);
    void pickSource (const ModSource&);

    /** For the mixer's inserts, on the track shown: the + Device menu, dropping from `from` (nullptr: this panel's
        button); and the right-click of a device, or with none of a rack, which picks it. */
    void showAddMenu (juce::Component* from = nullptr);
    void showMenuFor (te::Plugin*, const Rack&);

    /** The actions here that work from any panel (the app hands them on); `opens`: the panel is shown first. */
    struct Everywhere { const char* id; bool opens; };
    static const std::vector<Everywhere>& everywhere();

    void resized() override;
    void lookAndFeelChanged() override;

private:
    class Card;
    class InstrumentSlot;
    class Strip;

    ControlLearn& learn;
    Actions& actions;
    SongPiece& clipboard;
    void notice (const juce::String& message) { if (onNotice != nullptr) onNotice (message); }

    Selection& selection;
    SongWatcher& watcher;
    te::Track::Ptr track;
    te::Plugin::Ptr highlighted;
    juce::String rackPicked, sourcePicked;   // ids: at most one of the three is picked
    /** A press on a card, a rack's head or a source's card, their knobs and buttons too, picks it. */
    struct Picker final : juce::MouseListener
    {
        explicit Picker (DevicePanel& p) : panel (p) {}
        void mouseDown (const juce::MouseEvent&) override;
        DevicePanel& panel;
    };
    Picker picker { *this };
    juce::File lastPreset;   // what stepPreset() put on last: a stock preset and one of yours can share a name
    juce::Viewport viewport;
    std::unique_ptr<Strip> content;   // the cards in a row, on their racks; devices and racks are dragged along it
    std::vector<std::unique_ptr<Card>> cards;
    std::vector<std::unique_ptr<RackHead>> racks;   // as racksOf() lists them
    PartEdge railEdge;   // the column's right edge
    int railWidth = 0;   // 0: the theme's
    bool wasEmpty = false;
    int widthOfRail() const;
    ModulationRail rail;                       // left of the cards, which scroll beside it
    std::unique_ptr<SourceCard> sourceCard;    // the source picked in it, first among the cards
    juce::Label hint;
    juce::TextButton addDevice { "+ Device" };
    std::unique_ptr<InstrumentSlot> instrumentSlot;   // first on a MIDI track with no instrument

    // Presets dropped anywhere but on a card they fit go on the track.
    bool takesFile (const juce::File& file) const override { return track != nullptr && takesPreset (*track, file); }
    bool wantsSounds (const juce::Array<juce::File>& files) override { return files.size() == 1; }
    bool soundsOver (const juce::Array<juce::File>&, juce::Point<int>) override { addDevice.setToggleState (true, juce::dontSendNotification); return true; }
    void soundsGone() override { addDevice.setToggleState (false, juce::dontSendNotification); }
    void dropSounds (const juce::Array<juce::File>&, juce::Point<int>) override;

    /** Sampler, then each instrument plugin. On a MIDI track each one replaces the instrument; on a beat track the
        Sampler is a new row and the plugins are greyed. */
    juce::PopupMenu instrumentMenu();

    void setTrack (te::Track*);
    void pick (te::Plugin*);
    void pickOnly (te::Plugin*, const juce::String& rack, const juce::String& source);
    /** A clip dropped on a Sampler, or (nullptr) where the track's instrument goes: it plays the clip's sound. */
    void takeClip (te::Clip&, SamplerPlugin*);
    void addActions();
    bool canAdd() const { return track != nullptr; }
    /** What stands in the row: the devices, and an empty chain's strip for each of those. */
    juce::Array<te::Plugin*> standing() const;
    /** Picks the device or rack after (1) or before (-1) the one picked, as they stand, or an end with none picked. */
    void chooseNext (int step);
    void chooseNextSource (int step);
    /** Puts the next (1) or previous (-1) of its presets on the picked device: stock ones, then yours, round and round. */
    void stepPreset (int step);
    /** The picked device, or all of the picked rack's; none for a source. */
    juce::Array<te::Plugin*> chosenDevices() const;
    void bringIntoView (juce::Rectangle<int>);
    void showPicked();   // brings the picked device or rack into view, as the chain now stands
    void paste (const SongPiece&);
    void addEdits (juce::PopupMenu&);   // cut, copy, paste and duplicate
    void rename();
    void saveRack();
    void showDeviceMenu (te::Plugin&);
    void showRackMenu (const Rack&);
    void showSourceMenu (const ModSource&);
    /** The knobs of what's picked get the keys (Knob). */
    std::vector<Knob*> chosenKnobs() const;
    void changeListenerCallback (juce::ChangeBroadcaster*) override { if (! selection.isHoldingClip() && ! held) setTrack (selection.getTrack()); }
    /** Reads the song: rows or cards for what's there, and their values. */
    void refresh();
    void songChanged() override;
    void frame() override { if (isShowing()) refresh(); }
    void layoutCards();
    /** Where a device shows: its card, or the folded rack it's in. */
    juce::Rectangle<int> boundsShowing (te::Plugin&) const;
    /** Follows which racks there are, what's in them and which are folded. True if any of that changed. */
    bool refreshRacks();
    juce::StringArray rackShape;
    bool held = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DevicePanel)
};
} // namespace wwd
