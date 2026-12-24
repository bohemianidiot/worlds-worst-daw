#include "engine/Beat.h"
#include "engine/Mixer.h"
#include "engine/MidiMap.h"
#include "engine/Modulation.h"
#include "engine/Song.h"
#include "engine/Tracks.h"
#include "TestEngine.h"

namespace
{
namespace te = tracktion;

class MidiMapTest final : public juce::UnitTest
{
public:
    MidiMapTest() : UnitTest ("MIDI buttons and knobs, the same in every song (actions.md)", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::test::TestEngine t;
        wwd::MidiMap map (t.engine);
        const auto send = [&map] (const juce::MidiMessage& m) { map.handleIncomingMidiMessage (m); map.handleUpdateNowIfNeeded(); };
        const auto cc = [&send] (int number, int value) { send (juce::MidiMessage::controllerEvent (1, number, value)); };
        juce::StringArray ran;
        map.onPress = [&ran] (const juce::String& id) { ran.add (id); };

        beginTest ("A button learnt for an action runs it as it's pressed, once a press; the learning press doesn't");
        {
            map.learn ("transport.play");
            cc (20, 0);   // a button let go isn't it
            expectEquals (map.learning(), juce::String ("transport.play"));
            cc (20, 127);
            expect (map.learning().isEmpty() && ran.isEmpty());
            cc (20, 0);
            cc (20, 127);
            cc (20, 120);
            expectEquals (ran.joinIntoString (" "), juce::String ("transport.play"));

            map.learn ("transport.record");
            send (juce::MidiMessage::noteOn (10, 36, (juce::uint8) 90));
            send (juce::MidiMessage::noteOff (10, 36));
            send (juce::MidiMessage::noteOn (10, 36, (juce::uint8) 1));   // however softly
            send (juce::MidiMessage::noteOn (1, 36, (juce::uint8) 90));   // another channel: not it
            expectEquals (ran.joinIntoString (" "), juce::String ("transport.play transport.record"));
        }

        beginTest ("While Settings waits for a key, a learnt button runs nothing");
        {
            ran.clear();
            map.buttonsRest = true;
            cc (20, 0);
            cc (20, 127);
            expect (ran.isEmpty());
            map.buttonsRest = false;
            expect (ran.isEmpty(), "nor afterwards");
            cc (20, 0);
            cc (20, 127);
            expectEquals (ran.joinIntoString (" "), juce::String ("transport.play"));
        }

        beginTest ("One button does one thing; the map comes back from its text");
        {
            map.learn ("edit.undo");
            cc (20, 0);
            cc (20, 127);
            expectEquals (map.takenFrom(), juce::String ("transport.play"));
            expect (! map.sourceOf ("transport.play").has_value());

            wwd::MidiMap other (t.engine);
            other.fromText (map.toText());
            expect (other.sourceOf ("edit.undo") == map.sourceOf ("edit.undo"));
            expect (other.sourceOf ("transport.record") == map.sourceOf ("transport.record"));
            other.fromText ("not a map");
            expect (! other.sourceOf ("edit.undo").has_value());
        }

        beginTest ("A knob follows the selected track, and waits until it passes the value");
        {
            auto edit = te::createEmptyEdit (t.engine, {});
            wwd::applySongDefaults (*edit);
            auto* one = wwd::addAudioTrack (*edit);
            auto* two = wwd::addAudioTrack (*edit);
            te::Track* selected = one;
            map.resolve = [&] (const juce::String& id) { return wwd::resolveControl (*edit, selected, id); };
            const auto volume = [] (te::Track& track) { return wwd::baseNormalised (*wwd::faderOf (track)->volParam); };
            map.assign ("control.volume", { wwd::MidiSource::Kind::controller, 7, 1 });
            const auto start = volume (*one);
            expect (start > 0.2f && start < 0.95f);

            cc (7, 0);
            cc (7, 10);
            expectWithinAbsoluteError (volume (*one), start, 1.0e-4f, "hasn't passed it yet");
            cc (7, 126);   // past it in one move
            expectWithinAbsoluteError (volume (*one), 126.0f / 127.0f, 0.01f);
            cc (7, 30);
            expectWithinAbsoluteError (volume (*one), 30.0f / 127.0f, 0.01f, "it has hold");

            selected = two;
            cc (7, 20);
            expectWithinAbsoluteError (volume (*two), start, 1.0e-4f, "another track: it waits again");
            map.waits = false;
            cc (7, 21);
            expectWithinAbsoluteError (volume (*two), 21.0f / 127.0f, 0.01f, "or goes straight there");
            expectWithinAbsoluteError (volume (*one), 30.0f / 127.0f, 0.01f);

            const auto place = te::getAudioTracks (*edit).indexOf (two) + 1;   // an empty song may come with a track
            expect (wwd::resolveControl (*edit, one, "control.track" + juce::String (place)) == wwd::faderOf (*two)->volParam.get());
            expect (wwd::resolveControl (*edit, one, "control.track8") == nullptr);
            expect (wwd::resolveControl (*edit, one, "control.macro1") == nullptr);
            const auto macro = wwd::addSource (*one, wwd::SourceKind::macro);
            expect (wwd::resolveControl (*edit, one, "control.macro1") == macro.macro.get());
            for (const auto& target : wwd::controlTargets())   // with nothing selected, only what doesn't need it
                expect ((wwd::resolveControl (*edit, nullptr, target.id) == nullptr) == target.name.startsWith ("Selected")
                        || target.id.startsWith ("control.track"), target.id);
        }
    }
};

MidiMapTest midiMapTest;
} // namespace
