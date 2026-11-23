#include "engine/LoudnessMeter.h"
#include "engine/Mixer.h"
#include "engine/Song.h"
#include "TestEngine.h"

namespace
{
namespace te = tracktion;
constexpr double rate = 48000.0;

class LoudnessTest final : public juce::UnitTest
{
public:
    LoudnessTest() : UnitTest ("Loudness: LUFS and RMS on Main", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::test::TestEngine t;
        auto edit = te::createEmptyEdit (t.engine, {});
        auto plugin = edit->getPluginCache().createNewPlugin (wwd::LoudnessMeterPlugin::xmlTypeName, {});
        auto& meter = dynamic_cast<wwd::LoudnessMeterPlugin&> (*plugin);
        meter.initialise ({ {}, rate, 512 });
        juce::int64 phase = 0;

        // Feeds `seconds` of a stereo 1 kHz sine at `peakDb` dBFS (or silence) in 512-sample blocks, reading as the UI would.
        const auto feed = [&] (double seconds, float peakDb)
        {
            const auto amplitude = peakDb <= -100.0f ? 0.0f : juce::Decibels::decibelsToGain (peakDb);
            juce::AudioBuffer<float> buffer (2, 512);
            for (int done = 0; done < (int) (seconds * rate); done += 512)
            {
                for (int i = 0; i < 512; ++i, ++phase)
                    for (int ch = 0; ch < 2; ++ch)
                        buffer.setSample (ch, i, amplitude * (float) std::sin (juce::MathConstants<double>::twoPi * 1000.0 * phase / rate));
                meter.applyToBuffer ({ &buffer, juce::AudioChannelSet::stereo(), 0, 512, nullptr, 0.0, {}, true, false, false, false });
                meter.update();
            }
            return meter.update();
        };

        beginTest ("EBU Tech 3341 case 1: a stereo 1 kHz sine at -23 dBFS reads -23.0 LUFS momentary, short-term and integrated");
        {
            const auto r = feed (20.0, -23.0f);
            expectWithinAbsoluteError (r.momentary, -23.0f, 0.1f);
            expectWithinAbsoluteError (r.shortTerm, -23.0f, 0.1f);
            expectWithinAbsoluteError (r.integrated, -23.0f, 0.1f);
            expectWithinAbsoluteError (r.rms, -26.01f, 0.05f, "a sine's RMS is 3 dB under its peak");
        }

        beginTest ("Gating ignores -80 dBFS (and silence) in integrated loudness");
        {
            feed (10.0, -80.0f);
            const auto r = feed (5.0, -100.0f);
            expectWithinAbsoluteError (r.integrated, -23.0f, 0.1f);
            expect (r.momentary < -70.0f);
        }

        beginTest ("EBU Tech 3341 case 3: -36 / -23 / -36 dBFS for 10 / 60 / 10 s reads -23.0 LUFS integrated (the relative gate)");
        {
            meter.resetReadings();
            feed (10.0, -36.0f);
            feed (60.0, -23.0f);
            expectWithinAbsoluteError (feed (10.0, -36.0f).integrated, -23.0f, 0.1f);
        }

        beginTest ("Reset starts afresh");
        {
            meter.resetReadings();
            expectEquals (meter.update().integrated, wwd::LoudnessMeterPlugin::Readings::none);
            const auto r = feed (5.0, -14.0f);
            expectWithinAbsoluteError (r.integrated, -14.0f, 0.1f);
        }

        beginTest ("The Main strip ends with the loudness meter, hidden from its devices, kept once on reopen");
        {
            const auto file = t.folder.getChildFile ("Loud").getChildFile ("Loud.wwdsong");
            {
                wwd::Song song (t.engine, file);
                auto& main = wwd::mainTrack (song.getEdit());
                expect (dynamic_cast<wwd::LoudnessMeterPlugin*> (main.pluginList.getPlugins().getLast().get()) != nullptr);
                expect (wwd::loudnessOf (song.getEdit()) != nullptr);
                expect (wwd::deviceChain (main).isEmpty());
                expect (song.save());
            }
            wwd::Song reopened (t.engine, file);
            expectEquals (wwd::mainTrack (reopened.getEdit()).pluginList.size(), 3);
        }
    }
};

static LoudnessTest loudnessTest;
} // namespace
