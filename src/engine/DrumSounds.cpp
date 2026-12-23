#include "DrumSounds.h"

namespace wwd::drums
{
namespace
{
constexpr double rate = 48000.0;
constexpr float silence = 6.9f;   // exp (-6.9): 60 dB down
}

const std::vector<Kit>& kits()
{
    //    name, note,  body from to fall decay,  noise low high decay,  metal decay,  bursts, drive, peak
    static const std::vector<Kit> all {
        { "Deep", {   // long and round, for slow beats
            { "Kick", 36, 1.0f, 160, 44, 0.035f, 0.9f, 0.05f, 1000, 6000, 0.01f, 0, 0.1f, 1, 1.4f, 0.95f },
            { "Rim", 37, 0.8f, 1750, 1650, 0.004f, 0.04f, 0.15f, 2000, 9000, 0.02f, 0, 0.1f, 1, 1.5f, 0.6f },
            { "Snare", 38, 0.7f, 240, 175, 0.02f, 0.18f, 0.7f, 900, 9000, 0.22f, 0, 0.1f, 1, 1.2f, 0.8f },
            { "Clap", 39, 0, 200, 50, 0.03f, 0.2f, 1.0f, 900, 5000, 0.28f, 0, 0.1f, 4, 1.4f, 0.75f },
            { "Low tom", 41, 1.0f, 130, 82, 0.05f, 0.55f, 0.03f, 500, 3000, 0.05f, 0, 0.1f, 1, 1.2f, 0.8f },
            { "Closed hat", 42, 0, 200, 50, 0.03f, 0.2f, 0.35f, 7000, 16000, 0.05f, 0.9f, 0.05f, 1, 1.0f, 0.5f },
            { "High tom", 45, 1.0f, 220, 145, 0.04f, 0.4f, 0.03f, 500, 3000, 0.05f, 0, 0.1f, 1, 1.2f, 0.8f },
            { "Open hat", 46, 0, 200, 50, 0.03f, 0.2f, 0.35f, 7000, 16000, 0.4f, 0.9f, 0.45f, 1, 1.0f, 0.5f },
            { "Cowbell", 56, 0.8f, 562, 560, 0.01f, 0.3f, 0, 200, 9000, 0.1f, 0.25f, 0.2f, 1, 2.0f, 0.55f },
            { "Shaker", 70, 0, 200, 50, 0.03f, 0.2f, 1.0f, 5000, 12000, 0.09f, 0, 0.1f, 1, 1.0f, 0.4f } } },
        { "Punch", {   // short and hard, for fast beats
            { "Kick", 36, 1.0f, 420, 52, 0.022f, 0.3f, 0.25f, 1500, 9000, 0.012f, 0, 0.1f, 1, 2.2f, 0.95f },
            { "Rim", 37, 0.8f, 950, 820, 0.006f, 0.05f, 0.4f, 1500, 9000, 0.03f, 0, 0.1f, 1, 1.8f, 0.65f },
            { "Snare", 38, 0.8f, 330, 195, 0.015f, 0.14f, 0.8f, 1500, 13000, 0.17f, 0, 0.1f, 1, 2.0f, 0.85f },
            { "Clap", 39, 0, 200, 50, 0.03f, 0.2f, 1.0f, 1100, 7500, 0.17f, 0, 0.1f, 3, 2.0f, 0.8f },
            { "Low tom", 41, 1.0f, 210, 95, 0.03f, 0.3f, 0.12f, 800, 5000, 0.04f, 0, 0.1f, 1, 1.8f, 0.85f },
            { "Closed hat", 42, 0, 200, 50, 0.03f, 0.2f, 0.8f, 8000, 18000, 0.035f, 0.5f, 0.04f, 1, 1.3f, 0.5f },
            { "High tom", 45, 1.0f, 340, 165, 0.03f, 0.24f, 0.12f, 800, 5000, 0.04f, 0, 0.1f, 1, 1.8f, 0.85f },
            { "Open hat", 46, 0, 200, 50, 0.03f, 0.2f, 0.8f, 8000, 18000, 0.28f, 0.5f, 0.3f, 1, 1.3f, 0.5f },
            { "Crash", 49, 0, 200, 50, 0.03f, 0.2f, 0.8f, 3500, 18000, 1.8f, 0.6f, 1.6f, 1, 1.3f, 0.6f },
            { "Shaker", 70, 0, 200, 50, 0.03f, 0.2f, 1.0f, 6500, 15000, 0.06f, 0, 0.1f, 1, 1.0f, 0.4f } } },
        { "Dusty", {   // dull and soft, as if off an old record
            { "Kick", 36, 1.0f, 130, 58, 0.03f, 0.24f, 0.2f, 100, 1200, 0.05f, 0, 0.1f, 1, 2.5f, 0.9f },
            { "Rim", 37, 0.7f, 620, 520, 0.006f, 0.05f, 0.3f, 600, 4000, 0.04f, 0, 0.1f, 1, 1.5f, 0.6f },
            { "Snare", 38, 0.6f, 215, 180, 0.02f, 0.13f, 0.9f, 400, 5000, 0.2f, 0, 0.1f, 1, 2.2f, 0.75f },
            { "Clap", 39, 0, 200, 50, 0.03f, 0.2f, 1.0f, 600, 3500, 0.2f, 0, 0.1f, 3, 1.8f, 0.7f },
            { "Low tom", 41, 1.0f, 140, 100, 0.04f, 0.28f, 0.15f, 200, 1500, 0.08f, 0, 0.1f, 1, 1.8f, 0.8f },
            { "Closed hat", 42, 0, 200, 50, 0.03f, 0.2f, 0.9f, 3500, 8000, 0.06f, 0.3f, 0.04f, 1, 1.5f, 0.42f },
            { "High tom", 45, 1.0f, 230, 170, 0.04f, 0.22f, 0.15f, 200, 1500, 0.08f, 0, 0.1f, 1, 1.8f, 0.8f },
            { "Open hat", 46, 0, 200, 50, 0.03f, 0.2f, 0.9f, 3500, 8000, 0.32f, 0.3f, 0.3f, 1, 1.5f, 0.42f },
            { "Ride", 51, 0.05f, 2900, 2900, 0.01f, 0.5f, 0.25f, 3000, 7500, 0.5f, 0.7f, 0.9f, 1, 1.2f, 0.4f },
            { "Shaker", 70, 0, 200, 50, 0.03f, 0.2f, 1.0f, 3000, 7000, 0.1f, 0, 0.1f, 1, 1.0f, 0.36f } } } };
    return all;
}

juce::AudioBuffer<float> render (const Hit& h)
{
    const auto longest = std::max ({ h.body > 0 ? h.bodyDecay : 0.0f, h.noise > 0 ? h.noiseDecay : 0.0f, h.metal > 0 ? h.metalDecay : 0.0f });
    const auto length = (int) (rate * (longest + 0.05));
    juce::AudioBuffer<float> out (1, length);
    auto* d = out.getWritePointer (0);
    juce::Random random ((juce::int64) h.note * 7919 + (juce::int64) h.low);
    const auto coefficient = [] (float hz) { return 1.0f - std::exp (-juce::MathConstants<float>::twoPi * hz / (float) rate); };
    const auto lowPass = coefficient (std::min (h.high, 20000.0f)), highPass = coefficient (h.low), metalPass = coefficient (6000.0f);
    const std::array<float, 6> metalHz { 2050, 3070, 3690, 5230, 5410, 8000 };
    std::array<double, 6> metalPhase {};
    double phase = 0.0;
    float dark1 = 0, dark2 = 0, under1 = 0, under2 = 0, metalUnder1 = 0, metalUnder2 = 0;
    constexpr float gap = 0.011f;   // between a clap's hands

    for (int i = 0; i < length; ++i)
    {
        const auto t = (float) (i / rate);
        phase += (h.to + (h.from - h.to) * std::exp (-t / h.fall)) / rate;
        const auto body = h.body * (float) std::sin (juce::MathConstants<double>::twoPi * phase) * std::exp (-t * silence / h.bodyDecay);

        // Noise between two gentle slopes; a clap opens it again for each hand, the last one ringing on.
        dark1 += lowPass * (random.nextFloat() * 2.0f - 1.0f - dark1);
        dark2 += lowPass * (dark1 - dark2);
        under1 += highPass * (dark2 - under1);
        const auto lifted = dark2 - under1;
        under2 += highPass * (lifted - under2);
        const auto hand = std::min ((int) (t / gap), h.bursts - 1);
        const auto since = t - (float) hand * gap;
        const auto noise = h.noise * 3.0f * (lifted - under2) * std::exp (-since * silence / (hand < h.bursts - 1 ? gap * 1.5f : h.noiseDecay));

        float ring = 0.0f;
        for (size_t m = 0; m < metalHz.size(); ++m)
        {
            metalPhase[m] += metalHz[m] / rate;
            ring += metalPhase[m] - std::floor (metalPhase[m]) < 0.5 ? 1.0f : -1.0f;
        }
        metalUnder1 += metalPass * (ring - metalUnder1);
        const auto once = ring - metalUnder1;
        metalUnder2 += metalPass * (once - metalUnder2);
        const auto metal = h.metal * 0.25f * (once - metalUnder2) * std::exp (-t * silence / h.metalDecay);

        d[i] = std::tanh ((body + noise + metal) * h.drive);
    }
    const auto start = std::min (length, 24);   // half a millisecond, so it starts without a click of its own
    out.applyGainRamp (0, start, 0.0f, 1.0f);
    out.applyGainRamp (length - 480, 480, 1.0f, 0.0f);
    out.applyGain (h.peak / std::max (0.001f, out.getMagnitude (0, length)));
    return out;
}

bool write (const juce::File& file, const Hit& hit)
{
    if (! file.getParentDirectory().createDirectory())
        return false;
    file.deleteFile();
    auto stream = file.createOutputStream();
    if (stream == nullptr)
        return false;
    std::unique_ptr<juce::AudioFormatWriter> writer (juce::WavAudioFormat().createWriterFor (stream.get(), rate, 1, 24, {}, 0));
    if (writer != nullptr)
        stream.release();   // the writer owns it now
    const auto sound = render (hit);
    return writer != nullptr && writer->writeFromAudioSampleBuffer (sound, 0, sound.getNumSamples());
}
} // namespace wwd::drums
