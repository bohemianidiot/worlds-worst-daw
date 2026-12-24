#include "MidiLearn.h"
#include "Modulation.h"

namespace wwd
{
namespace
{
bool storing = false;   // our own writes don't need re-reading (and mustn't: Tracktion is mid-write)

/** Writes the mappings into the song now (Tracktion otherwise does it only on save), so the song counts as changed
    and the change can be undone. */
void storeMappings (te::Edit& edit)
{
    const juce::ScopedValueSetter<bool> writing (storing, true);
    edit.getUndoManager().beginNewTransaction();
    edit.getParameterControlMappings().saveToEdit();
}
} // namespace

MidiLearn::MidiLearn (te::Edit& e) : te::MidiLearnState::Listener (e.engine.getMidiLearnState()), edit (e)
{
    if (! sourcesOf (*edit.getMasterTrack()).empty())   // Tracktion read the mappings before it could find these
    {
        listSongSources (edit);
        edit.getParameterControlMappings().loadFromEdit();
    }
    edit.state.addListener (this);
    followMapped();
}

MidiLearn::~MidiLearn()
{
    edit.state.removeListener (this);
    for (auto& param : followed)
        if (param != nullptr)
            param->removeListener (this);
    ownerState.setActive (false);
}

void MidiLearn::reloadIfMappings (const juce::ValueTree& changed, const juce::ValueTree& child)
{
    const auto isMappings = [] (const juce::ValueTree& t) { return t.hasType (te::IDs::CONTROLLERMAPPINGS) || t.hasType (te::IDs::MAP); };
    const auto isDevices = child.isValid() && (child.hasType (te::IDs::PLUGIN) || te::TrackList::isTrack (child));   // back by undo, its controls are new ones
    const auto isSource = changed.hasType (te::IDs::MODIFIERS) && changed.getParent() == edit.getMasterTrack()->state;
    if (isSource)
        listSongSources (edit);
    if (! storing && (isMappings (changed) || isMappings (child) || isDevices || isSource))
    {
        edit.getParameterControlMappings().loadFromEdit();
        followMapped();
    }
}

void MidiLearn::followMapped()
{
    for (auto& param : followed)
        if (param != nullptr)
            param->removeListener (this);
    followed.clear();
    for (auto* param : allControls (edit))
        if (edit.getParameterControlMappings().isParameterMapped (*param))
        {
            param->addListener (this);
            followed.emplace_back (param);
        }
}

void MidiLearn::parameterChanged (te::AutomatableParameter& param, float)
{
    if (auto& undo = edit.getUndoManager(); ! undo.isPerformingUndoRedo())
        keepBase (param, &undo);
}

void MidiLearn::learn (te::AutomatableParameter& param)
{
    param.getEdit().engine.getMidiLearnState().setActive (true);
    param.getEdit().getParameterChangeHandler().parameterChanged (param, false);   // pending until a controller moves
}

void MidiLearn::cancel (te::Engine& engine)
{
    engine.getMidiLearnState().setActive (false);
}

bool MidiLearn::isLearning (te::AutomatableParameter& param)
{
    auto& edit = param.getEdit();
    return edit.engine.getMidiLearnState().isActive() && edit.getParameterChangeHandler().getPendingParam (false).get() == &param;
}

juce::String MidiLearn::describeMapping (te::AutomatableParameter& param)
{
    int channel = 0, controller = 0;
    if (! param.getEdit().getParameterControlMappings().getParameterMapping (param, channel, controller))
        return {};

    // Tracktion's controller IDs: 0x10000 + CC number for plain controllers; RPN, NRPN and pressure above that.
    const juce::String dot (juce::CharPointer_UTF8 (" \xc2\xb7 "));
    const auto what = controller >= 0x10000 && controller < 0x20000 ? "CC " + juce::String (controller & 0x7f)
                                                                     : "Controller " + juce::String::toHexString (controller);
    return what + dot + "ch " + juce::String (channel);
}

bool MidiLearn::isMapped (te::AutomatableParameter& param)
{
    return param.getEdit().getParameterControlMappings().isParameterMapped (param);
}

void MidiLearn::forget (te::AutomatableParameter& param)
{
    if (param.getEdit().getParameterControlMappings().removeParameterMapping (param))
        storeMappings (param.getEdit());
}

void MidiLearn::midiLearnAssignmentChanged (te::MidiLearnState::ChangeType type)
{
    if (type != te::MidiLearnState::added)
        return;

    ownerState.setActive (false);   // one controller per Learn
    storeMappings (edit);
    followMapped();
}
} // namespace wwd
