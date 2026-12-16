#include "Controllers.h"

namespace wwd
{
namespace
{
const juce::Identifier curveID ("wwdCurve"), lanesID ("wwdControllerLanes"), bendRangeID ("wwdBendRange");
constexpr int defaultBendRange = 2;           // semitones (DRAFT)
constexpr float centreSnap = 0.03f;           // of the lane (DRAFT)
constexpr double rampStep = 1.0 / 64.0;       // beats between ramp values at most
constexpr double resetLead = 1.0 / 512.0;     // beats before the clip's end: events at its end aren't sent

juce::UndoManager* undoOf (te::MidiClip& clip)   { return &clip.edit.getUndoManager(); }

/** The value steps a kind has: 16384 for pitch bend, 128 for the rest. */
int stepOf (int kind, int raw)   { return kind == lanes::pitchBend ? raw : raw >> 7; }
} // namespace

bool isControllerLane (int kind)
{
    return juce::isPositiveAndBelow (kind, 128) || kind == lanes::pitchBend || kind == lanes::pressure;
}

juce::String laneKindName (int kind)
{
    switch (kind)
    {
        case lanes::velocity:   return "Velocity";
        case lanes::release:    return "Release";
        case lanes::pitchBend:  return "Pitch bend";
        case lanes::pressure:   return "Channel pressure";
        case lanes::modWheel:   return "Mod wheel";
        case lanes::expression: return "Expression";
        case lanes::sustain:    return "Sustain";
        default: break;
    }
    const juce::String name (juce::MidiMessage::getControllerName (kind));
    return "CC " + juce::String (kind) + (name.isNotEmpty() ? ": " + name : juce::String());
}

juce::String laneShortName (int kind)
{
    switch (kind)
    {
        case lanes::velocity:   return "Vel";
        case lanes::release:    return "Rel";
        case lanes::pitchBend:  return "Bend";
        case lanes::pressure:   return "Press";
        case lanes::modWheel:   return "Mod";
        case lanes::expression: return "Expr";
        case lanes::sustain:    return "Sus";
        default:                return "CC " + juce::String (kind);
    }
}

const std::vector<int>& mainLaneKinds()
{
    static const std::vector<int> kinds { lanes::velocity, lanes::release, lanes::pitchBend, lanes::modWheel,
                                          lanes::expression, lanes::sustain, lanes::pressure };
    return kinds;
}

juce::Array<int> controllerKindsIn (te::MidiClip& clip)
{
    juce::Array<int> kinds;
    for (auto* e : clip.getSequence().getControllerEvents())
        if (isControllerLane (e->getType()))
            kinds.addIfNotAlreadyThere (e->getType());
    std::sort (kinds.begin(), kinds.end(), [] (int a, int b)
    {
        const auto& main = mainLaneKinds();
        const auto rank = [&] (int k) { const auto it = std::find (main.begin(), main.end(), k); return it != main.end() ? (int) (it - main.begin()) : 100 + k; };
        return rank (a) < rank (b);
    });
    return kinds;
}

juce::Array<int> shownControllerLanes (te::MidiClip& clip)
{
    if (! clip.state.hasProperty (lanesID))
        return controllerKindsIn (clip);
    juce::Array<int> shown;
    for (const auto& token : juce::StringArray::fromTokens (clip.state[lanesID].toString(), "|", {}))
        if (const auto kind = token.getIntValue(); isControllerLane (kind))
            shown.addIfNotAlreadyThere (kind);
    return shown;
}

void setShownControllerLanes (te::MidiClip& clip, const juce::Array<int>& shown)
{
    juce::StringArray tokens;
    for (auto kind : shown)
        tokens.addIfNotAlreadyThere (juce::String (kind));
    clip.state.setProperty (lanesID, tokens.joinIntoString ("|"), nullptr);
}

int bendRange (const te::MidiClip& clip)   { return clip.state.getProperty (bendRangeID, defaultBendRange); }
void setBendRange (te::MidiClip& clip, int semitones)
{
    clip.state.setProperty (bendRangeID, juce::jlimit (1, 48, semitones), undoOf (clip));
}

float toLaneValue (int kind, int raw)
{
    return kind == lanes::pitchBend ? (float) juce::jlimit (0, 16383, raw) / 16383.0f : (float) juce::jlimit (0, 127, raw >> 7) / 127.0f;
}

int fromLaneValue (int kind, float value)
{
    value = juce::jlimit (0.0f, 1.0f, value);
    return kind == lanes::pitchBend ? juce::roundToInt (value * 16383.0f) : juce::roundToInt (value * 127.0f) << 7;
}

float laneDefault (int kind)
{
    return kind == lanes::pitchBend ? toLaneValue (kind, 8192) : kind == lanes::expression ? 1.0f : 0.0f;
}

float snapToCentre (int kind, float value)
{
    const auto centre = laneDefault (lanes::pitchBend);
    return kind == lanes::pitchBend && std::abs (value - centre) <= centreSnap ? centre : value;
}

//==============================================================================
ControllerLane::ControllerLane (te::MidiClip& c, int kind) : clip (&c), type (kind) {}

std::vector<te::MidiControllerEvent*> ControllerLane::events() const
{
    std::vector<te::MidiControllerEvent*> found;
    for (auto* e : clip->getSequence().getControllerEvents())
        if (e->getType() == type)
            found.push_back (e);
    std::stable_sort (found.begin(), found.end(), [] (auto* a, auto* b) { return a->getBeatPosition() < b->getBeatPosition(); });
    return found;
}

CurvePoints ControllerLane::points() const
{
    CurvePoints points;
    for (auto* e : events())
        points.push_back ({ e->getBeatPosition().inBeats(), toLaneValue (type, e->getControllerValue()),
                            (float) e->state.getProperty (curveID, 0.0f), ! e->state.hasProperty (curveID) });
    return points;
}

int ControllerLane::add (CurvePoint p) const
{
    auto* e = clip->getSequence().addControllerEvent (te::BeatPosition::fromBeats (std::max (0.0, p.time)), type,
                                                      fromLaneValue (type, p.value), undoOf (*clip));
    if (e == nullptr)
        return -1;
    if (! p.step)
        e->state.setProperty (curveID, juce::jlimit (-0.5f, 0.5f, p.curve), undoOf (*clip));
    const auto all = events();
    return (int) (std::find (all.begin(), all.end(), e) - all.begin());
}

void ControllerLane::remove (juce::Array<int> indices) const
{
    // A clip still showing every kind it has data for keeps its lanes from now on, so emptying one doesn't hide it.
    if (! clip->state.hasProperty (lanesID))
        setShownControllerLanes (*clip, controllerKindsIn (*clip));
    const auto all = events();
    std::vector<juce::ValueTree> going;   // by state: removing one event can rebuild Tracktion's list
    for (auto i : indices)
        if (juce::isPositiveAndBelow (i, (int) all.size()))
            going.push_back (all[(size_t) i]->state);
    for (auto& state : going)
        clip->getSequence().state.removeChild (state, undoOf (*clip));
}

void ControllerLane::set (int index, CurvePoint p) const
{
    const auto all = events();
    if (! juce::isPositiveAndBelow (index, (int) all.size()))
        return;
    auto* e = all[(size_t) index];
    auto* undo = undoOf (*clip);
    e->setBeatPosition (te::BeatPosition::fromBeats (std::max (0.0, p.time)), undo);
    e->setControllerValue (fromLaneValue (type, p.value), undo);
    if (p.step)
        e->state.removeProperty (curveID, undo);
    else
        e->state.setProperty (curveID, juce::jlimit (-0.5f, 0.5f, p.curve), undo);
}

juce::String ControllerLane::text (float value) const
{
    const auto raw = fromLaneValue (type, value);
    if (type == lanes::pitchBend)
    {
        const auto semitones = (double) (raw - 8192) / (raw >= 8192 ? 8191.0 : 8192.0) * bendRange (*clip);
        return std::abs (semitones) < 0.005 ? juce::String ("0 st") : (semitones > 0 ? "+" : "") + juce::String (semitones, 2) + " st";
    }
    if (type == lanes::sustain)
        return (raw >> 7) >= 64 ? "On" : "Off";
    return juce::String (raw >> 7);
}

juce::UndoManager& ControllerLane::undo() const   { return clip->edit.getUndoManager(); }

//==============================================================================
const std::vector<std::pair<PenShape, const char*>>& penShapes()
{
    static const std::vector<std::pair<PenShape, const char*>> shapes { { PenShape::free, "Free" }, { PenShape::line, "Line" },
        { PenShape::sine, "Sine" }, { PenShape::triangle, "Triangle" }, { PenShape::square, "Square" }, { PenShape::random, "Random" } };
    return shapes;
}

CurvePoints penPoints (PenShape shape, const CurvePoints& path, double step, juce::int64 seed)
{
    CurvePoints out;
    if (path.empty())
        return out;
    if (step <= 0.0)
        step = 0.25;   // the grid is off: a 1/16
    auto first = path.front(), last = path.back();
    first.curve = last.curve = 0.0f;
    first.step = last.step = false;
    if (shape == PenShape::free)
    {
        // The mouse's samples, thinned as a recording is: one per 1/64 beat at most, and only when the value moves.
        auto samples = path;
        std::stable_sort (samples.begin(), samples.end(), [] (auto& a, auto& b) { return a.time < b.time; });
        for (const auto& p : samples)
            if (out.empty() || (p.time - out.back().time >= rampStep && std::abs (p.value - out.back().value) >= 0.005f))
                out.push_back ({ p.time, p.value, 0.0f, false });
        if (samples.size() > 1 && out.back().time != samples.back().time)
            out.push_back ({ samples.back().time, samples.back().value, 0.0f, false });
        return out;
    }
    if (first.time > last.time)
        std::swap (first, last);
    if (shape == PenShape::line || last.time - first.time < step / 2.0)
    {
        out.push_back (first);
        if (last.time > first.time)
            out.push_back (last);
        return out;
    }
    if (shape == PenShape::sine)   // eight straight pieces per step, swinging between the two ends' values
    {
        const auto pieces = (int) std::floor ((last.time - first.time) / step * 8.0 + 1.0e-9);
        const auto middle = (first.value + last.value) / 2.0f, swing = (first.value - last.value) / 2.0f;
        for (int k = 0; k <= pieces; ++k)
            out.push_back ({ first.time + k * step / 8.0, middle + swing * (float) std::cos (juce::MathConstants<double>::pi * k / 8.0), 0.0f, false });
        return out;
    }
    juce::Random random (seed);
    const auto low = std::min (first.value, last.value), high = std::max (first.value, last.value);
    const auto count = (int) std::floor ((last.time - first.time) / step + 1.0e-9);
    for (int k = 0; k <= count; ++k)
    {
        const auto value = shape == PenShape::random ? low + random.nextFloat() * (high - low) : k % 2 == 0 ? first.value : last.value;
        out.push_back ({ first.time + k * step, value, 0.0f, shape != PenShape::triangle });
    }
    return out;
}

void drawPoints (const CurveLane& lane, const CurvePoints& drawn)
{
    if (drawn.empty())
        return;
    const auto from = drawn.front().time, to = drawn.back().time;
    juce::Array<int> covered;
    const auto points = lane.points();
    for (int i = 0; i < (int) points.size(); ++i)
        if (points[(size_t) i].time >= from - 1.0e-9 && points[(size_t) i].time <= to + 1.0e-9)
            covered.add (i);
    lane.remove (covered);
    for (const auto& p : drawn)
        lane.add (p);
}

//==============================================================================
void writeControllerPlayback (te::MidiList& played, te::MidiClip& clip, juce::Range<double> shown)
{
    const auto kinds = controllerKindsIn (clip);
    if (kinds.isEmpty())
        return;

    // The lane's windows of content beats and where each lands in `played`: the clip's beats, or each repeat of its loop.
    struct Window { double from, to, offset; };
    std::vector<Window> windows;
    if (clip.isLooping())
    {
        const auto loop = clip.getLoopStartBeats().inBeats(), length = clip.getLoopLengthBeats().inBeats();
        for (int k = 0; length > 0.0 && k * length < shown.getEnd(); ++k)
            windows.push_back ({ loop, loop + length, k * length - loop });
    }
    else
        windows.push_back ({ shown.getStart(), shown.getEnd(), 0.0 });

    for (auto kind : kinds)
    {
        for (auto* e : juce::Array<te::MidiControllerEvent*> (played.getControllerEvents()))
            if (e->getType() == kind)
                played.removeControllerEvent (*e, nullptr);

        const auto points = ControllerLane (clip, kind).points();
        const auto resetAt = shown.getEnd() - resetLead;
        const auto resets = kind == lanes::pitchBend || kind == lanes::modWheel || kind == lanes::expression || kind == lanes::sustain;
        std::vector<std::pair<double, int>> sent;   // (beat in `played`, raw), in time order
        for (const auto& w : windows)
        {
            const auto from = std::max (w.from, shown.getStart() - w.offset), to = std::min (w.to, shown.getEnd() - w.offset);
            if (to <= from)
                continue;
            std::vector<std::pair<double, int>> values { { from, fromLaneValue (kind, valueAt (points, from)) } };
            for (size_t i = 0; i < points.size(); ++i)
            {
                const auto& a = points[i];
                if (a.time > from && a.time < to)
                    values.emplace_back (a.time, fromLaneValue (kind, a.value));
                if (i + 1 == points.size() || a.step)
                    continue;
                const auto& b = points[i + 1];
                const auto rawA = fromLaneValue (kind, a.value), rawB = fromLaneValue (kind, b.value);
                const auto changes = std::abs (stepOf (kind, rawB) - stepOf (kind, rawA));
                const auto count = std::min ((int) std::ceil ((b.time - a.time) / rampStep - 1.0e-9), changes);
                for (int s = 1; s < count; ++s)
                    if (const auto t = a.time + (b.time - a.time) * s / count; t > from && t < to)
                        values.emplace_back (t, fromLaneValue (kind, segmentValue (a, b, t)));
            }
            std::stable_sort (values.begin(), values.end(), [] (auto& x, auto& y) { return x.first < y.first; });
            for (size_t i = 0; i < values.size(); ++i)
                if (const auto t = values[i].first + w.offset; ! resets || t < resetAt)
                    if (i == 0 || values[i].second != sent.back().second)   // each window starts with its value
                        sent.emplace_back (t, values[i].second);
        }
        if (resets && ! sent.empty())
            sent.emplace_back (std::max (shown.getStart(), resetAt), fromLaneValue (kind, laneDefault (kind)));
        for (const auto& [beat, raw] : sent)
            played.addControllerEvent (te::BeatPosition::fromBeats (beat), kind, raw, nullptr);
    }
}

int thinControllers (te::MidiClip& clip)
{
    // A value is kept when it has moved at least 2% from the last kept one, or rests (the next is a 1/16 or more
    // away), or is the last, or returns to the default; the rest of a sweep goes (DRAFT amounts).
    constexpr double rest = 0.25;
    int removed = 0;
    for (auto kind : controllerKindsIn (clip))
    {
        const ControllerLane lane (clip, kind);
        const auto points = lane.points();
        const auto tolerance = 0.02f, home = laneDefault (kind);
        juce::Array<int> going;
        auto kept = 0;
        for (int i = 1; i < (int) points.size(); ++i)
        {
            const auto& p = points[(size_t) i];
            const auto last = i + 1 == (int) points.size();
            const auto rests = last || points[(size_t) i + 1].time - p.time >= rest;
            if (p.value == points[(size_t) kept].value || (! rests && p.value != home && std::abs (p.value - points[(size_t) kept].value) < tolerance))
                going.add (i);
            else
                kept = i;
        }
        removed += going.size();
        lane.remove (going);
    }
    return removed;
}

//==============================================================================
void deleteControllers (te::MidiClip& clip, juce::Range<double> range)
{
    for (auto kind : controllerKindsIn (clip))
    {
        const ControllerLane lane (clip, kind);
        juce::Array<int> inside;
        const auto points = lane.points();
        for (int i = 0; i < (int) points.size(); ++i)
            if (points[(size_t) i].time >= range.getStart() - 1.0e-9 && points[(size_t) i].time < range.getEnd() - 1.0e-9)
                inside.add (i);
        lane.remove (inside);
    }
}

ControllerClipboard copyControllers (te::MidiClip& clip, juce::Range<double> range)
{
    ControllerClipboard copied;
    for (auto kind : controllerKindsIn (clip))
    {
        CurveClipboard lane;
        for (auto p : ControllerLane (clip, kind).points())
            if (p.time >= range.getStart() - 1.0e-9 && p.time < range.getEnd() - 1.0e-9)
            {
                p.time -= range.getStart();
                lane.points.push_back (p);
            }
        lane.length = range.getLength();
        if (! lane.isEmpty())
            copied[kind] = lane;
    }
    return copied;
}

void pasteControllers (te::MidiClip& clip, const ControllerClipboard& copied, double at)
{
    // What's there over the copy's span goes first, once (a second kind's clearing mustn't take the first's paste).
    auto length = 0.0;
    for (const auto& [kind, lane] : copied)
        length = std::max (length, lane.length);
    deleteControllers (clip, { at, at + length });
    for (const auto& [kind, lane] : copied)
    {
        const ControllerLane target (clip, kind);
        for (auto p : lane.points)
        {
            p.time += at;
            target.add (p);
        }
    }
}

void stretchControllers (te::MidiClip& clip, juce::Range<double> from, juce::Range<double> to)
{
    if (from.getLength() <= 0.0 || to.getLength() <= 0.0)
        return;
    const auto scale = to.getLength() / from.getLength();
    for (auto kind : controllerKindsIn (clip))
    {
        // Taken out and put back, since stretched points can pass the ones after the range.
        const ControllerLane lane (clip, kind);
        const auto points = lane.points();
        juce::Array<int> inside;
        CurvePoints moved;
        for (int i = 0; i < (int) points.size(); ++i)
            if (auto p = points[(size_t) i]; p.time >= from.getStart() - 1.0e-9 && p.time < from.getEnd() - 1.0e-9)   // [start, end), as delete and copy
            {
                inside.add (i);
                p.time = to.getStart() + (p.time - from.getStart()) * scale;
                moved.push_back (p);
            }
        lane.remove (inside);
        for (const auto& p : moved)
            lane.add (p);
    }
}
} // namespace wwd
