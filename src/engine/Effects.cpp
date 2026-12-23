#include "Effects.h"
#include "Devices.h"
#include "Racks.h"
#include "Vocoder.h"

namespace wwd
{
using namespace stock;

namespace rhythm
{
const std::vector<Division>& divisions()
{
    static const std::vector<Division> all {
        { "1/64", 0.0625 }, { "1/32", 0.125 }, { "1/16T", 1.0 / 6.0 }, { "1/32D", 0.1875 }, { "1/16", 0.25 }, { "1/8T", 1.0 / 3.0 },
        { "1/16D", 0.375 }, { "1/8", 0.5 }, { "1/8D", 0.75 }, { "1/4T", 2.0 / 3.0 }, { "1/4", 1.0 }, { "1/4D", 1.5 },
        { "1/2", 2.0 }, { "1/2D", 3.0 }, { "1/1", 4.0 }, { "2/1", 8.0 }, { "4/1", 16.0 } };
    return all;
}
const Division& at (float index) { return divisions()[(size_t) juce::jlimit (0, (int) divisions().size() - 1, juce::roundToInt (index))]; }
juce::NormalisableRange<float> range() { return { 0.0f, (float) divisions().size() - 1.0f, 1.0f }; }
juce::String name (float index) { return at (index).name; }
} // namespace rhythm

namespace
{
constexpr float pi = juce::MathConstants<float>::pi, twoPi = juce::MathConstants<float>::twoPi;
constexpr double butterworth = 0.70710678;
const juce::NormalisableRange<float> toggle { 0.0f, 1.0f, 1.0f };

juce::String ms (float v)    { return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " s" : juce::String (v, v < 10.0f ? 1 : 0) + " ms"; }
juce::String hz (float v)    { return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz"; }
juce::String slow (float v)  { return juce::String (v, 2) + " Hz"; }
juce::String secs (float v)  { return juce::String (v, 1) + " s"; }
juce::String synced (float v) { return v >= 0.5f ? "Song" : "Free"; }

/** A stepped parameter that names its choices. */
std::function<juce::String (float)> names (juce::StringArray list)
{
    return [list] (float v) { return list[juce::jlimit (0, list.size() - 1, juce::roundToInt (v))]; };
}
juce::NormalisableRange<float> steps (int count) { return { 0.0f, (float) count - 1.0f, 1.0f }; }
bool on (const te::AutomatableParameter::Ptr& p) { return p->getCurrentValue() >= 0.5f; }

/** Hz, or Off at the bottom of the range. */
std::function<juce::String (float)> offBelow (float lowest) { return [lowest] (float v) { return v < lowest ? juce::String ("Off") : hz (v); }; }

/** Percentages, smoothed. */
void start (juce::SmoothedValue<float>& v, const te::AutomatableParameter::Ptr& p, double rate)
{
    v.reset (rate, smoothingSeconds);
    v.setCurrentAndTargetValue (p->getCurrentValue() / 100.0f);
}
void aim (juce::SmoothedValue<float>& v, const te::AutomatableParameter::Ptr& p) { v.setTargetValue (p->getCurrentValue() / 100.0f); }

/** Puts a smoothed value where it's aimed, in prepare: a device starts at its settings, never gliding to them. */
void settle (std::initializer_list<juce::SmoothedValue<float>*> values)
{
    for (auto* v : values)
        v->setCurrentAndTargetValue (v->getTargetValue());
}

/** A feedback loop can't blow up past this. */
float tame (float x) { return std::tanh (x); }

/** The LFO's step per sample, free (Hz) or by note value; while synced and playing its phase is the song's, so the
    movement lands on the same place every time the song plays. */
double lfoStep (dsp::SlowPhase& lfo, bool sync, float speed, float note, double rate, double bpm, double beat, bool playing)
{
    if (! sync)
        return speed / rate;
    const auto beats = rhythm::at (note).beats;
    if (playing)
        lfo.phase = beat / beats - std::floor (beat / beats);
    return bpm / 60.0 / beats / rate;
}
} // namespace

void dsp::DelayLine::prepare (int longestSamples)
{
    const auto size = juce::nextPowerOfTwo (longestSamples + 4);
    data.assign ((size_t) size, 0.0f);
    mask = size - 1;
    pos = filled = 0;
}

void dsp::Ducker::prepare (double rate)
{
    envelope = 0.0f;
    rise = 1.0f - coefficient (rate, 5.0);
    fall = 1.0f - coefficient (rate, 250.0);
}

//==============================================================================
EffectPlugin::EffectPlugin (te::PluginCreationInfo info) : StockPlugin (info) {}

void EffectPlugin::addMix (float defaultPercent)
{
    mix = addFloat ("mix", "Mix", { 0.0f, 100.0f }, defaultPercent, percent, "How much of the effect you hear against the untouched sound.");
}

void EffectPlugin::initialise (const te::PluginInitialisationInfo& info)
{
    rate = info.sampleRate;
    position = std::make_unique<te::tempo::Sequence::Position> (te::createPosition (edit.tempoSequence));
    position->set (info.startTime);
    bpm = position->getTempo();
    wet.reset (rate, smoothingSeconds);
    wet.setCurrentAndTargetValue (mix->getCurrentValue() / 100.0f);
    prepare();
}

void EffectPlugin::applyToBuffer (const te::PluginRenderContext& fc)
{
    if (fc.destBuffer == nullptr || fc.destBuffer->getNumChannels() < 2)
        return;

    SCOPED_REALTIME_CHECK
    begin();
    position->set (fc.editTime.getStart());
    bpm = position->getTempo();
    beat = position->getBeats().inBeats();
    playing = fc.isPlaying;
    for (int ch = 0; ch < 2; ++ch)   // Tracktion puts a sidechain's channels after ours
        keys[ch] = fc.destBuffer->getNumChannels() >= 4 ? fc.destBuffer->getReadPointer (2 + ch, fc.bufferStartSample) : nullptr;
    wet.setTargetValue (mix->getCurrentValue() / 100.0f);
    process (fc.destBuffer->getWritePointer (0, fc.bufferStartSample), fc.destBuffer->getWritePointer (1, fc.bufferStartSample), fc.bufferNumSamples);
}

//==============================================================================
DelayPlugin::DelayPlugin (te::PluginCreationInfo info) : EffectPlugin (info)
{
    sync = addFloat ("sync", "Timing", toggle, 1.0f, synced, "Song: the repeats follow the tempo, set by Note. Free: they're set in milliseconds by Time.");
    note = addFloat ("note", "Note", rhythm::range(), (float) rhythm::dottedEighth, rhythm::name, "The time between repeats as a note length (when Timing is Song).");
    time = addFloat ("time", "Time", skewed (1.0f, 2000.0f, 300.0f), 350.0f, ms, "The time between repeats (when Timing is Free).");
    feedback = addFloat ("feedback", "Feedback", { 0.0f, 110.0f }, 40.0f, percent, "How much of each repeat feeds the next. Past 100% it builds up.");
    pingPong = addFloat ("pingPong", "Ping-pong", toggle, 0.0f, onOff, "Repeats bounce between left and right.");
    lowCut = addFloat ("lowCut", "Low cut", skewed (20.0f, 2000.0f, 200.0f), 120.0f, hz, "Takes low end out of the repeats.");
    highCut = addFloat ("highCut", "High cut", skewed (500.0f, 20000.0f, 5000.0f), 6000.0f, hz, "Takes brightness out of each repeat, as tape does.");
    wobble = addFloat ("wobble", "Wobble", { 0.0f, 100.0f }, 0.0f, percent, "A slow drift in the repeats' pitch, like worn tape.");
    addMix (30.0f);
    either (sync, note, time);
    more();
    offset = addFloat ("offset", "Offset", { -50.0f, 50.0f }, 0.0f, percent, "Makes the right side's repeats come sooner or later than the left's.");
    dirt = addFloat ("dirt", "Dirt", { 0.0f, 100.0f }, 0.0f, percent, "Each repeat is a little more distorted than the last.");
    smear = addFloat ("smear", "Smear", { 0.0f, 100.0f }, 0.0f, percent, "Blurs the repeats, more each time, until they turn into a reverb.");
    duck = addFloat ("duck", "Duck", { 0.0f, 100.0f }, 0.0f, percent, "Turns the repeats down while you're playing, so they fill the gaps.");
    width = addFloat ("width", "Width", { 0.0f, 150.0f }, 100.0f, percent, "How wide the repeats spread. At 0% they're in the middle.");
    hold = addFloat ("hold", "Hold", toggle, 0.0f, onOff, "Keeps what's in the delay going round and lets nothing new in.");
}

double DelayPlugin::delaySeconds() const
{
    return on (sync) ? std::min (8.0, rhythm::at (note->getCurrentValue()).beats * 60.0 / bpm) : time->getCurrentValue() / 1000.0;
}

double DelayPlugin::getTailLength() const
{
    if (on (hold))
        return 20.0;
    // Until the repeats are 60 dB down, at most 20 s.
    const auto feed_ = juce::jlimit (0.001, 0.98, (double) feedback->getCurrentValue() / 100.0);
    return std::min (20.0, delaySeconds() * std::max (1.0, 1.0 + offset->getCurrentValue() / 100.0) * (1.0 + 3.0 / -std::log10 (feed_)));
}

void DelayPlugin::prepare()
{
    for (auto& line : lines)
        line.prepare ((int) (rate * 12.2));   // the longest delay at the furthest Offset
    length.reset (rate, 0.15);   // a moved time glides, as a tape machine's does
    length.setCurrentAndTargetValue ((float) (delaySeconds() * rate));
    feed.reset (rate, smoothingSeconds);
    feed.setCurrentAndTargetValue (feedback->getCurrentValue() / 100.0f);
    apart.reset (rate, 0.15);
    drifting.reset (rate, 0.15);
    holding.reset (rate, smoothingSeconds);
    aimAll();
    settle ({ &apart, &drifting, &holding });
    for (const auto& [value, param] : { std::pair (&dirty, &dirt), std::pair (&smeared, &smear), std::pair (&ducked, &duck), std::pair (&wide, &width) })
        start (*value, *param, rate);
    for (auto& channel : diffuse)
        for (auto& line : channel)
            line.prepare ((int) (rate * 0.06));
    ducker.prepare (rate);
    reset();
}

void DelayPlugin::reset()
{
    for (auto& line : lines)
        line.clear();
    for (auto& channel : diffuse)
        for (auto& line : channel)
            line.clear();
    low.reset();
    high.reset();
}

void DelayPlugin::aimAll()
{
    apart.setTargetValue (1.0f + offset->getCurrentValue() / 100.0f);
    drifting.setTargetValue (on (hold) ? 0.0f : wobble->getCurrentValue() / 100.0f * (float) rate * 0.0025f);
    holding.setTargetValue (on (hold) ? 1.0f : 0.0f);
}

void DelayPlugin::process (float* left, float* right, int samples)
{
    length.setTargetValue ((float) (delaySeconds() * rate));
    feed.setTargetValue (feedback->getCurrentValue() / 100.0f);
    low.set (dsp::Biquad::Shape::highPass, rate, lowCut->getCurrentValue(), butterworth, 0.0);
    high.set (dsp::Biquad::Shape::lowPass, rate, highCut->getCurrentValue(), butterworth, 0.0);
    const auto bounce = on (pingPong);
    const auto held = on (hold);
    aimAll();
    aim (dirty, dirt);
    aim (smeared, smear);
    aim (ducked, duck);
    aim (wide, width);
    // What a repeat goes through on its way round: the cuts, after smear and before dirt, each more every time.
    constexpr float smearMs[2][2] { { 23.7f, 41.3f }, { 27.1f, 37.9f } };
    // What the blur is made from is read earlier by the time the blur takes, so blurred repeats stay in time.
    const auto blurTakes = (smearMs[0][0] + smearMs[0][1]) * 0.001f * (float) rate;
    const auto round = [&] (int ch, float x, float sooner, float dirtNow, float smearNow)
    {
        auto y = sooner;
        for (int i = 0; i < 2; ++i)
        {
            auto& line = diffuse[ch][i];
            const auto past = line.read (smearMs[ch][i] * 0.001f * (float) rate - 1.0f);
            const auto in = y + past * 0.6f;
            line.write (in);
            y = past - in * 0.6f;
        }
        x = blend (x, y, smearNow);
        x = high.process (ch, low.process (ch, x));
        if (dirtNow > 0.0f)
        {
            // As loud as it came while it's quiet, so Dirt never makes repeats build up that Feedback lets fade.
            const auto push = 1.0f + 4.0f * dirtNow;
            x = std::tanh (x * push) / push;
        }
        return x;
    };

    for (int i = 0; i < samples; ++i)
    {
        const auto still = held && ! drifting.isSmoothing() && ! length.isSmoothing() && ! apart.isSmoothing();
        const auto move = drifting.getNextValue() * (1.0f + std::sin (twoPi * (float) wobblePhase.advance (0.7 / rate)));
        const auto time_ = length.getNextValue(), ratio = apart.getNextValue();
        const auto place = [&] (float samples_)   // held: on whole samples, so going round for ever loses nothing
        {
            const auto at = juce::jlimit (1.0f, (float) lines[0].longest() - 1.0f, samples_ + move);
            return still ? std::round (at) : at;
        };
        auto l = lines[0].read (place (time_) - 1.0f), r = lines[1].read (place (time_ * ratio) - 1.0f);
        const auto f = feed.getNextValue(), amount = wet.getNextValue(), dirtNow = dirty.getNextValue(), smearNow = smeared.getNextValue();
        const auto ahead = [&] (float every)   // a repeat shorter than the blur: as many repeats back as it takes to stay in time
        {
            const auto early = every - blurTakes;
            return place (early >= 1.0f ? early : early + std::ceil ((1.0f - early) / every) * every) - 1.0f;
        };
        const float sooner[2] { lines[0].read (ahead (time_)), lines[1].read (ahead (time_ * ratio)) };
        const auto toLeft = round (0, bounce ? r : l, sooner[bounce ? 1 : 0], dirtNow, smearNow);
        const auto toRight = round (1, bounce ? l : r, sooner[bounce ? 0 : 1], dirtNow, smearNow);
        // Held, what comes round is written back as it is, and nothing new goes in; one fades into the other.
        const auto h = holding.getNextValue();
        lines[0].write (blend ((bounce ? (left[i] + right[i]) * 0.5f : left[i]) + tame (toLeft * f), bounce ? r : l, h));
        lines[1].write (blend ((bounce ? 0.0f : right[i]) + tame (toRight * f), bounce ? l : r, h));
        const auto quiet = ducker.gain (std::max (std::abs (left[i]), std::abs (right[i])), ducked.getNextValue());
        const auto mid = (l + r) * 0.5f, side = (l - r) * 0.5f * wide.getNextValue();
        l = (mid + side) * quiet;
        r = (mid - side) * quiet;
        left[i] = blend (left[i], l, amount);
        right[i] = blend (right[i], r, amount);
    }
}

//==============================================================================
namespace
{
// Lengths in ms with no common multiples, so echoes don't pile up on one pitch.
constexpr float networkMs[] { 31.7f, 37.9f, 43.3f, 47.1f, 53.9f, 61.3f, 69.7f, 79.9f };
// Early echoes: ms and level, left then right.
constexpr float earlyMs[2][6] { { 7.1f, 13.7f, 21.9f, 33.1f, 47.3f, 63.7f }, { 8.9f, 16.3f, 24.7f, 36.7f, 51.1f, 67.9f } };
constexpr float earlyLevel[] { 0.8f, -0.65f, 0.55f, 0.45f, -0.35f, 0.25f };
// Hall, Room, Plate: how long the network's lines are, and how thickly what goes in is blurred.
constexpr float spaceScale[] { 1.0f, 0.45f, 0.6f }, spaceBlur[] { 0.62f, 0.5f, 0.74f };
constexpr float shimmerSeconds = 0.08f;
constexpr float diffuserMs[2][4] { { 4.77f, 3.59f, 12.73f, 9.31f }, { 5.03f, 3.41f, 13.11f, 8.87f } };
} // namespace

ReverbPlugin::ReverbPlugin (te::PluginCreationInfo info) : EffectPlugin (info)
{
    size = addFloat ("size", "Size", { 20.0f, 200.0f }, 100.0f, percent, "How big the space is, from a box to a cathedral.");
    decay = addFloat ("decay", "Decay", skewed (0.1f, 20.0f, 2.5f), 2.2f, secs, "How long it takes to die away.");
    preDelay = addFloat ("preDelay", "Pre-delay", { 0.0f, 250.0f }, 15.0f, ms, "A gap before the reverb starts, which keeps the front of the sound clear.");
    damping = addFloat ("damping", "Damping", skewed (500.0f, 20000.0f, 5000.0f), 6500.0f, hz, "Above this the reverb dies away sooner, as in a room with soft furniture.");
    lowCut = addFloat ("lowCut", "Low cut", skewed (20.0f, 1000.0f, 150.0f), 150.0f, hz, "Keeps low end out of the reverb, so it doesn't get muddy.");
    width = addFloat ("width", "Width", { 0.0f, 150.0f }, 100.0f, percent, "How wide the reverb spreads.");
    movement = addFloat ("movement", "Movement", { 0.0f, 100.0f }, 25.0f, percent, "A slow drift inside the reverb that keeps long tails from ringing.");
    hold = addFloat ("hold", "Hold", toggle, 0.0f, onOff, "Keeps what's in the reverb ringing and lets nothing new in.");
    addMix (25.0f);
    more();
    space = addFloat ("space", "Space", steps (3), 0.0f, names ({ "Hall", "Room", "Plate" }), "Hall: open and slow to build. Room: small and close. Plate: dense from the start, good on voices and drums.");
    early = addFloat ("early", "Early", { 0.0f, 100.0f }, 0.0f, percent, "The first echoes off the walls, which say how big the room is.");
    lowDecay = addFloat ("lowDecay", "Low decay", { 25.0f, 200.0f }, 100.0f, percent, "How long the low end rings against the rest. Lower keeps a mix clear; higher is warmer.");
    highCut = addFloat ("highCut", "High cut", skewed (1000.0f, 20000.0f, 6000.0f), 20000.0f, hz, "Takes brightness out of the whole reverb.");
    duck = addFloat ("duck", "Duck", { 0.0f, 100.0f }, 0.0f, percent, "Turns the reverb down while you're playing, so it blooms in the gaps.");
    shimmer = addFloat ("shimmer", "Shimmer", { 0.0f, 100.0f }, 0.0f, percent, "Feeds the reverb back in an octave higher, for a rising glow.");
}

void ReverbPlugin::prepare()
{
    for (int i = 0; i < lines; ++i)
        network[i].prepare ((int) (networkMs[i] * 0.002f * rate * 1.1));
    for (int ch = 0; ch < 2; ++ch)
    {
        before[ch].prepare ((int) (rate * (0.26 + 0.07 * 2.0)));   // the longest pre-delay, then the last early echo at the largest size
        for (int i = 0; i < diffusers; ++i)
            diffuse[ch][i].prepare ((int) (diffuserMs[ch][i] * 0.001f * rate * 1.1));
    }
    scale.reset (rate, 0.2);
    scale.setCurrentAndTargetValue (size->getCurrentValue() / 100.0f * spaceScale[spaceIndex()]);
    for (const auto& [value, param] : { std::pair (&first, &early), std::pair (&ducked, &duck), std::pair (&shine, &shimmer) })
        start (*value, *param, rate);
    above.prepare ((int) (rate * shimmerSeconds * 1.1));
    wait.reset (rate, 0.1);
    wide.reset (rate, smoothingSeconds);
    drifting.reset (rate, 0.2);
    holding.reset (rate, smoothingSeconds);
    aimAll();
    settle ({ &wait, &wide, &drifting, &holding });
    ducker.prepare (rate);
    reset();
}

void ReverbPlugin::reset()
{
    for (auto& line : network)
        line.clear();
    for (int ch = 0; ch < 2; ++ch)
    {
        before[ch].clear();
        for (auto& line : diffuse[ch])
            line.clear();
    }
    damped.fill (0.0f);
    lows.fill (0.0f);
    above.clear();
    cut.reset();
    dull.reset();
}

void ReverbPlugin::aimAll()
{
    wait.setTargetValue (preDelay->getCurrentValue() * 0.001f * (float) rate);
    aim (wide, width);
    drifting.setTargetValue (on (hold) ? 0.0f : movement->getCurrentValue() / 100.0f * (float) rate * 0.0004f);
    holding.setTargetValue (on (hold) ? 1.0f : 0.0f);
}

void ReverbPlugin::process (float* left, float* right, int samples)
{
    const auto held = on (hold);
    const auto seconds = decay->getCurrentValue();
    scale.setTargetValue (size->getCurrentValue() / 100.0f * spaceScale[spaceIndex()]);
    const auto blur = spaceBlur[spaceIndex()];
    aim (first, early);
    aim (ducked, duck);
    aim (shine, shimmer);
    const auto cutsHighs = highCut->getCurrentValue() < 19999.0f;
    if (cutsHighs)
        dull.set (dsp::Biquad::Shape::lowPass, rate, highCut->getCurrentValue(), butterworth, 0.0);
    const auto lowLasts = lowDecay->getCurrentValue() / 100.0f;
    const auto lowStep = 1.0f - (float) std::exp (-juce::MathConstants<double>::twoPi * 250.0 / rate);
    cut.set (dsp::Biquad::Shape::highPass, rate, lowCut->getCurrentValue(), butterworth, 0.0);
    const auto soften = (float) std::exp (-juce::MathConstants<double>::twoPi * std::min (0.45, damping->getCurrentValue() / rate));
    aimAll();

    // Each line's loss per trip, so that all of them are 60 dB down after `decay`. Per block: a Size glide is slow.
    std::array<float, lines> loss, lowLoss;
    float kept = 0.0f;
    for (int i = 0; i < lines; ++i)
    {
        loss[(size_t) i] = std::pow (10.0f, -3.0f * networkMs[i] * 0.001f * scale.getCurrentValue() / seconds);
        lowLoss[(size_t) i] = std::pow (10.0f, -3.0f * networkMs[i] * 0.001f * scale.getCurrentValue() / (seconds * lowLasts));
        kept = std::max ({ kept, loss[(size_t) i], lowLoss[(size_t) i] });
    }
    // A long decay piles up what's fed into it, so shimmer feeds in less the longer it is.
    const auto shimmerLevel = 0.9f * std::sqrt (std::max (0.0f, 1.0f - kept * kept));
    const auto window = shimmerSeconds * (float) rate;

    for (int n = 0; n < samples; ++n)
    {
        const auto amount = wet.getNextValue();
        // Held and at rest, it reads whole samples: going round for ever loses nothing.
        const auto still = held && ! drifting.isSmoothing() && ! scale.isSmoothing();
        const auto s = scale.getNextValue(), waitNow = wait.getNextValue(), driftNow = drifting.getNextValue();
        float in[2] { left[n], right[n] }, echoes[2] {};
        const auto quiet = ducker.gain (std::max (std::abs (left[n]), std::abs (right[n])), ducked.getNextValue());
        const auto h = holding.getNextValue(), open = 1.0f - h;   // held: nothing new goes in, and what's there goes round as it is
        const auto earlyNow = first.getNextValue() * open, shineNow = shine.getNextValue() * shimmerLevel * open;
        for (int ch = 0; ch < 2; ++ch)
        {
            before[ch].write (cut.process (ch, in[ch]));
            auto x = before[ch].read (waitNow) * open;
            if (earlyNow > 0.0f)
                for (int e = 0; e < 6; ++e)
                    echoes[ch] += earlyLevel[e] * earlyNow * before[ch].read (waitNow + earlyMs[ch][e] * 0.001f * (float) rate * s);
            for (int i = 0; i < diffusers; ++i)
            {
                auto& line = diffuse[ch][i];
                const auto past = line.read (diffuserMs[ch][i] * 0.001f * (float) rate - 1.0f);
                const auto fed = x + past * blur;
                line.write (fed);
                x = past - fed * blur;
            }
            in[ch] = x;
        }
        if (shineNow > 0.0f)   // two readers a half window apart, each running at twice the speed and fading in and out
        {
            const auto turn = (float) octave.advance (1.0 / window);
            float up = 0.0f;
            for (auto p : { turn, turn + 0.5f - std::floor (turn + 0.5f) })
                up += above.read (window * (1.0f - p)) * juce::square (std::sin (pi * p));
            up = tame (up) * shineNow;
            in[0] += up;
            in[1] += up;
        }

        const auto phase = twoPi * (float) drift.advance (0.45 / rate);
        std::array<float, lines> out;
        float sum = 0.0f;
        for (int i = 0; i < lines; ++i)
        {
            const auto at = networkMs[i] * 0.001f * (float) rate * s + driftNow * (1.0f + std::sin (phase + (float) i * pi / 4.0f));
            const auto x = network[i].read (still ? std::round (at) : at);
            auto& memory = damped[(size_t) i];
            memory = x + (memory - x) * soften;
            auto& deep = lows[(size_t) i];
            deep += (memory - deep) * lowStep;
            out[(size_t) i] = blend (memory * loss[(size_t) i] + deep * (lowLoss[(size_t) i] - loss[(size_t) i]), x, h);
            sum += out[(size_t) i];
        }
        // A Householder mix: every line feeds every other, and none of the energy is lost or made.
        for (int i = 0; i < lines; ++i)
            network[i].write (in[i & 1] * 0.5f + out[(size_t) i] - sum * (2.0f / lines));

        const auto a = (out[0] - out[2] + out[4] - out[6]) * 0.6f, b = (out[1] - out[3] + out[5] - out[7]) * 0.6f;
        above.write ((a + b) * 0.5f);
        float wet_[2] { a + echoes[0], b + echoes[1] };
        if (cutsHighs)
            for (int ch = 0; ch < 2; ++ch)
                wet_[ch] = dull.process (ch, wet_[ch]);
        const auto mid = (wet_[0] + wet_[1]) * 0.5f * quiet, side = (wet_[0] - wet_[1]) * 0.5f * wide.getNextValue() * quiet;
        left[n] = blend (left[n], mid + side, amount);
        right[n] = blend (right[n], mid - side, amount);
    }
}

//==============================================================================
SaturatorPlugin::SaturatorPlugin (te::PluginCreationInfo info) : EffectPlugin (info)
{
    kind = addFloat ("type", "Type", steps (6), 0.0f, names ({ "Tape", "Tube", "Clip", "Fold", "Fuzz", "Octave" }),
                      "Tape: soft and round. Tube: warmer, uneven top and bottom. Clip: hard edges. Fold: bends loud parts back over themselves. "
                      "Fuzz: thick and squashed flat. Octave: adds the note above.");
    drive = addFloat ("drive", "Drive", { 0.0f, 36.0f }, 6.0f, db, "How hard the sound is pushed into the curve.");
    tone = addFloat ("tone", "Tone", { -12.0f, 12.0f }, 0.0f, db, "Tilts the result darker or brighter.");
    output = addFloat ("output", "Output", { -24.0f, 12.0f }, 0.0f, db, "Level after the curve.");
    addMix (100.0f);
    more();
    bias = addFloat ("bias", "Bias", { 0.0f, 100.0f }, 0.0f, percent, "Pushes the sound off centre, so its top and bottom bend differently: richer, and spluttery when high.");
    keepLows = addFloat ("keepLows", "Keep lows", skewed (20.0f, 500.0f, 120.0f), 20.0f, offBelow (20.5f), "Below this the sound stays clean, so a bass keeps its weight.");
    autoLevel = addFloat ("autoLevel", "Auto level", toggle, 0.0f, onOff, "Keeps the result as loud as what went in, so Drive changes the tone and not the level.");
}

float SaturatorPlugin::shaped (float x, int curve)
{
    switch (curve)
    {
        case 1:  return x >= 0.0f ? std::tanh (x) : std::tanh (x * 0.7f) / 0.7f * 0.85f;
        case 2:  return juce::jlimit (-1.0f, 1.0f, x);
        case 3:  return std::sin (x * pi / 2.0f);
        case 4:  return std::copysign (1.0f - std::exp (-2.5f * std::abs (x)), x);
        case 5:  return std::tanh (0.5f * x + 1.2f * std::abs (x));
        default: return x / std::pow (1.0f + std::pow (std::abs (x), 2.5f), 0.4f);
    }
}

double SaturatorPlugin::getLatencySeconds() { return isEnabled() ? oversampling.getLatencyInSamples() / rate : 0.0; }

void SaturatorPlugin::prepare()
{
    oversampling.initProcessing (32);
    for (auto* gain : { &driveGain, &outputGain })
        gain->reset (rate, smoothingSeconds);
    start (lean, bias, rate);
    toneDb.reset (rate, smoothingSeconds);
    toneDb.setCurrentAndTargetValue (tone->getCurrentValue());
    driveGain.setCurrentAndTargetValue (dsp::dbToGain (drive->getCurrentValue()));
    outputGain.setCurrentAndTargetValue (dsp::dbToGain (output->getCurrentValue()));
    reset();
}

void SaturatorPlugin::reset()
{
    oversampling.reset();
    tilt.reset();
    blocker.reset();
    split.reset();
    before = after = 0.0f;
    // A first guess for Auto level, from what the curve does to a middling level, until there's sound to go by.
    const auto bent = std::abs (leaning (0.25f * dsp::dbToGain (drive->getCurrentValue()), curve(), bias->getCurrentValue() / 100.0f));
    matched = on (autoLevel) ? juce::jlimit (0.01f, 1.0f, 0.25f / std::max (1.0e-3f, bent)) : 1.0f;
}

void SaturatorPlugin::process (float* left, float* right, int samples)
{
    driveGain.setTargetValue (dsp::dbToGain (drive->getCurrentValue()));
    outputGain.setTargetValue (dsp::dbToGain (output->getCurrentValue()));
    const auto which = curve();
    toneDb.setTargetValue (tone->getCurrentValue());
    blocker.set (dsp::Biquad::Shape::highPass, rate * 2.0, 10.0, butterworth, 0.0);   // Tube's lopsided curve adds DC
    aim (lean, bias);
    const auto splits = keepLows->getCurrentValue() > 20.5f, matches = on (autoLevel);
    split.set (rate * 2.0, keepLows->getCurrentValue());
    const auto slow = 1.0f - dsp::coefficient (rate * 2.0, 200.0), ease = 1.0f - dsp::coefficient (rate * 2.0, 50.0);

    for (int start = 0; start < samples; start += 32)
    {
        const auto n = std::min (32, samples - start);
        // A high shelf up and the whole down by half of it: a tilt round 800 Hz.
        const auto leans = toneDb.skip (n);
        tilt.set (dsp::Biquad::Shape::highShelf, rate * 2.0, 800.0, butterworth, leans);
        const auto level = dsp::dbToGain (-leans / 2.0f);
        float* channels[] { left + start, right + start };
        juce::dsp::AudioBlock<float> block (channels, 2, (size_t) n);
        auto up = oversampling.processSamplesUp (block);
        for (int i = 0; i < (int) up.getNumSamples(); ++i)
        {
            if ((i & 1) == 0)
            {
                driveGain.getNextValue();
                lean.getNextValue();
                outputGain.getNextValue();
                wet.getNextValue();
            }
            for (int ch = 0; ch < 2; ++ch)
            {
                auto& x = up.getChannelPointer ((size_t) ch)[i];
                const auto low = split.low (ch, x), clean = splits ? low : 0.0f;
                const auto bent = blocker.process (ch, leaning ((x - clean) * driveGain.getCurrentValue(), which, lean.getCurrentValue()));
                if (matches)
                {
                    before += (juce::square (x - clean) - before) * slow;
                    after += (juce::square (bent) - after) * slow;
                }
                // Through a silence it stays where it was.
                const auto wanted = ! matches ? 1.0f : after > 1.0e-7f ? juce::jlimit (0.01f, 4.0f, std::sqrt (before / after)) : matched;
                matched += (wanted - matched) * ease;
                const auto y = tilt.process (ch, bent * matched + clean) * level * outputGain.getCurrentValue();
                x = blend (x, y, wet.getCurrentValue());   // inside, so the dry sound is as late as the wet
            }
        }
        oversampling.processSamplesDown (block);
    }
}

//==============================================================================
CrusherPlugin::CrusherPlugin (te::PluginCreationInfo info) : EffectPlugin (info)
{
    bits = addFloat ("bits", "Bits", { 1.0f, 16.0f }, 8.0f, [] (float v) { return juce::String (v, 1); }, "Fewer bits: grainier and noisier.");
    sampleRate = addFloat ("rate", "Rate", skewed (200.0f, 48000.0f, 6000.0f), 12000.0f, hz, "A lower sample rate: duller, with ringing overtones.");
    jitter = addFloat ("jitter", "Jitter", { 0.0f, 100.0f }, 0.0f, percent, "Makes the lower rate uneven, for a rougher sound.");
    addMix (100.0f);
}

void CrusherPlugin::process (float* left, float* right, int samples)
{
    const auto levels = std::pow (2.0f, bits->getCurrentValue() - 1.0f);
    const auto step = std::min (1.0, sampleRate->getCurrentValue() / rate);
    const auto loose = jitter->getCurrentValue() / 100.0f;
    for (int i = 0; i < samples; ++i)
    {
        if ((counter += step * (1.0 + loose * (random.nextFloat() - 0.5f))) >= 1.0)
        {
            counter -= std::floor (counter);
            held[0] = std::round (left[i] * levels) / levels;
            held[1] = std::round (right[i] * levels) / levels;
        }
        const auto amount = wet.getNextValue();
        left[i] = blend (left[i], held[0], amount);
        right[i] = blend (right[i], held[1], amount);
    }
}

//==============================================================================
ChorusPlugin::ChorusPlugin (te::PluginCreationInfo info) : EffectPlugin (info)
{
    mode = addFloat ("mode", "Type", steps (3), 0.0f, names ({ "Chorus", "Flanger", "Vibrato" }),
                     "Chorus: thicker, like several players. Flanger: a sweeping, jet-like comb. Vibrato: only the wobble in pitch.");
    speed = addFloat ("speed", "Speed", skewed (0.02f, 10.0f, 1.0f), 0.6f, slow, "How fast it moves.");
    depth = addFloat ("depth", "Depth", { 0.0f, 100.0f }, 45.0f, percent, "How far it moves.");
    feedback = addFloat ("feedback", "Feedback", { -95.0f, 95.0f }, 0.0f, percent, "Feeds the result back in, for a sharper sweep. Below zero sounds hollow.");
    width = addFloat ("width", "Width", { 0.0f, 100.0f }, 100.0f, percent, "How differently left and right move.");
    addMix (50.0f);
    section ("Timing");
    sync = addFloat ("sync", "Timing", toggle, 0.0f, synced, "Song: the movement follows the tempo, set by Note. Free: it's set by Speed.");
    note = addFloat ("note", "Note", rhythm::range(), (float) rhythm::bar, rhythm::name, "One sweep as a note length (when Timing is Song).");
    more();
    voices = addFloat ("voices", "Voices", { 1.0f, (float) mostVoices, 1.0f }, 1.0f, [] (float v) { return juce::String (juce::roundToInt (v)); }, "More copies, each at its own point in the movement: a wider, smoother ensemble.");
    keepLows = addFloat ("keepLows", "Keep lows", skewed (20.0f, 500.0f, 120.0f), 20.0f, offBelow (20.5f), "Below this the sound is left alone, so a bass stays solid.");
    either (sync, note, speed);
    unless (mix, mode, 2);   // Vibrato is all wet
}

void ChorusPlugin::aimAll()
{
    const auto which = juce::roundToInt (mode->getCurrentValue());
    const auto centreMs = which == 1 ? 2.6f : which == 2 ? 6.0f : 14.0f, sweepMs = which == 1 ? 2.4f : which == 2 ? 5.0f : 7.0f;
    centreNow.setTargetValue (centreMs * 0.001f * (float) rate);
    depthNow.setTargetValue (sweepMs * 0.001f * (float) rate * depth->getCurrentValue() / 100.0f);
    aim (back, feedback);
    apart.setTargetValue (width->getCurrentValue() / 100.0f * pi / 2.0f);
}

void ChorusPlugin::prepare()
{
    for (auto& line : lines)
        line.prepare ((int) (rate * 0.05));
    for (auto* v : { &depthNow, &centreNow, &back, &apart })
        v->reset (rate, 0.05);
    aimAll();
    settle ({ &depthNow, &centreNow, &back, &apart });
    for (int v = 0; v < mostVoices; ++v)
    {
        voiceLevels[(size_t) v].reset (rate, 0.05);
        voiceLevels[(size_t) v].setCurrentAndTargetValue (v < juce::roundToInt (voices->getCurrentValue()) ? 1.0f : 0.0f);
    }
    if (isVibrato())
        wet.setCurrentAndTargetValue (1.0f);
    reset();
}

void ChorusPlugin::reset()
{
    for (auto& line : lines)
        line.clear();
    fed[0] = fed[1] = 0.0f;
    dryLows.reset();
    wetLows.reset();
}

void ChorusPlugin::process (float* left, float* right, int samples)
{
    aimAll();
    if (isVibrato())   // all of it moves, whatever Mix says
        wet.setTargetValue (1.0f);
    const auto step = lfoStep (lfo, on (sync), speed->getCurrentValue(), note->getCurrentValue(), rate, bpm, beat, playing);
    const auto count = juce::roundToInt (voices->getCurrentValue());
    for (int v = 0; v < mostVoices; ++v)
        voiceLevels[(size_t) v].setTargetValue (v < count ? 1.0f : 0.0f);
    const auto splits = keepLows->getCurrentValue() > 20.5f;
    dryLows.set (rate, keepLows->getCurrentValue());
    wetLows.set (rate, keepLows->getCurrentValue());

    for (int i = 0; i < samples; ++i)
    {
        const auto phase = twoPi * (float) lfo.advance (step);
        const auto centre = centreNow.getNextValue(), sweep = depthNow.getNextValue(), backNow = back.getNextValue(), apartNow = apart.getNextValue();
        const auto amount = wet.getNextValue();
        std::array<float, mostVoices> levels;
        float sum = 0.0f;
        for (int v = 0; v < mostVoices; ++v)
            sum += levels[(size_t) v] = voiceLevels[(size_t) v].getNextValue();
        const auto each = 1.0f / std::sqrt (std::max (1.0f, sum));   // copies out of step add up as noise does
        float* channels[] { left + i, right + i };
        for (int ch = 0; ch < 2; ++ch)
        {
            auto& x = *channels[ch];
            lines[ch].write (x + tame (fed[ch] * backNow));
            float y = 0.0f;
            for (int v = 0; v < mostVoices; ++v)   // each a little further back than the last, at its own point in the sweep
                if (levels[(size_t) v] > 0.0f)
                    y += levels[(size_t) v] * lines[ch].read (std::max (1.0f, centre * (1.0f + 0.17f * (float) v) + sweep * std::sin (phase + (float) ch * apartNow + twoPi * (float) v / (float) mostVoices)));
            y *= each;
            fed[ch] = y;
            const auto dryLow = dryLows.low (ch, x), wetLow = wetLows.low (ch, y);
            if (splits)
                y += dryLow - wetLow;
            x = blend (x, y, amount);
        }
    }
}

//==============================================================================
PhaserPlugin::PhaserPlugin (te::PluginCreationInfo info) : EffectPlugin (info)
{
    sync = addFloat ("sync", "Timing", toggle, 0.0f, synced, "Song: the sweep follows the tempo, set by Note. Free: it's set by Speed.");
    speed = addFloat ("speed", "Speed", skewed (0.02f, 10.0f, 0.8f), 0.3f, slow, "How fast it sweeps (when Timing is Free).");
    note = addFloat ("note", "Note", rhythm::range(), (float) rhythm::bar, rhythm::name, "One sweep as a note length (when Timing is Song).");
    stages = addFloat ("stages", "Stages", { 2.0f, 12.0f, 2.0f }, 6.0f, [] (float v) { return juce::String (juce::roundToInt (v)); }, "More stages make more notches: a denser sweep.");
    centre = addFloat ("centre", "Centre", skewed (100.0f, 8000.0f, 900.0f), 900.0f, hz, "The middle of the sweep.");
    depth = addFloat ("depth", "Depth", { 0.0f, 100.0f }, 65.0f, percent, "How far it sweeps, up to two octaves each way.");
    feedback = addFloat ("feedback", "Feedback", { 0.0f, 95.0f }, 35.0f, percent, "Sharpens the notches.");
    width = addFloat ("width", "Width", { 0.0f, 100.0f }, 50.0f, percent, "How differently left and right sweep.");
    addMix (50.0f);
    either (sync, note, speed);
}

void PhaserPlugin::prepare()
{
    for (auto& level : stageLevels)
        level.reset (rate, smoothingSeconds);
    for (auto* v : { &middle, &far, &back, &apart })
        v->reset (rate, smoothingSeconds);
    aimAll();
    settle ({ &middle, &far, &back, &apart });
    for (auto& level : stageLevels)
        settle ({ &level });
    reset();
}

void PhaserPlugin::aimAll()
{
    middle.setTargetValue (centre->getCurrentValue());
    far.setTargetValue (2.0f * depth->getCurrentValue() / 100.0f);
    apart.setTargetValue (width->getCurrentValue() / 100.0f * pi);
    aim (back, feedback);
    for (int s = 0; s < mostStages; ++s)
        stageLevels[(size_t) s].setTargetValue (s < juce::roundToInt (stages->getCurrentValue()) ? 1.0f : 0.0f);
}

void PhaserPlugin::reset()
{
    for (auto& channel : memory)
        std::fill (std::begin (channel), std::end (channel), 0.0f);
    fed[0] = fed[1] = 0.0f;
}

void PhaserPlugin::process (float* left, float* right, int samples)
{
    const auto step = lfoStep (lfo, on (sync), speed->getCurrentValue(), note->getCurrentValue(), rate, bpm, beat, playing);
    aimAll();
    float* channels[] { left, right };
    float a[2] {};
    for (int i = 0; i < samples; ++i)
    {
        const auto phase = twoPi * (float) lfo.advance (step);
        const auto amount = wet.getNextValue(), centreNow = middle.getNextValue(), farNow = far.getNextValue(), backNow = back.getNextValue(), apartNow = apart.getNextValue();
        std::array<float, mostStages> levels;
        for (int s = 0; s < mostStages; ++s)
            levels[(size_t) s] = stageLevels[(size_t) s].getNextValue();
        for (int ch = 0; ch < 2; ++ch)
        {
            if ((i & 15) == 0)   // the filters move every 16 samples
            {
                const auto f = std::min (rate * 0.45, (double) centreNow * std::pow (2.0, farNow * std::sin (phase + (float) ch * apartNow)));
                const auto w = std::tan (juce::MathConstants<double>::pi * f / rate);
                a[ch] = (float) ((w - 1.0) / (w + 1.0));
            }
            auto& x = channels[ch][i];
            auto y = x + tame (fed[ch] * backNow);
            for (int s = 0; s < mostStages && levels[(size_t) s] > 0.0f; ++s)
            {
                auto& z = memory[ch][s];
                const auto out = a[ch] * y + z;
                z = y - a[ch] * out;
                y = blend (y, out, levels[(size_t) s]);
            }
            fed[ch] = y;
            x = blend (x, y, amount);
        }
    }
}

//==============================================================================
TremoloPlugin::TremoloPlugin (te::PluginCreationInfo info) : EffectPlugin (info)
{
    sync = addFloat ("sync", "Timing", toggle, 1.0f, synced, "Song: it follows the tempo, set by Note. Free: it's set by Speed.");
    note = addFloat ("note", "Note", rhythm::range(), (float) rhythm::eighth, rhythm::name, "One pulse as a note length (when Timing is Song).");
    speed = addFloat ("speed", "Speed", skewed (0.05f, 30.0f, 4.0f), 5.0f, slow, "How fast it pulses (when Timing is Free).");
    depth = addFloat ("depth", "Depth", { 0.0f, 100.0f }, 60.0f, percent, "How quiet it gets between pulses.");
    shape = addFloat ("shape", "Shape", { 0.0f, 100.0f }, 0.0f, percent, "From a smooth wave to a hard on-and-off chop.");
    stereo = addFloat ("stereo", "Stereo", { 0.0f, 100.0f }, 0.0f, percent, "At 100% left and right take turns: an auto-pan.");
    addMix (100.0f);
    either (sync, note, speed);
}

void TremoloPlugin::process (float* left, float* right, int samples)
{
    const auto step = lfoStep (lfo, on (sync), speed->getCurrentValue(), note->getCurrentValue(), rate, bpm, beat, playing);
    const auto glide = 1.0f - dsp::coefficient (rate, 0.8);   // even a hard chop doesn't click
    for (int i = 0; i < samples; ++i)
    {
        const auto phase = (float) lfo.advance (step);
        const auto amount = wet.getNextValue();
        float* channels[] { left + i, right + i };
        for (int ch = 0; ch < 2; ++ch)
        {
            gains[ch] += (level (phase, ch) - gains[ch]) * glide;
            *channels[ch] *= blend (1.0f, gains[ch], amount);
        }
    }
}

float TremoloPlugin::level (float phase, int channel) const
{
    const auto deep = depth->getCurrentValue() / 100.0f, hard = 1.0f + 40.0f * juce::square (shape->getCurrentValue() / 100.0f);
    const auto wave = std::tanh (std::cos (twoPi * phase + (float) channel * stereo->getCurrentValue() / 100.0f * pi) * hard) / std::tanh (hard);   // loudest on the beat
    return 1.0f - deep * 0.5f * (1.0f - wave);
}

//==============================================================================
FilterPlugin::FilterPlugin (te::PluginCreationInfo info) : EffectPlugin (info)
{
    mode = addFloat ("mode", "Type", steps (4), 0.0f, names ({ "Low pass", "Band pass", "High pass", "Notch" }), "Which part of the sound gets through.");
    cutoff = addFloat ("cutoff", "Cutoff", skewed (20.0f, 20000.0f, 900.0f), 1200.0f, hz, "Where the filter works.");
    resonance = addFloat ("resonance", "Resonance", { 0.0f, 100.0f }, 25.0f, percent, "A peak at the cutoff.");
    drive = addFloat ("drive", "Drive", { 0.0f, 24.0f }, 0.0f, db, "Pushes the sound into the filter for extra grit.");
    follow = addFloat ("follow", "Follow", { -100.0f, 100.0f }, 0.0f, percent, "Louder sounds move the cutoff up (or down, below zero): an auto-wah.");
    amount = addFloat ("lfo", "LFO", { -100.0f, 100.0f }, 0.0f, percent, "How far the LFO moves the cutoff.");
    sync = addFloat ("sync", "LFO timing", toggle, 1.0f, synced, "Song: the LFO follows the tempo, set by LFO note. Free: it's set by LFO speed.");
    note = addFloat ("note", "LFO note", rhythm::range(), (float) rhythm::quarter, rhythm::name, "One LFO cycle as a note length (when its timing is Song).");
    speed = addFloat ("speed", "LFO speed", skewed (0.02f, 20.0f, 1.5f), 1.0f, slow, "How fast the LFO moves (when its timing is Free).");
    addMix (100.0f);
    either (sync, note, speed);
}

void FilterPlugin::aimAll()
{
    logCutoff.setTargetValue (std::log2 (cutoff->getCurrentValue()));
    aim (peak, resonance);
    driveDb.setTargetValue (drive->getCurrentValue());
}

void FilterPlugin::prepare()
{
    for (auto* v : { &logCutoff, &peak, &driveDb })
        v->reset (rate / 16.0, smoothingSeconds);
    aimAll();
    settle ({ &logCutoff, &peak, &driveDb });
    reset();
}

void FilterPlugin::reset()
{
    filter.reset();
    envelope = 0.0f;
}

float FilterPlugin::responseDb (float frequency) const
{
    // The state variable filter's transfer function, s = j·frequency / cutoff.
    const auto x = frequency / cutoff->getCurrentValue(), k = 2.0f - 1.96f * resonance->getCurrentValue() / 100.0f;
    const auto below = std::sqrt (juce::square (1.0f - x * x) + juce::square (k * x));
    const float above[] { 1.0f, k * x, x * x, std::abs (1.0f - x * x) };
    return dsp::gainToDb (above[juce::jlimit (0, 3, juce::roundToInt (mode->getCurrentValue()))] / std::max (1.0e-6f, below));
}

void FilterPlugin::process (float* left, float* right, int samples)
{
    const auto step = lfoStep (lfo, on (sync), speed->getCurrentValue(), note->getCurrentValue(), rate, bpm, beat, playing);
    aimAll();
    const auto which = juce::roundToInt (mode->getCurrentValue());
    const auto rise = 1.0f - dsp::coefficient (rate, 5.0), fall = 1.0f - dsp::coefficient (rate, 120.0);
    const auto byLevel = follow->getCurrentValue() / 100.0f * 6.0f, byLfo = amount->getCurrentValue() / 100.0f * 4.0f;   // octaves
    float k = 2.0f;
    dsp::Push push (0.0f);
    float* channels[] { left, right };

    for (int i = 0; i < samples; ++i)
    {
        const auto level = std::max (std::abs (left[i]), std::abs (right[i]));
        envelope += (level - envelope) * (level > envelope ? rise : fall);
        const auto phase = (float) lfo.advance (step);
        if ((i & 15) == 0)
        {
            const auto octave = logCutoff.getNextValue() + byLevel * std::min (1.0f, envelope * 1.5f) + byLfo * std::sin (twoPi * phase);
            k = 2.0f - 1.96f * peak.getNextValue();
            filter.set (std::tan (pi * juce::jlimit (20.0f, (float) rate * 0.45f, std::exp2 (octave)) / (float) rate), k);
            push = dsp::Push (driveDb.getNextValue());
        }
        const auto wetNow = wet.getNextValue();
        for (int ch = 0; ch < 2; ++ch)
        {
            auto& x = channels[ch][i];
            const auto [low, band, high] = filter.process (ch, push (x));
            const auto y = which == 0 ? low : which == 1 ? band * k : which == 2 ? high : high + low;
            x = blend (x, y, wetNow);
        }
    }
}

//==============================================================================
PitchPlugin::PitchPlugin (te::PluginCreationInfo info) : EffectPlugin (info)
{
    semitones = addFloat ("semitones", "Pitch", { -24.0f, 24.0f, 1.0f }, 12.0f,
                          [] (float v) { return (v > 0 ? "+" : "") + juce::String (juce::roundToInt (v)) + " st"; }, "How far the sound moves, in semitones.");
    cents = addFloat ("cents", "Fine", { -100.0f, 100.0f }, 0.0f, [] (float v) { return juce::String (juce::roundToInt (v)) + " ct"; }, "Small pitch adjustment, in hundredths of a semitone.");
    detune = addFloat ("detune", "Spread", { 0.0f, 50.0f }, 0.0f, [] (float v) { return juce::String (juce::roundToInt (v)) + " ct"; }, "Left a little lower and right a little higher, for width.");
    window = addFloat ("window", "Window", { 10.0f, 150.0f }, 50.0f, ms, "Longer is smoother on held sounds; shorter is tighter on drums.");
    feedback = addFloat ("feedback", "Feedback", { 0.0f, 95.0f }, 0.0f, percent, "Feeds the shifted sound back in, so it keeps climbing or falling.");
    addMix (100.0f);
}

void PitchPlugin::prepare()
{
    for (auto& line : lines)
        line.prepare ((int) (rate * 0.32));
    span.reset (rate, 0.1);
    back.reset (rate, smoothingSeconds);
    for (auto& s : still)
        s.reset (rate, smoothingSeconds);
    aimAll();
    settle ({ &span, &back, &still[0], &still[1] });
    reset();
}

float PitchPlugin::shiftOf (int channel) const
{
    return semitones->getCurrentValue() + (cents->getCurrentValue() + detune->getCurrentValue() * (channel == 0 ? -1.0f : 1.0f)) / 100.0f;
}

void PitchPlugin::aimAll()
{
    span.setTargetValue (window->getCurrentValue() * 0.001f * (float) rate);
    aim (back, feedback);
    for (int ch = 0; ch < 2; ++ch)
        still[ch].setTargetValue (std::abs (shiftOf (ch)) < 0.001f ? 1.0f : 0.0f);
}

void PitchPlugin::reset()
{
    for (auto& line : lines)
        line.clear();
    taps[0] = taps[1] = 0.0;
    offsets[0][0] = offsets[0][1] = offsets[1][0] = offsets[1][1] = 0.0f;
    fed[0] = fed[1] = 0.0f;
}

StockPlugin::Readout PitchPlugin::getReadout() { return { juce::String (juce::roundToInt (window->getCurrentValue() / 2.0f)) + " ms behind" }; }

float PitchPlugin::align (float from, float other) const
{
    // The extra delay, up to 12 ms, where the last 10 ms read there look most like the tap still sounding.
    // It looks as finely at any sample rate, so a high one doesn't cost more.
    const auto most = (int) (rate * 0.012), length = (int) (rate * 0.010);
    const auto fine = std::max (1, juce::roundToInt (rate / 16000.0)), coarse = std::max (1, juce::roundToInt (rate / 4000.0));
    const auto mid = [this] (float delay) { return lines[0].read (delay) + lines[1].read (delay); };
    float best = -1.0f, offset = 0.0f;
    for (int lag = 0; lag < most; lag += fine)
    {
        float match = 0.0f, energy = 1.0e-9f;
        for (int k = 0; k < length; k += coarse)
        {
            const auto a = mid (from + (float) (lag + k)), b = mid (other + (float) k);
            match += a * b;
            energy += a * a;
        }
        if (const auto score = match / std::sqrt (energy); score > best)
        {
            best = score;
            offset = (float) lag;
        }
    }
    return offset;
}

void PitchPlugin::process (float* left, float* right, int samples)
{
    aimAll();
    double step[2];
    for (int ch = 0; ch < 2; ++ch)
        step[ch] = 1.0 - std::pow (2.0, shiftOf (ch) / 12.0);   // samples it falls behind (or gains) a sample
    float* channels[] { left, right };
    for (int i = 0; i < samples; ++i)
    {
        const auto amount = wet.getNextValue(), spanNow = span.getNextValue(), backNow = back.getNextValue();
        for (int ch = 0; ch < 2; ++ch)
        {
            auto& x = channels[ch][i];
            lines[ch].write (x + tame (fed[ch] * backNow));
            const auto second = [] (double p) { return (float) (p < 0.5 ? p + 0.5 : p - 0.5); };
            const auto before = taps[ch];
            taps[ch] += step[ch] / spanNow;
            const auto wrapped = taps[ch] < 0.0 || taps[ch] >= 1.0;
            taps[ch] -= std::floor (taps[ch]);
            const auto a = (float) taps[ch], b = second (taps[ch]);
            if (wrapped)   // each tap is silent as it jumps back, and picks its place then
                offsets[ch][0] = align (1.0f + a * spanNow, 1.0f + b * spanNow + offsets[ch][1]);
            else if ((before < 0.5) != (taps[ch] < 0.5))
                offsets[ch][1] = align (1.0f + b * spanNow, 1.0f + a * spanNow + offsets[ch][0]);
            const auto fade = 0.5f - 0.5f * std::cos (twoPi * a);
            fed[ch] = lines[ch].read (1.0f + a * spanNow + offsets[ch][0]) * fade + lines[ch].read (1.0f + b * spanNow + offsets[ch][1]) * (1.0f - fade);
            // Not moved: one steady reader, as late as the two are on average. They would stop where they were and comb.
            if (const auto rest = still[ch].getNextValue(); rest > 0.0f)
                fed[ch] = blend (fed[ch], lines[ch].read (1.0f + spanNow * 0.5f), rest);
            x = blend (x, fed[ch], amount);
        }
    }
}

te::Plugin* transposeInput (te::AudioTrack& track)
{
    const auto chain = deviceChain (track);
    if (auto* first = dynamic_cast<PitchPlugin*> (chain.getFirst()))
        return first;
    auto plugin = track.edit.getPluginCache().createNewPlugin (PitchPlugin::xmlTypeName, {});
    auto& pitch = dynamic_cast<PitchPlugin&> (*plugin);
    setValue (*pitch.semitones, 0.0f);   // not setParameter without a notification, which never reaches the song
    setValue (*pitch.window, 30.0f);   // DRAFT: 15 ms behind, still clean on a low guitar string
    auto* added = insertDevice (track, plugin);
    if (! chain.isEmpty())
        moveDevices (track, { added }, chain.getFirst(), {});
    return added;
}

//==============================================================================
GatePlugin::GatePlugin (te::PluginCreationInfo info) : EffectPlugin (info)
{
    threshold = addFloat ("threshold", "Threshold", { -80.0f, 0.0f }, -40.0f, db, "Sounds louder than this open the gate.");
    attack = addFloat ("attack", "Attack", skewed (0.05f, 50.0f, 3.0f), 0.5f, ms, "How fast it opens.");
    holdTime = addFloat ("hold", "Hold", skewed (0.0f, 500.0f, 60.0f), 30.0f, ms, "How long it stays open after the sound drops.");
    release = addFloat ("release", "Release", skewed (5.0f, 2000.0f, 150.0f), 100.0f, ms, "How slowly it closes.");
    range = addFloat ("range", "Range", { -80.0f, 0.0f }, -80.0f, db, "How far down it turns what it shuts out.");
    addMix (100.0f);
}

void GatePlugin::process (float* left, float* right, int samples)
{
    const auto opens = dsp::dbToGain (threshold->getCurrentValue()), closes = opens * 0.7f;   // 3 dB apart, so it doesn't chatter
    const auto up = 1.0f - dsp::coefficient (rate, attack->getCurrentValue()), down = 1.0f - dsp::coefficient (rate, release->getCurrentValue());
    const auto fall = dsp::coefficient (rate, 10.0);
    const auto shut = dsp::dbToGain (range->getCurrentValue());
    const auto holds = (int) (holdTime->getCurrentValue() * 0.001 * rate);
    float lowest = 1.0f;
    for (int i = 0; i < samples; ++i)
    {
        level = std::max ({ std::abs (left[i]), std::abs (right[i]), level * fall });
        if (level >= opens)
        {
            open = true;
            heldFor = holds;
        }
        else if (level < closes && open && --heldFor <= 0)
        {
            open = false;
        }
        const auto target = open ? 1.0f : shut;
        gain += (target - gain) * (target > gain ? up : down);
        lowest = std::min (lowest, gain);
        const auto g = blend (1.0f, gain, wet.getNextValue());
        left[i] *= g;
        right[i] *= g;
    }
    reduction = std::min (99.9f, -dsp::gainToDb (std::max (1.0e-4f, lowest)));
}

//==============================================================================
const std::vector<EffectKind>& effectKinds()
{
    static const std::vector<EffectKind> all {
        { EqPlugin::xmlTypeName, EqPlugin::getPluginName(), "Tone" },
        { FilterPlugin::xmlTypeName, FilterPlugin::getPluginName(), "Tone" },
        { CompressorPlugin::xmlTypeName, CompressorPlugin::getPluginName(), "Dynamics" },
        { LimiterPlugin::xmlTypeName, LimiterPlugin::getPluginName(), "Dynamics" },
        { GatePlugin::xmlTypeName, GatePlugin::getPluginName(), "Dynamics" },
        { ReverbPlugin::xmlTypeName, ReverbPlugin::getPluginName(), "Space and time" },
        { DelayPlugin::xmlTypeName, DelayPlugin::getPluginName(), "Space and time" },
        { SaturatorPlugin::xmlTypeName, SaturatorPlugin::getPluginName(), "Colour" },
        { CrusherPlugin::xmlTypeName, CrusherPlugin::getPluginName(), "Colour" },
        { ChorusPlugin::xmlTypeName, ChorusPlugin::getPluginName(), "Movement" },
        { PhaserPlugin::xmlTypeName, PhaserPlugin::getPluginName(), "Movement" },
        { TremoloPlugin::xmlTypeName, TremoloPlugin::getPluginName(), "Movement" },
        { PitchPlugin::xmlTypeName, PitchPlugin::getPluginName(), "Pitch" },
        { VocoderPlugin::xmlTypeName, VocoderPlugin::getPluginName(), "Pitch" } };
    return all;
}

void registerEffects (te::PluginManager& plugins)
{
    plugins.createBuiltInType<DelayPlugin>();
    plugins.createBuiltInType<ReverbPlugin>();
    plugins.createBuiltInType<SaturatorPlugin>();
    plugins.createBuiltInType<CrusherPlugin>();
    plugins.createBuiltInType<ChorusPlugin>();
    plugins.createBuiltInType<PhaserPlugin>();
    plugins.createBuiltInType<TremoloPlugin>();
    plugins.createBuiltInType<FilterPlugin>();
    plugins.createBuiltInType<PitchPlugin>();
    plugins.createBuiltInType<GatePlugin>();
    plugins.createBuiltInType<VocoderPlugin>();
}
} // namespace wwd
