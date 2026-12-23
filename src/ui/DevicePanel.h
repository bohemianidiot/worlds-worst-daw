#pragma once

#include "ModulationRail.h"
#include "RackHead.h"
#include "SoundDrop.h"
#include "engine/Presets.h"
#include "engine/Devices.h"
#include "Selection.h"
#include "theme/ThemeLookAndFeel.h"

#include "Panel.h"

namespace wwd
{
/** The strip along the bottom of the window: the selected track's device chain, one card per device, left to right
    (see docs/systems/devices.md). It reads the chain and the parameters on every song change and every frame
    (SongWatcher), so it follows every change, whoever made it. */
class DevicePanel final : public juce::Component,
                          public SoundDropTarget,
                          public PanelMenu,
                          public MinimumContent,
                          public InnerLayoutOwner,
                          private SongWatcher::Listener,
                          private juce::ChangeListener
{
public:
    /** Shows the selected track's chain; a card's + pins by touch through the song's `learn`. */
    DevicePanel (Selection&, SongWatcher&, ControlLearn& learn);
    ~DevicePanel() override;

    /** Called with a short message for the status strip (a sample that couldn't load). */
    std::function<void (const juce::String&)> onNotice;

    /** No cards: one line, "No devices on Bass · + Device" (theme-adoption.md, DRAFT). */
    bool isEmpty() const { return cards.empty() && instrumentSlot == nullptr && rail.isEmpty(); }

    void addPanelMenu (juce::PopupMenu&) override;
    juce::Point<int> minimumContent() const override;
    /** How wide the modulation sources' column is. */
    juce::String innerLayout() const override;
    void setInnerLayout (const juce::String&) override;

    /** Scrolls to a device's card and outlines it (a beat row picked in the Beat view); nullptr for none. */
    void highlight (te::Plugin*);
    te::Plugin* getHighlighted() const { return highlighted.get(); }

    /** The device the named actions work on: the outlined one, if it's on the track shown. A click on a card picks it. */
    te::Plugin* chosen() const;
    /** Picks the device after (1) or before (-1) it, or an end of the chain with none picked. */
    void chooseNext (int step);
    /** Puts the next (1) or previous (-1) of its presets on it: stock ones, then yours, round and round. */
    void stepPreset (int step);
    bool canAdd() const { return track != nullptr; }
    void showAddMenu();

    void resized() override;
    void lookAndFeelChanged() override;

private:
    class Card;
    class InstrumentSlot;
    class Strip;

    ControlLearn& learn;
    void notice (const juce::String& message) { if (onNotice != nullptr) onNotice (message); }

    Selection& selection;
    SongWatcher& watcher;
    te::Track::Ptr track;
    te::Plugin::Ptr highlighted;
    juce::File lastPreset;   // what stepPreset() put on last: a stock preset and one of yours can share a name
    juce::Viewport viewport;
    std::unique_ptr<Strip> content;   // the cards in a row, on their racks; devices and racks are dragged along it
    std::vector<std::unique_ptr<Card>> cards;
    std::vector<std::unique_ptr<RackHead>> racks;   // as racksOf() lists them
    /** The column's right edge, to drag. */
    struct Edge final : juce::Component
    {
        std::function<void (int)> onDrag;
        int from = 0;
        Edge() { setMouseCursor (juce::MouseCursor::LeftRightResizeCursor); }
        void mouseDown (const juce::MouseEvent&) override { from = getX(); }
        void mouseDrag (const juce::MouseEvent& e) override { onDrag (from + e.getEventRelativeTo (getParentComponent()).getDistanceFromDragStartX()); }
    } railEdge;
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
    void changeListenerCallback (juce::ChangeBroadcaster*) override { setTrack (selection.getTrack()); }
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

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DevicePanel)
};
} // namespace wwd
