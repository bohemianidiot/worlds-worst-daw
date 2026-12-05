#include "StockDsp.h"

#include <complex>

namespace wwd::dsp
{
void Biquad::set (Shape shape, double sampleRate, double frequency, double q, double gainDb)
{
    const auto w = juce::MathConstants<double>::twoPi * juce::jlimit (10.0, sampleRate * 0.49, frequency) / sampleRate;
    const auto cosW = std::cos (w), alpha = std::sin (w) / (2.0 * q);
    const auto A = std::pow (10.0, gainDb / 40.0);
    const auto shelf = 2.0 * std::sqrt (A) * alpha;
    double c[6] {};   // b0 b1 b2 a0 a1 a2

    switch (shape)
    {
        case Shape::highPass:  c[0] = (1 + cosW) / 2; c[1] = -(1 + cosW); c[2] = c[0]; c[3] = 1 + alpha; c[4] = -2 * cosW; c[5] = 1 - alpha; break;
        case Shape::lowPass:   c[0] = (1 - cosW) / 2; c[1] = 1 - cosW; c[2] = c[0]; c[3] = 1 + alpha; c[4] = -2 * cosW; c[5] = 1 - alpha; break;
        case Shape::bell:
            c[0] = 1 + alpha * A; c[1] = -2 * cosW; c[2] = 1 - alpha * A;
            c[3] = 1 + alpha / A; c[4] = -2 * cosW; c[5] = 1 - alpha / A;
            break;
        case Shape::lowShelf:
            c[0] = A * ((A + 1) - (A - 1) * cosW + shelf); c[1] = 2 * A * ((A - 1) - (A + 1) * cosW); c[2] = A * ((A + 1) - (A - 1) * cosW - shelf);
            c[3] = (A + 1) + (A - 1) * cosW + shelf;       c[4] = -2 * ((A - 1) + (A + 1) * cosW);    c[5] = (A + 1) + (A - 1) * cosW - shelf;
            break;
        case Shape::highShelf:
            c[0] = A * ((A + 1) + (A - 1) * cosW + shelf); c[1] = -2 * A * ((A - 1) + (A + 1) * cosW); c[2] = A * ((A + 1) + (A - 1) * cosW - shelf);
            c[3] = (A + 1) - (A - 1) * cosW + shelf;       c[4] = 2 * ((A - 1) - (A + 1) * cosW);      c[5] = (A + 1) - (A - 1) * cosW - shelf;
            break;
    }

    b0 = c[0] / c[3]; b1 = c[1] / c[3]; b2 = c[2] / c[3]; a1 = c[4] / c[3]; a2 = c[5] / c[3];
}

double Biquad::magnitudeDb (double frequency, double sampleRate) const
{
    const auto w = juce::MathConstants<double>::twoPi * frequency / sampleRate;
    const auto once = std::polar (1.0, -w), twice = std::polar (1.0, -2.0 * w);   // z^-1, z^-2 on the unit circle
    const auto h = (b0 + b1 * once + b2 * twice) / (1.0 + a1 * once + a2 * twice);
    return 20.0 * std::log10 (std::max (std::abs (h), 1.0e-6));
}
} // namespace wwd::dsp
