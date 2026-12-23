#pragma once
/** Not Rubber Band. Tracktion compiles its time stretcher against a header of this name and shape; ours has Signalsmith
    Stretch behind it, so Tracktion's code stays unchanged (time-and-pitch.md, "Under the hood"). Only what Tracktion
    calls is here. At its own speed and pitch a sound passes through untouched. Nothing allocates after the constructor:
    safe on the audio thread. */
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>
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
        : channels (numChannels), tonalityLimit (8000.0f / (float) sampleRate), stretch (1)
    {
        // The window's length is the library's own for music; a shorter one keeps a drum's attack. It stops growing at
        // high sample rates so that a start still fits in one request.
        const auto seconds = (options & PercussiveOptions) != 0 ? 0.05 : 0.12;
        const auto window = std::min ((int) (seconds * (double) sampleRate), 5760);
        stretch.configure ((int) channels, window, window / 4);
        in = stretch.inputLatency();
        out = stretch.outputLatency();
        behind = 2 * window + 2 * out;

        input.assign (channels, std::vector<float> ((size_t) (2 * behind + 6 * maxRequest)));
        output.assign (channels, std::vector<float> ((size_t) std::max (hop, 2 * out)));
        fading.assign (channels, std::vector<float> ((size_t) hop));
        inputs.resize (channels);
        outputs.resize (channels);
        reset();
    }

    void reset()
    {
        // Silence comes before the start.
        for (auto& channel : input)
            std::fill_n (channel.begin(), behind, 0.0f);
        held = behind;
        position = behind;
        ready = taken = 0;
        started = false;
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
    size_t getChannelCount() const { return channels; }

    /** The start's delay is dealt with here, at every reset. */
    size_t getStartDelay() const { return 0; }
    size_t getPreferredStartPad() const { return 0; }

    /** Nothing while what's held ahead is enough: Tracktion's read-ahead takes a block as soon as it's made, and must find
        the next one possible then. Fixed until that block is made, as Tracktion can change the speed between asking and
        giving; what's held ahead covers the difference. */
    size_t getSamplesRequired() const { return ready > 0 ? 0 : (size_t) request; }
    int available() const { return ready; }

    /** `final` adds nothing: Tracktion only sends it when writing stretched files, which we never have it do. */
    void process (const float* const* source, size_t numSamples, bool /*final*/)
    {
        if (ready > 0)
            return;
        take (source, (int) numSamples);

        const auto speed = 1.0 / timeRatio;
        const auto wantsPlain = std::abs (speed - 1.0) < 1.0e-5 && std::abs (pitch - 1.0) < 1.0e-6;
        const auto changed = started && wantsPlain != plain;
        if (changed)
            render (plain, fading, speed);
        if (! wantsPlain && (! started || changed))
            startStretch (speed);
        render (wantsPlain, output, speed);
        if (changed)
            for (size_t c = 0; c < channels; ++c)
                for (size_t i = 0; i < (size_t) hop; ++i)
                    output[c][i] = fading[c][i] + (output[c][i] - fading[c][i]) * (float) i / (float) hop;
        plain = wantsPlain;
        const auto first = ! std::exchange (started, true);
        position += hop * speed;
        ready = hop;

        const auto until = position + in + (out + hop) * speed + hop;
        request = first ? 0 : std::clamp ((int) std::ceil (until - held), 0, maxRequest);
    }

    size_t retrieve (float* const* destination, size_t numSamples)
    {
        const auto count = std::min ((int) numSamples, ready);
        for (size_t c = 0; c < channels; ++c)
            std::copy_n (output[c].begin() + taken, count, destination[c]);
        ready -= count;
        taken = ready > 0 ? taken + count : 0;
        return (size_t) count;
    }

private:
    using Buffers = std::vector<std::vector<float>>;
    static constexpr int hop = 256, maxRequest = 8000;

    const size_t channels;
    const float tonalityLimit;
    signalsmith::stretch::SignalsmithStretch<float> stretch;
    int in = 0, out = 0;       // the stretcher's delay on each side
    int behind = 0;            // how much input is kept from before `position`
    Buffers input, output, fading;
    std::vector<const float*> inputs;
    std::vector<float*> outputs;
    double pitch = 1.0, timeRatio = 1.0;
    double position = 0.0;     // in `input`: the moment the next sample out is of
    int held = 0, fed = 0;     // in `input`: how far it's filled, and how far the stretcher has read
    int ready = 0, taken = 0, request = maxRequest;
    bool started = false, plain = false;

    void take (const float* const* source, int count)
    {
        if (held + count > (int) input[0].size())
        {
            const auto drop = std::clamp ((int) position - behind, 0, held);
            for (auto& channel : input)
                std::copy (channel.begin() + drop, channel.begin() + held, channel.begin());
            held -= drop;
            fed = std::max (0, fed - drop);
            position -= drop;
        }
        for (size_t c = 0; c < channels; ++c)
            std::copy_n (source[c], count, input[c].begin() + held);
        held += count;
    }

    /** One hop from `position`. */
    void render (bool asIs, Buffers& to, double speed)
    {
        if (asIs)
        {
            const auto from = std::clamp ((int) std::lround (position), 0, held);
            const auto count = std::min (hop, held - from);
            for (size_t c = 0; c < channels; ++c)
            {
                std::copy_n (input[c].begin() + from, count, to[c].begin());
                std::fill (to[c].begin() + count, to[c].begin() + hop, 0.0f);
            }
            return;
        }
        run (to, hop, position + hop * speed + in + out * speed);
    }

    /** Sets the stretcher off a little before `position` and drops what comes before it, so its first sample out is
        the one wanted at full strength. */
    void startStretch (double speed)
    {
        stretch.reset();
        const auto upTo = position + in + out * speed;
        fed = std::clamp ((int) std::lround (upTo - 2 * out * speed), 0, held);
        const auto before = std::min (fed, stretch.blockSamples() + stretch.intervalSamples());
        for (size_t c = 0; c < channels; ++c)
            inputs[c] = input[c].data() + fed - before;
        stretch.seek (inputs, before, speed);
        run (output, 2 * out, upTo);
    }

    /** Makes `count` samples, reading the input on to `until` (or as far as there is: the rest is made up next time). */
    void run (Buffers& to, int count, double until)
    {
        const auto use = std::clamp ((int) std::lround (until) - fed, 0, held - fed);
        for (size_t c = 0; c < channels; ++c)
        {
            inputs[c] = input[c].data() + fed;
            outputs[c] = to[c].data();
        }
        stretch.process (inputs, use, outputs, count);
        fed += use;
    }
};
}
