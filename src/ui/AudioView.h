#pragma once

#include "engine/ClipTime.h"
#include "engine/LoopTempo.h"
#include "engine/Slicing.h"
#include "Actions.h"
#include "DragFeel.h"
#include "EmptyState.h"
#include "PropertiesBeside.h"
#include "Selection.h"
#include "StyleMenu.h"
#include "Tools.h"
#include <atomic>

namespace wwd
{
/** The *Time and pitch* submenu of an audio clip's right-click, wherever it's shown. */
void addTimeAndPitch (juce::PopupMenu&, Actions&, ActionScope*);
/** The *Slice to a beat track* submenu, for one audio clip (beat.md "Slicing a loop"). */
void addSlicing (juce::PopupMenu&, Actions&, ActionScope*);
/** What its items do, to the clip `target` gives (only a sound on the timeline). */
void handleSlicing (ActionScope&, std::function<te::Clip*()> target, std::function<void (te::WaveAudioClip&, SliceBy)> slice);
/** What its items do, to the audio clips `targets` gives, each as one undo step. `notice`: says what went wrong. */
void handleTimeAndPitch (ActionScope&, std::function<juce::Array<te::AudioClipBase*>()> targets, std::function<void (const juce::String&)> notice);

/** The Audio panel (docs/systems/time-and-pitch.md "The Audio panel"): the audio clip last selected, large, with its hits as
    ticks and its warp markers to drag onto the beat, and its tempo and pitch in Properties beside it. */
class AudioView final : public juce::Component,
                        public ActionScope,
                        public PropertiesBeside,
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

    /** Something went wrong (Main: the status bar). */
    std::function<void (const juce::String&)> onNotice;

    /** What the clip's length says its tempo may be, while nobody has said it (time-and-pitch.md "Finding its tempo"). */
    std::vector<TempoOffer> offers() const;
    void take (TempoOffer);

    /** The Arrangement's actions, which a stretch of the song selected here is for (Main). */
    std::function<const ActionScope*()> arrangement;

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
    bool keyPressed (const juce::KeyPress&) override;
    bool keyStateChanged (bool) override { tools.keysChanged(); return false; }
    void focusLost (FocusChangeType) override { tools.stopBorrowing(); }

    /** Its tools (tools.md "Audio"). */
    ToolSet& getTools() { return tools; }

private:
    te::Edit& edit;
    Selection& selection;
    SongWatcher& watcher;
    Actions& actions;
    juce::ScrollBar across { false };
    ToolSet tools { *this, actions, {
        { Tool::pointer, "notes.pointerTool", "Moves warp markers; drag on the sound to select a stretch of it in the song. Double-click adds or removes a marker" },
        { Tool::marker, "tool.marker", "A click pins the sound there with a warp marker, on a hit if one's near; drag on to move it. Click one to remove it" },
        { Tool::split, "notes.splitTool", "A line shows where a click cuts the clip in two, in the song; Alt cuts off the grid",
          { "clip.sliceHits", "clip.sliceMarkers", "clip.sliceBeats", "clip.sliceEighths", "clip.sliceSixteenths" } } } };
    ToolRow toolRow { tools };
    EmptyState empty;   // with no audio clip

    te::EditItemID shown;
    std::unique_ptr<te::SmartThumbnail> thumbnail;
    juce::File drawnFile;
    /** Along the panel: seconds of the sound at its own tempo, markers applied (a WarpMark's `at`). */
    double viewStart = 0.0, pixelsPerSecond = 100.0;
    int marker = -1, hover = -1;   // the one selected, the one under the mouse
    float playheadX = -1.0f;
    ScrollDirection scrollDirection;

    enum class Drag { none, marker, ruler, range } drag = Drag::none;
    bool moved = false;
    bool removes = false;          // the Marker tool pressed a marker: let go without a drag, it goes
    double grabbed = 0.0;          // from the marker to where it was pressed; for a stretch, where it began
    std::optional<double> cutAt;   // the Split tool's line, as a place
    double leftAt = 0.0;           // where the drag last put it: elsewhere, something else (an undo) moved it
    bool wantsFit = false;         // a new clip, before the panel had a size

    /** The shown file's hits, found in the background. */
    struct Search { std::atomic<bool> stop { false }, done { false }; std::vector<double> found; };
    std::shared_ptr<Search> search;
    std::vector<double> hits;
    int tapsShown = 0;   // how many taps Properties counts
    juce::ThreadPool finder { juce::ThreadPoolOptions().withNumberOfThreads (1) };

    te::WaveAudioClip* clip() const;
    /** What Properties and the menu change: every selected audio clip if the shown one is among them, else it alone. */
    juce::Array<te::AudioClipBase*> targets() const;
    void show (te::WaveAudioClip*);
    void zoomToFit();
    void setView (double start, double pixels);
    double length() const;

    juce::Rectangle<int> toolsArea() const, rulerArea() const, handlesArea() const, waveArea() const;
    float xOf (double at) const { return (float) ((at - viewStart) * pixelsPerSecond); }
    double atX (float x) const { return viewStart + x / pixelsPerSecond; }
    /** The song's beat a moment of the sound falls on (the first time round, in a loop), and back. */
    double beatOf (double at) const;
    double placeOf (double beat) const;
    /** What the clip plays of the sound: its loop, or from its offset to its end. */
    juce::Range<double> played() const;
    double gridStep() const;
    double snapped (double at, bool free) const;
    /** When a place is heard in the song, the first time round. */
    te::TimePosition timeOf (double at) const;
    /** Whether Split can cut at a place: inside a clip of the arrangement, not on a frozen track. */
    bool cuts (double at) const;
    void cut (double at);
    int markerAt (juce::Point<int>) const;
    /** The hit nearest `sound`, if one is within a few pixels; else `sound`. */
    double nearHit (double sound) const;

    PortalDescription describe();
    bool hasSubject() const override { return clip() != nullptr; }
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
