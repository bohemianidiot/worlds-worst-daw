#include "Automation.h"
#include "Devices.h"
#include "Mixer.h"

namespace wwd
{
namespace
{
const juce::Identifier lanesID ("wwdLanes"), lanesOpenID ("wwdLanesOpen");
} // namespace

juce::String laneIdOf (te::AutomatableParameter& param)
{
    auto* plugin = param.getPlugin();
    return plugin != nullptr ? plugin->itemID.toString() + ":" + param.paramID : juce::String();
}

te::AutomatableParameter* findLane (te::Edit& edit, const juce::String& laneId)
{
    const auto plugin = te::findPluginForID (edit, te::EditItemID::fromString (laneId.upToFirstOccurrenceOf (":", false, false)));
    if (plugin == nullptr)
        return nullptr;
    return plugin->getAutomatableParameterByID (laneId.fromFirstOccurrenceOf (":", false, false)).get();
}

juce::Array<te::AutomatableParameter*> automatableParameters (te::Track& track)
{
    juce::Array<te::AutomatableParameter*> params;
    if (auto* fader = faderOf (track))
    {
        params.add (fader->volParam.get());
        params.add (fader->panParam.get());
    }
    for (auto* send : sendsOf (track))
        params.add (send->gain.get());
    for (auto* device : deviceChain (track))
    {
        params.addArray (shownParameters (*device));
        for (auto* p : device->getAutomatableParameters())
            if (p->hasAutomationPoints())
                params.addIfNotAlreadyThere (p);
    }
    return params;
}

juce::String laneName (te::AutomatableParameter& param)
{
    auto* plugin = param.getPlugin();
    if (auto* fader = dynamic_cast<te::VolumeAndPanPlugin*> (plugin); fader != nullptr && roleOf (*fader) == PluginRole::mixer)
        return &param == fader->panParam.get() ? "Pan" : "Volume";
    if (auto* send = dynamic_cast<te::AuxSendPlugin*> (plugin))
        return "Send: " + (busOf (*send) != nullptr ? busOf (*send)->getName() : juce::String ("?"));
    return (plugin != nullptr ? plugin->getName() + ": " : juce::String()) + param.getParameterName();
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

bool lanesOpen (te::Track& track)            { return track.state[lanesOpenID]; }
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
    for (auto* param : edit.getAllAutomatableParams (true))
    {
        param->addListener (this);
        watched.add (param);
    }
}

void AutomationPasses::unwatchParameters()
{
    for (auto* param : watched)
        param->removeListener (this);
    watched.clear();
    passes.clear();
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
            passes[&param] = { param.getCurve().state.createCopy(), track->automationMode.get(), false };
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
        const auto returnTo = valueBefore (param, pass->second, back);
        const auto held = curve.getValueAt (release);
        curve.removePointsInRegion ({ release, back + te::TimeDuration::fromSeconds (1.0e-6) });
        curve.addPoint (release, held, 0.0f);
        curve.addPoint (back, returnTo, 0.0f);
    }
    passes.erase (pass);
}

void AutomationPasses::playStopped()
{
    // Tracktion's stop cuts back to a lane that had points; a lane that was empty would keep the last value to the
    // end of the song, so it goes back to the value from before the pass where the pass stopped.
    // Every point is the pass's, so its last one marks where Stop ended it.
    for (auto& [param, pass] : passes)
        if (auto& curve = param->getCurve(); pass.stopped && pass.before.getNumChildren() == 0 && curve.getNumPoints() > 0)
            curve.addPoint (curve.getPointTime (curve.getNumPoints() - 1) + te::TimeDuration::fromSeconds (1.0e-3),
                            valueBefore (*param, pass, {}), 0.0f);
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
    return param.getCurve().getNumPoints() > 0 ? param.getCurve().getPointValue (0) : param.getCurrentValue();
}

LaneLearn::LaneLearn (te::Edit& e) : edit (e) {}
LaneLearn::~LaneLearn() { setActive (false); }

void LaneLearn::setActive (bool on)
{
    if (on == isActive())
        return;
    for (auto* param : watched)
        param->removeListener (this);
    watched.clear();
    if (on)
    {
        learnt = nullptr;
        for (auto* param : edit.getAllAutomatableParams (true))
        {
            // A lane lives on a track, for a control in its own device chain (not a clip's plugins or a macro).
            auto* plugin = param->getPlugin();
            auto* track = param->getTrack();
            if (plugin != nullptr && track != nullptr && track->pluginList.indexOf (plugin) >= 0)
            {
                param->addListener (this);
                watched.add (param);
            }
        }
    }
    sendChangeMessage();
}

void LaneLearn::parameterChanged (te::AutomatableParameter& param, float)
{
    if (! isHosted (*param.getPlugin()))   // a hosted plugin's values arrive unasked; its grab counts instead
        learn (param);
}

void LaneLearn::learn (te::AutomatableParameter& param)
{
    if (! isActive())
        return;
    learnt = &param;
    showLane (param);    // before the change message, so its listeners see the lane
    setActive (false);   // removing ourselves mid-callback is safe: JUCE's listener lists allow it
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

void removePoints (te::AutomatableParameter& param, juce::Array<int> indices)
{
    indices.sort();
    for (int i = indices.size(); --i >= 0;)
        if (indices[i] < param.getCurve().getNumPoints())
            param.getCurve().removePoint (indices[i]);
}

void resetPoints (te::AutomatableParameter& param, const juce::Array<int>& indices)
{
    const auto value = param.getDefaultValue();
    if (! value.has_value())
        return;
    for (auto i : indices)
        param.getCurve().setPointValue (i, *value);
}

void movePoints (te::AutomatableParameter& param, const AutomationPoints& from, const juce::Array<int>& indices, double seconds, float laneDelta)
{
    auto& curve = param.getCurve();
    if (indices.isEmpty() || (int) from.size() != curve.getNumPoints())
        return;

    // The time move stops where any selected point would reach an unselected neighbour, or 0.
    auto low = -std::numeric_limits<double>::max(), high = std::numeric_limits<double>::max();
    for (auto i : indices)
    {
        const auto t = from[(size_t) i].time.inSeconds();
        low = std::max (low, -t);
        if (i > 0 && ! indices.contains (i - 1))
            low = std::max (low, from[(size_t) i - 1].time.inSeconds() - t);
        if (i + 1 < (int) from.size() && ! indices.contains (i + 1))
            high = std::min (high, from[(size_t) i + 1].time.inSeconds() - t);
    }
    const auto dt = juce::jlimit (std::min (low, 0.0), std::max (high, 0.0), seconds);

    for (auto i : indices)
    {
        const auto& p = from[(size_t) i];
        curve.setPointTime (i, p.time + te::TimeDuration::fromSeconds (dt));
        curve.setPointValue (i, fromLane (param, toLane (param, p.value) + laneDelta));
    }
}

void setCurve (te::AutomatableParameter& param, int index, float curve)
{
    if (index >= 0 && index < param.getCurve().getNumPoints())
        param.getCurve().setCurveValue (index, juce::jlimit (-0.5f, 0.5f, curve));
}

void bendSegment (te::AutomatableParameter& param, int index, float curveFrom, float laneDelta)
{
    auto& curve = param.getCurve();
    if (index < 0 || index + 1 >= curve.getNumPoints())
        return;

    // A flat or zero-length segment has no bend to show.
    if (curve.getPointValue (index) == curve.getPointValue (index + 1) || curve.getPointTime (index) == curve.getPointTime (index + 1))
        return;

    // Which way a positive curve bends depends on the slope (Tracktion's bezier): try one and look at the middle.
    const auto linear = (curve.getPointValue (index) + curve.getPointValue (index + 1)) / 2.0f;
    setCurve (param, index, 0.25f);
    const auto up = curve.getBezierHandle (index).value >= linear ? 1.0f : -1.0f;
    setCurve (param, index, curveFrom + up * laneDelta);
}

AutomationClipboard copyPoints (te::AutomatableParameter& param, const juce::Array<int>& indices)
{
    AutomationClipboard clip;
    const auto all = pointsOf (param);
    auto sorted = indices;
    sorted.sort();
    for (auto i : sorted)
        if (i >= 0 && i < (int) all.size())
            clip.points.push_back (all[(size_t) i]);
    if (clip.points.empty())
        return clip;

    // Times from the first point; values in lane units, so points copied from one parameter paste into another.
    const auto first = clip.points.front().time;
    for (auto& p : clip.points)
    {
        p.time = te::TimePosition() + (p.time - first);
        p.value = toLane (param, p.value);
    }
    clip.length = clip.points.back().time.inSeconds();
    return clip;
}

juce::Array<int> pastePoints (te::AutomatableParameter& param, const AutomationClipboard& clip, te::TimePosition at)
{
    juce::Array<int> added;
    if (clip.isEmpty())
        return added;

    auto& curve = param.getCurve();
    const auto start = te::TimePosition::fromSeconds (std::max (0.0, at.inSeconds()));
    curve.removePointsInRegion ({ start, start + te::TimeDuration::fromSeconds (clip.length) + te::TimeDuration::fromSeconds (1.0e-6) });
    for (const auto& p : clip.points)
    {
        const auto index = curve.addPoint (start + toDuration (p.time), fromLane (param, p.value), p.curve);
        for (auto& a : added)   // a point added before one already added moves it along
            if (a >= index)
                ++a;
        added.add (index);
    }
    return added;
}
} // namespace wwd
