#pragma once

#include "engine/Song.h"
#include "theme/ThemeLookAndFeel.h"

namespace wwd
{
/** The main canvas: track headers on the left, the ruler and track lanes with their clips on the right, and the
    playhead. Clips are selected, moved, trimmed and deleted here (see docs/systems/arrangement.md). */
class ArrangementView final : public juce::Component,
                              public juce::SettableTooltipClient,
                              private juce::ValueTree::Listener,
                              private juce::AsyncUpdater
{
public:
    explicit ArrangementView (te::Edit&);
    ~ArrangementView() override;

    /** Removes the selected clip, if any. */
    void deleteSelection();

    /** The track whose devices the device panel shows (the mixer shares it). Clicking a header selects it; so does
        adding a track. */
    void selectTrack (te::Track*);
    te::Track* getSelectedTrack() const;
    std::function<void (te::Track*)> onTrackSelected;

    /** Asks for the Beat view (a beat track was just added). */
    std::function<void()> onShowBeat;

    /** A pattern clip was double-clicked: open the Beat view on it. */
    std::function<void (te::Clip&)> onOpenPattern;

    void paint (juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    class TrackHeader;

    /** Right-click on a clip: Loop this clip; a pattern clip also offers another pattern, Make unique and New chance
        roll. */
    void showClipMenu (te::Clip&);

    /** A pattern clip's steps as a dot per on step and row, with a line where each repeat starts. */
    void drawPattern (juce::Graphics&, te::Clip&, juce::Rectangle<int> area);
    enum class Drag { none, ruler, loopNew, loopStart, loopEnd, move, trimStart, trimEnd };

    /** What a press in the ruler at x does: an end of the loop band moves that end, anything else the playhead. */
    Drag rulerDragAt (int x) const;

    te::Edit& edit;
    juce::Component headerColumn;   // clips the headers below the ruler
    std::vector<std::unique_ptr<TrackHeader>> headers;
    juce::TextButton addTrack { "+ Track" };
    std::map<te::EditItemID, std::unique_ptr<te::SmartThumbnail>> thumbnails;
    juce::VBlankAttachment vblank { this, [this] { updatePlayhead(); } };

    double viewStart = 0.0;         // seconds at the left edge of the lanes
    double pixelsPerSecond = 0.0;   // set from the theme on first layout
    int scrollY = 0;
    float playheadX = -1.0f;
    te::EditItemID selected, selectedTrack;

    Drag drag = Drag::none;
    te::ClipPosition dragFrom;
    double dragMouseFrom = 0.0;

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

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ArrangementView)
};
} // namespace wwd
