#pragma once

#include "Effects.h"

namespace wwd
{
/** Vocoder (docs/systems/stock-devices.md, roadmap 16.4): the sound on its track (a voice) shapes another. Both are cut
    into the same bands; each band of the second is played as loud as the voice is there. The second sound is the
    track picked as the sidechain, or the device's own chord of buzzing notes when none is. */
class VocoderPlugin final : public EffectPlugin
{
public:
    explicit VocoderPlugin (te::PluginCreationInfo);
    ~VocoderPlugin() override { notifyListenersOfDeletion(); }
    static constexpr const char* xmlTypeName = "wwdVocoder";
    static const char* getPluginName() { return "Vocoder"; }
    juce::String getName() const override { return getPluginName(); }
    void getChannelNames (juce::StringArray* ins, juce::StringArray* outs) override;
    void initialiseWithoutStopping (const te::PluginInitialisationInfo&) override { readKey(); }
    void reset() override;

    static constexpr int mostBands = 32;
    int bandCount() const { return juce::jlimit (4, mostBands, juce::roundToInt (bands->getCurrentValue())); }
    /** How loud the voice is in a band now, 0-1 of full scale: for the face. */
    float levelOf (int band) const { return levels[(size_t) band].load (std::memory_order_relaxed); }

    te::AutomatableParameter::Ptr bands, formant, attack, release, consonants, note, chord, noise, output;

private:
    juce::String type() const override { return xmlTypeName; }
    void prepare() override;
    void process (float*, float*, int) override;
    void readKey() { keyed = getSidechainSourceID().isValid(); }
    void setFilters (int count, float shift);

    /** Two band passes after each other, for a slope steep enough to tell bands apart. State per channel. */
    struct Band
    {
        double b0 = 0, a1 = 0, a2 = 0;
        double z[2][2][2] {};   // channel, stage, delays
        void set (double sampleRate, double frequency, double q);
        float process (int channel, float x);
        void clear() { std::memset (z, 0, sizeof (z)); }
    };
    std::array<Band, mostBands> voiceBands, carrierBands;
    std::array<float, mostBands> voiceLevel {}, carrierLevel {};
    std::array<std::atomic<float>, mostBands> levels {};
    int filtersFor = 0;
    float shiftFor = 0.0f;
    std::array<double, 4> phases {};
    juce::SmoothedValue<float> pitch, gain;
    dsp::Biquad hiss;
    juce::Random random;
    std::atomic<bool> keyed { false };
};
} // namespace wwd
