#pragma once

#include "AudioEngine.h"
#include "Spectrum.h"
#include "StockDsp.h"

namespace wwd
{
/** How the stock devices smooth, spell and shape their parameters. */
namespace stock
{
constexpr double smoothingSeconds = 0.02;   // DRAFT: long enough not to click, short enough to feel immediate

inline juce::String onOff (float v)   { return v >= 0.5f ? "On" : "Off"; }
inline juce::String db (float v)      { return (v > 0.0f ? "+" : "") + juce::String (v, 1) + " dB"; }
inline juce::String percent (float v) { return juce::String (juce::roundToInt (v)) + "%"; }

inline juce::String ms (float v)      { return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " s" : juce::String (v, v < 10.0f ? 1 : 0) + " ms"; }
inline juce::String hz (float v)      { return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz"; }
inline juce::String slow (float v)    { return juce::String (v, 2) + " Hz"; }
inline juce::String whole (float v)   { return juce::String (juce::roundToInt (v)); }
inline juce::String semis (float v)   { return (v > 0.0f ? "+" : "") + whole (v) + " st"; }

inline const juce::NormalisableRange<float> toggle { 0.0f, 1.0f, 1.0f };
inline bool on (const te::AutomatableParameter::Ptr& p)     { return p->getCurrentValue() >= 0.5f; }
inline float share (const te::AutomatableParameter::Ptr& p) { return p->getCurrentValue() / 100.0f; }

/** A stepped parameter's range, and its choices by name. */
inline juce::NormalisableRange<float> steps (int count) { return { 0.0f, (float) count - 1.0f, 1.0f }; }
inline std::function<juce::String (float)> names (juce::StringArray list)
{
    return [list] (float v) { return list[juce::jlimit (0, list.size() - 1, juce::roundToInt (v))]; };
}

inline juce::NormalisableRange<float> skewed (float low, float high, float centre)
{
    juce::NormalisableRange<float> range (low, high);
    range.setSkewForCentre (centre);
    return range;
}
} // namespace stock

/** What a stock device shares: float parameters saved in its state (undoable, smoothed by the device), each with a
    tooltip, stereo in and out, and an optional live readout for its card's header. */
class StockPlugin : public te::Plugin
{
public:
    explicit StockPlugin (te::PluginCreationInfo info) : te::Plugin (info) {}
    /** Lets go of the controls while they're still listed: Tracktion empties the list here, before any destructor of
        ours ends, and a control someone still holds (automation, an open knob) would reach into the freed device. */
    void selectableAboutToBeDeleted() override;

    /** A live value the card shows in its header, e.g. the compressor's "GR 9.0 dB" (empty for none). A warning shows
        in the warning colour, e.g. the Sampler's "Missing: kick.wav". */
    struct Readout
    {
        juce::String text;
        bool warning = false;
    };
    virtual Readout getReadout() { return {}; }

    /** What a parameter does, in plain words (empty if the device gave none). */
    juce::String describe (const te::AutomatableParameter&) const;

    /** False for a control another one leaves out: Time while a device follows the song, Note while it doesn't, Mix on Vibrato.
        The card shows the one in use. */
    bool isInUse (const te::AutomatableParameter&) const;

    /** The group of controls a parameter belongs to ("Filter"), or empty: the card lays groups side by side under
        their names. */
    juce::String sectionOf (const te::AutomatableParameter&) const;
    /** A parameter's name on its card, where its group's name is already above it: "Freq" for *Low shelf freq*. */
    juce::String labelOf (const te::AutomatableParameter&) const;
    /** How many of a group's controls belong side by side, as a table's row does (a link's From, To and Amount): 1 for
        most groups, which fill their columns from the top. */
    int rowLengthOf (const juce::String& section) const { const auto found = sideBySide.find (section); return found != sideBySide.end() ? found->second : 1; }
    /** A group can fold to its name on the card (saved with the device, not an undo step). More and other deep groups start folded. */
    bool isSectionFolded (const juce::String&) const;
    void setSectionFolded (const juce::String&, bool);

    juce::String getSelectableDescription() override   { return getName(); }
    int getNumOutputChannelsGivenInputs (int) override { return 2; }
    void deinitialise() override {}

    /** How loud it comes out, for a meter: kept by the devices whose card has one. */
    LevelTap levelOut;

    /** It begins again from silence at its next block. */
    void startOver() { fresh = true; }

    /** Silences any sample that isn't a number, or is absurdly large (120 dB over): one from a faulty plugin would stay in a
        filter or a delay for good, and silence all that follows. Audio thread. */
    static void cleanInput (const te::PluginRenderContext& fc)
    {
        if (fc.destBuffer != nullptr)
            for (int channel = 0; channel < fc.destBuffer->getNumChannels(); ++channel)
            {
                auto* samples = fc.destBuffer->getWritePointer (channel, fc.bufferStartSample);
                for (int i = 0; i < fc.bufferNumSamples; ++i)
                    samples[i] = std::abs (samples[i]) < 1.0e6f ? samples[i] : 0.0f;   // false for NaN too
            }
    }

protected:
    /** First thing in applyToBuffer: a device that was off heard nothing meanwhile, not even keys let go, so what it was
        in the middle of is dropped. */
    void begin()
    {
        if (fresh.exchange (false))
            reset();
    }
    /** It was turned on or off (message thread). */
    virtual void switched (bool on)
    {
        if (on)
            startOver();
    }
    /** For a device that looks ahead: it reports its latency only while it's on, as off it lets the sound straight through,
        and the song's timing is worked out again when it's switched. */
    virtual bool looksAhead() const { return false; }
    void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override;

    /** "GR  9.0 dB", fixed width up to 99.9; empty while bypassed (there's nothing to show). */
    Readout gainReductionReadout (float dB) { return { isEnabled() ? "GR " + juce::String (dB, 1).paddedLeft (' ', 4) + " dB" : juce::String() }; }

    /** Parameters added from here on belong to this group; `together` as rowLengthOf has it. */
    void section (const juce::String& name, bool startsFolded = false, int together = 1)
    {
        currentSection = name;
        if (together > 1)
            sideBySide[name] = together;
        if (startsFolded)
            foldedAtFirst.addIfNotAlreadyThere (name);
    }
    /** The deeper controls: they go last, in a group that starts folded, and do nothing until they're turned. */
    void more() { section ("More", true); }

    /** Of these two only one does anything: `whenOn` while `which` is on, `whenOff` while it's off. */
    void either (const te::AutomatableParameter::Ptr& which, const te::AutomatableParameter::Ptr& whenOn, const te::AutomatableParameter::Ptr& whenOff)
    {
        choices.push_back ({ whenOn.get(), which.get(), 1, true });
        choices.push_back ({ whenOff.get(), which.get(), 0, true });
    }
    /** This one does nothing while `which` is at its choice number `choice`. */
    void unless (const te::AutomatableParameter::Ptr& param, const te::AutomatableParameter::Ptr& which, int choice)
    {
        choices.push_back ({ param.get(), which.get(), choice, false });
    }

    /** A parameter saved as `id` in the device's state, shown as `name`, spelt by `text` and explained by `tooltip`. */
    te::AutomatableParameter::Ptr addFloat (const juce::String& id, const juce::String& name, juce::NormalisableRange<float>,
                                            float defaultValue, std::function<juce::String (float)> text,
                                            const juce::String& tooltip = {});

private:
    std::deque<juce::CachedValue<float>> values;   // a deque: the parameters keep pointers to these
    std::map<juce::String, juce::String> tooltips, sections;  // by parameter ID
    juce::String currentSection;
    juce::StringArray foldedAtFirst;
    std::map<juce::String, int> sideBySide;
    std::atomic<bool> fresh { false };
    struct Choice { te::AutomatableParameter* param; te::AutomatableParameter* which; int choice; bool shown; };
    std::vector<Choice> choices;
};

/** Six bands (DRAFT): low cut (12/24 dB/oct), low shelf, two bells, high shelf, high cut (see docs/systems/mixer.md). */
class EqPlugin final : public StockPlugin
{
public:
    explicit EqPlugin (te::PluginCreationInfo);
    ~EqPlugin() override;

    static const char* xmlTypeName;
    static const char* getPluginName() { return "EQ"; }
    juce::String getName() const override  { return getPluginName(); }
    juce::String getPluginType() override  { return xmlTypeName; }

    void initialise (const te::PluginInitialisationInfo&) override;
    void reset() override;
    void applyToBuffer (const te::PluginRenderContext&) override;

    struct Band
    {
        te::AutomatableParameter::Ptr on, frequency, gain, q;   // a cut's `gain` is null and its `q` is the slope (0 = 12 dB/oct, 1 = 24)
        juce::SmoothedValue<float> logFrequency, smoothedGain, smoothedQ;
        juce::SmoothedValue<float> engaged;   // a cut fades in and out as it's switched
        dsp::Biquad stages[2];
    };
    std::array<Band, 6> bands;
    te::AutomatableParameter::Ptr output;   // dB, after the bands

    /** The bands' boost or cut at `frequency` in dB, at the values set now (what playback glides to). Message
        thread: for the response curve. */
    double responseDb (double frequency) const;
    bool isOn (size_t band) const;
    static bool isCut (size_t band);   // the low and high cuts: no gain, a slope for Q
    SoundTap heard;   // what comes out, for the analyser
    double sampleRate() const { return rate; }

private:
    double rate = 48000.0;
    juce::SmoothedValue<float> outputGain;
    std::tuple<float, float, float> targetsFor (size_t band) const;   // log frequency, gain, Q (or slope)
    /** The band's filter sections at these values: one, or two for a 24 dB/oct cut. Returns how many. */
    int setStages (size_t band, dsp::Biquad (&stages)[2], double atRate, double frequency, double q, double gain) const;
    void updateFilters (int steps);
};

/** Threshold, ratio, attack, release, knee, makeup and mix, with its gain reduction readable while it plays. */
class CompressorPlugin final : public StockPlugin
{
public:
    explicit CompressorPlugin (te::PluginCreationInfo);
    ~CompressorPlugin() override;

    static const char* xmlTypeName;
    static const char* getPluginName() { return "Compressor"; }
    juce::String getName() const override  { return getPluginName(); }
    juce::String getPluginType() override  { return xmlTypeName; }
    Readout getReadout() override { return gainReductionReadout (getGainReduction()); }

    /** Inputs 3 and 4 are the sidechain: with a source picked, the detector listens to it instead of the input. */
    void getChannelNames (juce::StringArray* ins, juce::StringArray* outs) override;

    void initialise (const te::PluginInitialisationInfo&) override;
    void initialiseWithoutStopping (const te::PluginInitialisationInfo&) override;
    void reset() override;
    void applyToBuffer (const te::PluginRenderContext&) override;

    /** The largest gain reduction in the last processed block, in dB (positive). */
    float getGainReduction() const { return gainReduction.load(); }
    /** The level out for a steady level in, in dB, at the values set now: the transfer curve (makeup included). */
    float outputDb (float inputDb) const;

    te::AutomatableParameter::Ptr threshold, ratio, attack, release, knee, makeup, mix;
    LevelTap detected;   // what it listens to: its input, or the sidechain

private:
    double rate = 48000.0;
    float envelope = 0.0f, reductionDb = 0.0f;
    std::atomic<bool> isKeyed { false };
    juce::SmoothedValue<float> makeupGain, wet;
    std::atomic<float> gainReduction { 0.0f };
};

/** A lookahead brickwall limiter: the output never passes the ceiling. The lookahead is its latency (DRAFT 1.5 ms). */
class LimiterPlugin final : public StockPlugin
{
public:
    explicit LimiterPlugin (te::PluginCreationInfo);
    ~LimiterPlugin() override;

    static const char* xmlTypeName;
    static const char* getPluginName() { return "Limiter"; }
    static constexpr double lookaheadSeconds = 0.0015;
    juce::String getName() const override  { return getPluginName(); }
    juce::String getPluginType() override  { return xmlTypeName; }
    double getLatencySeconds() override;
    Readout getReadout() override { return gainReductionReadout (getGainReduction()); }

    void initialise (const te::PluginInitialisationInfo&) override;
    void reset() override;
    void applyToBuffer (const te::PluginRenderContext&) override;

    /** The largest gain reduction in the last processed block, in dB (positive). */
    float getGainReduction() const { return gainReduction.load(); }

    te::AutomatableParameter::Ptr boost, ceiling, release;

private:
    bool looksAhead() const override { return true; }
    double rate = 48000.0;
    juce::SmoothedValue<float> boostGain;
    int lookahead = 72, writePos = 0, targetPos = 0;   // writePos walks the delay line and the minima
    juce::AudioBuffer<float> delayLine;
    std::vector<float> targets;   // the last `lookahead + 1` samples' target gains
    std::vector<float> minima;    // the last `lookahead` window minima, averaged into the gain
    double minimaSum = 0.0;
    float gain = 1.0f;
    std::atomic<float> gainReduction { 0.0f };
};
} // namespace wwd
