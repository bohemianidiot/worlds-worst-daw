#include "engine/MixDevices.h"
#include "engine/Effects.h"
#include "engine/UtilityPlugin.h"
#include "TestEngine.h"

namespace
{
namespace te = tracktion;
constexpr double rate = 48000.0;

/** A sine of `frequency` Hz at `peakDb` dBFS in both channels. */
juce::AudioBuffer<float> sine (double frequency, float peakDb, int samples)
{
    juce::AudioBuffer<float> buffer (2, samples);
    const auto amplitude = juce::Decibels::decibelsToGain (peakDb);
    for (int i = 0; i < samples; ++i)
        for (int ch = 0; ch < 2; ++ch)
            buffer.setSample (ch, i, amplitude * (float) std::sin (juce::MathConstants<double>::twoPi * frequency * i / rate));
    return buffer;
}

/** Runs the buffer through the device in 512-sample blocks, as the engine would. */
void process (te::Plugin& plugin, juce::AudioBuffer<float>& buffer)
{
    plugin.initialise ({ {}, rate, 512 });
    for (int start = 0; start < buffer.getNumSamples(); start += 512)
        plugin.applyToBuffer ({ &buffer, juce::AudioChannelSet::stereo(), start, std::min (512, buffer.getNumSamples() - start),
                                nullptr, 0.0, {}, true, false, false, false });
}

/** The peak of the last `samples` samples, in dBFS. */
float tailPeakDb (const juce::AudioBuffer<float>& buffer, int samples)
{
    return juce::Decibels::gainToDecibels (buffer.getMagnitude (0, buffer.getNumSamples() - samples, samples));
}

/** How much the device changes a steady sine's level, in dB. */
float gainAt (te::Plugin& plugin, double frequency)
{
    auto buffer = sine (frequency, -20.0f, 48000);
    process (plugin, buffer);
    return tailPeakDb (buffer, 9600) + 20.0f;
}

class SpectrumTest final : public juce::UnitTest
{
public:
    SpectrumTest() : UnitTest ("Spectrum (the EQ's analyser)", "WorldsWorstDAW") {}

    void runTest() override
    {
        beginTest ("A full 1 kHz sine reads 0 dB at 1 kHz and far less elsewhere; it falls away after; nothing is kept while no one looks");
        wwd::SoundTap tap;
        const auto play = [&] (double hz)
        {
            const auto b = sine (hz, 1.0f, 8192);
            tap.write (b.getReadPointer (0), b.getReadPointer (1), 8192);
        };
        play (1000.0);
        expect (tap.count() == 0);
        {
            wwd::Spectrum spectrum (tap);
            expect (! spectrum.update());
            play (1000.0);
            expect (spectrum.update());
            expectWithinAbsoluteError (spectrum.between (900.0, 1100.0, rate), 0.0f, 1.5f);
            expect (spectrum.between (3000.0, 4000.0, rate) < -60.0f);
            for (int i = 0; i < 100; ++i)
                spectrum.update();
            expect (! spectrum.update());
        }
        play (1000.0);
        expect (tap.count() == 8192);
    }
};
const SpectrumTest spectrumTest;

class MixDevicesTest final : public juce::UnitTest
{
public:
    MixDevicesTest() : UnitTest ("Stock EQ, Compressor, Limiter", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::test::TestEngine t;
        auto edit = te::createEmptyEdit (t.engine, {});
        const auto create = [&] (const char* type) { return edit->getPluginCache().createNewPlugin (type, {}); };

        beginTest ("EQ: a bell at +6 dB, 1 kHz raises 1 kHz by 6 dB and leaves 100 Hz alone");
        {
            auto plugin = create (wwd::EqPlugin::xmlTypeName);
            auto& bell = dynamic_cast<wwd::EqPlugin&> (*plugin).bands[2];
            bell.frequency->setParameter (1000.0f, juce::dontSendNotification);
            bell.gain->setParameter (6.0f, juce::dontSendNotification);
            expectWithinAbsoluteError (gainAt (*plugin, 1000.0), 6.0f, 0.2f);
            expectWithinAbsoluteError (gainAt (*plugin, 100.0), 0.0f, 0.2f);
            // The face's curve is what you hear.
            const auto& eq = dynamic_cast<wwd::EqPlugin&> (*plugin);
            expectWithinAbsoluteError ((float) eq.responseDb (1000.0), 6.0f, 0.05f);
            expectWithinAbsoluteError ((float) eq.responseDb (100.0), gainAt (*plugin, 100.0), 0.2f);
        }

        beginTest ("EQ: low cut at 100 Hz is 3 dB down at 100 Hz, at both slopes");
        {
            auto plugin = create (wwd::EqPlugin::xmlTypeName);
            auto& cut = dynamic_cast<wwd::EqPlugin&> (*plugin).bands[0];
            cut.on->setParameter (1.0f, juce::dontSendNotification);
            cut.frequency->setParameter (100.0f, juce::dontSendNotification);
            expectWithinAbsoluteError (gainAt (*plugin, 100.0), -3.0f, 0.5f);
            expect (gainAt (*plugin, 25.0) < -20.0f, "12 dB/oct: two octaves down is past -20 dB");
            cut.q->setParameter (1.0f, juce::dontSendNotification);
            expectWithinAbsoluteError (gainAt (*plugin, 100.0), -3.0f, 0.5f);
            expect (gainAt (*plugin, 25.0) < -44.0f, "24 dB/oct");
            const auto& eq = dynamic_cast<wwd::EqPlugin&> (*plugin);
            expectWithinAbsoluteError ((float) eq.responseDb (100.0), -3.0f, 0.1f);
            expect (eq.responseDb (25.0) < -44.0, "the curve shows the steep slope too");
            cut.on->setParameter (0.0f, juce::dontSendNotification);
            expectWithinAbsoluteError ((float) eq.responseDb (25.0), 0.0f, 0.05f);   // a cut that's off draws flat
        }

        beginTest ("One sample that isn't a number, or is infinite, doesn't silence a device for good");
        {
            for (const auto* type : { wwd::EqPlugin::xmlTypeName, wwd::CompressorPlugin::xmlTypeName, wwd::LimiterPlugin::xmlTypeName,
                                      wwd::DelayPlugin::xmlTypeName, wwd::UtilityPlugin::xmlTypeName })
                for (const auto bad : { std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity() })
                {
                    auto plugin = create (type);
                    auto buffer = sine (1000.0, -20.0f, 48000);
                    buffer.setSample (0, 1000, bad);
                    process (*plugin, buffer);
                    bool finite = true;
                    for (int i = 0; i < buffer.getNumSamples(); ++i)
                        finite = finite && std::isfinite (buffer.getSample (0, i));
                    expect (finite && tailPeakDb (buffer, 4800) > -40.0f, type);
                }
        }

        beginTest ("EQ: at its defaults it changes nothing");
        {
            auto plugin = create (wwd::EqPlugin::xmlTypeName);
            for (auto frequency : { 50.0, 1000.0, 12000.0 })
                expectWithinAbsoluteError (gainAt (*plugin, frequency), 0.0f, 0.05f);
        }

        beginTest ("EQ: Output turns the whole of it up or down, and an EQ saved before it had one plays as it did");
        {
            auto plugin = create (wwd::EqPlugin::xmlTypeName);
            auto& eq = dynamic_cast<wwd::EqPlugin&> (*plugin);
            eq.output->setParameter (-6.0f, juce::dontSendNotification);
            for (auto frequency : { 50.0, 1000.0, 12000.0 })
                expectWithinAbsoluteError (gainAt (*plugin, frequency), -6.0f, 0.05f);

            auto saved = plugin->state.createCopy();
            saved.removeProperty ("output", nullptr);
            saved.removeProperty (te::IDs::id, nullptr);
            auto old = edit->getPluginCache().getOrCreatePluginFor (saved);
            expect (old != nullptr);
            expectWithinAbsoluteError (gainAt (*old, 1000.0), 0.0f, 0.05f);
        }

        beginTest ("Compressor: 4:1 at -20 dB, hard knee, takes a -8 dBFS sine to -17 dBFS and reads 9 dB GR");
        {
            auto plugin = create (wwd::CompressorPlugin::xmlTypeName);
            auto& comp = dynamic_cast<wwd::CompressorPlugin&> (*plugin);
            comp.threshold->setParameter (-20.0f, juce::dontSendNotification);
            comp.ratio->setParameter (4.0f, juce::dontSendNotification);
            comp.knee->setParameter (0.0f, juce::dontSendNotification);
            auto buffer = sine (1000.0, -8.0f, 48000);
            process (comp, buffer);
            expectWithinAbsoluteError (tailPeakDb (buffer, 4800), -17.0f, 0.5f);
            expectWithinAbsoluteError (comp.getGainReduction(), 9.0f, 0.5f);
            expect (comp.getReadout().text.startsWith ("GR  9."), "the readout keeps a fixed width");
            expectWithinAbsoluteError (comp.outputDb (-8.0f), -17.0f, 0.01f);   // the face's transfer curve agrees
            expectWithinAbsoluteError (comp.outputDb (-30.0f), -30.0f, 0.01f);  // below the threshold: untouched
            comp.mix->setParameter (50.0f, juce::dontSendNotification);          // half dry: 9 dB GR blends to -3.6 dB
            expectWithinAbsoluteError (comp.outputDb (-8.0f), -8.0f + juce::Decibels::gainToDecibels (0.5f + 0.5f * juce::Decibels::decibelsToGain (-9.0f)), 0.01f);
        }

        beginTest ("Limiter: a +6 dBFS burst never passes the -1 dBFS ceiling, and it reports 1.5 ms of latency");
        {
            auto plugin = create (wwd::LimiterPlugin::xmlTypeName);
            juce::AudioBuffer<float> buffer (2, 48000);
            buffer.clear();
            auto burst = sine (440.0, 6.0f, 4800);
            for (int ch = 0; ch < 2; ++ch)
                buffer.copyFrom (ch, 12000, burst, ch, 0, 4800);
            buffer.setSample (0, 30000, 2.0f);   // and a lone spike
            process (*plugin, buffer);
            expect (buffer.getMagnitude (0, buffer.getNumSamples()) <= juce::Decibels::decibelsToGain (-1.0f) * 1.0001f);
            expectWithinAbsoluteError (plugin->getLatencySeconds(), 0.0015, 1e-9);
            expect (buffer.getMagnitude (0, 12000, 72) < 1.0e-6f, "the burst comes out 72 samples late");
        }

        beginTest ("Limiter: its GR readout shows how far it pulls a loud tone down");
        {
            auto& limiter = dynamic_cast<wwd::LimiterPlugin&> (*create (wwd::LimiterPlugin::xmlTypeName));
            auto loud = sine (440.0, 6.0f, 9600);
            process (limiter, loud);
            expectWithinAbsoluteError (limiter.getGainReduction(), 7.0f, 0.1f, "+6 dBFS peaks against a -1 dBFS ceiling");
            expect (limiter.getReadout().text.startsWith ("GR  7."));
        }

        beginTest ("Limiter: Boost turns a quiet tone up, and the ceiling still holds");
        {
            auto& limiter = dynamic_cast<wwd::LimiterPlugin&> (*create (wwd::LimiterPlugin::xmlTypeName));
            limiter.boost->setParameter (12.0f, juce::dontSendNotification);
            auto quiet = sine (440.0, -20.0f, 9600);
            process (limiter, quiet);
            expectWithinAbsoluteError (juce::Decibels::gainToDecibels (quiet.getMagnitude (4800, 4800)), -8.0f, 0.1f, "-20 dBFS + 12 dB");
            auto loud = sine (440.0, -6.0f, 9600);
            process (limiter, loud);
            expect (loud.getMagnitude (0, loud.getNumSamples()) <= juce::Decibels::decibelsToGain (-1.0f) * 1.0001f);
        }
    }
};

static MixDevicesTest mixDevicesTest;
} // namespace
