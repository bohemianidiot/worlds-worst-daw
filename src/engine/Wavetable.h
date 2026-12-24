#pragma once

#include "VoicePool.h"

namespace wwd
{
/** The Wavetable synth's waves: each table is 16 shapes to move through, kept in copies with fewer and fewer harmonics
    so high notes don't alias. Worked out once, when the first Wavetable device is made. All our own shapes. */
class WaveBank
{
public:
    static constexpr int length = 2048, frames = 16, layers = 10;   // layer 0 has 512 harmonics, each after it half as many
    static const WaveBank& get();
    static const juce::StringArray& names();

    /** `length` samples and one more, the first again. */
    const float* wave (int table, int frame, int layer) const { return data.data() + (size_t) ((table * frames + frame) * layers + layer) * (length + 1); }
    /** The layer for a wave stepping `step` cycles a sample. */
    static int layerFor (float step);
    /** A table at a place between its shapes (0..1), at `phase` (0..1). */
    float read (int table, float place, float phase, int layer) const;

private:
    WaveBank();
    std::vector<float> data;
};

/** Wavetable: two oscillators that move through a table of shapes, bent, synced, mirrored, folded or modulating each
    other; unison, sub and noise; a filter; two envelopes and two LFOs for every note; and eight links, each from a
    source (an envelope, an LFO, velocity, key, wheel, pressure, slide, chance) to a control. */
class WavetablePlugin final : public InstrumentPlugin
{
public:
    explicit WavetablePlugin (te::PluginCreationInfo);
    ~WavetablePlugin() override { notifyListenersOfDeletion(); }
    static constexpr const char* xmlTypeName = "wwdWavetable";
    static const char* getPluginName() { return "Wavetable"; }
    juce::String getName() const override       { return getPluginName(); }
    juce::String getPluginType() override       { return xmlTypeName; }
    double getTailLength() const override       { return release->getCurrentValue(); }
    static constexpr int maxVoices = 16, maxUnison = stock::Unison::most;

    enum Warp { none, bend, sync, mirror, fold, cross };
    enum Source { off, envelope2, lfo1, lfo2, hitSource, key, wheel, pressureSource, slideSource, chance, sources };
    enum Target { placeA, warpA, levelA, placeB, warpB, levelB, pitch, noiseLevel, cutoffTarget, resonanceTarget, volumeTarget, pan, speed2, targets };

    struct Oscillator { te::AutomatableParameter::Ptr table, place, warp, amount, semitones, fine, level; };
    std::array<Oscillator, 2> oscillators;
    struct Lfo { te::AutomatableParameter::Ptr wave, sync, speed, note, restart, rise; };
    std::array<Lfo, 2> lfos;
    struct Link { te::AutomatableParameter::Ptr from, to, amount; };
    std::array<Link, 8> links;
    te::AutomatableParameter::Ptr sub, noise, unison, detune, spread, filterType, cutoff, resonance, drive, filterKeys,
        attack, decay, sustain, release, velocity, volume, attack2, decay2, sustain2, release2, mono, glide;

    /** The newest sounding note's place in an oscillator's table (0..1), or the control's while nothing sounds. */
    float shownPlace (int oscillator) const;
    /** An oscillator's wave as it's set (its warp too, but for Cross, which needs the other), at `phase`. For a picture. */
    float shape (int oscillator, float place, float phase) const;

private:
    struct Voice : SynthVoice
    {
        std::array<std::array<float, maxUnison>, 2> phase {}, last {};
        float subPhase = 0.0f, random = 0.0f, seconds = 0.0f;
        std::array<float, 2> lfoPhase {}, lfoHeld {};
        dsp::StateFilter filter, second12;   // the second: 24 dB an octave's other half
        float gain[2] {};                    // left, right: eased (swell)
        bool settled = false;                // false until its gain is set for the first time
    };
    VoicePool<Voice, maxVoices> voices;
    std::array<float, 2> sharedPhase {}, sharedHeld {};
    std::array<std::atomic<float>, 2> heardPlace { -1.0f, -1.0f };
    juce::Random random;
    juce::SmoothedValue<float> gain;
    enum Eased { easedCutoff, easedPlaceA, easedPlaceB, easedAmountA, easedAmountB, easedLevelA, easedLevelB, easedCount };
    std::array<juce::SmoothedValue<float>, easedCount> eased;
    float valueOf (Eased) const;

    void prepare() override;
    void silence() override
    {
        voices.silence();
        for (auto& place : heardPlace)
            place.store (-1.0f, std::memory_order_relaxed);
    }
    void startNote (int, float, int) override;
    void releaseNote (int, int) override;
    void releaseAll() override { voices.releaseAll(); }
    void render (float*, float*, int) override;
};
} // namespace wwd
