#include "Automation.h"
#include "RowChannels.h"
#include "Devices.h"
#include "Modulation.h"
#include "RackChains.h"
#include "Mixer.h"
#include <set>

namespace wwd
{
namespace
{
const juce::Identifier lanesID ("wwdLanes"), lanesOpenID ("wwdLanesOpen");
} // namespace

juce::String laneIdOf (te::AutomatableParameter& param)
{
    auto* plugin = param.getPlugin();
    if (plugin != nullptr)
        return plugin->itemID.toString() + ":" + param.paramID;
    if (dynamic_cast<te::MacroParameter*> (&param) != nullptr)
        return "macro:" + param.paramID;
    if (auto* modifier = dynamic_cast<te::Modifier*> (&param.automatableEditElement))   // a source's own control (Modulation.h)
        return modifier->itemID.toString() + ":" + param.paramID;
    return {};
}

te::AutomatableParameter* findLane (te::Edit& edit, const juce::String& laneId)
{
    const auto owner = laneId.upToFirstOccurrenceOf (":", false, false), param = laneId.fromFirstOccurrenceOf (":", false, false);
    if (owner == "macro")
        return te::getMacroParameterForID (edit, te::EditItemID::fromString (param)).get();
    const auto id = te::EditItemID::fromString (owner);
    if (const auto plugin = te::findPluginForID (edit, id))
        return plugin->getAutomatableParameterByID (param).get();
    if (const auto modifier = te::findModifierForID (edit, id))
        return modifier->getAutomatableParameterByID (param).get();
    return nullptr;
}

juce::Array<te::AutomatableParameter*> automatableParameters (te::Track& track)
{
    juce::Array<te::AutomatableParameter*> params;
    if (auto* fader = faderOf (track))
    {
        params.add (fader->volParam.get());
        params.add (fader->panParam.get());
    }
    for (auto* send : ownSendsOf (track))
        params.add (send->gain.get());
    for (auto* device : deviceChain (track))
    {
        params.addArray (shownParameters (*device));
        for (auto* p : device->getAutomatableParameters())
            if (p->hasAutomationPoints())
                params.addIfNotAlreadyThere (p);
    }
    for (auto* part : chainParts (track))
        if (roleOf (*part) == PluginRole::rack)
            params.addArray (part->getAutomatableParameters());
    for (const auto& source : sourcesOf (track))
        for (const auto& control : source.controls())
            params.add (control.param);
    return params;
}

juce::String laneName (te::AutomatableParameter& param)
{
    auto* plugin = param.getPlugin();
    if (auto* fader = dynamic_cast<te::VolumeAndPanPlugin*> (plugin); fader != nullptr && roleOf (*fader) == PluginRole::mixer)
        return &param == fader->panParam.get() ? "Pan" : "Volume";
    if (auto* send = dynamic_cast<te::AuxSendPlugin*> (plugin))
        return "Send: " + (busOf (*send) != nullptr ? busOf (*send)->getName() : juce::String ("?"));
    if (plugin != nullptr && roleOf (*plugin) == PluginRole::rack)
    {
        const auto chain = rackOf (*plugin);
        auto* track = plugin->getOwnerTrack();
        return (track != nullptr ? findRack (*track, chain.parent()).name() + " " : juce::String()) + chain.name() + ": " + param.getParameterName();
    }
    if (plugin != nullptr)
        return plugin->getName() + ": " + param.getParameterName();
    if (auto* macro = dynamic_cast<te::MacroParameter*> (&param))
        return ModSource { {}, macro }.name();
    if (auto* modifier = dynamic_cast<te::Modifier*> (&param.automatableEditElement))
    {
        const ModSource source { modifier, {} };
        for (const auto& control : source.controls())
            if (control.param == &param)
                return source.name() + ": " + control.name;
    }
    return param.getParameterName();
}

bool isAutomated (te::AutomatableParameter& param)
{
    return param.hasAutomationPoints() && ! param.getCurve().bypass.get();
}

namespace
{
/** What a track's lanes show the first time they open (or after every lane was hidden): the parameters with points,
    or Volume. */
juce::Array<te::AutomatableParameter*> firstLanes (te::Track& track)
{
    juce::Array<te::AutomatableParameter*> lanes;
    for (auto* p : automatableParameters (track))
        if (p->hasAutomationPoints())
            lanes.add (p);
    if (lanes.isEmpty())
        if (auto* fader = faderOf (track))
            lanes.add (fader->volParam.get());
    return lanes;
}
} // namespace

juce::Array<te::AutomatableParameter*> shownLanes (te::Track& track)
{
    juce::Array<te::AutomatableParameter*> lanes;
    if (! track.state.hasProperty (lanesID))
        return firstLanes (track);

    for (const auto& id : juce::StringArray::fromTokens (track.state[lanesID].toString(), "|", {}))
        if (auto* p = findLane (track.edit, id))
            lanes.addIfNotAlreadyThere (p);
    return lanes;
}

void setShownLanes (te::Track& track, const juce::Array<te::AutomatableParameter*>& lanes)
{
    juce::StringArray ids;
    for (auto* p : lanes)
        ids.addIfNotAlreadyThere (laneIdOf (*p));
    track.state.setProperty (lanesID, ids.joinIntoString ("|"), nullptr);
}

bool lanesOpen (te::Track& track)            { return track.state[lanesOpenID] && ! shownLanes (track).isEmpty(); }   // its lanes may have gone with their devices
void setLanesOpen (te::Track& track, bool open)
{
    if (open && shownLanes (track).isEmpty())
        setShownLanes (track, firstLanes (track));   // the first opening's choice stays; none left: start again
    track.state.setProperty (lanesOpenID, open, nullptr);
}

void showLane (te::AutomatableParameter& param)
{
    auto* track = param.getTrack();
    if (track == nullptr)
        return;
    setLanesOpen (*track, true);
    auto lanes = shownLanes (*track);
    if (! lanes.contains (&param))
    {
        lanes.add (&param);
        setShownLanes (*track, lanes);
    }
}

bool isLaneOn (te::AutomatableParameter& param)   { return ! param.getCurve().bypass.get(); }
void setLaneOn (te::AutomatableParameter& param, bool on)
{
    // Through the undo manager: Tracktion's own bypass setter skips it.
    param.getCurve().state.setProperty (te::IDs::bypass, ! on, &param.getEdit().getUndoManager());
    param.updateFromAutomationSources (param.getEdit().getTransport().getPosition());
}

te::AutomationMode modeOf (te::Track& track)  { return track.automationMode.get(); }
void setMode (te::Track& track, te::AutomationMode mode)
{
    track.edit.getUndoManager().beginNewTransaction();
    track.automationMode = mode;
}

juce::String modeName (te::AutomationMode mode)
{
    switch (mode)
    {
        case te::AutomationMode::read:  return "Read";
        case te::AutomationMode::touch: return "Touch";
        case te::AutomationMode::latch: return "Latch";
        case te::AutomationMode::write: return "Write";
    }
    return {};
}

AutomationPasses::AutomationPasses (te::Edit& e) : edit (e)
{
    edit.getTransport().addChangeListener (this);
    watchParameters();
}

AutomationPasses::~AutomationPasses()
{
    edit.getTransport().removeChangeListener (this);
    unwatchParameters();
}

void AutomationPasses::changeListenerCallback (juce::ChangeBroadcaster*)
{
    const auto now = edit.getTransport().isPlaying();
    if (now && ! playing)
    {
        edit.getUndoManager().beginNewTransaction();
        watchParameters();
    }
    if (playing && ! now)
        playStopped();   // after Tracktion's own punch-out: its record manager listened to the transport first
    playing = now;
}

void AutomationPasses::watchParameters()
{
    unwatchParameters();
    for (auto* param : allControls (edit))
    {
        param->addListener (this);
        watched.add (param);
        if (param->hasActiveModifierAssignments())
            settings[param] = param->getCurrentExplicitValue();
    }
}

void AutomationPasses::unwatchParameters()
{
    for (auto* param : watched)
        param->removeListener (this);
    watched.clear();
    passes.clear();
    settings.clear();
}

void AutomationPasses::recordingStatusChanged (te::AutomatableParameter& param)
{
    auto& transport = edit.getTransport();
    if (param.isCurrentlyRecording())
    {
        // Each controller's pass is its own undo step (a mouse touch already began one), so an edit made while the
        // song plays doesn't split it.
        edit.getUndoManager().beginNewTransaction();
        if (auto* track = param.getTrack())
        {
            auto& pass = passes[&param] = { param.getCurve().state.createCopy(), track->automationMode.get(), false, {}, 0.0, 0.0f };
            const auto was = settings.find (&param);   // none: modulated since playing began
            pass.rest = was != settings.end() ? was->second : param.getCurrentExplicitValue();
        }
        return;
    }

    const auto pass = passes.find (&param);
    if (pass == passes.end())
        return;
    if (! transport.isPlaying() || ! transport.isPlayContextActive())
    {
        pass->second.stopped = true;   // Stop: finished in playStopped, after Tracktion's punch-out
        return;
    }
    if (pass->second.mode == te::AutomationMode::touch)   // a release
    {
        constexpr auto touchReturn = te::TimeDuration::fromSeconds (0.25);
        const auto release = transport.getCurrentPlaybackContext()->getPosition();
        const auto back = release + touchReturn;
        auto& curve = param.getCurve();
        writeHand (param, pass->second);
        const auto returnTo = valueBefore (param, pass->second, back);
        const auto held = curve.getValueAt (release);
        curve.removePointsInRegion ({ release, back + te::TimeDuration::fromSeconds (1.0e-6) });
        curve.addPoint (release, held, 0.0f);
        curve.addPoint (back, returnTo, 0.0f);
    }
    passes.erase (pass);
}

void AutomationPasses::parameterChanged (te::AutomatableParameter& param, float)
{
    if (! param.hasActiveModifierAssignments())
        return;
    const auto value = param.getCurrentExplicitValue();
    settings[&param] = value;
    const auto pass = passes.find (&param);
    auto* playback = edit.getTransport().getCurrentPlaybackContext();
    if (pass == passes.end() || playback == nullptr || ! param.isCurrentlyRecording())
        return;
    // Going round a loop, the newest time over a stretch is the one kept.
    auto& [before, mode, stopped, hand, last, rest] = pass->second;
    const auto now = playback->getPosition().inSeconds();
    if (now >= last)
        hand.erase (hand.upper_bound (last), hand.upper_bound (now));
    hand[now] = value;
    last = now;
}

namespace
{
std::set<std::pair<double, float>> pointsIn (const te::AutomationCurve& curve)
{
    std::set<std::pair<double, float>> points;
    for (int i = 0; i < curve.getNumPoints(); ++i)
        points.insert ({ curve.getPointTime (i).inSeconds(), curve.getPointValue (i) });
    return points;
}
} // namespace

void AutomationPasses::writeHand (te::AutomatableParameter& param, const Pass& pass)
{
    if (pass.hand.empty())
        return;
    constexpr double block = 0.012;   // the value was written up to a block before it was noted here
    auto& curve = param.getCurve();
    te::AutomationCurve was ({}, pass.before);
    was.setOwnerParameter (&param);
    const auto old = pointsIn (was);
    for (int i = 0; i < curve.getNumPoints(); ++i)
    {
        const auto time = curve.getPointTime (i).inSeconds();
        const auto value = curve.getPointValue (i);
        if (old.count ({ time, value }) > 0)
            continue;
        const auto lane = old.empty() ? pass.rest : was.getValueAt (curve.getPointTime (i));
        if (time > pass.last + block && ! old.empty() && std::abs (value - lane) < 1.0e-4f)
            continue;   // back on the lane, after the pass
        auto after = pass.hand.upper_bound (time + block);   // the first set later than this point
        const auto isJump = i + 1 < curve.getNumPoints() && curve.getPointTime (i + 1).inSeconds() - time < 1.0e-5;   // the value it jumps from
        if (isJump && after != pass.hand.begin() && std::prev (after)->first > time - block)
            --after;
        curve.setPointValue (i, after != pass.hand.begin() ? std::prev (after)->second : lane);
    }
}

void AutomationPasses::playStopped()
{
    for (auto& [param, pass] : passes)
        if (pass.stopped)
            writeHand (*param, pass);

    // Tracktion leaves the lane ramping from the pass's last value to its next point, or holding it to the song's end;
    // it goes back at once to what it was, where Stop ended the pass: at the last point that's the pass's.
    for (auto& [param, pass] : passes)
    {
        if (! pass.stopped)
            continue;
        const te::AutomationCurve was ({}, pass.before);
        const auto old = pointsIn (was);
        auto& curve = param->getCurve();
        for (int i = curve.getNumPoints(); --i >= 0;)
            if (const auto time = curve.getPointTime (i); old.count ({ time.inSeconds(), curve.getPointValue (i) }) == 0)
            {
                const auto back = time + te::TimeDuration::fromSeconds (1.0e-3);
                auto bend = 0.0f;   // the lane's own from here on, if it was bent
                for (int k = 0; k < was.getNumPoints() && was.getPointTime (k) <= back; ++k)
                    bend = was.getPoint (k).curve;
                curve.addPoint (back, valueBefore (*param, pass, back), bend);
                break;
            }
    }
    passes.clear();
}

float AutomationPasses::valueBefore (te::AutomatableParameter& param, const Pass& pass, te::TimePosition time)
{
    if (pass.before.getNumChildren() > 0)
    {
        te::AutomationCurve was ({}, pass.before);
        was.setOwnerParameter (&param);
        return was.getValueAt (time);
    }
    // An empty lane: Tracktion anchors the pass with the value from before it, at its first point.
    return param.getCurve().getNumPoints() > 0 ? param.getCurve().getPointValue (0) : baseValue (param);
}

juce::Array<te::AutomatableParameter*> laneControls (te::Edit& edit)
{
    juce::Array<te::AutomatableParameter*> controls;
    for (auto* param : edit.getAllAutomatableParams (true))
        if (auto* plugin = param->getPlugin(); plugin != nullptr && param->getTrack() != nullptr
                                               && param->getTrack()->pluginList.indexOf (plugin) >= 0)
            controls.add (param);
    for (auto* track : te::getAudioTracks (edit))
        for (auto* macro : track->getMacroParameters())
            controls.add (macro);
    for (const auto& source : sourcesOf (*edit.getMasterTrack()))
        if (source.kind() == SourceKind::macro)
            controls.add (source.controls().front().param);
    return controls;
}

float toLane (te::AutomatableParameter& p, float value)   { return p.valueRange.convertTo0to1 (p.valueRange.getRange().clipValue (value)); }
float fromLane (te::AutomatableParameter& p, float lane)  { return p.valueRange.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, lane)); }

AutomationPoints pointsOf (te::AutomatableParameter& param)
{
    AutomationPoints points;
    auto& curve = param.getCurve();
    for (int i = 0; i < curve.getNumPoints(); ++i)
        points.push_back (curve.getPoint (i));
    return points;
}

int addPoint (te::AutomatableParameter& param, te::TimePosition time, float value)
{
    return param.getCurve().addPoint (te::TimePosition::fromSeconds (std::max (0.0, time.inSeconds())),
                                      param.valueRange.getRange().clipValue (value), 0.0f);
}

//==============================================================================
float CurveLane::valueAt (double time) const
{
    const auto all = points();
    return all.empty() ? defaultValue().value_or (0.0f) : wwd::valueAt (all, time);
}

float CurveLane::segmentAt (const CurvePoint& from, const CurvePoint& to, double time) const   { return segmentValue (from, to, time); }

CurvePoints ParameterLane::points() const
{
    CurvePoints points;
    for (const auto& p : pointsOf (*param))
        points.push_back ({ p.time.inSeconds(), toLane (*param, p.value), p.curve, false });
    return points;
}

int ParameterLane::add (CurvePoint p) const
{
    return param->getCurve().addPoint (te::TimePosition::fromSeconds (std::max (0.0, p.time)), fromLane (*param, p.value), juce::jlimit (-maxCurve, maxCurve, p.curve));
}

void ParameterLane::remove (juce::Array<int> indices) const
{
    indices.sort();
    for (int i = indices.size(); --i >= 0;)
        if (juce::isPositiveAndBelow (indices[i], param->getCurve().getNumPoints()))
            param->getCurve().removePoint (indices[i]);
}

void ParameterLane::set (int index, CurvePoint p) const
{
    auto& curve = param->getCurve();
    if (! juce::isPositiveAndBelow (index, curve.getNumPoints()))
        return;
    curve.setPointTime (index, te::TimePosition::fromSeconds (std::max (0.0, p.time)));
    curve.setPointValue (index, fromLane (*param, p.value));
    curve.setCurveValue (index, juce::jlimit (-maxCurve, maxCurve, p.curve));
}

juce::String ParameterLane::text (float value) const   { return param->valueToString (fromLane (*param, value)); }

std::optional<float> ParameterLane::defaultValue() const
{
    if (const auto value = param->getDefaultValue())
        return toLane (*param, *value);
    return std::nullopt;
}

float ParameterLane::valueAt (double time) const
{
    auto& curve = param->getCurve();
    return curve.getNumPoints() > 0 ? toLane (*param, curve.getValueAt (te::TimePosition::fromSeconds (time)))
                                    : toLane (*param, baseValue (*param));
}

bool ParameterLane::isOn() const                  { return isLaneOn (*param); }
juce::UndoManager& ParameterLane::undo() const    { return param->getEdit().getUndoManager(); }

namespace
{
/** Tracktion's one-handle Bezier (AutomationCurve::getBezierPoint): the control point of a segment bent by `curve`. */
std::pair<double, float> controlPoint (const CurvePoint& a, const CurvePoint& b)
{
    const auto c = (double) juce::jlimit (-1.0f, 1.0f, a.curve * 2.0f);
    const auto run = b.time - a.time;
    const auto xc = a.time + run / 2.0;
    const auto x = xc + run / 2.0 * c;
    if (b.value > a.value)
        return { x, (float) ((a.value + b.value) / 2.0 - (b.value - a.value) / 2.0 * c) };
    return { x, (float) ((a.value + b.value) / 2.0 + (a.value - b.value) / 2.0 * c) };
}

/** A Bezier with one control point: y at x (AutomationCurve::getBezierYFromX). */
float bezierY (double x, double x1, float y1, double xb, float yb, double x2, float y2)
{
    if (x1 == x2 || y1 == y2)
        return y1;
    const auto a = x1 - 2.0 * xb + x2, b = -2.0 * x1 + 2.0 * xb, c = x1 - x;
    auto t = 0.0;
    if (a == 0.0)
        t = -c / b;
    else
    {
        const auto root = std::sqrt (std::max (0.0, b * b - 4.0 * a * c));
        t = (-b + root) / (2.0 * a);
        if (t < 0.0 || t > 1.0)
            t = (-b - root) / (2.0 * a);
    }
    return (float) ((1.0 - t) * (1.0 - t) * y1 + 2.0 * t * (1.0 - t) * yb + t * t * y2);
}
/** Past half way the curve is pulled in at its ends (AutomationCurve::getBezierEnds): flat from one point, then a
    rounding into the other's value, sharper as it nears a corner. The Bezier runs between the two ends. */
struct Ends { double x1; float y1; double x2; float y2; };
Ends endsOf (const CurvePoint& a, const CurvePoint& b)
{
    if (std::abs (a.curve) <= 0.5f)
        return { a.time, a.value, b.time, b.value };
    const auto minic = (std::abs (a.curve) - 0.5f) * 2.0f;
    const auto run = minic * (b.time - a.time);
    const auto rise = minic * std::abs (b.value - a.value);
    if (a.curve > 0.0f)
        return { a.time + run, a.value, b.time, a.value < b.value ? b.value - rise : b.value + rise };
    return { a.time, a.value < b.value ? a.value + rise : a.value - rise, b.time - run, b.value };
}
} // namespace

float segmentValue (const CurvePoint& a, const CurvePoint& b, double time)
{
    if (time <= a.time || b.time <= a.time)
        return a.value;
    if (time >= b.time)
        return b.value;
    if (a.step)
        return a.value;
    if (a.curve == 0.0f)
        return a.value + (float) ((time - a.time) / (b.time - a.time)) * (b.value - a.value);
    const auto e = endsOf (a, b);
    if (time <= e.x1)
        return a.value;
    if (time >= e.x2)
        return b.value;
    const auto [xb, yb] = controlPoint (a, b);
    return bezierY (time, e.x1, e.y1, xb, yb, e.x2, e.y2);
}

float valueAt (const CurvePoints& points, double time)
{
    if (points.empty())
        return 0.0f;
    const auto next = std::upper_bound (points.begin(), points.end(), time, [] (double t, const CurvePoint& p) { return t < p.time; });
    if (next == points.begin())
        return points.front().value;
    if (next == points.end())
        return points.back().value;
    return segmentValue (*(next - 1), *next, time);
}

CurvePoint handleOf (const CurveLane& lane, const CurvePoints& points, int index)
{
    const auto& a = points[(size_t) index];
    const auto& b = points[(size_t) index + 1];
    // The Bezier at t = 0.5 is a quarter of each end plus half the control point (AutomationCurve::getBezierHandle).
    const auto e = endsOf (a, b);
    const auto x = a.curve == 0.0f || a.step ? (a.time + b.time) / 2.0 : (e.x1 + e.x2) / 4.0 + controlPoint (a, b).first / 2.0;
    return { x, lane.valueAt (x), a.curve, a.step };
}


void resetPoints (const CurveLane& lane, const juce::Array<int>& indices)
{
    const auto value = lane.defaultValue();
    if (! value.has_value())
        return;
    const auto points = lane.points();
    for (auto i : indices)
        if (juce::isPositiveAndBelow (i, (int) points.size()))
        {
            auto p = points[(size_t) i];
            p.value = *value;
            lane.set (i, p);
        }
}

void movePoints (const CurveLane& lane, const CurvePoints& from, const juce::Array<int>& indices, double time, float laneDelta)
{
    if (indices.isEmpty() || from.size() != lane.points().size())
        return;

    // The time move stops where any selected point would reach an unselected neighbour, or 0.
    auto low = -std::numeric_limits<double>::max(), high = std::numeric_limits<double>::max();
    for (auto i : indices)
    {
        const auto t = from[(size_t) i].time;
        low = std::max (low, -t);
        if (i > 0 && ! indices.contains (i - 1))
            low = std::max (low, from[(size_t) i - 1].time - t);
        if (i + 1 < (int) from.size() && ! indices.contains (i + 1))
            high = std::min (high, from[(size_t) i + 1].time - t);
        high = std::min (high, lane.endTime() - t);
    }
    const auto dt = juce::jlimit (std::min (low, 0.0), std::max (high, 0.0), time);

    // The one in front goes first, so none passes another on the way and every index stays its point's.
    auto order = indices;
    order.sort();
    if (from[(size_t) order.getFirst()].time + dt > lane.points()[(size_t) order.getFirst()].time)
        std::reverse (order.begin(), order.end());
    for (auto i : order)
    {
        auto p = from[(size_t) i];
        p.time += dt;
        p.value = juce::jlimit (0.0f, 1.0f, p.value + laneDelta);
        lane.set (i, p);
    }
}

void setCurve (const CurveLane& lane, int index, float curve)
{
    const auto points = lane.points();
    if (! juce::isPositiveAndBelow (index, (int) points.size()))
        return;
    auto p = points[(size_t) index];
    p.curve = juce::jlimit (-maxCurve, maxCurve, curve);
    p.step = false;
    lane.set (index, p);
}

void bendSegment (const CurveLane& lane, int index, float curveFrom, float laneDelta)
{
    const auto points = lane.points();
    if (index < 0 || index + 1 >= (int) points.size())
        return;
    const auto& a = points[(size_t) index];
    const auto& b = points[(size_t) index + 1];
    if (a.value == b.value || a.time == b.time)   // a flat or zero-length segment has no bend to show
        return;
    // Tracktion's Bezier: a positive curve lowers a rising segment's middle and raises a falling one's.
    const auto up = b.value > a.value ? -1.0f : 1.0f;
    setCurve (lane, index, curveFrom + up * laneDelta);
}

void setShape (const CurveLane& lane, int index, Shape shape)
{
    const auto points = lane.points();
    if (index < 0 || index + 1 >= (int) points.size())
        return;
    const auto a = points[(size_t) index], b = points[(size_t) index + 1];
    switch (shape)
    {
        case Shape::straight: setCurve (lane, index, 0.0f); break;
        case Shape::bend:     setCurve (lane, index, 0.0f); bendSegment (lane, index, 0.0f, 0.25f); break;
        case Shape::sCurve:
        {
            // A point at the middle on the straight line; the halves bent opposite ways, so it leaves the first value
            // slowly and settles into the second (ease in and out).
            setCurve (lane, index, 0.0f);
            const auto rising = b.value > a.value;
            const auto middle = lane.add ({ (a.time + b.time) / 2.0, (a.value + b.value) / 2.0f, 0.0f, false });
            bendSegment (lane, middle - 1, 0.0f, rising ? -0.25f : 0.25f);
            bendSegment (lane, middle, 0.0f, rising ? 0.25f : -0.25f);
            break;
        }
        case Shape::step:
        {
            setCurve (lane, index, 0.0f);
            if (lane.holdsSteps())
                lane.set (index, { a.time, a.value, 0.0f, true });
            else if (const auto at = std::max (a.time, b.time - laneHair); at > a.time)
                lane.add ({ at, a.value, 0.0f, false });
            break;
        }
    }
}

CurveClipboard copyPoints (const CurveLane& lane, const juce::Array<int>& indices)
{
    CurveClipboard clip;
    const auto all = lane.points();
    auto sorted = indices;
    sorted.sort();
    for (auto i : sorted)
        if (juce::isPositiveAndBelow (i, (int) all.size()))
            clip.points.push_back (all[(size_t) i]);
    if (clip.points.empty())
        return clip;

    const auto first = clip.points.front().time;
    for (auto& p : clip.points)
        p.time -= first;
    clip.length = clip.points.back().time;
    return clip;
}

juce::Array<int> pastePoints (const CurveLane& lane, const CurveClipboard& clip, double at)
{
    auto placed = clip.points;
    for (auto& p : placed)
        p.time += std::max (0.0, at);
    return replacePoints (lane, placed);
}

juce::Array<int> replacePoints (const CurveLane& lane, const CurvePoints& wanted)
{
    juce::Array<int> added;
    auto placed = wanted;
    placed.erase (std::remove_if (placed.begin(), placed.end(), [&lane] (auto& p) { return p.time > lane.endTime() + 1.0e-9; }), placed.end());
    if (placed.empty() || (placed.size() < wanted.size() && placed.front().time > lane.endTime() - 1.0e-9))   // no room: only its first would land, on the end
        return added;

    const auto start = placed.front().time, end = placed.back().time;
    juce::Array<int> covered;
    const auto points = lane.points();
    for (int i = 0; i < (int) points.size(); ++i)
        if (points[(size_t) i].time >= start - 1.0e-9 && points[(size_t) i].time <= end + 1.0e-9)
            covered.add (i);
    lane.remove (covered);
    if (! lane.holdsSteps())
    {
        const auto after = std::find_if (points.begin(), points.end(), [end] (const auto& p) { return p.time > end + 1.0e-9; });
        CurvePoints held;
        for (size_t i = 0; i < placed.size(); ++i)
        {
            held.push_back (placed[i]);
            held.back().step = false;
            if (! placed[i].step || (i + 1 == placed.size() && after == points.end()))   // the last holds by itself, with nothing after it
                continue;
            if (const auto at = (i + 1 < placed.size() ? placed[i + 1].time : after->time) - laneHair; at > placed[i].time)
                held.push_back ({ at, placed[i].value, 0.0f, false });
        }
        placed = std::move (held);
    }
    for (const auto& p : placed)
    {
        const auto index = lane.add (p);
        for (auto& a : added)   // a point added before one already added moves it along
            if (a >= index)
                ++a;
        added.add (index);
    }
    return added;
}

CurvePoints replacedPoints (const CurvePoints& lane, const CurvePoints& placed)
{
    if (placed.empty())
        return lane;
    const auto start = placed.front().time, end = placed.back().time;
    CurvePoints out;
    for (const auto& p : lane)
        if (p.time < start - 1.0e-9 || p.time > end + 1.0e-9)
            out.push_back (p);
    out.insert (out.end(), placed.begin(), placed.end());
    std::stable_sort (out.begin(), out.end(), [] (const CurvePoint& a, const CurvePoint& b) { return a.time < b.time; });
    return out;
}
} // namespace wwd
