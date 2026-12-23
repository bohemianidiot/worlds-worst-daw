#pragma once

#include "Effects.h"
#include "NoteBends.h"

namespace wwd
{
/** How the instruments spell and read their parameters. */
namespace stock
{
inline juce::String secs (float v) { return v < 1.0f ? juce::String (juce::roundToInt (v * 1000.0f)) + " ms" : juce::String (v, 2) + " s"; }
inline juce::String hz (float v)   { return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz"; }
inline juce::String slow (float v) { return juce::String (v, 2) + " Hz"; }
inline juce::String cents (float v) { return juce::String (juce::roundToInt (v)) + " ct"; }
inline juce::String semis (float v) { return (v > 0 ? "+" : "") + juce::String (juce::roundToInt (v)) + " st"; }
inline juce::String whole (float v) { return juce::String (juce::roundToInt (v)); }
inline std::function<juce::String (float)> names (juce::StringArray list)
{
    return [list] (float v) { return list[juce::jlimit (0, list.size() - 1, juce::roundToInt (v))]; };
}
inline juce::NormalisableRange<float> steps (int count) { return { 0.0f, (float) count - 1.0f, 1.0f }; }
inline bool on (const te::AutomatableParameter::Ptr& p) { return p->getCurrentValue() >= 0.5f; }
inline float share (const te::AutomatableParameter::Ptr& p) { return p->getCurrentValue() / 100.0f; }
inline double hertz (float note) { return 440.0 * std::exp2 ((note - 69.0) / 12.0); }
} // namespace stock

/** What our playable instruments share (docs/systems/stock-devices.md): notes start and stop on their exact sample, the
    sustain pedal holds them, pitch bend and mod wheel are kept, and the output adds to the input as the Sampler's does. */
class InstrumentPlugin : public StockPlugin
{
public:
    explicit InstrumentPlugin (te::PluginCreationInfo info) : StockPlugin (info) {}

    bool isSynth() override                       { return true; }
    bool takesMidiInput() override                { return true; }
    bool takesAudioInput() override               { return true; }
    bool producesAudioWhenNoAudioInput() override { return true; }

    void initialise (const te::PluginInitialisationInfo&) final;
    void applyToBuffer (const te::PluginRenderContext&) final;
    void reset() final;

protected:
    virtual void prepare() = 0;
    virtual void silence() = 0;                                  // every voice stops at once (playback starts, a rate change)
    virtual void startNote (int note, float velocity, int channel) = 0;   // velocity 0..1
    virtual void releaseNote (int note, int channel) = 0;        // let go, pedal up
    virtual void releaseAll() = 0;
    /** Adds `samples` of sound. */
    virtual void render (float* left, float* right, int samples) = 0;

    double rate = 48000.0, bpm = 120.0, beat = 0.0;
    bool playing = false;
    float modWheel = 0.0f;   // 0..1
    ChannelBends bends;
    /** Per MIDI channel, 0..1: how hard a key is pressed after it's down, and how far a finger slid up it (MPE). */
    std::array<float, 17> pressure {}, slideUp {};
    /** A note's own channel's or, as channel 1's reaches every note, that one's if it's more. */
    static float touchOf (const std::array<float, 17>& of, int channel) { return std::max (of[1], of[(size_t) juce::jlimit (1, 16, channel)]); }
    /** An LFO's place: sine, triangle, saw, square. */
    static float simpleWave (int wave, float phase);

private:
    std::unique_ptr<te::tempo::Sequence::Position> position;
    std::array<std::array<bool, 128>, 16> down {}, pedalled {};   // by channel, as two may play the same note (MPE)
    bool pedal = false;
    void handle (const juce::MidiMessage&);
};

/** An ADSR with curved decay and release, as analogue ones have. */
struct Envelope
{
    enum class Stage { off, attack, decay, release };
    Stage stage = Stage::off;
    float level = 0.0f, attackStep = 1.0f, decayRate = 0.0f, sustain = 1.0f, releaseRate = 0.0f;

    void set (double rate, float attack, float decay, float sustainLevel, float release);
    void start()   { stage = Stage::attack; }
    void let_go()  { if (stage != Stage::off) stage = Stage::release; }
    float next();
};

/** Synth: two oscillators with a sub and noise, up to seven detuned copies, a filter with its own envelope, an LFO,
    glide and mono. */
class SynthPlugin final : public InstrumentPlugin
{
public:
    explicit SynthPlugin (te::PluginCreationInfo);
    ~SynthPlugin() override;
    static constexpr const char* xmlTypeName = "wwdSynth";
    static const char* getPluginName() { return "Synth"; }
    juce::String getName() const override       { return getPluginName(); }
    juce::String getPluginType() override       { return xmlTypeName; }
    double getTailLength() const override       { return release->getCurrentValue(); }
    static constexpr int maxVoices = 16, maxUnison = 7;

    te::AutomatableParameter::Ptr wave1, octave1, level1, wave2, pitch2, fine2, level2, pulse, sub, noise, unison, detune, spread,
        filterType, cutoff, resonance, filterEnv, filterKeys, drive, filterAttack, filterDecay, filterSustain, filterRelease,
        attack, decay, sustain, release, velocity,
        lfoSync, lfoSpeed, lfoNote, lfoWave, lfoPitch, lfoCutoff, lfoLevel, mono, glide, volume;

private:
    struct Voice;
    struct Pool;   // its voices (VoicePool.h)
    std::unique_ptr<Pool> pool;
    dsp::SlowPhase lfo;
    juce::Random random;
    juce::SmoothedValue<float> gain, smoothCutoff;
    static constexpr int easedCount = 6;
    std::array<juce::SmoothedValue<float>, easedCount> eased;
    std::array<float, easedCount> easedTargets() const { return { stock::share (level1), stock::share (level2), stock::share (sub), stock::share (noise), stock::share (pulse), stock::share (resonance) }; }

    void prepare() override;
    void silence() override;
    void startNote (int, float, int) override;
    void releaseNote (int, int) override;
    void releaseAll() override;
    void render (float*, float*, int) override;
};

/** Keys: piano, electric piano, organ, clav and mallets, each built from sine partials that ring and die away as the
    real thing's do. No samples, so nothing to license or load. */
class KeysPlugin final : public InstrumentPlugin
{
public:
    explicit KeysPlugin (te::PluginCreationInfo);
    ~KeysPlugin() override { notifyListenersOfDeletion(); }
    static constexpr const char* xmlTypeName = "wwdKeys";
    static const char* getPluginName() { return "Keys"; }
    juce::String getName() const override       { return getPluginName(); }
    juce::String getPluginType() override       { return xmlTypeName; }
    double getTailLength() const override       { return 1.0; }
    static constexpr int maxVoices = 24, spares = 4, maxPartials = 20;   // spares: where stolen voices fade out
    enum Kind { piano, electric, organ, clav, mallets };

    te::AutomatableParameter::Ptr kind, tone, hammer, length, release, tremolo, tremoloSpeed, width, velocity, tune, volume;

private:
    struct Partial { float re = 0.0f, im = 0.0f, cosine = 1.0f, sine = 0.0f, pan = 0.5f; };   // a sine kept turning by a rotation
    struct Voice
    {
        int note = -1, channel = 1, partials = 0;
        bool held = false, sustains = false;
        VoiceBend bend;
        juce::uint64 age = 0;
        float level = 0.0f, fade = 1.0f, fadeStep = 0.0f, attack = 0.0f, attackStep = 1.0f;
        float knock = 0.0f, knockFall = 0.0f, knockTone = 0.0f, knockMemory = 0.0f;
        std::array<Partial, maxPartials> sines;
    };
    std::array<Voice, maxVoices + spares> voices;
    juce::uint64 started = 0;
    dsp::SlowPhase wobble;
    juce::Random random;
    juce::SmoothedValue<float> gain;

    void prepare() override;
    void silence() override;
    void startNote (int, float, int) override;
    void releaseNote (int, int) override;
    void releaseAll() override;
    void render (float*, float*, int) override;
    void let_go (Voice&, float seconds);
};
} // namespace wwd
