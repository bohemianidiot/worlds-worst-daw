#pragma once

#include "Effects.h"
#include "NoteBends.h"

namespace wwd
{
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
    virtual void releaseNote (int note) = 0;                     // let go, pedal up
    virtual void releaseAll() = 0;
    /** Adds `samples` of sound. */
    virtual void render (float* left, float* right, int samples) = 0;

    double rate = 48000.0, bpm = 120.0, beat = 0.0;
    bool playing = false;
    float modWheel = 0.0f;   // 0..1
    ChannelBends bends;

private:
    std::unique_ptr<te::tempo::Sequence::Position> position;
    std::array<bool, 128> down {}, pedalled {};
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
    ~SynthPlugin() override { notifyListenersOfDeletion(); }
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
    struct Voice
    {
        int note = -1;
        bool held = false;
        VoiceBend bend;
        float velocity = 1.0f, pitch = 60.0f, target = 60.0f;   // glides from one to the other
        juce::uint64 age = 0;
        float phase1[maxUnison] {}, phase2[maxUnison] {}, subPhase = 0.0f;
        float s1[2] {}, s2[2] {};
        Envelope amp, filter;
    };
    std::array<Voice, maxVoices> voices;
    struct HeldKey { int note, channel; };
    std::vector<HeldKey> heldNotes;  // mono: the keys down, newest last (reserved, never grows)
    juce::uint64 started = 0;
    float lastPitch = 60.0f;
    dsp::SlowPhase lfo;
    juce::Random random;
    juce::SmoothedValue<float> gain, smoothCutoff;

    void prepare() override;
    void silence() override;
    void startNote (int, float, int) override;
    void releaseNote (int) override;
    void releaseAll() override;
    void render (float*, float*, int) override;
    void begin (Voice&, HeldKey, float velocity, bool retrigger);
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
    static constexpr int maxVoices = 24, maxPartials = 20;
    enum Kind { piano, electric, organ, clav, mallets };

    te::AutomatableParameter::Ptr kind, tone, hammer, length, release, tremolo, tremoloSpeed, width, velocity, tune, volume;

private:
    struct Partial { float re = 0.0f, im = 0.0f, cosine = 1.0f, sine = 0.0f, pan = 0.5f; };   // a sine kept turning by a rotation
    struct Voice
    {
        int note = -1, partials = 0;
        bool held = false, sustains = false;
        VoiceBend bend;
        juce::uint64 age = 0;
        float level = 0.0f, fade = 1.0f, fadeStep = 0.0f, attack = 0.0f, attackStep = 1.0f;
        float knock = 0.0f, knockFall = 0.0f, knockTone = 0.0f, knockMemory = 0.0f;
        std::array<Partial, maxPartials> sines;
    };
    std::array<Voice, maxVoices> voices;
    juce::uint64 started = 0;
    dsp::SlowPhase wobble;
    juce::Random random;
    juce::SmoothedValue<float> gain;

    void prepare() override;
    void silence() override;
    void startNote (int, float, int) override;
    void releaseNote (int) override;
    void releaseAll() override;
    void render (float*, float*, int) override;
    void let_go (Voice&, float seconds);
};
} // namespace wwd
