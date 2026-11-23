#include "engine/MidiLearn.h"
#include "engine/Song.h"
#include "engine/UtilityPlugin.h"
#include "TestEngine.h"

namespace
{
namespace te = tracktion;

class UtilityTest final : public juce::UnitTest
{
public:
    UtilityTest() : UnitTest ("Utility: gain, pan, width, invert", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::test::TestEngine t;
        auto edit = te::createEmptyEdit (t.engine, {});
        auto plugin = edit->getPluginCache().createNewPlugin (wwd::UtilityPlugin::xmlTypeName, {});
        auto& utility = *dynamic_cast<wwd::UtilityPlugin*> (plugin.get());

        // Settles past the smoothing, then returns the last L and R output for a constant (l, r) input.
        const auto run = [&] (float l, float r)
        {
            utility.initialise ({ {}, 48000.0, 4800 });
            juce::AudioBuffer<float> buffer (2, 4800);
            for (int i = 0; i < buffer.getNumSamples(); ++i)
            {
                buffer.setSample (0, i, l);
                buffer.setSample (1, i, r);
            }
            utility.applyToBuffer ({ &buffer, juce::AudioChannelSet::stereo(), 0, buffer.getNumSamples(), nullptr, 0.0,
                                     {}, true, false, false, false });
            return std::pair { buffer.getSample (0, 4799), buffer.getSample (1, 4799) };
        };
        const auto reset = [&]
        {
            for (auto* p : { utility.gain.get(), utility.pan.get(), utility.invertL.get(), utility.invertR.get() })
                p->setParameter (0.0f, juce::dontSendNotification);
            utility.width->setParameter (100.0f, juce::dontSendNotification);
        };

        beginTest ("At its defaults it changes nothing");
        {
            const auto [l, r] = run (0.5f, -0.25f);
            expectWithinAbsoluteError (l, 0.5f, 1e-5f);
            expectWithinAbsoluteError (r, -0.25f, 1e-5f);
        }

        beginTest ("+6.02 dB doubles the amplitude");
        {
            utility.gain->setParameter (6.0206f, juce::dontSendNotification);
            const auto [l, r] = run (0.25f, 0.25f);
            expectWithinAbsoluteError (l, 0.5f, 1e-4f);
            expectWithinAbsoluteError (r, 0.5f, 1e-4f);
            reset();
        }

        beginTest ("Pan hard left silences R");
        {
            utility.pan->setParameter (-100.0f, juce::dontSendNotification);
            const auto [l, r] = run (0.5f, 0.5f);
            expect (std::abs (r) < 1e-5f);
            expect (l > 0.5f);
            reset();
        }

        beginTest ("Width 0 makes L equal R");
        {
            utility.width->setParameter (0.0f, juce::dontSendNotification);
            const auto [l, r] = run (0.8f, 0.2f);
            expectWithinAbsoluteError (l, 0.5f, 1e-5f);
            expectWithinAbsoluteError (r, 0.5f, 1e-5f);
            reset();
        }

        beginTest ("Invert flips the sign of its side only");
        {
            utility.invertL->setParameter (1.0f, juce::dontSendNotification);
            const auto [l, r] = run (0.5f, 0.5f);
            expectWithinAbsoluteError (l, -0.5f, 1e-5f);
            expectWithinAbsoluteError (r, 0.5f, 1e-5f);
            reset();
        }

        beginTest ("A change ramps instead of jumping");
        {
            utility.initialise ({ {}, 48000.0, 512 });
            utility.gain->setParameter (-60.0f, juce::dontSendNotification);
            juce::AudioBuffer<float> buffer (2, 64);
            for (int i = 0; i < 64; ++i)
                buffer.setSample (0, i, 1.0f), buffer.setSample (1, i, 1.0f);
            utility.applyToBuffer ({ &buffer, juce::AudioChannelSet::stereo(), 0, 64, nullptr, 0.0, {}, true, false, false, false });
            expect (buffer.getSample (0, 0) > 0.9f, "first sample still near the old gain");
            expect (buffer.getSample (0, 63) < buffer.getSample (0, 0));
            reset();
        }

        beginTest ("A MIDI mapping is readable data in the song, survives save and open, and can be forgotten");
        {
            const auto file = t.folder.getChildFile ("Mapped").getChildFile ("Mapped.wwdsong");
            {
                wwd::Song saved (t.engine, file);
                auto& edit = saved.getEdit();
                auto* device = wwd::insertDevice (*te::getAudioTracks (edit)[0],
                                                  edit.getPluginCache().createNewPlugin (wwd::UtilityPlugin::xmlTypeName, {}));
                auto& gain = *dynamic_cast<wwd::UtilityPlugin*> (device)->gain;

                // What a learn of CC 74 on channel 1 leaves in the song, written by hand as a user could.
                auto map = juce::ValueTree ("MAP").setProperty ("id", 0x10000 + 74, nullptr).setProperty ("channel", 1, nullptr)
                               .setProperty ("param", gain.getFullName(), nullptr)
                               .setProperty ("pluginID", gain.getOwnerID().toString(), nullptr);
                edit.state.getOrCreateChildWithName ("CONTROLLERMAPPINGS", nullptr).addChild (map, -1, nullptr);
                edit.getParameterControlMappings().loadFromEdit();
                expectEquals (wwd::MidiLearn::describeMapping (gain), juce::String (juce::CharPointer_UTF8 ("CC 74 \xc2\xb7 ch 1")));
                expect (saved.save());
            }

            wwd::Song reopened (t.engine, file);
            auto& edit = reopened.getEdit();
            auto& gain = *dynamic_cast<wwd::UtilityPlugin*> (wwd::deviceChain (*te::getAudioTracks (edit)[0])[0])->gain;
            expectEquals (wwd::MidiLearn::describeMapping (gain), juce::String (juce::CharPointer_UTF8 ("CC 74 \xc2\xb7 ch 1")));

            edit.getParameterControlMappings().sendChange (0x10000 + 74, 0.0f, 1);   // the controller moves the mapped gain
            expectWithinAbsoluteError (gain.getCurrentValue(), -60.0f, 1e-3f);

            wwd::MidiLearn midiLearn (edit);   // the open song's listener, which follows undo and redo
            wwd::MidiLearn::forget (gain);
            expect (! wwd::MidiLearn::isMapped (gain));
            expect (! edit.state.getChildWithName ("CONTROLLERMAPPINGS").isValid());
            edit.getUndoManager().undo();
            expect (wwd::MidiLearn::isMapped (gain), "undoing Forget brings the mapping back");
            edit.getUndoManager().redo();
            expect (! wwd::MidiLearn::isMapped (gain));
        }

        beginTest ("A song keeps the Utility's settings through save and open");
        {
            const auto file = t.folder.getChildFile ("Utility").getChildFile ("Utility.wwdsong");
            {
                wwd::Song saved (t.engine, file);
                auto& track = *te::getAudioTracks (saved.getEdit())[0];
                auto* device = dynamic_cast<wwd::UtilityPlugin*> (
                    wwd::insertDevice (track, saved.getEdit().getPluginCache().createNewPlugin (wwd::UtilityPlugin::xmlTypeName, {})));
                device->gain->setParameter (-3.5f, juce::sendNotification);
                device->pan->setParameter (40.0f, juce::sendNotification);
                device->width->setParameter (150.0f, juce::sendNotification);
                device->invertR->setParameter (1.0f, juce::sendNotification);
                expect (saved.save());
            }

            wwd::Song reopened (t.engine, file);
            auto* device = dynamic_cast<wwd::UtilityPlugin*> (wwd::deviceChain (*te::getAudioTracks (reopened.getEdit())[0])[0]);
            expect (device != nullptr);
            expectWithinAbsoluteError (device->gain->getCurrentValue(), -3.5f, 1e-4f);
            expectWithinAbsoluteError (device->pan->getCurrentValue(), 40.0f, 1e-4f);
            expectWithinAbsoluteError (device->width->getCurrentValue(), 150.0f, 1e-4f);
            expectWithinAbsoluteError (device->invertR->getCurrentValue(), 1.0f, 1e-4f);
        }
    }
};

static UtilityTest utilityTest;
} // namespace
