#include "Devices.h"
#include "RowChannels.h"
#include "Racks.h"
#include "Bounce.h"
#include "LoudnessMeter.h"
#include "Beat.h"
#include "Effects.h"
#include "Wavetable.h"
#include "MidiEffects.h"
#include "MixDevices.h"
#include "Sampler.h"
#include "UtilityPlugin.h"
#include "Modulation.h"
#include "RackChains.h"

namespace wwd
{
namespace
{
const juce::Identifier instrumentID ("instrument"), pinnedID ("pinned"), roleID ("role");   // our properties on a PLUGIN
const char* const roleNames[] { "device", "mixer", "rack" };

/** The role of a plugin nobody gave one: Tracktion's own new-track fader and meter, or a song from before 9.0. */
PluginRole roleByType (te::Plugin& plugin)
{
    if (dynamic_cast<te::VolumeAndPanPlugin*> (&plugin) != nullptr || dynamic_cast<te::LevelMeterPlugin*> (&plugin) != nullptr
        || dynamic_cast<te::AuxSendPlugin*> (&plugin) != nullptr || dynamic_cast<te::AuxReturnPlugin*> (&plugin) != nullptr
        || dynamic_cast<LoudnessMeterPlugin*> (&plugin) != nullptr)
        return PluginRole::mixer;
    return PluginRole::device;
}

/** Pinned parameter IDs, saved as pinned="12|47|103". */
juce::StringArray pinnedIDs (te::Plugin& plugin)
{
    return juce::StringArray::fromTokens (plugin.state[pinnedID].toString(), "|", {});
}
} // namespace

PluginRole roleOf (te::Plugin& plugin)
{
    const auto stored = plugin.state[roleID].toString();
    for (size_t i = 0; i < std::size (roleNames); ++i)
        if (stored == roleNames[i])
            return (PluginRole) i;
    return roleByType (plugin);
}

void setRole (te::Plugin& plugin, PluginRole role)
{
    plugin.state.setProperty (roleID, roleNames[(int) role], nullptr);
}

void ensurePluginRoles (te::Edit& edit)
{
    for (auto* track : te::getAllTracks (edit))
        for (auto* plugin : track->pluginList)
            if (! plugin->state.hasProperty (roleID))
                setRole (*plugin, roleByType (*plugin));
}

juce::Array<te::Plugin*> deviceChain (te::Track& track)
{
    juce::Array<te::Plugin*> chain;
    for (auto* plugin : track.pluginList)
        if (roleOf (*plugin) == PluginRole::device)
            chain.add (plugin);
    return chain;
}

juce::Array<juce::PluginDescription> availablePlugins (te::Engine& engine)
{
    auto plugins = engine.getPluginManager().knownPluginList.getTypes();
    plugins.removeIf ([] (const auto& d) { return d.pluginFormatName != "VST3"; });
    std::sort (plugins.begin(), plugins.end(), [] (auto& a, auto& b) { return a.name.compareIgnoreCase (b.name) < 0; });
    return plugins;
}

juce::Array<juce::PluginDescription> availableInstruments (te::Engine& engine)
{
    auto instruments = availablePlugins (engine);
    instruments.removeIf ([] (const auto& d) { return ! d.isInstrument; });
    std::stable_partition (instruments.begin(), instruments.end(), [] (auto& d) { return d.name == "Vital"; });
    return instruments;
}

te::Plugin* insertDevice (te::Track& track, te::Plugin::Ptr plugin)
{
    if (plugin == nullptr)
        return nullptr;

    // Effects go after the last device, ahead of the mixer's sends, Volume & Pan and Level Meter; on a bus, after the
    // Aux Return that brings its signal in.
    const auto chain = chainParts (track);
    const auto afterReturns = track.pluginList.getPluginsOfType<te::AuxReturnPlugin>().size();
    int midiEffects = 0;   // they come first, in the order they were added
    while (midiEffects < track.pluginList.size() && isMidiEffect (*track.pluginList[midiEffects]))
        ++midiEffects;
    const auto index = isInstrument (*plugin) || isMidiEffect (*plugin) ? midiEffects
                     : chain.isEmpty()                                  ? afterReturns
                                                                        : track.pluginList.indexOf (chain.getLast()) + 1;
    setRole (*plugin, PluginRole::device);
    {
        const KeepRowChannels keep (track);
        track.pluginList.insertPlugin (plugin, index, nullptr);
    }
    joinRackAround (*plugin);
    settleChains (track);
    return plugin.get();
}

te::Plugin::Ptr createHosted (te::Edit& edit, const juce::PluginDescription& description)
{
    auto plugin = edit.getPluginCache().createNewPlugin (te::ExternalPlugin::xmlTypeName, description);
    if (plugin != nullptr && description.isInstrument)
        plugin->state.setProperty (instrumentID, true, nullptr);   // Tracktion doesn't save it, and a missing plugin can't say
    return plugin;
}

te::Plugin* insertPlugin (te::Track& track, const juce::PluginDescription& description)
{
    return insertDevice (track, createHosted (track.edit, description));
}

const std::vector<StockDevice>& stockDevices()
{
    static const auto all = []
    {
        std::vector<StockDevice> list { { SamplerPlugin::xmlTypeName, SamplerPlugin::getPluginName(), "Instruments", DeviceKind::instrument },
                                        { SynthPlugin::xmlTypeName, SynthPlugin::getPluginName(), "Instruments", DeviceKind::instrument },
                                        { WavetablePlugin::xmlTypeName, WavetablePlugin::getPluginName(), "Instruments", DeviceKind::instrument },
                                        { KeysPlugin::xmlTypeName, KeysPlugin::getPluginName(), "Instruments", DeviceKind::instrument } };
        for (const auto& kind : midiEffectKinds())
            list.push_back ({ kind.type, kind.name, "MIDI effects", DeviceKind::midiEffect });
        for (const auto& kind : effectKinds())
            list.push_back ({ kind.type, kind.name, kind.category, DeviceKind::effect });
        list.push_back ({ UtilityPlugin::xmlTypeName, UtilityPlugin::getPluginName(), "Utility", DeviceKind::effect });
        return list;
    }();
    return all;
}

te::Plugin::Ptr createStock (te::Edit& edit, const juce::String& type)
{
    return edit.getPluginCache().createNewPlugin (type, {});
}

te::EditLimits editLimits()
{
    te::EditLimits limits;
    limits.maxPluginsOnTrack = 192;   // 32 beat rows, each with its channel's send and cut, and effects
    limits.maxNumMasterPlugins = 64;   // Tracktion's default of 4 left Main room for one device after its own three
    return limits;
}

void registerStockDevices (te::Engine& engine)
{
    auto& plugins = engine.getPluginManager();
    plugins.createBuiltInType<UtilityPlugin>();
    plugins.createBuiltInType<EqPlugin>();
    plugins.createBuiltInType<CompressorPlugin>();
    plugins.createBuiltInType<LimiterPlugin>();
    plugins.createBuiltInType<SamplerPlugin>();
    plugins.createBuiltInType<RowCutPlugin>();
    plugins.createBuiltInType<SynthPlugin>();
    plugins.createBuiltInType<WavetablePlugin>();
    plugins.createBuiltInType<KeysPlugin>();
    registerEffects (plugins);
    registerMidiEffects (plugins);
    plugins.createBuiltInType<LoudnessMeterPlugin>();   // the Main strip's own, not in + Device
    registerSongSources (plugins);
    plugins.createBuiltInType<RackPartPlugin>();
    // An automated plugin plays in pieces of a block; a rack's parts pass each other whole ones. Nor may one with notes
    // going on to a device after it (a beat's next row, an arp's synth): Tracktion puts each piece's notes back as if the
    // piece began the block, so they'd play early.
    plugins.canUseFineGrainAutomation = [] (te::Plugin& plugin)
    {
        if (dynamic_cast<RackPartPlugin*> (&plugin) != nullptr)
            return false;
        bool after = false;
        if (auto* list = plugin.getOwnerList())
            for (auto* other : *list)
            {
                if (after && other->takesMidiInput())
                    return false;
                after = after || other == &plugin;
            }
        return true;
    };
}

bool isInstrument (te::Plugin& plugin)
{
    return plugin.isSynth() || (bool) plugin.state[instrumentID];
}

bool isHosted (te::Plugin& plugin)
{
    return dynamic_cast<te::ExternalPlugin*> (&plugin) != nullptr;
}

juce::StringArray missingPlugins (te::Edit& edit)
{
    juce::StringArray here;   // one just installed is silent until the song is opened again, but it isn't missing
    for (const auto& type : edit.engine.getPluginManager().knownPluginList.getTypes())
        here.add (type.name);
    std::map<juce::String, juce::StringArray> on;
    for (auto* plugin : te::getAllPlugins (edit, true))
        if (plugin->isMissing() && ! here.contains (plugin->getName()))
        {
            auto* track = plugin->getOwnerTrack();
            if (track == nullptr || ! isFrozen (*track))
                on[plugin->getName()].addIfNotAlreadyThere (track == nullptr || track->isMasterTrack() ? juce::String ("Main") : track->getName());
        }
    juce::StringArray lines;
    for (const auto& [name, tracks] : on)
        lines.add (name + ", on " + (tracks.size() == 1 ? tracks[0] : tracks.joinIntoString (", ", 0, tracks.size() - 1) + " and " + tracks[tracks.size() - 1]));
    return lines;
}

void collectMovedControls (te::AutomatableEditItem& item)   // as AutomatableEditItem::saveChangedParametersToState
{
    juce::MemoryOutputStream stream;
    for (auto* param : item.getAutomatableParameters())
        if (! juce::exactlyEqual (param->getCurrentValue(), param->getCurrentExplicitValue()))
        {
            stream.writeString (param->paramID);
            stream.writeFloat (param->getCurrentExplicitValue());
        }
    stream.flush();
    if (stream.getDataSize() > 0)
        item.elementState.setProperty (te::IDs::parameters, stream.getMemoryBlock(), nullptr);
    else
        item.elementState.removeProperty (te::IDs::parameters, nullptr);
}

void collectState (te::Plugin& plugin)
{
    auto* hosted = dynamic_cast<te::ExternalPlugin*> (&plugin);
    auto* instance = hosted != nullptr ? hosted->getAudioPluginInstance() : nullptr;
    if (hosted != nullptr && instance == nullptr)   // missing: its controls are too, and what's written is all there is
        return;

    collectMovedControls (plugin);
    if (instance == nullptr)
        return;
    if (instance->getNumPrograms() > 0)
        plugin.state.setProperty (te::IDs::programNum, instance->getCurrentProgram(), nullptr);
    juce::MemoryBlock chunk;
    instance->suspendProcessing (true);
    instance->getStateInformation (chunk);
    instance->suspendProcessing (false);
    if (chunk.getSize() > 0)
        plugin.state.setProperty (te::IDs::state, chunk.toBase64Encoding(), nullptr);
    if (const auto& bounds = plugin.windowState->lastWindowBounds; bounds && ! bounds->isEmpty())
    {
        plugin.state.setProperty (te::IDs::windowX, bounds->getX(), nullptr);
        plugin.state.setProperty (te::IDs::windowY, bounds->getY(), nullptr);
        plugin.state.setProperty (te::IDs::windowLocked, plugin.windowState->windowLocked, nullptr);
    }
}

void restoreState (te::ExternalPlugin& plugin, const juce::ValueTree& state)
{
    plugin.restorePluginStateFromValueTree (state);
    auto* instance = plugin.getAudioPluginInstance();
    if (instance == nullptr)
        return;
    // Tracktion doesn't follow a plugin's own change of a control that something moves, so each is told.
    const auto& own = instance->getParameters();
    for (int i = 0; i < own.size(); ++i)
    {
        const auto* named = dynamic_cast<juce::AudioProcessorParameterWithID*> (own[i]);   // the ids Tracktion gives them
        if (auto param = plugin.getAutomatableParameterByID (named != nullptr ? named->paramID : juce::String (i)))
            param->setParameter (own[i]->getValue(), juce::sendNotification);
    }
    // What the plugin saved is what it played; these are where the hand had set the ones that were being moved.
    if (const auto* moved = state[te::IDs::parameters].getBinaryData())
        for (juce::MemoryInputStream stream (*moved, false); ! stream.isExhausted();)
        {
            const auto id = stream.readString();
            const auto value = stream.readFloat();
            if (auto param = plugin.getAutomatableParameterByID (id))
                param->setParameter (value, juce::sendNotification);
        }
}

void RemovedDevices::collect (const juce::ValueTree& gone)
{
    if (gone.hasType (te::IDs::PLUGIN))
    {
        // Tracktion holds on to a plugin for a moment after it goes, so it can still be asked.
        if (auto plugin = edit.getPluginCache().getPluginFor (gone); plugin != nullptr && isHosted (*plugin))
            collectState (*plugin);
        return;
    }
    if (te::TrackList::isTrack (gone))
        for (const auto& child : gone)
            collect (child);
}

juce::Array<te::AutomatableParameter*> shownParameters (te::Plugin& plugin)
{
    if (! isHosted (plugin))
        return plugin.getAutomatableParameters();

    juce::Array<te::AutomatableParameter*> pinned;
    for (const auto& id : pinnedIDs (plugin))
        if (auto param = plugin.getAutomatableParameterByID (id))
            pinned.add (param.get());
    return pinned;
}

juce::String parameterTooltip (te::AutomatableParameter& param)
{
    if (auto* stock = dynamic_cast<StockPlugin*> (param.getPlugin()))
        if (const auto text = stock->describe (param); text.isNotEmpty())
            return text;
    return param.getParameterName() + ".";
}

namespace
{
std::vector<ControlLearn*>& learners()
{
    static std::vector<ControlLearn*> all;
    return all;
}
} // namespace

ControlLearn::ControlLearn (te::Edit& e) : edit (e) { learners().push_back (this); }

ControlLearn::~ControlLearn()
{
    stop();
    std::erase (learners(), this);
}

ControlLearn* ControlLearn::of (te::Edit& wanted)
{
    for (auto* learner : learners())
        if (&learner->edit == &wanted)
            return learner;
    return nullptr;
}

bool ControlLearn::cancelMapping()
{
    if (mapping().isEmpty())
        return false;
    stop();
    return true;
}

void ControlLearn::choose (te::AutomatableParameter& param, bool another)
{
    if (mapping().isEmpty())
        return;
    const auto onLearnt = learnt;   // kept: stopping lets go of it
    if (! another)
        stop();
    onLearnt (param);
}

void ControlLearn::start (const juce::String& newPurpose, const juce::Array<te::AutomatableParameter*>& controls, Learnt onLearnt)
{
    stop();
    purpose = newPurpose;
    learnt = std::move (onLearnt);
    watch (controls);
    sendChangeMessage();
}

void ControlLearn::watch (const juce::Array<te::AutomatableParameter*>& more)
{
    for (auto* param : more)
        if (! watched.contains (param))
        {
            param->addListener (this);
            watched.add (param);
        }
}

void ControlLearn::stop()
{
    if (purpose.isEmpty())
        return;
    for (auto* param : watched)
        param->removeListener (this);   // safe mid-callback: JUCE's listener lists allow it
    watched.clear();
    purpose = {};
    sendChangeMessage();
}

void ControlLearn::parameterChangeGestureBegin (te::AutomatableParameter& param)
{
    heard (param);
}

void ControlLearn::parameterChanged (te::AutomatableParameter& param, float)
{
    if (! isHosted (*param.getPlugin()))   // a hosted plugin's values arrive unasked; its grab counts instead
        heard (param);
}

void ControlLearn::heard (te::AutomatableParameter& param)
{
    // Plugins usually report on the message thread, but not all do: learn there.
    if (juce::MessageManager::getInstance()->isThisTheMessageThread())
        return learn (param);
    juce::MessageManager::callAsync ([self = juce::WeakReference<ControlLearn> (this), p = te::AutomatableParameter::Ptr (&param)]
    {
        if (self != nullptr)
            self->learn (*p);
    });
}

void ControlLearn::learn (te::AutomatableParameter& param)
{
    if (purpose.isEmpty() || ! watched.contains (&param) || param.getTrack() == nullptr)
        return;   // off, not on the list, or its device has left the song since
    auto onLearnt = std::move (learnt);
    stop();
    onLearnt (param);
}

bool isPinned (te::AutomatableParameter& param)
{
    return param.getPlugin() != nullptr && pinnedIDs (*param.getPlugin()).contains (param.paramID);
}

bool hasTwoStates (te::AutomatableParameter& param)
{
    const auto& range = param.valueRange;
    return param.getNumberOfStates() == 2
           || (range.interval > 0.0f && juce::roundToInt (range.getRange().getLength() / range.interval) == 1);
}

juce::StringArray choicesOf (te::AutomatableParameter& param)
{
    const auto& range = param.valueRange;
    const auto last = range.interval == 1.0f ? juce::roundToInt (range.getRange().getLength()) : 0;
    if (last < 2 || last > 31)
        return {};
    juce::StringArray all;
    for (int i = 0; i <= last; ++i)
        all.add (param.valueToString (range.start + (float) i));
    const auto named = [] (const juce::String& s) { return juce::CharacterFunctions::isLetter (s[0]) || s.containsChar ('/'); };
    return named (all[0]) && named (all[all.size() - 1]) ? all : juce::StringArray();
}

void setPinned (te::AutomatableParameter& param, bool pinned)
{
    auto* plugin = param.getPlugin();
    if (plugin == nullptr || isPinned (param) == pinned)
        return;

    auto ids = pinnedIDs (*plugin);
    if (pinned)
        ids.add (param.paramID);
    else
        ids.removeString (param.paramID);
    plugin->state.setProperty (pinnedID, ids.joinIntoString ("|"), &plugin->edit.getUndoManager());
}

namespace
{
/** A value never moved isn't in the song yet (its CachedValue uses the default). Undoing its first move would then
    remove it, and the parameter following its removed value during undo (see wwd::undo) would write the default back
    while the undo runs, which the undo manager refuses. So write it
    first, outside undo: setParameter with the value it already has skips Tracktion's undoable write
    (setParameterValue returns early) and, with sendNotification, runs AttachedValue::handleAsyncUpdate, which writes
    the CachedValue with no undo manager. Relies on tracktion_AutomatableParameter.cpp at the pinned commit. */
void writeOutsideUndo (te::AutomatableParameter& param)
{
    param.setParameter (param.getCurrentExplicitValue(), juce::sendNotification);   // not what modulation adds to it
    keepBase (param, nullptr);
}
} // namespace

void setValue (te::AutomatableParameter& param, float value)
{
    writeOutsideUndo (param);
    param.setParameter (value, juce::sendNotification);
    keepBase (param, &param.getEdit().getUndoManager());
}

void ParameterGesture::begin (bool newStep)
{
    dragging = true;
    if (newStep)
        param.getEdit().getUndoManager().beginNewTransaction();
    writeOutsideUndo (param);
    param.parameterChangeGestureBegin();
}

void ParameterGesture::set (float normalised)
{
    if (! dragging)
    {
        param.getEdit().getUndoManager().beginNewTransaction();
        writeOutsideUndo (param);
    }
    param.setNormalisedParameter (normalised, juce::sendNotification);
    keepBase (param, &param.getEdit().getUndoManager());
}

void ParameterGesture::end()
{
    param.parameterChangeGestureEnd();
    dragging = false;
}

void setDeviceOn (te::Plugin& plugin, bool on)
{
    plugin.edit.getUndoManager().beginNewTransaction();
    plugin.setEnabled (on);
    if (auto* track = plugin.getOwnerTrack(); on && track != nullptr)
        wakeChains (*track);
}

void removeDevice (te::Plugin& plugin, bool newStep)
{
    if (newStep)
        plugin.edit.getUndoManager().beginNewTransaction();
    if (auto* row = dynamic_cast<SamplerPlugin*> (&plugin))
        removeRowChannel (*row);
    plugin.deleteFromParent();
}
} // namespace wwd
