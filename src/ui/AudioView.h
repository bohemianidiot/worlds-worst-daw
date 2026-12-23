#pragma once

#include "engine/ClipTime.h"
#include "engine/Slicing.h"
#include "Actions.h"
#include "DragFeel.h"
#include "InnerDock.h"
#include "NotesLayout.h"
#include "Panel.h"
#include "Portal.h"
#include "Selection.h"
#include "StyleMenu.h"
#include <atomic>

namespace wwd
{
/** The *Time and pitch* submenu of an audio clip's right-click, wherever it's shown. */
void addTimeAndPitch (juce::PopupMenu&, Actions&, ActionScope*);
/** The *Slice to a beat track* submenu, for one audio clip (beat.md "Slicing a loop"). */
void addSlicing (juce::PopupMenu&, const std::function<void (SliceBy)>&, bool hasMarkers);
/** What its items do, to the audio clips `targets` gives, each as one undo step. */
void handleTimeAndPitch (ActionScope&, std::function<juce::Array<te::AudioClipBase*>()> targets);

/** The Audio panel (docs/systems/time-and-pitch.md "The Audio panel"): the audio clip last selected, large, with its hits as
    ticks and its warp markers to drag onto the beat, and its tempo and pitch in Properties beside it. */
class AudioView final : public juce::Component,
                        public ActionScope,
                        public PanelMenu,
                        public InnerLayoutOwner,
                        public juce::SettableTooltipClient,
                        public DrawsElements,
                        private juce::ScrollBar::Listener,
                        private SongWatcher::Listener,
                        private juce::ChangeListener
{
public:
    AudioView (te::Edit&, AppPropertyStorage&, Selection&, SongWatcher&, Actions&);
    ~AudioView() override;

    /** The ruler was clicked: the playhead goes there (Main: the transport). */
    std::function<void (te::TimePosition)> onJump;

    /** *Slice to a beat track* was picked for the clip shown (Main). */
    std::function<void (te::WaveAudioClip&, SliceBy)> onSlice;

    void addPanelMenu (juce::PopupMenu&) override;
    bool hasProperties() const override { return true; }
    bool propertiesShown() const override { return layout.propertiesShown; }
    void showProperties (bool) override;
    juce::String innerLayout() const override { return layout.toString(); }
    void setInnerLayout (const juce::String&) override;

    const char* elementAt (juce::Point<int>) const override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override { resized(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    te::Edit& edit;
    Selection& selection;
    SongWatcher& watcher;
    Actions& actions;
    std::unique_ptr<Portal> portal;
    InnerDock dock;
    NotesLayout layout;   // only its Properties part
    juce::ScrollBar across { false };

    te::EditItemID shown;
    std::unique_ptr<te::SmartThumbnail> thumbnail;
    juce::File drawnFile;
    /** Along the panel: seconds of the sound at its own tempo, markers applied (a WarpMark's `at`). */
    double viewStart = 0.0, pixelsPerSecond = 100.0;
    int marker = -1, hover = -1;   // the one selected, the one under the mouse
    float playheadX = -1.0f;
    ScrollDirection scrollDirection;

    enum class Drag { none, marker, ruler } drag = Drag::none;
    bool moved = false;
    double grabbed = 0.0;          // from the marker to where it was pressed
    double leftAt = 0.0;           // where the drag last put it: elsewhere, something else (an undo) moved it
    bool wantsFit = false;         // a new clip, before the panel had a size

    /** The shown file's hits, found in the background. */
    struct Search { std::atomic<bool> stop { false }, done { false }; std::vector<double> found; };
    std::shared_ptr<Search> search;
    std::vector<double> hits;
    juce::ThreadPool finder { juce::ThreadPoolOptions().withNumberOfThreads (1) };

    te::WaveAudioClip* clip() const;
    /** What Properties and the menu change: every selected audio clip if the shown one is among them, else it alone. */
    juce::Array<te::AudioClipBase*> targets() const;
    void show (te::WaveAudioClip*);
    void zoomToFit();
    void setView (double start, double pixels);
    double length() const;

    juce::Rectangle<int> rulerArea() const, handlesArea() const, waveArea() const;
    juce::Rectangle<int> contentArea() const;
    float xOf (double at) const { return (float) (contentArea().getX() + (at - viewStart) * pixelsPerSecond); }
    double atX (float x) const { return viewStart + (x - (float) contentArea().getX()) / pixelsPerSecond; }
    /** The song's beat a moment of the sound falls on (the first time round, in a loop), and back. */
    double beatOf (double at) const;
    double placeOf (double beat) const;
    /** What the clip plays of the sound: its loop, or from its offset to its end. */
    juce::Range<double> played() const;
    double gridStep() const;
    int markerAt (juce::Point<int>) const;
    /** The hit nearest `sound`, if one is within a few pixels; else `sound`. */
    double nearHit (double sound) const;

    PortalDescription describe();
    void placePortal();
    void addMarkerAt (double sound);
    void removeMarker (int index);
    void showMenu (juce::Point<int>);
    void updateTooltip (juce::Point<int>);

    void scrollBarMoved (juce::ScrollBar*, double) override;
    void songChanged() override;
    void frame() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioView)
};
} // namespace wwd
