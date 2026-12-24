#pragma once

#include "AudioEngine.h"

namespace wwd
{
/** What a button, knob or key on a MIDI controller sends: its controller or note number, and channel. */
struct MidiSource
{
    enum class Kind { controller, note };
    Kind kind = Kind::controller;
    int number = 0, channel = 1;

    juce::String describe() const;   // "CC 74 · ch 1", "C2 · ch 10"
    auto operator<=> (const MidiSource&) const = default;
};

/** A control a knob or fader can move in whatever song is open, by where it is rather than which it is. */
struct ControlTarget { juce::String id, name, description; };
const std::vector<ControlTarget>& controlTargets();
/** The parameter a target means now, with `selected` the selected track; nullptr when there's none. */
te::AutomatableParameter* resolveControl (te::Edit&, te::Track* selected, const juce::String& id);

/** The user's own controller map, the same in every song (docs/systems/actions.md "MIDI buttons and knobs"): buttons that
    run actions, knobs and faders that move a target. A song's own MIDI learn (MidiLearn.h) is separate and works beside
    it. Listens to every MIDI input that's on; the callbacks come on the message thread. */
class MidiMap final : public te::PhysicalMidiInputDevice::Listener,
                      public juce::ChangeBroadcaster,
                      private juce::ChangeListener,
                      private juce::AsyncUpdater
{
public:
    explicit MidiMap (te::Engine&);
    ~MidiMap() override;

    std::function<void (const juce::String& actionId)> onPress;
    /** The parameter a knob means now. */
    std::function<te::AutomatableParameter* (const juce::String& targetId)> resolve;

    /** The next button or knob moved is given to `id` (an action or a target). */
    void learn (const juce::String& id);
    void stopLearning();
    /** Whether there is anything to learn from. */
    bool hasInputs() const { return ! heard.empty(); }
    /** Whether a note, a knob or a wheel came in within the last `ms`. */
    bool heardWithin (int ms) const { const auto at = heardAt.load(); return at != 0 && juce::Time::getMillisecondCounter() - at < (juce::uint32) ms; }
    juce::String learning() const { return learningId; }
    /** What `id` last took a source from, when it was learnt (empty: nothing). */
    juce::String takenFrom() const { return loser; }

    std::optional<MidiSource> sourceOf (const juce::String& id) const;
    void assign (const juce::String& id, const MidiSource&);
    void remove (const juce::String& id);

    /** On: a knob moves its target only once it has passed where the target stands, so nothing jumps. */
    bool waits = true;

    /** On while a key is awaited for an action: a button pressed meanwhile runs nothing. */
    bool buttonsRest = false;

    juce::String toText() const;
    void fromText (const juce::String&);

    void handleIncomingMidiMessage (const juce::MidiMessage&) override;   // any thread but the audio's
    using juce::AsyncUpdater::handleUpdateNowIfNeeded;

private:
    struct Event { MidiSource source; int value = 0; };   // 0-127
    te::Engine& engine;
    std::map<juce::String, MidiSource> sources;
    juce::String learningId, loser;
    std::vector<std::weak_ptr<te::MidiInputDevice>> heard;
    std::atomic<juce::uint32> heardAt { 0 };   // 0: never
    juce::CriticalSection lock;
    std::vector<Event> waiting;
    std::map<MidiSource, int> last;   // each source's last value: a button's press is its rise, a knob's pass is a crossing
    std::map<juce::String, std::pair<te::AutomatableParameter*, float>> held;   // what each knob moves, and where it left it (compared, never followed)

    void listen();
    void stopListening();
    void changeListenerCallback (juce::ChangeBroadcaster*) override { listen(); }
    void handleAsyncUpdate() override;
    void turn (const juce::String& id, float to, std::optional<float> from);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MidiMap)
};
} // namespace wwd
