#include "FrameTimeOverlay.h"
#include "theme/ThemeText.h"
#include "theme/Material.h"
#include "theme/ThemeLookAndFeel.h"
#include "theme/ThemedWindow.h"

namespace wwd
{
FrameTimeOverlay::FrameTimeOverlay (juce::Component& c) : content (c) {}

void FrameTimeOverlay::setShown (bool on)
{
    shown = on;
    frames.clear();
    if (on)
        startTimerHz (4);
    else
        stopTimer();
    content.repaint (area());
}

void FrameTimeOverlay::setViewArea (juce::Rectangle<int> area)
{
    content.repaint (this->area());
    view = area;
}

juce::Rectangle<int> FrameTimeOverlay::area() const
{
    // Over the top-right of the view.
    const auto& t = ThemeLookAndFeel::theme (content);
    return juce::Rectangle<int> (2 * t.size.fieldWide, t.size.row)
        .withPosition (view.getRight() - 2 * t.size.fieldWide - t.space.s, view.getY() + t.space.s);
}

void FrameTimeOverlay::frameDone (juce::Graphics& g)
{
    if (! shown)
        return;

    const auto now = juce::Time::getMillisecondCounterHiRes();
    if (! area().contains (g.getClipBounds()))
        if (const auto* window = content.findParentComponentOfClass<ThemedWindow>(); window != nullptr && window->paintStarted != 0)
        {
            frames.emplace_back (now, juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - window->paintStarted) * 1000.0);
            while (frames.size() > 1 && frames.front().first < now - 2000.0)
                frames.pop_front();
        }

    const auto& t = ThemeLookAndFeel::theme (content);
    const auto& screen = t.material (MaterialRole::screen);
    const auto box = area().toFloat();
    paintMaterial (g, box, screen, { t, &content });
    const auto text = frames.empty() ? juce::String ("Frame: -")
                                     : "Frame " + juce::String (frames.back().second, 1) + " ms, worst " + juce::String (worst(), 1);
    g.setColour (textColour (t, screen, t.roles.textPrimary));
    ThemeText::draw (g, t, TextStyle::readout, text, box.reduced ((float) t.space.s, 0), juce::Justification::centredLeft);
}

double FrameTimeOverlay::worst() const
{
    auto out = 0.0;
    for (const auto& f : frames)
        out = std::max (out, f.second);
    return out;
}

juce::String FrameTimeOverlay::report() const
{
    auto sum = 0.0;
    for (const auto& f : frames)
        sum += f.second;
    return juce::String ((int) frames.size()) + " frames, mean " + juce::String (frames.empty() ? 0.0 : sum / (double) frames.size(), 1)
           + " ms, worst " + juce::String (worst(), 1) + " ms";
}

void FrameTimeOverlay::timerCallback()
{
    content.repaint (area());
}
} // namespace wwd
