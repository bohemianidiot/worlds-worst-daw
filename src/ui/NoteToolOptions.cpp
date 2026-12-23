#include "NoteToolOptions.h"
#include "engine/AudioEngine.h"

namespace wwd
{
namespace
{
/** Every option with the name it's saved under (a number with its lowest and highest). */
template <typename Options, typename Visit>
    requires std::is_same_v<std::remove_const_t<Options>, NoteToolOptions>
void visit (Options& o, Visit&& v)
{
    v ("hearMoves", o.hearMoves);
    v ("pen", o.pen);
    v ("penStep", o.penStep);
    v ("newLength", o.newLength);
    v ("fixedLength", o.fixedLength);
    v ("newVelocity", o.newVelocity);
    v ("velocity", o.velocity, 1, 127);
    v ("velocityLow", o.velocityLow, 1, 127);
    v ("velocityHigh", o.velocityHigh, 1, 127);
    v ("paintRuns", o.paintRuns);
    v ("cuts", o.cuts);
    v ("offGrid", o.offGrid);
    v ("pieces", o.pieces);
    v ("pieceLength", o.pieceLength);
    v ("keepVelocity", o.keepVelocity);
    v ("secondVelocity", o.secondVelocity, 1, 127);
    v ("erases", o.erases);
    v ("onePitch", o.onePitch);
    v ("lineSnaps", o.lineSnaps);
    v ("glide", o.glide);
}

template <typename Options, typename Visit>
    requires std::is_same_v<std::remove_const_t<Options>, NoteViewOptions>
void visit (Options& o, Visit&& v)
{
    v ("otherClips", o.otherClips);
    v ("otherClipsStrength", o.otherClipsStrength, 0, NoteViewOptions::strongest);
    v ("from", o.from);
    v ("follow", o.follow);
    v ("velocityAsStrength", o.velocityAsStrength);
    v ("hearKeys", o.hearKeys);
    v ("velocityLane", o.velocityLane);
    v ("dataLanes", o.dataLanes);
    v ("bendSnap", o.bendSnap, 0, 25);
}

/** The last value of each choice, so a setting from a newer version opens as the default. */
constexpr int lastOf (PenShape)                  { return (int) PenShape::random; }
constexpr int lastOf (NoteToolOptions::Length)   { return (int) NoteToolOptions::Length::fixed; }
constexpr int lastOf (NoteToolOptions::Velocity) { return (int) NoteToolOptions::Velocity::random; }
constexpr int lastOf (NoteToolOptions::Cuts)     { return (int) NoteToolOptions::Cuts::selected; }
constexpr int lastOf (NoteToolOptions::Erases)   { return (int) NoteToolOptions::Erases::points; }

constexpr int lastOf (NoteViewOptions::From)     { return (int) NoteViewOptions::From::picked; }
constexpr int lastOf (NoteViewOptions::Follow)   { return (int) NoteViewOptions::Follow::smooth; }

constexpr auto toolsStoredAs = "notes.toolOptions", viewStoredAs = "notes.viewOptions";

template <typename Options>
juce::String write (const Options& options)
{
    auto* o = new juce::DynamicObject();
    const juce::var json (o);
    visit (options, [o] (const char* name, const auto& value, auto...)
    {
        using T = std::decay_t<decltype (value)>;
        if constexpr (std::is_same_v<T, TimeValue>)
            o->setProperty (name, value.toString());
        else if constexpr (std::is_enum_v<T>)
            o->setProperty (name, (int) value);
        else
            o->setProperty (name, value);
    });
    return juce::JSON::toString (json, true);
}

template <typename Options>
Options read (const juce::String& text)
{
    Options options;
    const auto json = juce::JSON::parse (text);
    visit (options, [&json] (const char* name, auto& value, auto... limits)
    {
        using T = std::decay_t<decltype (value)>;
        if (! json.hasProperty (name))
            return;
        const auto saved = json[name];
        if constexpr (std::is_same_v<T, TimeValue>)
        {
            if (const auto v = TimeValue::fromString (saved.toString()); v && v->amount > 0.0)
                value = *v;
        }
        else if constexpr (std::is_enum_v<T>)
        {
            if (juce::isPositiveAndNotGreaterThan ((int) saved, lastOf (value)))
                value = (T) (int) saved;
        }
        else if constexpr (sizeof... (limits) == 2)
            value = juce::jlimit (limits..., (int) saved);
        else
            value = (T) saved;
    });
    return options;
}
} // namespace

double NoteToolOptions::penStepBeats (double grid) const
{
    return std::max (shortest, penStep.toBeats ({ grid > 0.0 ? grid : 0.25, 2.0 }));   // a note value or grid steps: the tempo doesn't matter
}

void NoteToolOptions::wheelPenStep (double direction, bool free)
{
    const auto steps = penStep.unit == TimeUnit::gridSteps;
    const auto power = std::log2 (penStep.amount);
    const auto next = free ? power + 0.25 * direction
                           : direction > 0.0 ? std::floor (power + 1.0 + 1.0e-9) : std::ceil (power - 1.0 - 1.0e-9);   // the next whole power of two
    penStep.amount = juce::jlimit (steps ? penStepsMin : penNoteMin, steps ? penStepsMax : penNoteMax, std::pow (2.0, next));
}

juce::String NoteToolOptions::toString() const                              { return write (*this); }
NoteToolOptions NoteToolOptions::fromString (const juce::String& text)      { return read<NoteToolOptions> (text); }
NoteToolOptions NoteToolOptions::load (AppPropertyStorage* storage)         { return storage != nullptr ? fromString (storage->getPortalState (toolsStoredAs)) : NoteToolOptions(); }
void NoteToolOptions::save (AppPropertyStorage* storage) const              { if (storage != nullptr) storage->setPortalState (toolsStoredAs, toString()); }

juce::String NoteViewOptions::toString() const                              { return write (*this); }
NoteViewOptions NoteViewOptions::fromString (const juce::String& text)      { return read<NoteViewOptions> (text); }
NoteViewOptions NoteViewOptions::load (AppPropertyStorage* storage)         { return storage != nullptr ? fromString (storage->getPortalState (viewStoredAs)) : NoteViewOptions(); }
void NoteViewOptions::save (AppPropertyStorage* storage) const              { if (storage != nullptr) storage->setPortalState (viewStoredAs, toString()); }
} // namespace wwd
