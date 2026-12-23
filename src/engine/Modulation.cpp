#include "Modulation.h"

namespace wwd
{
namespace
{
const juce::Identifier nameID ("wwdName"), colourID ("wwdColour"), shownID ("wwdShownSource");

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
    if (macro == nullptr)
        for (const auto& type : sourceTypes())
            if (modifier->state.hasType (stateType (type.kind)))
                return type.kind;
    return SourceKind::macro;
}

juce::String ModSource::id() const   { return macro != nullptr ? macro->paramID : modifier->itemID.toString(); }

juce::String ModSource::name() const
{
    const auto& state = macro != nullptr ? macro->state : modifier->state;
    return state.getProperty (nameID, typeName (kind()));
}

void ModSource::setName (const juce::String& wanted) const
{
    auto state = macro != nullptr ? macro->state : modifier->state;
    state.setProperty (nameID, wanted, macro != nullptr ? &macro->edit.getUndoManager() : &modifier->edit.getUndoManager());
}

int ModSource::colour() const { return (macro != nullptr ? macro->state : modifier->state)[colourID]; }

te::Track* ModSource::track() const
{
    return macro != nullptr ? macro->getTrack() : te::getTrackContainingModifier (modifier->edit, modifier);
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
    for (const auto& source : id.isNotEmpty() ? sourcesOf (track) : std::vector<ModSource>())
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

ModSource findSource (te::Edit& edit, const juce::String& id)
{
    const auto itemID = te::EditItemID::fromString (id);
    if (auto modifier = te::findModifierForID (edit, itemID))
        return { modifier, {} };
    return { {}, te::getMacroParameterForID (edit, itemID) };
}

ModSource addSource (te::Track& track, SourceKind kind)
{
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
    if (kind == SourceKind::macro)
    {
        if (auto* audio = dynamic_cast<te::AudioTrack*> (&track))   // Main has none
        {
            auto& list = audio->getMacroParameterListForWriting();
            if (! list.state.getParent().isValid())   // undoing the track's first macro took the list out of the song; Tracktion keeps using it
                audio->state.addChild (list.state, -1, &track.edit.getUndoManager());
            made.macro = list.createMacroParameter();
            made.macro->macroName = "Macro " + made.macro->paramID;   // Tracktion finds a controller's macro again by this: never two alike
        }
    }
    else if (auto* list = track.getModifierList())
    {
        juce::ValueTree state (stateType (kind));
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
        auto state = made.macro != nullptr ? made.macro->state : made.modifier->state;
        state.setProperty (colourID, colour, &track.edit.getUndoManager());
    }
    return made;
}

void removeSource (const ModSource& source)
{
    for (auto* param : targetsOf (source))
        param->removeModifier (source.get());
    if (source.modifier != nullptr)
        source.modifier->remove();
    else if (auto* list = dynamic_cast<te::MacroParameterList*> (&source.macro->automatableEditElement))
        list->removeMacroParameter (*source.macro);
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
    auto& edit = source.macro != nullptr ? source.macro->edit : source.modifier->edit;
    for (auto* param : te::getAllParametersBeingModifiedBy (edit, source.get()))
        found.push_back (param);
    return found;
}

bool canModulate (const ModSource& source, te::AutomatableParameter& param) { return source && param.getTrack() == source.track() && ! drives (param, source); }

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

float baseValue (te::AutomatableParameter& param)
{
    return param.hasActiveModifierAssignments() ? param.getCurrentBaseValue() : param.getCurrentValue();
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
