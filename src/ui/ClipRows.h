#pragma once

#include "Portal.h"
#include "engine/AudioEngine.h"

namespace wwd
{
/** The clips a Properties panel is about, and what their rows need of its window. */
struct ClipSubject
{
    te::Edit& edit;
    std::function<juce::Array<te::Clip*>()> clips;
    std::function<double()> gridStep = [] { return 0.25; };   // beats: what a drag of Start or Length moves by
    std::function<void()> changed = [] {};                    // after each change
};

/** A value of several clips at once, one row each (properties-portal.md "Other windows"): every window that shows a clip
    takes its rows from here, so they read and undo alike. Their ids are `prefix` and the value ("arrangement.clip" +
    ".gain"). The audio ones act on the audio clips among them, and show when there is one. */
struct ClipRows
{
    juce::String prefix;
    ClipSubject subject;

    PortalRow name() const;
    PortalRow colour() const;
    /** The earliest one's place; the rest keep their distance from it. */
    PortalRow start() const;
    /** On the timeline, how long it lasts; in a cell, how long it goes before it comes round. */
    PortalRow length() const;
    PortalRow loopLength() const;
    PortalRow repeat() const;
    PortalRow muted() const;
    PortalRow gain() const;
    PortalRow transpose() const;
    /** Melodic or Percussive: how it's stretched. */
    PortalRow sound() const;
    /** Fade in and out, each with its shape while there is one. */
    std::vector<PortalRow> fades() const;
};

/** "Kick 2", or "3 clips selected". */
juce::String clipsHeading (const juce::Array<te::Clip*>&);

/** What the Mute action does to these clips: "Mute clip", or "Unmute clips" when all are silent. */
juce::String clipMuteName (const juce::Array<te::Clip*>&);

/** A fade's shapes, from the quickest to rise to the slowest: the order a drag goes through them. */
struct FadeShape { te::AudioFadeCurve::Type type; const char* name; };
const std::array<FadeShape, 4>& fadeShapes();
} // namespace wwd
