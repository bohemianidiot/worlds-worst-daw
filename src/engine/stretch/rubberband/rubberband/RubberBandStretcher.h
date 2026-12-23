#pragma once
/** Not Rubber Band. Tracktion compiles its time stretcher against a header of this name and shape; ours has Signalsmith
    Stretch behind it, so Tracktion's code stays unchanged (time-and-pitch.md, "Under the hood"). Only what Tracktion
    calls is here. Nothing allocates after the constructor, so it is safe on the audio thread. */
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>
#include <signalsmith-stretch.h>

namespace RubberBand
{
class RubberBandStretcher
{
public:
    using Options = int;
    enum Option
    {
        OptionProcessRealTime = 0,
        OptionPitchHighConsistency = 0,
        OptionWindowShort = 0,
        PercussiveOptions = 1
    };

    RubberBandStretcher (size_t sampleRate, size_t numChannels, Options options)
        : channels ((int) numChannels), tonalityLimit (8000.0f / (float) sampleRate), stretch (1)
    {
        // The windows' lengths are the library's own for music; shorter ones keep a drum's attack. They stop growing at
        // high sample rates so that a start still fits in one request.
        const auto seconds = (options & PercussiveOptions) != 0 ? 0.05 : 0.12;
        const auto window = std::min ((int) (seconds * (double) sampleRate), 5760);
        stretch.configure (channels, window, window / 4);

        const auto capacity = (size_t) (stretch.outputLatency() * maxPaddedSpeed + 2 * maxRequest);
        input.assign ((size_t) channels, std::vector<float> (capacity));
        output.assign ((size_t) channels, std::vector<float> ((size_t) std::max (hop, 2 * stretch.outputLatency())));
        inputs.resize ((size_t) channels);
        outputs.resize ((size_t) channels);
        for (size_t c = 0; c < outputs.size(); ++c)
            outputs[c] = output[c].data();
        reset();
    }

    void reset()
    {
        stretch.reset();
        started = false;
        held = ready = taken = 0;
        owed = 0.0;
        request = maxRequest;
    }

    void setPitchScale (double scale)
    {
        pitch = scale;
        stretch.setTransposeFactor ((float) scale, tonalityLimit);
    }
    void setTimeRatio (double ratio) { timeRatio = ratio; }
    double getPitchScale() const { return pitch; }
    double getTimeRatio() const { return timeRatio; }
    size_t getChannelCount() const { return (size_t) channels; }

    /** The start's delay is dealt with here, at every reset. */
    size_t getStartDelay() const { return 0; }
    size_t getPreferredStartPad() const { return 0; }

    /** Fixed until the next block is made: Tracktion can change the speed between asking and giving. What's spare from
        the start's large request covers the difference. */
    size_t getSamplesRequired() const { return ready > 0 ? 0 : (size_t) request; }
    int available() const { return ready; }

    /** `final` adds nothing: Tracktion only sends it when writing stretched files, which we never have it do. */
    void process (const float* const* source, size_t numSamples, bool /*final*/)
    {
        if (ready > 0 || numSamples == 0)
            return;

        const auto speed = 1.0 / timeRatio;
        if (! started)
            pad (speed);
        for (size_t c = 0; c < input.size(); ++c)
            std::copy_n (source[c], numSamples, input[c].begin() + held);
        held += (int) numSamples;

        auto used = 0;
        if (! started)
        {
            // Starts as if there were silence before, and drops it, so the first sample out is the first one in.
            for (size_t c = 0; c < input.size(); ++c)
                inputs[c] = input[c].data();
            used = std::min (held, stretch.inputLatency());
            stretch.seek (inputs, used, speed);
            used += render (used, 2 * stretch.outputLatency(), speed);
            started = true;
        }
        used += render (used, hop, speed);
        ready = hop;

        for (auto& channel : input)
            std::copy (channel.begin() + used, channel.begin() + held, channel.begin());
        held -= used;
        request = std::clamp ((int) std::ceil (hop * speed + std::max (0.0, owed)), 1, maxRequest);
    }

    size_t retrieve (float* const* destination, size_t numSamples)
    {
        const auto count = std::min ((int) numSamples, ready);
        for (size_t c = 0; c < output.size(); ++c)
            std::copy_n (output[c].begin() + taken, count, destination[c]);
        ready -= count;
        taken = ready > 0 ? taken + count : 0;
        return (size_t) count;
    }

private:
    static constexpr int hop = 256, maxRequest = 8000, maxPaddedSpeed = 8;

    const int channels;
    const float tonalityLimit;
    signalsmith::stretch::SignalsmithStretch<float> stretch;
    std::vector<std::vector<float>> input, output;
    std::vector<const float*> inputs;
    std::vector<float*> outputs;
    double pitch = 1.0, timeRatio = 1.0;
    double owed = 0.0;   // input the speed calls for that hasn't been used yet
    int held = 0, ready = 0, taken = 0, request = maxRequest;
    bool started = false;

    void pad (double speed)
    {
        held = (int) std::lround (stretch.outputLatency() * std::min (speed, (double) maxPaddedSpeed));
        for (auto& channel : input)
            std::fill_n (channel.begin(), held, 0.0f);
    }

    /** Makes `count` samples from the input at `from`. @returns how much input it used. */
    int render (int from, int count, double speed)
    {
        owed += count * speed;
        const auto use = std::clamp ((int) std::lround (owed), 0, held - from);
        owed -= use;
        for (size_t c = 0; c < input.size(); ++c)
            inputs[c] = input[c].data() + from;
        stretch.process (inputs, use, outputs, count);
        return use;
    }
};
}
