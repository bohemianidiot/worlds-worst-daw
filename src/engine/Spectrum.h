#pragma once

#include <juce_dsp/juce_dsp.h>

namespace wwd
{
/** How loud a sound has been, for a device's meter and picture: the audio thread keeps each side's peak, the message
    thread takes it. Nothing is measured unless something is looking. */
class LevelTap
{
public:
    /** Audio thread. */
    void write (const float* left, const float* right, int samples)
    {
        if (watching.load (std::memory_order_relaxed) == 0)
            return;
        for (const auto* side : { left, right })
        {
            const auto range = juce::FloatVectorOperations::findMinAndMax (side, samples);
            auto& peak = peaks[side == left ? 0 : 1];
            peak.store (std::max ({ peak.load (std::memory_order_relaxed), -range.getStart(), range.getEnd() }), std::memory_order_relaxed);
        }
    }
    /** The loudest one side has been since this was last asked, as a gain. */
    float takePeak (int side) { return peaks[(size_t) side].exchange (0.0f, std::memory_order_relaxed); }

    /** While one of these is kept, it's measured. */
    class Watch
    {
    public:
        explicit Watch (LevelTap& t) : tap (t) { tap.watching.fetch_add (1, std::memory_order_relaxed); }
        ~Watch() { tap.watching.fetch_sub (1, std::memory_order_relaxed); }

    private:
        LevelTap& tap;
        JUCE_DECLARE_NON_COPYABLE (Watch)
    };

private:
    std::array<std::atomic<float>, 2> peaks {};
    std::atomic<int> watching { 0 };
};

/** The last moment of a device's sound, for its picture: the audio thread writes it, the message thread reads it. Nothing
    is written unless a picture is looking. A reader may catch a block half written, which a picture can bear. */
class SoundTap
{
public:
    static constexpr int size = 4096;

    /** Audio thread. */
    void write (const float* left, const float* right, int samples)
    {
        if (watching.load (std::memory_order_relaxed) == 0)
            return;
        auto at = written.load (std::memory_order_relaxed);
        for (int i = 0; i < samples; ++i)
            ring[(size_t) (at++ % size)].store ((left[i] + right[i]) * 0.5f, std::memory_order_relaxed);
        written.store (at, std::memory_order_release);
    }

    void watch (bool on) { watching.fetch_add (on ? 1 : -1, std::memory_order_relaxed); }
    juce::uint32 count() const { return written.load (std::memory_order_acquire); }
    /** The last `size` samples, oldest first. */
    void read (float* out) const
    {
        const auto at = count();
        for (juce::uint32 i = 0; i < size; ++i)
            out[i] = ring[(size_t) ((at + i) % size)].load (std::memory_order_relaxed);
    }

private:
    static_assert (juce::isPowerOfTwo (size));   // so the count can wrap
    std::array<std::atomic<float>, size> ring {};
    std::atomic<juce::uint32> written { 0 };
    std::atomic<int> watching { 0 };
};

/** How loud each pitch in a SoundTap is, falling back gently as an analyser's does. Message thread. */
class Spectrum
{
public:
    explicit Spectrum (SoundTap& t) : tap (t) { tap.watch (true); }
    ~Spectrum() { tap.watch (false); }

    /** Takes what's new; true while there's anything to see. Call it about 30 times a second. */
    bool update()
    {
        const auto now = tap.count();
        const auto fresh = std::exchange (last, now) != now;
        std::fill (work.begin(), work.end(), 0.0f);
        if (fresh)
        {
            tap.read (work.data());
            window.multiplyWithWindowingTable (work.data(), (size_t) SoundTap::size);
            fft.performFrequencyOnlyForwardTransform (work.data(), true);
        }
        auto seen = false;
        for (size_t i = 0; i < levels.size(); ++i)
        {
            const auto dB = juce::Decibels::gainToDecibels (work[i] * 4.0f / (float) SoundTap::size, floorDb);   // a full sine reads 0 dB
            levels[i] = std::max (dB, std::max (floorDb, levels[i] - fallDb));
            seen = seen || levels[i] > floorDb;
        }
        return seen;
    }

    /** The loudest between two pitches, in dB. */
    float between (double lowHz, double highHz, double rate) const
    {
        const auto bin = [&] (double hz) { return hz * SoundTap::size / rate; };
        const auto from = bin (lowHz), to = bin (highHz);
        if (to - from < 1.0)   // less than a bin apart: between the two beside it
        {
            const auto i = (size_t) juce::jlimit (0.0, (double) levels.size() - 2.0, std::floor (from));
            return levels[i] + (levels[i + 1] - levels[i]) * (float) juce::jlimit (0.0, 1.0, from - (double) i);
        }
        auto most = floorDb;
        for (auto i = (size_t) from; i <= std::min (levels.size() - 1, (size_t) to); ++i)
            most = std::max (most, levels[i]);
        return most;
    }

    static constexpr float floorDb = -100.0f, fallDb = 1.5f;   // fallDb: a look (DRAFT)

private:
    SoundTap& tap;
    juce::uint32 last = 0;
    juce::dsp::FFT fft { 12 };
    juce::dsp::WindowingFunction<float> window { (size_t) SoundTap::size, juce::dsp::WindowingFunction<float>::hann, false };
    std::vector<float> work = std::vector<float> ((size_t) SoundTap::size * 2);
    std::array<float, SoundTap::size / 2> levels = [] { std::array<float, SoundTap::size / 2> all; all.fill (floorDb); return all; }();
};
} // namespace wwd
