#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <deque>

namespace wwd
{
/** View → Show frame time (theme-engine.md "Performance budget"): the last and the worst paint time over 2 s, drawn
    in the top-right corner of a window's content. A paint is timed from the window's background to the end of the
    content's paintOverChildren. Repaints of the readout itself aren't counted. */
class FrameTimeOverlay final : private juce::Timer
{
public:
    explicit FrameTimeOverlay (juce::Component& content);

    bool isShown() const { return shown; }
    void setShown (bool);
    /** Where the view sits in the content: the readout goes in its top-right corner. */
    void setViewArea (juce::Rectangle<int>);

    /** Call at the end of the content's paintOverChildren. */
    void frameDone (juce::Graphics&);

    /** The frames of the last 2 s, for a log: "<count> frames, mean <ms>, worst <ms>". */
    juce::String report() const;

private:
    void timerCallback() override;
    juce::Rectangle<int> area() const;
    double worst() const;

    juce::Component& content;
    bool shown = false;
    juce::Rectangle<int> view;
    std::deque<std::pair<double, double>> frames;   // (when, ms)
};
} // namespace wwd
