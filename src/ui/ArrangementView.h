#pragma once

#include "engine/Song.h"
#include "SoundDrop.h"
#include "Selection.h"
#include "engine/Editing.h"
#include "engine/Grid.h"
#include "theme/ThemeLookAndFeel.h"

namespace wwd
{
/** The main canvas: track headers on the left, the ruler and track lanes with their clips on the right, and the
    playhead. Clips are selected, moved, trimmed and deleted here (see docs/systems/arrangement.md). Sounds dropped on an
    audio lane (from the browser or Explorer) become clips there; under the last track, a new track (browser.md). */
class ArrangementView final : public juce::Component,
                              public juce::SettableTooltipClient,
                              public SoundDropTarget,
                              private juce::ValueTree::Listener,
                              private juce::AsyncUpdater,
                              private juce::ChangeListener
{
public:
    /** Clicking a header selects its track, adding a track selects it, clicking a clip selects it (all in `selection`). */
    ArrangementView (te::Edit&, Selection&);
    ~ArrangementView() override;

    /** Removes the selected clips, if any, as one undo step. */
    void deleteSelection();

    /** `time` on the song's grid at the current zoom (docs/systems/editing.md, 7.5); unchanged while Alt is held. */
    te::TimePosition snapped (te::TimePosition time) const;

    /** Asks for the Beat view (a beat track was just added). */
    std::function<void()> onShowBeat;

    /** A pattern clip was double-clicked: open the Beat view on it. */
    std::function<void (te::Clip&)> onOpenPattern;

    /** Enter or double-click in the browser: the sound as a clip at the playhead on the selected track, if that takes
        sounds. */
    void loadSound (const juce::File&);

    /** A dropped sound that couldn't be used, in plain words for the status strip. */
    std::function<void (const juce::String&)> onNotice;

    void paint (juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    class TrackHeader;

    /** Right-click on a clip: Loop this clip; a pattern clip also offers another pattern, Make unique and New chance
        roll. */
    void showClipMenu (te::Clip&);

    /** A pattern clip's steps as a dot per on step and row, with a line where each repeat starts. */
    void drawPattern (juce::Graphics&, te::Clip&, juce::Rectangle<int> area);
    enum class Drag { none, ruler, loopNew, loopStart, loopEnd, move, trimStart, trimEnd, gain, box, fadeIn, fadeOut, crossfade };

    /** What a press in the ruler at x does: an end of the loop band moves that end, anything else the playhead. */
    Drag rulerDragAt (int x) const;

    te::Edit& edit;
    Selection& selection;
    juce::Component headerColumn;   // clips the headers below the ruler
    std::vector<std::unique_ptr<TrackHeader>> headers;
    juce::TextButton addTrack { "+ Track" };
    juce::TextButton gridButton;   // over the headers, beside the ruler: shows and sets the grid
    void showGridMenu();
    std::map<te::EditItemID, std::unique_ptr<te::SmartThumbnail>> thumbnails;
    juce::VBlankAttachment vblank { this, [this] { updatePlayhead(); } };

    double viewStart = 0.0;         // seconds at the left edge of the lanes
    double pixelsPerSecond = 0.0;   // set from the theme on first layout
    int scrollY = 0;
    float playheadX = -1.0f;
    te::EditItemID dragClip;        // the clip being moved or trimmed

    /** Sounds dragged over the lanes: where they'd go (`track` == the track count: a new track under the rest). */
    struct SoundsOver
    {
        juce::Array<juce::File> files;
        double length = 0.0;    // all of them end to end, in seconds
        int track = -1;         // -1: they wouldn't drop here
        te::TimePosition start;
    };
    SoundsOver soundsHover;

    bool wantsSounds (const juce::Array<juce::File>&) override { return true; }
    bool soundsOver (const juce::Array<juce::File>&, juce::Point<int>) override;
    void soundsGone() override;
    void dropSounds (const juce::Array<juce::File>&, juce::Point<int>) override;
    void drop (te::AudioTrack*, te::TimePosition, const juce::Array<juce::File>&);

    Drag drag = Drag::none;
    te::ClipPosition dragFrom;          // the clip under the mouse, as the drag began
    std::vector<ClipFrom> movedFrom;    // every selected clip, as a move began
    int dragTrackFrom = 0;
    float gainFrom = 0.0f;
    te::EditItemID crossfadeLeft;       // the clip before the join whose crossfade is dragged
    double joinFrom = 0.0;              // where that join was, in seconds
    double dragMouseFrom = 0.0;
    juce::Rectangle<int> box;           // the selection box being drawn
    juce::Array<te::Clip*> boxKeeps;    // clips selected before a Ctrl box began
    te::EditItemID hovered;             // the clip under the mouse: only it shows its fade handles

    /** Where a clip's gain line sits in its bounds: 0 dB a fifth down, -48 dB (and silence) at the bottom (DRAFT). */
    static float gainY (juce::Rectangle<int> clipArea, float db);
    static float gainAt (juce::Rectangle<int> clipArea, float y);
    void selectInBox();
    /** Where an audio clip's handles sit (x): its fade-in and fade-out squares' centres, and the join with the clip
        before it, if it has one. Hit-testing and drawing both use this. */
    struct Handles
    {
        float fadeIn = 0.0f, fadeOut = 0.0f;
        te::AudioClipBase* left = nullptr;
        float join = 0.0f;
    };
    Handles handlesOf (te::AudioClipBase&) const;
    /** An audio clip's fade curves and, when it's hovered, its fade handles. (Join handles are drawn after every clip.) */
    void drawFades (juce::Graphics&, te::AudioClipBase&, juce::Rectangle<int> clipArea);

    juce::Rectangle<int> rulerArea() const;
    juce::Rectangle<int> lanesArea() const;
    float timeToX (double seconds) const;
    double xToTime (float x) const;
    int trackTop (int index) const;
    te::AudioTrack* trackAt (int y) const;
    juce::Rectangle<int> clipBounds (te::Clip&, int trackIndex) const;
    te::Clip* clipAt (juce::Point<int>, Drag& mode) const;
    te::SmartThumbnail* thumbnailFor (te::WaveAudioClip&);
    void clampScroll();
    void rebuildHeaders();
    void updatePlayhead();

    // The transport writes its position into the Edit continuously while playing; the playhead has its own redraw.
    // Of the transport, only the loop (the ruler's band) needs a repaint.
    void valueTreePropertyChanged (juce::ValueTree& tree, const juce::Identifier& id) override
    {
        if (! tree.hasType (te::IDs::TRANSPORT))
            triggerAsyncUpdate();
        else if (id == te::IDs::looping || id == te::IDs::loopPoint1 || id == te::IDs::loopPoint2)
            repaint (rulerArea());
    }
    void valueTreeChildAdded (juce::ValueTree&, juce::ValueTree&) override               { triggerAsyncUpdate(); }
    void valueTreeChildRemoved (juce::ValueTree&, juce::ValueTree&, int) override        { triggerAsyncUpdate(); }
    void handleAsyncUpdate() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ArrangementView)
};
} // namespace wwd
