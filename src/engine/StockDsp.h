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
/** How hard a sound is pushed into a soft curve, from `dB`. The curve comes in over the first 3 dB, so turning Drive up
    from 0 doesn't jump. */
struct Push
{
    explicit Push (float dB) : gain (dbToGain (dB)), amount (std::min (1.0f, dB / 3.0f)) {}
    float operator() (float x) const { return amount <= 0.0f ? x : x + (std::tanh (x * gain) - x) * amount; }
    float gain, amount;
};

/** A zero-delay state variable filter, 12 dB an octave, two sides. Resonance can ring up to about 12 dB over full scale
    and no further, however far it's turned up. */
struct StateFilter
{
    struct Out { float low, band, high; };

    /** `g` is tan (pi * cutoff / rate); `k` falls from 2 (no resonance) towards 0. */
    void set (float newG, float newK)
    {
        g = newG;
        k = newK;
        d = 1.0f / (1.0f + g * (g + k));
    }
    Out process (int side, float x)
    {
        const auto high = (x - (g + k) * band[side] - low[side]) * d;
        const auto middle = high * g + band[side];
        const auto bottom = middle * g + low[side];
        band[side] = bounded (high * g + middle);
        low[side] = middle * g + bottom;
        return { bottom, middle, high };
    }
    void reset() { band[0] = band[1] = low[0] = low[1] = 0.0f; }

private:
    float g = 0.1f, k = 2.0f, d = 1.0f, band[2] {}, low[2] {};
    static float bounded (float x) { return std::abs (x) <= 2.0f ? x : std::copysign (2.0f + 2.0f * std::tanh (std::abs (x) * 0.5f - 1.0f), x); }
};
} // namespace wwd::dsp
