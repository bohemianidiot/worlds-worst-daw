#include "Modulation.h"
#include "NoteDrives.h"
#include "Racks.h"

namespace wwd
{
namespace
{
const juce::Identifier nameID ("wwdName"), colourID ("wwdColour"), shownID ("wwdShownSource"), macroID ("wwdMacro");

juce::Identifier stateType (SourceKind kind)
{
    switch (kind)
    {
        case SourceKind::lfo:      return te::IDs::LFO;
        case SourceKind::steps:    return te::IDs::STEP;
        case SourceKind::random:   return te::IDs::RANDOM;
        case SourceKind::follower: return te::IDs::ENVELOPEFOLLOWER;
        case SourceKind::keys:     return te::IDs::MIDITRACKER;
        case SourceKind::macro:    break;
    }
    return te::IDs::MACROPARAMETER;
}

juce::String typeName (SourceKind kind)
{
    for (const auto& type : sourceTypes())
        if (type.kind == kind)
            return type.name;
    return {};
}

ModSource sourceFrom (te::AutomatableParameter::ModifierSource* source)
{
    return { dynamic_cast<te::Modifier*> (source), dynamic_cast<te::MacroParameter*> (source) };
}

/** Whether `param` is one of the source's own controls, or of a source that moves one of them. */
bool drives (te::AutomatableParameter& param, const ModSource& source, int depth = 0)
{
    if (depth > 16)
        return true;
    if (source.macro != nullptr && &param == source.macro.get())
        return true;
    std::vector<te::AutomatableParameter*> own;
    if (source.macro != nullptr)
        own.push_back (source.macro.get());
    else
        for (auto* p : source.modifier->getAutomatableParameters())
            own.push_back (p);
    for (auto* p : own)
    {
        if (p == &param)
            return true;
        for (const auto& m : modulationsOf (*p))
            if (drives (param, m.source, depth + 1))
                return true;
    }
    return false;
}

/** Has a control say its value in words, wherever it shows: a knob, a lane, a readout. */
void say (te::AutomatableParameter& param, const juce::StringArray& choices)
{
    param.valueToStringFunction = [choices] (float v) { return choices[juce::jlimit (0, choices.size() - 1, juce::roundToInt (v))]; };
}

void sayPercent (te::AutomatableParameter& param)
{
    param.valueToStringFunction = [] (float v) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; };
}

/** The speed (a length in the song's time, or its own), what starts it again, and the multiplier or Hz beside it. */
void sayTiming (te::AutomatableParameter& speed, te::AutomatableParameter& restart, te::AutomatableParameter& rate)
{
    static const juce::StringArray speeds { "Free", "4 bars", "2 bars", "1 bar", "1/2T", "1/2", "1/2D", "1/4T", "1/4", "1/4D", "1/8T", "1/8",
                                            "1/8D", "1/16T", "1/16", "1/16D", "1/32T", "1/32", "1/32D", "1/64T", "1/64", "1/64D" };
    say (speed, speeds);
    say (restart, { "Never", "With song", "Each note" });
    rate.valueToStringFunction = [&speed] (float v)   // both belong to the same source, so they live as long
    {
        return speed.getCurrentValue() < 0.5f ? juce::String (v, 2) + " Hz" : "x " + juce::String (v, v < 10.0f ? 2 : 1);
    };
}

const juce::StringArray waysToGo { "Up only", "Both ways" };
} // namespace

const std::vector<SourceType>& sourceTypes()
{
    static const std::vector<SourceType> types {
        { SourceKind::macro,    "Macro",    "One knob that moves several others; a MIDI controller can turn it" },
        { SourceKind::lfo,      "LFO",      "A wave that goes round and round, free or in time" },
        { SourceKind::steps,    "Steps",    "A pattern of levels, one after another" },
        { SourceKind::random,   "Random",   "A new value every so often" },
        { SourceKind::follower, "Follower", "Follows how loud the track is" },
        { SourceKind::keys,     "Keys",     "Follows which note is played, or how hard" },
    };
    return types;
}

SourceKind ModSource::kind() const
{
    if (macro == nullptr && ! modifier->state[macroID])
        for (const auto& type : sourceTypes())
            if (modifier->state.hasType (stateType (type.kind)))
                return type.kind;
    return SourceKind::macro;
}

te::Edit& ModSource::edit() const         { return macro != nullptr ? macro->edit : modifier->edit; }
juce::ValueTree ModSource::state() const  { return macro != nullptr ? macro->state : modifier->state; }

juce::String ModSource::id() const   { return macro != nullptr ? macro->paramID : modifier->itemID.toString(); }

juce::String ModSource::name() const
{
    return state().getProperty (nameID, typeName (kind()));
}

void ModSource::setName (const juce::String& wanted) const
{
    state().setProperty (nameID, wanted, &edit().getUndoManager());
}

int ModSource::colour() const { return state()[colourID]; }

te::Track* ModSource::track() const
{
    return macro != nullptr ? macro->getTrack() : te::getTrackContainingModifier (modifier->edit, modifier);
}

bool ModSource::reachesSong() const
{
    auto* on = *this ? track() : nullptr;
    return on != nullptr && on->isMasterTrack() && kind() != SourceKind::follower;
}

bool ModSource::goesBothWays() const
{
    if (auto* lfo = dynamic_cast<te::LFOModifier*> (modifier.get()))
        return lfo->bipolarParam->getCurrentValue() >= 0.5f;
    if (auto* random = dynamic_cast<te::RandomModifier*> (modifier.get()))
        return random->bipolarParam->getCurrentValue() >= 0.5f;
    return false;
}

ModSource shownSource (te::Track& track)
{
    const auto id = track.state[shownID].toString();
    if (id.isNotEmpty())
        for (const auto& source : sourcesFor (track))
            if (source.id() == id)
                return source;
    return {};
}

void setShownSource (te::Track& track, const juce::String& id) { track.state.setProperty (shownID, id, nullptr); }

float ModSource::level() const   { return macro != nullptr ? macro->getCurrentNormalisedValue() : modifier->getCurrentValue(); }

te::AutomatableParameter::ModifierSource& ModSource::get() const
{
    if (macro != nullptr)
        return *macro;
    return *modifier;
}

std::vector<ModSource::Control> ModSource::controls() const
{
    if (macro != nullptr)
    {
        sayPercent (*macro);
        return { { macro.get(), "Amount" } };
    }
    if (auto* m = dynamic_cast<te::LFOModifier*> (modifier.get()))
    {
        if (kind() == SourceKind::macro)
        {
            sayPercent (*m->offsetParam);
            return { { m->offsetParam.get(), "Amount" } };
        }
        say (*m->waveParam, { "Sine", "Triangle", "Saw up", "Saw down", "Square", "4 up", "4 down", "8 up", "8 down", "Random", "Drift" });
        sayTiming (*m->rateTypeParam, *m->syncTypeParam, *m->rateParam);
        sayPercent (*m->phaseParam);
        say (*m->bipolarParam, waysToGo);
        return { { m->waveParam.get(), "Wave" }, { m->syncTypeParam.get(), "Restart" }, { m->rateTypeParam.get(), "Speed" }, { m->rateParam.get(), "Rate" },
                 { m->phaseParam.get(), "Start at" }, { m->bipolarParam.get(), "Goes" } };
    }
    if (auto* m = dynamic_cast<te::StepModifier*> (modifier.get()))
    {
        m->numStepsParam->valueToStringFunction = [] (float v) { return juce::String (juce::roundToInt (v)); };
        sayTiming (*m->rateTypeParam, *m->syncTypeParam, *m->rateParam);
        return { { m->numStepsParam.get(), "Steps" }, { m->syncTypeParam.get(), "Restart" }, { m->rateTypeParam.get(), "Step length" }, { m->rateParam.get(), "Rate" } };
    }
    if (auto* m = dynamic_cast<te::RandomModifier*> (modifier.get()))
    {
        sayTiming (*m->rateTypeParam, *m->syncTypeParam, *m->rateParam);
        for (auto* p : { m->shapeParam.get(), m->smoothParam.get(), m->stepDepthParam.get() })
            sayPercent (*p);
        say (*m->bipolarParam, waysToGo);
        return { { m->rateTypeParam.get(), "Speed" }, { m->rateParam.get(), "Rate" }, { m->shapeParam.get(), "Glide" }, { m->smoothParam.get(), "Smooth" },
                 { m->stepDepthParam.get(), "Jump" }, { m->bipolarParam.get(), "Goes" } };
    }
    if (auto* m = dynamic_cast<te::EnvelopeFollowerModifier*> (modifier.get()))
        return { { m->gainDbParam.get(), "Gain" }, { m->attackParam.get(), "Attack" }, { m->holdParam.get(), "Hold" }, { m->releaseParam.get(), "Release" } };
    if (auto* m = dynamic_cast<te::MIDITrackerModifier*> (modifier.get()))
    {
        say (*m->typeParam, { "Which key", "How hard" });
        say (*m->modeParam, { "Fixed", "Around" });
        m->relativeRootParam->valueToStringFunction = [] (float v) { return juce::MidiMessage::getMidiNoteName (juce::roundToInt (v), true, true, 4); };
        m->relativeSpreadParam->valueToStringFunction = [] (float v) { return juce::String (juce::roundToInt (v)); };
        return { { m->typeParam.get(), "Follows" }, { m->modeParam.get(), "Mode" }, { m->relativeRootParam.get(), "Centre note" }, { m->relativeSpreadParam.get(), "Spread" } };
    }
    return {};
}

std::vector<ModSource> sourcesOf (te::Track& track)
{
    std::vector<ModSource> found;
    if (auto* audio = dynamic_cast<te::AudioTrack*> (&track))
        for (auto* macro : audio->getMacroParameters())
            found.push_back ({ {}, macro });
    if (auto* list = track.getModifierList())
        for (auto* modifier : list->getModifiers())
            found.push_back ({ modifier, {} });
    return found;
}

std::vector<ModSource> sourcesFor (te::Track& track)
{
    auto found = sourcesOf (track);
    if (! track.isMasterTrack())
        for (const auto& source : sourcesOf (*track.edit.getMasterTrack()))
            if (source.reachesSong())
                found.push_back (source);
    return found;
}

bool canHaveSource (te::Track& track, SourceKind kind) { return ! (track.isMasterTrack() && kind == SourceKind::keys); }

ModSource findSource (te::Edit& edit, const juce::String& id)
{
    const auto itemID = te::EditItemID::fromString (id);
    if (auto modifier = te::findModifierForID (edit, itemID))
        return { modifier, {} };
    return { {}, te::getMacroParameterForID (edit, itemID) };
}

juce::String lastingIdOf (const ModSource& source)
{
    static const juce::Identifier id ("wwdSourceID");
    auto state = source.state();
    if (! state.hasProperty (id))
        state.setProperty (id, juce::Uuid().toString(), nullptr);
    return state[id].toString();
}

ModSource addSource (te::Track& track, SourceKind kind)
{
    if (! canHaveSource (track, kind))
        return {};
    juce::StringArray used;
    int colour = 2;   // DRAFT: clear of the first tracks' colours
    for (const auto& source : sourcesOf (track))
    {
        used.add (source.name());
        colour = std::max (colour, source.colour() + 1);
    }
    juce::String name;
    for (int n = 1; name.isEmpty() || used.contains (name); ++n)
        name = typeName (kind) + " " + juce::String (n);

    ModSource made;
    if (auto* audio = dynamic_cast<te::AudioTrack*> (&track); audio != nullptr && kind == SourceKind::macro)
    {
        auto& list = audio->getMacroParameterListForWriting();
        if (! list.state.getParent().isValid())   // undoing the track's first macro took the list out of the song; Tracktion keeps using it
            audio->state.addChild (list.state, -1, &track.edit.getUndoManager());
        made.macro = list.createMacroParameter();
        made.macro->macroName = "Macro " + made.macro->paramID;   // Tracktion finds a controller's macro again by this: never two alike
    }
    else if (auto* list = track.getModifierList())
    {
        juce::ValueTree state (kind == SourceKind::macro ? te::IDs::LFO : stateType (kind));
        if (kind == SourceKind::macro)   // Main's: a wave of no height, at the level its knob sets
        {
            state.setProperty (macroID, true, nullptr);
            state.setProperty (te::IDs::depth, 0.0f, nullptr);
            state.setProperty (te::IDs::offset, 0.5f, nullptr);   // where Tracktion's macros start
        }
        if (kind == SourceKind::lfo || kind == SourceKind::random)
            state.setProperty (te::IDs::bipolar, 1.0f, nullptr);
        if (kind != SourceKind::follower && kind != SourceKind::keys)
        {
            state.setProperty (te::IDs::syncType, (float) te::ModifierCommon::transport, nullptr);   // the same every time the song plays
            state.setProperty (te::IDs::rateType, (float) (kind == SourceKind::lfo ? te::ModifierCommon::bar : te::ModifierCommon::eighth), nullptr);
        }
        made.modifier = list->insertModifier (state, -1, nullptr);
        if (auto* steps = dynamic_cast<te::StepModifier*> (made.modifier.get()))
            for (int i = 0; i < 16; ++i)   // DRAFT: something to hear at once
                steps->setStep (i, i % 4 == 0 ? 1.0f : i % 2 == 0 ? 0.5f : 0.0f);
    }
    if (made)
    {
        made.setName (name);
        made.state().setProperty (colourID, colour, &track.edit.getUndoManager());
        if (track.isMasterTrack())
            listSongSources (track.edit);
    }
    return made;
}

void removeSource (const ModSource& source)
{
    for (auto* param : targetsOf (source))
        param->removeModifier (source.get());
    letGoOfNotes (source.edit(), source.id());
    if (source.modifier != nullptr)
    {
        const auto onMain = source.track() != nullptr && source.track()->isMasterTrack();
        source.modifier->remove();
        if (onMain)
            listSongSources (source.edit());
    }
    else if (auto* list = dynamic_cast<te::MacroParameterList*> (&source.macro->automatableEditElement))
        list->removeMacroParameter (*source.macro);
}

bool canMoveSource (const ModSource& source, te::Track& to)
{
    auto* from = source ? source.track() : nullptr;
    const auto stays = [] (const ModSource& s) { return s.kind() == SourceKind::follower || s.kind() == SourceKind::keys; };
    if (from == nullptr || from == &to || from->isMasterTrack() == to.isMasterTrack() || stays (source))
        return false;
    for (const auto& control : source.controls())
        for (const auto& m : modulationsOf (*control.param))
            if (! m.source.reachesSong() && ! canMoveSource (m.source, to))
                return false;
    const auto targets = targetsOf (source);
    return to.isMasterTrack() || (std::all_of (targets.begin(), targets.end(), [&to] (auto* p) { return p->getTrack() == &to; })
                                  && ! drivesNotesOffTrack (source.edit(), source.id(), to));
}

namespace
{
/** A controller mapped to one control turns another instead. Tracktion's list of them is written in the song, and read
    again when that changes (MidiLearn). */
void passController (te::AutomatableParameter& from, te::AutomatableParameter& to)
{
    auto* um = &from.getEdit().getUndoManager();
    auto maps = from.getEdit().state.getChildWithName (te::IDs::CONTROLLERMAPPINGS);
    for (int i = 0; i < maps.getNumChildren(); ++i)
        if (auto map = maps.getChild (i); map[te::IDs::param] == juce::var (from.getFullName())
                                          && te::EditItemID::fromProperty (map, te::IDs::pluginID) == from.getOwnerID())
        {
            auto passed = map.createCopy();
            passed.setProperty (te::IDs::param, to.getFullName(), nullptr);
            to.getOwnerID().setProperty (passed, te::IDs::pluginID, nullptr);
            maps.removeChild (i, um);
            maps.addChild (passed, i, um);
        }
}
} // namespace

ModSource moveSource (const ModSource& source, te::Track& to)
{
    if (! canMoveSource (source, to))
        return {};
    for (const auto& control : source.controls())
        for (const auto& m : modulationsOf (*control.param))
            if (! m.source.reachesSong())
                moveSource (m.source, to);   // one that moves it comes along, or it couldn't

    const auto made = addSource (to, source.kind());
    juce::StringArray names;
    for (const auto& other : sourcesOf (to))
        if (! (other == made))
            names.add (other.name());
    if (! names.contains (source.name()))
        made.setName (source.name());
    made.state().setProperty (colourID, source.colour(), &to.edit.getUndoManager());
    putInRack (made, rackOf (source));

    const auto was = source.controls(), now = made.controls();
    for (size_t i = 0; i < was.size(); ++i)
    {
        copyControl (*now[i].param, *was[i].param);
        for (const auto& m : modulationsOf (*was[i].param))
            modulate (m.source, *now[i].param, m.amount());
        passController (*was[i].param, *now[i].param);
        if (to.isMasterTrack() && now[i].name == "Restart" && baseValue (*now[i].param) > (float) te::ModifierCommon::transport)
            setValue (*now[i].param, (float) te::ModifierCommon::transport);   // no notes there to restart it
    }
    if (auto* from = dynamic_cast<te::StepModifier*> (source.modifier.get()))
        if (auto* pattern = dynamic_cast<te::StepModifier*> (made.modifier.get()))
            for (int i = 0; i < 64; ++i)
                pattern->setStep (i, from->getStep (i));
    std::vector<std::pair<te::AutomatableParameter*, float>> moved;
    for (auto* param : targetsOf (source))
        for (const auto& m : modulationsOf (*param))
            if (m.source == source)
                moved.emplace_back (param, m.amount());
    passNotes (source.edit(), source.id(), made.id());
    removeSource (source);
    for (const auto& [param, amount] : moved)
        modulate (made, *param, amount);
    return made;
}

std::vector<Modulation> modulationsOf (te::AutomatableParameter& param)
{
    std::vector<Modulation> found;
    for (auto* source : param.getModifiers())
        for (auto* assignment : param.getAssignments())
            if (assignment->isForModifierSource (*source))
                found.push_back ({ sourceFrom (source), assignment });
    return found;
}

std::vector<te::AutomatableParameter*> targetsOf (const ModSource& source)
{
    std::vector<te::AutomatableParameter*> found;
    for (auto* param : te::getAllParametersBeingModifiedBy (source.edit(), source.get()))
        found.push_back (param);
    return found;
}

bool canModulate (const ModSource& source, te::AutomatableParameter& param)
{
    auto* track = param.getTrack();
    return source && track != nullptr && (track == source.track() || source.reachesSong()) && ! drives (param, source);
}

void modulate (const ModSource& source, te::AutomatableParameter& param, float amount)
{
    if (canModulate (source, param))
        param.addModifier (source.get(), amount, 0.0f, 0.0f);   // curve 0: straight (Tracktion's own default bends it)
}

void setAmount (const Modulation& m, float amount)
{
    m.assignment->state.setProperty (te::IDs::value, juce::jlimit (-1.0f, 1.0f, amount), &m.assignment->edit.getUndoManager());
}

void stopModulating (const ModSource& source, te::AutomatableParameter& param) { param.removeModifier (source.get()); }

void copyControl (te::AutomatableParameter& to, te::AutomatableParameter& from)
{
    setValue (to, baseValue (from));
    auto& curve = from.getCurve();
    for (int i = 0; i < curve.getNumPoints(); ++i)
    {
        const auto point = curve.getPoint (i);
        to.getCurve().addPoint (point.time, point.value, point.curve);
    }
    if (curve.bypass.get())
        to.getCurve().bypass = true;
}

float baseValue (te::AutomatableParameter& param)
{
    return param.hasActiveModifierAssignments() ? param.getCurrentBaseValue() : param.getCurrentValue();
}

/** See listSongSources. Off, so it plays no part in the sound; the modifiers are held so none goes before its controls. */
class SongSourcesPlugin final : public te::Plugin
{
public:
    explicit SongSourcesPlugin (te::PluginCreationInfo info) : Plugin (info) {}
    ~SongSourcesPlugin() override
    {
        notifyListenersOfDeletion();
        clearParameterList();   // they aren't its to delete, nor are the controllers mapped to them
    }

    static const char* xmlTypeName;
    juce::String getName() const override              { return "Song sources"; }
    juce::String getPluginType() override              { return xmlTypeName; }
    juce::String getSelectableDescription() override   { return getName(); }
    void initialise (const te::PluginInitialisationInfo&) override {}
    void deinitialise() override {}
    void applyToBuffer (const te::PluginRenderContext&) override {}
    void flushPluginStateToValueTree() override {}     // each modifier saves its own
    void restorePluginStateFromValueTree (const juce::ValueTree&) override {}

    void list (const std::vector<ModSource>& sources)
    {
        clearParameterList();
        held.clear();
        for (const auto& source : sources)
        {
            held.push_back (source.modifier);
            for (auto* param : source.modifier->getAutomatableParameters())
                addAutomatableParameter (*param);
        }
    }

private:
    std::vector<te::Modifier::Ptr> held;
};

const char* SongSourcesPlugin::xmlTypeName = "wwdSongSources";

void registerSongSources (te::PluginManager& plugins) { plugins.createBuiltInType<SongSourcesPlugin>(); }

void listSongSources (te::Edit& edit)
{
    const auto sources = sourcesOf (*edit.getMasterTrack());
    auto& list = edit.getMasterPluginList();
    auto* lister = list.findFirstPluginOfType<SongSourcesPlugin>();
    if (lister == nullptr && ! sources.empty())
    {
        auto made = edit.getPluginCache().createNewPlugin (SongSourcesPlugin::xmlTypeName, {});
        setRole (*made, PluginRole::mixer);
        made->state.setProperty (te::IDs::enabled, false, nullptr);
        list.insertPlugin (made, 0, nullptr);
        lister = dynamic_cast<SongSourcesPlugin*> (made.get());
    }
    if (lister != nullptr)
        lister->list (sources);
}

juce::Array<te::AutomatableParameter*> allControls (te::Edit& edit)
{
    auto controls = edit.getAllAutomatableParams (true);
    for (auto* track : te::getAudioTracks (edit))
        for (auto* macro : track->getMacroParameters())
            controls.add (macro);
    return controls;
}

void keepBase (te::AutomatableParameter& param, juce::UndoManager* undo)
{
    if (! param.hasActiveModifierAssignments())
        return;
    const auto base = param.getCurrentExplicitValue();
    auto* macro = dynamic_cast<te::MacroParameter*> (&param);
    auto state = macro != nullptr ? macro->state : param.automatableEditElement.elementState;
    // Each control is saved under its own id but for these.
    const auto saved = macro != nullptr                                             ? te::IDs::value
                     : dynamic_cast<te::AuxSendPlugin*> (param.getPlugin()) != nullptr ? te::IDs::auxSendSliderPos
                     : param.paramID == "biopolar"                                  ? te::IDs::bipolar
                                                                                    : juce::Identifier (param.paramID);
    if (state.hasProperty (saved))   // a hosted plugin's controls are saved by the plugin
        state.setProperty (saved, base, undo);
    if (auto& curve = param.getCurve(); undo != nullptr && curve.getNumPoints() == 1 && ! param.isCurrentlyRecording())
        curve.setPointValue (0, base);
}

void keepBases (te::Edit& edit)
{
    for (auto* param : allControls (edit))
        keepBase (*param, nullptr);
}

float baseNormalised (te::AutomatableParameter& param) { return param.valueRange.convertTo0to1 (param.valueRange.getRange().clipValue (baseValue (param))); }

juce::String baseText (te::AutomatableParameter& param)
{
    if (! param.hasActiveModifierAssignments())
        return param.getCurrentValueAsStringWithLabel();
    const auto text = param.valueToString (baseValue (param)), label = param.getLabel();
    return label.isEmpty() || text.endsWith (label) ? text : text + " " + label;
}
} // namespace wwd
