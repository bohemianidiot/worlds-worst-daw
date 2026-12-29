#pragma once

#include "engine/Mixer.h"
#include "Actions.h"
#include "InsertList.h"
#include "MixerParts.h"
#include "Panel.h"
#include "PropertiesBeside.h"
#include "Selection.h"
#include "theme/ThemeLookAndFeel.h"

namespace wwd
{
class Actions;

/** The mixer (see docs/systems/mixer.md): one channel strip per track, left to right in track order, scrolling
    sideways, with the Main strip fixed at the right edge, and Properties beside them. The strips' parts (inserts, sends,
    pan, Main's loudness) are sized and folded for all of them at once (MixerParts). Strips follow the
    song's tracks on songChanged() and read their values and meters every frame(), so they follow every change whoever
    made it (a fader under MIDI learn included). */
class MixerView final : public juce::Component,
                        public ActionScope,
                        public PropertiesBeside,
                        public MinimumContent,
                        private SongWatcher::Listener,
                        private juce::ChangeListener
{
public:
    /** The selected track's strip is outlined; clicking a strip selects its track. */
    MixerView (te::Edit&, AppPropertyStorage&, Selection&, SongWatcher&, Actions&);
    ~MixerView() override;

    void resized() override;
    void lookAndFeelChanged() override;
    void addPanelMenu (juce::PopupMenu&) override;
    /** Main and one strip, its parts folded but for one insert, with a fader short but usable. */
    juce::Point<int> minimumContent() const override;
    juce::String innerLayout() const override;
    void setInnerLayout (const juce::String&) override;

    InsertHost insertHost;   // what the strips' inserts ask of the Devices panel

private:
    class Fader;
    class SendRow;
    class PartHead;
    class PanLine;
    class Strip;

    te::Edit& edit;
    AppPropertyStorage& storage;
    juce::Viewport viewport;
    juce::Component content;
    std::vector<std::unique_ptr<Strip>> strips;
    std::unique_ptr<Strip> mainStrip;
    std::vector<std::unique_ptr<PartEdge>> stripEdges;   // each strip's right edge sizes them all
    Selection& selection;
    SongWatcher& watcher;
    Actions& actions;

    bool isSelected (const te::Track& track) const { return selection.isSelected (track); }
    void songChanged() override;
    void frame() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    MixerParts parts;
    MixerParts::Shown shown;   // what of them there's room for
    int mostInserts = 0, mostSends = 0;   // on one strip
    bool anyLatency = false;   // a track's devices add some: every strip has the line for it
    void countParts();
    void partsChanged();
    void setStripWidth (int);
    PortalDescription describe();
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MixerView)
};
} // namespace wwd
