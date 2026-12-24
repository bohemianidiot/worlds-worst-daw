#pragma once

#include "Modulation.h"
#include <unordered_map>

namespace wwd
{
/** When a note starts, and what a Keys source would make of it. */
struct NoteMoment
{
    double seconds = 0.0;   // song time
    bool lanes = true;      // controls count as their automation has them there; off (a cell's own time), as they're set
    int key = 60, velocity = 100;
};

/** What a source gives at a moment of the song, worked out from its settings rather than heard (modulation.md "What each
    source gives a note"), so playing, drawing and exporting agree. For a source in the song's time it's what Tracktion's own
    modifier gives a knob there. A random one rolls for itself, the same each time. Message thread; made for one pass over
    some notes, as it looks each control up once. */
class SourceReading
{
public:
    explicit SourceReading (te::Edit& e) : edit (e) {}

    /** A source's level, as ModSource::level gives it (a Follower's is nothing: it hears sound, which comes later). */
    float levelAt (const ModSource&, const NoteMoment&);
    /** The same for a source by its id; nothing for one that isn't there. */
    float levelAt (const juce::String& source, const NoteMoment&);
    /** A control's value, moved by its sources. */
    float valueAt (te::AutomatableParameter&, const NoteMoment&);

private:
    struct Control
    {
        std::vector<std::pair<ModSource, float>> sources;
        bool hasLane;
    };
    struct Walk { float jump = -1.0f; bool bothWays = false; std::vector<float> values; };

    te::Edit& edit;
    std::unordered_map<te::AutomatableParameter*, Control> controls;
    std::unordered_map<juce::String, ModSource> found;
    std::map<juce::String, Walk> walks;
    int depth = 0;

    /** Where a source that goes round is: whole rounds since the song's start, and the part of one. */
    struct Round { juce::int64 whole; float part; };
    Round roundAt (te::AutomatableParameter& speed, te::AutomatableParameter& restart, te::AutomatableParameter& rate, const NoteMoment&, float startAt);
    float walked (const juce::String& id, juce::int64 step, float jump, bool bothWays);
};
} // namespace wwd
