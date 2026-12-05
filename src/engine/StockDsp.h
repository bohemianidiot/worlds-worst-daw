#pragma once

#include <juce_core/juce_core.h>

namespace wwd::dsp
{
/** One second-order filter section (RBJ cookbook coefficients, transposed direct form II). Coefficients are plain
    numbers, so recomputing them on the audio thread allocates nothing. */
struct Biquad
{
    enum class Shape { highPass, lowPass, lowShelf, highShelf, bell };

    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double z1[2] {}, z2[2] {};   // per channel

    void set (Shape, double sampleRate, double frequency, double q, double gainDb);
    /** How much the section boosts (or cuts) a sine at `frequency`, in dB. Message thread: for drawing the curve. */
    double magnitudeDb (double frequency, double sampleRate) const;
    void reset() { z1[0] = z1[1] = z2[0] = z2[1] = 0; }

    float process (int channel, float x)
    {
        const auto y = b0 * x + z1[channel];
        z1[channel] = b1 * x - a1 * y + z2[channel];
        z2[channel] = b2 * x - a2 * y;
        return (float) y;
    }
};

/** Linear gain of a level in dB; −∞ for anything at or below −100 dB. */
inline float dbToGain (float dB) { return dB <= -100.0f ? 0.0f : std::pow (10.0f, dB / 20.0f); }
inline float gainToDb (float gain) { return gain <= 1.0e-5f ? -100.0f : 20.0f * std::log10 (gain); }

/** A compressor's gain reduction in dB for a level `overDb` above the threshold, with a soft knee `kneeDb` wide centred on
    the threshold. `slope` is 1 − 1 / ratio. */
inline float softKneeReduction (float overDb, float kneeDb, float slope)
{
    if (2.0f * overDb >= kneeDb)
        return slope * overDb;
    if (kneeDb > 0.0f && 2.0f * overDb > -kneeDb)
        return slope * (overDb + kneeDb / 2.0f) * (overDb + kneeDb / 2.0f) / (2.0f * kneeDb);
    return 0.0f;
}

/** One-pole smoothing coefficient for a time constant, per sample. */
inline float coefficient (double sampleRate, double milliseconds)
{
    return milliseconds <= 0.0 ? 0.0f : (float) std::exp (-1.0 / (sampleRate * milliseconds / 1000.0));
}
} // namespace wwd::dsp
