#pragma once

#include "AudioEngine.h"

namespace wwd
{
/** MIDI learn for one song (see docs/systems/devices.md): learn() arms a parameter, and the next controller moved
    maps to it. Mappings are Tracktion's ParameterControlMappings, saved in the song as
    <CONTROLLERMAPPINGS><MAP id channel param pluginID/>. Lives as long as the song is open: it ends a learn once a
    controller is mapped, and re-reads the mappings when undo or redo changes them in the song. */
class MidiLearn final : private te::MidiLearnState::Listener,
                        private juce::ValueTree::Listener,
                        private te::AutomatableParameter::Listener
{
public:
    explicit MidiLearn (te::Edit&);
    ~MidiLearn() override;

    /** Arms `param`: the next controller moved maps to it (replacing its old mapping). */
    static void learn (te::AutomatableParameter&);

    /** Stops waiting for a controller. While waiting, mapped controllers don't move their parameters. */
    static void cancel (te::Engine&);

    /** True while `param` waits for a controller. */
    static bool isLearning (te::AutomatableParameter&);

    /** "CC 74 · ch 1", or empty if the parameter isn't mapped. */
    static juce::String describeMapping (te::AutomatableParameter&);

    /** Removes the parameter's mapping (one undo step). */
    static void forget (te::AutomatableParameter&);

    /** True if a controller is mapped to `param`. */
    static bool isMapped (te::AutomatableParameter&);

private:
    te::Edit& edit;
    std::vector<te::SafeSelectable<te::AutomatableParameter>> followed;   // the mapped ones

    /** A controller sets a parameter without going through ours (wwd::setValue), so a modulated one's own value is put
        right after it. */
    void parameterChanged (te::AutomatableParameter&, float) override;
    void curveHasChanged (te::AutomatableParameter&) override {}
    void followMapped();

    void midiLearnStatusChanged (bool) override {}
    void midiLearnAssignmentChanged (te::MidiLearnState::ChangeType) override;

    void reloadIfMappings (const juce::ValueTree& changed, const juce::ValueTree& child = {});
    void valueTreeChildAdded (juce::ValueTree& parent, juce::ValueTree& child) override         { reloadIfMappings (parent, child); }
    void valueTreeChildRemoved (juce::ValueTree& parent, juce::ValueTree& child, int) override  { reloadIfMappings (parent, child); }
    void valueTreePropertyChanged (juce::ValueTree& tree, const juce::Identifier&) override     { reloadIfMappings (tree); }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MidiLearn)
};
} // namespace wwd
