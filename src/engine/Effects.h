#pragma once

#include "MixDevices.h"

namespace wwd
{
/** Lengths of time as note values, for anything that can follow the song (docs/systems/stock-devices.md): a delay's time,
    an LFO's rate, an arpeggiator's step. */
namespace rhythm
{
struct Division { const char* name; double beats; };   // beats are quarter notes
const std::vector<Division>& divisions();
constexpr int sixteenth = 4, eighth = 7, dottedEighth = 8, quarter = 10, bar = 14;   // indexes into divisions()
/** The division a parameter's value picks (its value is the index). */
const Division& at (float index);
juce::NormalisableRange<float> range();
juce::String name (float index);
} // namespace rhythm

namespace dsp
{
/** A delay line read at any fraction of a sample. Allocates only in prepare(). */
class DelayLine
{
public:
    void prepare (int longestSamples);
    /** Costs nothing however long the line is, so it can be done while playing: what hasn't been written since reads as silence. */
    void clear()              { filled = 0; }
    void write (float x)
    {
        data[(size_t) (pos = (pos + 1) & mask)] = x;
        filled = std::min (filled + 1, mask + 1);
    }
    /** The sample written `delay` samples ago (0 is the one just written). */
    float read (float delay) const
    {
        const auto whole = (int) delay;
        const auto fraction = delay - (float) whole;
        const auto a = at (whole), b = at (whole + 1);
        return a + (b - a) * fraction;
    }
    int longest() const       { return mask - 1; }

private:
    float at (int ago) const { return ago < filled ? data[(size_t) ((pos - ago) & mask)] : 0.0f; }
    std::vector<float> data { 0.0f, 0.0f };
    int pos = 0, mask = 1, filled = 0;
};

/** A gentle split into lows and the rest, which add back up to the untouched sound. */
struct Split
{
    float memory[2] {}, k = 0.0f;
    void set (double rate, float hertz)   { k = 1.0f - (float) std::exp (-juce::MathConstants<double>::twoPi * hertz / rate); }
    float low (int channel, float x)      { return memory[channel] += (x - memory[channel]) * k; }
    void reset()                          { memory[0] = memory[1] = 0.0f; }
};

/** Turns an effect down while the sound going into it is loud, and lets it back up after. */
struct Ducker
{
    float envelope = 0.0f, rise = 0.0f, fall = 0.0f;
    void prepare (double rate);
    float gain (float level, float amount)
    {
        envelope += (level - envelope) * (level > envelope ? rise : fall);
        return 1.0f - amount * std::min (1.0f, envelope * 3.0f);
    }
};

/** A low-frequency sine that can follow the song: its phase comes from the song's position while synced and playing. */
struct SlowPhase
{
    double phase = 0.0;
    double advance (double perSample) { phase += perSample; phase -= std::floor (phase); return phase; }

    /** Its step per sample, free (Hz) or by note value. While synced and playing its phase is the song's, so the movement
        lands on the same place every time the song plays. */
    double timed (bool sync, float hz, float note, double rate, double bpm, double beat, bool playing);
};
} // namespace dsp

/** What the effects share: a dry/wet mix, and the song's tempo where the block starts. */
class EffectPlugin : public StockPlugin
{
public:
    explicit EffectPlugin (te::PluginCreationInfo);

    juce::String getPluginType() override                 { return type(); }
    void initialise (const te::PluginInitialisationInfo&) final;
    void applyToBuffer (const te::PluginRenderContext&) final;

    te::AutomatableParameter::Ptr mix;

protected:
    virtual juce::String type() const = 0;
    virtual void prepare() = 0;
    /** One block, in place. `beat` is the song position of its first sample in quarter notes. */
    virtual void process (float* left, float* right, int samples) = 0;

    void addMix (float defaultPercent);
    /** The sidechain's channel in the block being processed, or nullptr: for a device that names inputs 3 and 4. */
    const float* key (int channel) const { return keys[channel]; }
    /** Blends the untouched input with the processed sound, equal at both ends. */
    static float blend (float dry, float effected, float amount) { return dry + (effected - dry) * amount; }

    double rate = 48000.0, beat = 0.0;
    std::atomic<double> bpm { 120.0 };   // also read for the tail's length, off the audio thread
    bool playing = false;
    juce::SmoothedValue<float> wet;

private:
    std::unique_ptr<te::tempo::Sequence::Position> position;
    const float* keys[2] {};
};

/** Delay: time in ms or note values, feedback that darkens, ping-pong, a slow wobble. Under More: the right side's own
    time, dirt and smear that build with each repeat, ducking, width and Hold. */
class DelayPlugin final : public EffectPlugin
{
public:
    explicit DelayPlugin (te::PluginCreationInfo);
    ~DelayPlugin() override { notifyListenersOfDeletion(); }
    static constexpr const char* xmlTypeName = "wwdDelay";
    static const char* getPluginName() { return "Delay"; }
    juce::String getName() const override { return getPluginName(); }
    void reset() override;
    double getTailLength() const override;
    double delaySeconds() const;
    /** A note length at the song's tempo. */
    double noteSeconds (float noteValue) const { return std::min (8.0, rhythm::at (noteValue).beats * 60.0 / bpm); }

    te::AutomatableParameter::Ptr sync, time, note, feedback, pingPong, lowCut, highCut, wobble, offset, dirt, smear, duck, width, hold;

private:
    juce::String type() const override { return xmlTypeName; }
    void prepare() override;
    void process (float*, float*, int) override;
    dsp::DelayLine lines[2];
    dsp::DelayLine diffuse[2][2];
    dsp::Biquad low, high;
    dsp::SlowPhase wobblePhase;
    dsp::Ducker ducker;
    juce::SmoothedValue<float> length, feed, apart, dirty, smeared, ducked, wide, drifting, holding;
    void aimAll();
};

/** Reverb: a feedback network of eight delays behind four diffusers. Size, decay, damping, and Hold, which keeps
    what's in it ringing. Under More: the kind of space, early echoes, the lows' own decay, a high cut, ducking and
    shimmer, which feeds an octave up back in. */
class ReverbPlugin final : public EffectPlugin
{
public:
    explicit ReverbPlugin (te::PluginCreationInfo);
    ~ReverbPlugin() override { notifyListenersOfDeletion(); }
    static constexpr const char* xmlTypeName = "wwdReverb";
    static const char* getPluginName() { return "Reverb"; }
    juce::String getName() const override { return getPluginName(); }
    void reset() override;
    double getTailLength() const override { return hold->getCurrentValue() >= 0.5f ? 20.0 : decay->getCurrentValue() * std::max (1.0f, lowDecay->getCurrentValue() / 100.0f); }

    te::AutomatableParameter::Ptr size, decay, preDelay, damping, lowCut, width, movement, hold, space, early, lowDecay, highCut, duck, shimmer;

private:
    juce::String type() const override { return xmlTypeName; }
    void prepare() override;
    void process (float*, float*, int) override;
    static constexpr int lines = 8, diffusers = 4;
    int spaceIndex() const { return juce::jlimit (0, 2, juce::roundToInt (space->getCurrentValue())); }
    dsp::DelayLine network[lines], diffuse[2][diffusers], before[2];
    std::array<float, lines> damped {};
    std::array<float, lines> lows {};
    dsp::Biquad cut, dull;
    dsp::SlowPhase drift, octave;
    dsp::DelayLine above;   // what shimmer reads an octave up
    dsp::Ducker ducker;
    juce::SmoothedValue<float> scale, first, ducked, shine, wait, wide, drifting, holding;
    void aimAll();
};

/** Saturator: six curves from gentle to broken, a tilt of tone, run at twice the rate so the added
    harmonics don't fold back. Under More: lopsidedness, lows left clean, and a level that stays put as Drive turns. */
class SaturatorPlugin final : public EffectPlugin
{
public:
    explicit SaturatorPlugin (te::PluginCreationInfo);
    ~SaturatorPlugin() override { notifyListenersOfDeletion(); }
    static constexpr const char* xmlTypeName = "wwdSaturator";
    static const char* getPluginName() { return "Saturator"; }
    juce::String getName() const override { return getPluginName(); }
    void reset() override;
    double getLatencySeconds() override;

    /** What a level in comes out as, for the face's curve. */
    float shape (float in) const { return leaning (in * dsp::dbToGain (drive->getCurrentValue()), curve(), bias->getCurrentValue() / 100.0f); }

    te::AutomatableParameter::Ptr kind, drive, tone, output, bias, keepLows, autoLevel;

private:
    juce::String type() const override { return xmlTypeName; }
    void prepare() override;
    void process (float*, float*, int) override;
    int curve() const { return juce::roundToInt (kind->getCurrentValue()); }
    static float shaped (float x, int curve);
    /** The curve entered off its middle by `bias`, so top and bottom bend differently; silence stays silent. */
    static float leaning (float x, int curve, float bias) { return bias == 0.0f ? shaped (x, curve) : shaped (x + bias * 0.6f, curve) - shaped (bias * 0.6f, curve); }
    juce::dsp::Oversampling<float> oversampling { 2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };
    juce::SmoothedValue<float> driveGain, outputGain, lean, toneDb;
    bool looksAhead() const override { return true; }
    dsp::Biquad tilt, blocker;
    dsp::Split split;
    float before = 0.0f, after = 0.0f, matched = 1.0f;   // levels squared into and out of the curve, and the gain between them
};

/** Crusher: fewer bits and a lower sample rate, on purpose. */
class CrusherPlugin final : public EffectPlugin
{
public:
    explicit CrusherPlugin (te::PluginCreationInfo);
    ~CrusherPlugin() override { notifyListenersOfDeletion(); }
    static constexpr const char* xmlTypeName = "wwdCrusher";
    static const char* getPluginName() { return "Crusher"; }
    juce::String getName() const override { return getPluginName(); }
    void reset() override { held[0] = held[1] = 0.0f; counter = 1.0; }

    te::AutomatableParameter::Ptr bits, sampleRate, jitter;

private:
    juce::String type() const override { return xmlTypeName; }
    void prepare() override { reset(); }
    void process (float*, float*, int) override;
    float held[2] {};
    double counter = 1.0;
    juce::Random random;
};

/** Chorus: one device for chorus, flanger and vibrato, which differ only in how long the moving delay is. Under More:
    more voices, the song's tempo, and lows left alone. */
class ChorusPlugin final : public EffectPlugin
{
public:
    explicit ChorusPlugin (te::PluginCreationInfo);
    ~ChorusPlugin() override { notifyListenersOfDeletion(); }
    static constexpr const char* xmlTypeName = "wwdChorus";
    static const char* getPluginName() { return "Chorus"; }
    juce::String getName() const override { return getPluginName(); }
    void reset() override;

    te::AutomatableParameter::Ptr mode, speed, depth, feedback, width, voices, sync, note, keepLows;

private:
    juce::String type() const override { return xmlTypeName; }
    void prepare() override;
    void process (float*, float*, int) override;
    static constexpr int mostVoices = 4;
    dsp::DelayLine lines[2];
    dsp::Split dryLows, wetLows;
    std::array<juce::SmoothedValue<float>, mostVoices> voiceLevels;
    float fed[2] {};
    dsp::SlowPhase lfo;
    juce::SmoothedValue<float> depthNow, centreNow, back, apart;
    bool isVibrato() const { return juce::roundToInt (mode->getCurrentValue()) == 2; }
    void aimAll();
};

/** Phaser: 2 to 12 all-pass stages swept by an LFO, free or in time with the song. */
class PhaserPlugin final : public EffectPlugin
{
public:
    explicit PhaserPlugin (te::PluginCreationInfo);
    ~PhaserPlugin() override { notifyListenersOfDeletion(); }
    static constexpr const char* xmlTypeName = "wwdPhaser";
    static const char* getPluginName() { return "Phaser"; }
    juce::String getName() const override { return getPluginName(); }
    void reset() override;

    te::AutomatableParameter::Ptr sync, speed, note, stages, centre, depth, feedback, width;

private:
    juce::String type() const override { return xmlTypeName; }
    void prepare() override;
    void process (float*, float*, int) override;
    static constexpr int mostStages = 12;
    float memory[2][mostStages] {}, fed[2] {};
    std::array<juce::SmoothedValue<float>, mostStages> stageLevels;   // a stage fades in or out as Stages moves
    juce::SmoothedValue<float> middle, far, back, apart;
    dsp::SlowPhase lfo;
    void aimAll();
};

/** Tremolo: volume or left-right movement, free or in time with the song. */
class TremoloPlugin final : public EffectPlugin
{
public:
    explicit TremoloPlugin (te::PluginCreationInfo);
    ~TremoloPlugin() override { notifyListenersOfDeletion(); }
    static constexpr const char* xmlTypeName = "wwdTremolo";
    static const char* getPluginName() { return "Tremolo"; }
    juce::String getName() const override { return getPluginName(); }
    void reset() override { lfo.phase = 0.0; gains[0] = gains[1] = 1.0f; }

    /** How loud it is at a point of its cycle (0-1), left or right: what it plays and what its face draws. */
    float level (float phase, int channel) const;

    te::AutomatableParameter::Ptr sync, speed, note, depth, shape, stereo;

private:
    juce::String type() const override { return xmlTypeName; }
    void prepare() override { reset(); }
    void process (float*, float*, int) override;
    dsp::SlowPhase lfo;
    float gains[2] { 1.0f, 1.0f };
};

/** Filter: low, band, high pass or notch with resonance and drive, moved by an LFO and by the sound's own level. */
class FilterPlugin final : public EffectPlugin
{
public:
    explicit FilterPlugin (te::PluginCreationInfo);
    ~FilterPlugin() override { notifyListenersOfDeletion(); }
    static constexpr const char* xmlTypeName = "wwdFilter";
    static const char* getPluginName() { return "Filter"; }
    juce::String getName() const override { return getPluginName(); }
    void reset() override;

    /** What it does at a frequency, in dB, with its cutoff there: for the face. */
    float responseDb (float frequency, float cutoffHz) const;
    /** Where the LFO and Follow have the cutoff. */
    float movedCutoff() const { return moved.load (std::memory_order_relaxed); }

    te::AutomatableParameter::Ptr mode, cutoff, resonance, drive, follow, sync, speed, note, amount;

private:
    juce::String type() const override { return xmlTypeName; }
    void prepare() override;
    void process (float*, float*, int) override;
    dsp::StateFilter filter;
    std::atomic<float> moved { 0.0f };
    float envelope = 0.0f;
    dsp::SlowPhase lfo;
    juce::SmoothedValue<float> logCutoff, peak, driveDb;
    void aimAll();
};

/** Pitch: moves the sound up or down in semitones by crossfading two moving taps, each lined up with
    the other as it starts so they never cancel. What it plays runs behind by half its window on average, which it says;
    it isn't latency the song makes up for, as the first of a sound comes sooner. */
class PitchPlugin final : public EffectPlugin
{
public:
    explicit PitchPlugin (te::PluginCreationInfo);
    ~PitchPlugin() override { notifyListenersOfDeletion(); }
    static constexpr const char* xmlTypeName = "wwdPitch";
    static const char* getPluginName() { return "Pitch"; }
    juce::String getName() const override { return getPluginName(); }
    void reset() override;

    Readout getReadout() override;

    te::AutomatableParameter::Ptr semitones, cents, detune, window, feedback;

private:
    juce::String type() const override { return xmlTypeName; }
    void prepare() override;
    void process (float*, float*, int) override;
    dsp::DelayLine lines[2];
    double taps[2] {};           // per channel: how far the first tap is through its window; the second is half a window on
    float offsets[2][2] {};      // per channel and tap: how much further back it reads, chosen when it starts
    float fed[2] {};
    juce::SmoothedValue<float> span, back, still[2];   // the window in samples; and 1 where a side isn't moved at all
    float shiftOf (int channel) const;            // semitones
    void aimAll();
    float align (float from, float other) const;
};

/** The Pitch at the front of an audio track, put there if there's none (at 0 semitones, quick enough to play through):
    what's played in is heard, and played back, in another key, and recorded as it was played. Joins the caller's undo step. */
te::Plugin* transposeInput (te::AudioTrack&);

/** Gate: shuts out what's quieter than the threshold; Range sets how far down. */
class GatePlugin final : public EffectPlugin
{
public:
    explicit GatePlugin (te::PluginCreationInfo);
    ~GatePlugin() override { notifyListenersOfDeletion(); }
    static constexpr const char* xmlTypeName = "wwdGate";
    static const char* getPluginName() { return "Gate"; }
    juce::String getName() const override { return getPluginName(); }
    void reset() override { level = 0.0f; gain = 0.0f; heldFor = 0; open = false; }
    Readout getReadout() override { return gainReductionReadout (getGainReduction()); }
    /** The largest in the last processed block, in dB (positive). */
    float getGainReduction() const { return reduction.load(); }

    te::AutomatableParameter::Ptr threshold, attack, holdTime, release, range;
    LevelTap detected;   // what comes in, for its picture

private:
    juce::String type() const override { return xmlTypeName; }
    void prepare() override { reset(); }
    void process (float*, float*, int) override;
    float level = 0.0f, gain = 0.0f;
    int heldFor = 0;
    bool open = false;
    std::atomic<float> reduction { 0.0f };
};

/** The effects by category, for the + Device menu and the browser. */
struct EffectKind { const char* type; const char* name; const char* category; };
const std::vector<EffectKind>& effectKinds();
void registerEffects (te::PluginManager&);
} // namespace wwd
