#pragma once

#include "engine/Modulation.h"
#include "theme/ThemeLookAndFeel.h"

namespace wwd
{
/** Learn mode's tint over `area` (style devices/learning): what a touch or a click would be taken from. */
void paintLearning (juce::Graphics&, const Theme&, juce::Rectangle<float> area, float radius);

/** Lies over a control and shows only while Map to... (modulation.md) waits for a source this control can take. Lit, it takes
    the next click before the control does: that connects the two, and Shift goes on to another. */
class MapSpot final : public juce::Component,
                      public juce::SettableTooltipClient
{
public:
    /** Over a parameter's control. */
    explicit MapSpot (te::AutomatableParameter&);
    /** Over anything else in a song: whether it can take the source, and what a click does. */
    MapSpot (std::function<te::Edit*()>, std::function<bool (const ModSource&)> takes, std::function<void (ControlLearn&, const ModSource&, bool another)> chosen);

    /** Polled by the control it's over. */
    void refresh();
    /** Connects as a click does (Enter, with the keys on its control). False if it isn't lit. */
    bool choose (bool another);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    std::function<te::Edit*()> edit;
    std::function<bool (const ModSource&)> takes;
    std::function<void (ControlLearn&, const ModSource&, bool)> chosen;
    ModSource waiting() const;   // the source to connect, if this can take it
};

/** Map to... for a source: waits for clicks on ours (MapSpot) and grabs in plugins' windows. Each connects in an undo step of
    its own, at the first amount, unless the source moves that already; `connected` then hears of it. */
void startMapping (const ModSource&, std::function<void (const ModSource&, te::AutomatableParameter&)> connected);
/** While Map to... waits, has it hear plugins added since it began. */
void mapNewPlugins (te::Edit&);
} // namespace wwd
