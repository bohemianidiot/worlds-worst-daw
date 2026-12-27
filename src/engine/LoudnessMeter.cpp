#include "LoudnessMeter.h"
#include "MixDevices.h"

namespace wwd
{
namespace
{
constexpr int momentaryBlocks = 4, shortTermBlocks = 30, rmsBlocks = 3;   // 400 ms, 3 s; RMS over 300 ms (DRAFT)
constexpr float absoluteGate = -70.0f, relativeGate = -10.0f;

/** BS.1770 loudness of a K-weighted mean square (summed over channels), and back. */
float lufs (double meanSquare) { return meanSquare <= 0.0 ? LoudnessMeterPlugin::Readings::none : (float) (-0.691 + 10.0 * std::log10 (meanSquare)); }
double meanSquareAt (double loudness) { return std::pow (10.0, (loudness + 0.691) / 10.0); }

/** The two K-weighting stages for any sample rate (BS.1770-4's analogue prototypes, as pyloudnorm derives them). */
void setKWeighting (dsp::Biquad& shelf, dsp::Biquad& highPass, double rate)
{
    {
        const double gain = 3.999843853973347, f0 = 1681.974450955533, q = 0.7071752369554196;
        const auto k = std::tan (juce::MathConstants<double>::pi * f0 / rate);
        const auto vh = std::pow (10.0, gain / 20.0), vb = std::pow (vh, 0.4996667741545416);
        const auto a0 = 1.0 + k / q + k * k;
        shelf.b0 = (vh + vb * k / q + k * k) / a0;
        shelf.b1 = 2.0 * (k * k - vh) / a0;
        shelf.b2 = (vh - vb * k / q + k * k) / a0;
        shelf.a1 = 2.0 * (k * k - 1.0) / a0;
        shelf.a2 = (1.0 - k / q + k * k) / a0;
    }
    {
        const double f0 = 38.13547087602444, q = 0.5003270373238773;
        const auto k = std::tan (juce::MathConstants<double>::pi * f0 / rate);
        const auto a0 = 1.0 + k / q + k * k;
        highPass.b0 = 1.0; highPass.b1 = -2.0; highPass.b2 = 1.0;
        highPass.a1 = 2.0 * (k * k - 1.0) / a0;
        highPass.a2 = (1.0 - k / q + k * k) / a0;
    }
    shelf.reset();
    highPass.reset();
}
} // namespace

const char* LoudnessMeterPlugin::xmlTypeName = "wwdLoudness";

LoudnessMeterPlugin::LoudnessMeterPlugin (te::PluginCreationInfo info) : te::Plugin (info)
{
    recent.reserve (shortTermBlocks + 1);   // it holds one more for a moment before dropping the oldest
}

LoudnessMeterPlugin::~LoudnessMeterPlugin()
{
    notifyListenersOfDeletion();
}

void LoudnessMeterPlugin::initialise (const te::PluginInitialisationInfo& info)
{
    setKWeighting (shelf, highPass, info.sampleRate);
    blockLength = std::max (1, juce::roundToInt (info.sampleRate / 10.0));
    inBlock = 0;
    weightedSum = plainSum = 0.0;
}

void LoudnessMeterPlugin::applyToBuffer (const te::PluginRenderContext& fc)
{
    if (fc.destBuffer == nullptr || fc.destBuffer->getNumChannels() < 2)
        return;

    SCOPED_REALTIME_CHECK
    StockPlugin::cleanInput (fc);
    const auto* left = fc.destBuffer->getReadPointer (0, fc.bufferStartSample);
    const auto* right = fc.destBuffer->getReadPointer (1, fc.bufferStartSample);

    if (const auto now = generation.load(); now != measuring)   // a Reset: drop the partial block and the filter tails
    {
        measuring = now;
        shelf.reset();
        highPass.reset();
        inBlock = 0;
        weightedSum = plainSum = 0.0;
    }

    for (int i = 0; i < fc.bufferNumSamples; ++i)
    {
        const auto l = highPass.process (0, shelf.process (0, left[i]));
        const auto r = highPass.process (1, shelf.process (1, right[i]));
        weightedSum += (double) l * l + (double) r * r;
        plainSum += ((double) left[i] * left[i] + (double) right[i] * right[i]) * 0.5;

        if (++inBlock == blockLength)
        {
            const auto scope = fifo.write (1);   // a full FIFO (no reader for 100 s) drops the block
            if (scope.blockSize1 > 0)
                fifoData[(size_t) scope.startIndex1] = { (float) (weightedSum / blockLength), (float) (plainSum / blockLength), measuring };
            inBlock = 0;
            weightedSum = plainSum = 0.0;
        }
    }
}

LoudnessMeterPlugin::Readings LoudnessMeterPlugin::update()
{
    bool changed = false;
    const auto current = generation.load();
    while (fifo.getNumReady() > 0)
    {
        const auto scope = fifo.read (1);
        if (fifoData[(size_t) scope.startIndex1].generation != current)
            continue;   // measured before the last Reset
        recent.push_back (fifoData[(size_t) scope.startIndex1]);
        if ((int) recent.size() > shortTermBlocks)
            recent.erase (recent.begin());
        changed = true;

        // Each 100 ms step closes a 400 ms gating window (75% overlap).
        if ((int) recent.size() >= momentaryBlocks)
        {
            double sum = 0.0;
            for (auto it = recent.end() - momentaryBlocks; it != recent.end(); ++it)
                sum += it->weighted;
            gatingBlocks.push_back ((float) (sum / momentaryBlocks));
        }
    }

    if (! changed)
        return readings;

    const auto meanOfLast = [this] (int count, auto member)
    {
        double sum = 0.0;
        for (auto it = recent.end() - count; it != recent.end(); ++it)
            sum += (*it).*member;
        return sum / count;
    };

    const auto size = (int) recent.size();
    readings.momentary = size >= momentaryBlocks ? lufs (meanOfLast (momentaryBlocks, &Block::weighted)) : Readings::none;
    readings.shortTerm = size >= shortTermBlocks ? lufs (meanOfLast (shortTermBlocks, &Block::weighted)) : Readings::none;
    const auto rmsSquare = size >= rmsBlocks ? meanOfLast (rmsBlocks, &Block::plain) : 0.0;
    readings.rms = rmsSquare > 0.0 ? (float) (10.0 * std::log10 (rmsSquare)) : Readings::none;

    // Integrated: windows above −70 LUFS, then those within 10 LU of their own loudness. Gates compare mean squares,
    // so the history (10 windows a second) costs no logarithms.
    const auto gatedMean = [this] (double gate)
    {
        const auto threshold = meanSquareAt (gate);
        double sum = 0.0;
        int count = 0;
        for (auto block : gatingBlocks)
            if (block > threshold)
            {
                sum += block;
                ++count;
            }
        return count > 0 ? sum / count : 0.0;
    };
    const auto ungated = gatedMean (absoluteGate);
    readings.integrated = ungated > 0.0 ? lufs (gatedMean (std::max ((double) absoluteGate, (double) lufs (ungated) + relativeGate)))
                                        : Readings::none;
    return readings;
}

void LoudnessMeterPlugin::resetReadings()
{
    ++generation;   // blocks measured before this, even ones still being written, are dropped by update()
    recent.clear();
    gatingBlocks.clear();
    readings = {};
}
} // namespace wwd
