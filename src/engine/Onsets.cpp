#include "Onsets.h"

namespace wwd
{
namespace
{
/** Adds the rises in `level` (a peak per millisecond). */
void addRises (const std::vector<float>& level, std::vector<int>& to)
{
    constexpr int ahead = 10, behind = 30, apart = 50;
    constexpr float rise = 2.0f;
    const auto loudest = level.empty() ? 0.0f : *std::max_element (level.begin(), level.end());
    const auto floor = loudest * 0.03f;   // about 30 dB under the loudest
    if (loudest < 1.0e-4f)
        return;
    const auto most = [&level] (int from, int until)
    {
        auto peak = 0.0f;
        for (int i = std::max (0, from); i < std::min (until, (int) level.size()); ++i)
            peak = std::max (peak, level[(size_t) i]);
        return peak;
    };
    for (int i = 0; i < (int) level.size(); ++i)
    {
        const auto before = most (i - behind, i);
        if (level[(size_t) i] <= before * 1.2f + floor * 0.5f || most (i, i + ahead) <= before * rise + floor)
            continue;
        to.push_back (i);
        i += apart - 1;
    }
}
} // namespace

std::vector<double> findOnsets (juce::AudioFormatReader& reader, const std::atomic<bool>& stop)
{
    const auto frame = std::max (1, juce::roundToInt (reader.sampleRate / 1000.0));
    constexpr int frames = 256;
    juce::AudioBuffer<float> block (std::min (2, (int) reader.numChannels), frame * frames);
    std::vector<float> level, bright, last ((size_t) block.getNumChannels());
    for (juce::int64 at = 0; at < reader.lengthInSamples; at += block.getNumSamples())
    {
        if (stop)
            return {};
        const auto count = (int) std::min ((juce::int64) block.getNumSamples(), reader.lengthInSamples - at);
        reader.read (&block, 0, count, at, true, true);
        for (int from = 0; from < count; from += frame)
        {
            auto peak = 0.0f, change = 0.0f;
            for (int c = 0; c < block.getNumChannels(); ++c)
                for (int i = from; i < std::min (count, from + frame); ++i)
                {
                    const auto sample = block.getSample (c, i);
                    peak = std::max (peak, std::abs (sample));
                    change = std::max (change, std::abs (sample - std::exchange (last[(size_t) c], sample)));
                }
            level.push_back (peak);
            bright.push_back (change);
        }
    }
    std::vector<int> found;
    addRises (level, found);
    addRises (bright, found);
    std::sort (found.begin(), found.end());
    std::vector<double> onsets;
    for (const auto at : found)
        if (const auto time = at * frame / reader.sampleRate; onsets.empty() || time - onsets.back() >= 0.05)
            onsets.push_back (time);
    return onsets;
}
} // namespace wwd
