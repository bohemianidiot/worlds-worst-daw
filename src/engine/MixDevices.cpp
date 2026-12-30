#include "MixDevices.h"
#include <numeric>

namespace wwd
{
using namespace stock;

namespace
{
constexpr int chunk = 32;                   // the EQ recomputes its smoothed filters every 32 samples

/** Output and input in one place: Tracktion always hands a plugin at least two channels. */
bool stereo (const te::PluginRenderContext& fc) { return fc.destBuffer != nullptr && fc.destBuffer->getNumChannels() >= 2; }
} // namespace

//==============================================================================
void StockPlugin::selectableAboutToBeDeleted()
{
    for (auto* param : getAutomatableParameters())
        param->detachFromCurrentValue();
    te::Plugin::selectableAboutToBeDeleted();
}

te::AutomatableParameter::Ptr StockPlugin::addFloat (const juce::String& id, const juce::String& name,
                                                     juce::NormalisableRange<float> range, float defaultValue,
                                                     std::function<juce::String (float)> text, const juce::String& tooltip)
{
    if (tooltip.isNotEmpty())
        tooltips[id] = tooltip;
    if (currentSection.isNotEmpty())
        sections[id] = currentSection;
    auto& value = values.emplace_back();
    value.referTo (state, id, getUndoManager(), defaultValue);
    auto param = addParam (id, name, range, std::move (text), [] (const juce::String& s) { return s.getFloatValue(); });
    param->attachToCurrentValue (value);
    return param;
}

juce::String StockPlugin::describe (const te::AutomatableParameter& param) const
{
    const auto found = tooltips.find (param.paramID);
    return found != tooltips.end() ? found->second : juce::String();
}

bool StockPlugin::isInUse (const te::AutomatableParameter& param) const
{
    return std::none_of (choices.begin(), choices.end(), [&] (const Choice& c)
    {
        return &param == c.param && (juce::roundToInt (c.which->getCurrentBaseValue()) == c.choice) != c.shown;
    });
}

void StockPlugin::valueTreePropertyChanged (juce::ValueTree& tree, const juce::Identifier& i)
{
    te::Plugin::valueTreePropertyChanged (tree, i);
    if (tree != state || i != te::IDs::enabled)
        return;
    switched (tree.getProperty (i, true));
    if (looksAhead())
        edit.restartPlayback();
}

juce::String StockPlugin::labelOf (const te::AutomatableParameter& param) const
{
    const auto name = param.getParameterName(), group = sectionOf (param) + " ";
    if (! name.startsWith (group))
        return name;
    const auto rest = name.substring (group.length());
    return rest.substring (0, 1).toUpperCase() + rest.substring (1);
}

juce::String StockPlugin::sectionOf (const te::AutomatableParameter& param) const
{
    const auto found = sections.find (param.paramID);
    return found != sections.end() ? found->second : juce::String();
}

namespace
{
const juce::Identifier flippedSections ("flippedSections");   // the groups that aren't as they start
} // namespace

bool StockPlugin::isSectionFolded (const juce::String& name) const
{
    return juce::StringArray::fromLines (state[flippedSections].toString()).contains (name) != foldedAtFirst.contains (name);
}

void StockPlugin::setSectionFolded (const juce::String& name, bool folded)
{
    auto flipped = juce::StringArray::fromLines (state[flippedSections].toString());
    flipped.removeEmptyStrings();
    if (folded != foldedAtFirst.contains (name))
        flipped.addIfNotAlreadyThere (name);
    else
        flipped.removeString (name);
    state.setProperty (flippedSections, flipped.joinIntoString ("\n"), nullptr);
}

//==============================================================================
const char* EqPlugin::xmlTypeName = "wwdEq";   // prefixed: Tracktion's built-ins use plain names ("compressor")

namespace
{
using Shape = dsp::Biquad::Shape;

struct BandSpec
{
    const char* id;
    const char* label;   // its group on the card, and what its controls' names start with (DRAFT)
    Shape shape;
    float frequency, q;
    bool isCut, on;
};

// DRAFT defaults: cuts off at the edges of hearing, the rest on and flat.
const BandSpec bandSpecs[] = {
    { "lowCut",    "Low cut", Shape::highPass,  30.0f,    0.0f, true,  false },
    { "lowShelf",  "Low shelf", Shape::lowShelf,  100.0f,   0.71f, false, true },
    { "bell1",     "Bell 1", Shape::bell,      400.0f,   1.0f, false, true },
    { "bell2",     "Bell 2", Shape::bell,      2500.0f,  1.0f, false, true },
    { "highShelf", "High shelf", Shape::highShelf, 8000.0f,  0.71f, false, true },
    { "highCut",   "High cut", Shape::lowPass,   18000.0f, 0.0f, true,  false },
};
} // namespace

EqPlugin::EqPlugin (te::PluginCreationInfo info) : StockPlugin (info)
{
    for (size_t i = 0; i < bands.size(); ++i)
    {
        const auto& spec = bandSpecs[i];
        auto& band = bands[i];
        const juce::String id (spec.id), label (spec.label);
        section (label);
        band.on = addFloat (id + "On", label + " on", toggle, spec.on ? 1.0f : 0.0f, onOff, "Turns this band on or off.");
        band.frequency = addFloat (id + "Freq", label + " freq", skewed (20.0f, 20000.0f, 632.0f), spec.frequency, hz, "Where in the sound this band works.");
        if (spec.isCut)
        {
            band.q = addFloat (id + "Slope", label + " slope", toggle, 0.0f,
                               [] (float v) { return juce::String (v >= 0.5f ? "24" : "12") + " dB/oct"; }, "How steeply it cuts.");
        }
        else
        {
            band.gain = addFloat (id + "Gain", label + " gain", { -18.0f, 18.0f }, 0.0f, db, "How much it turns that part up or down.");
            band.q = addFloat (id + "Q", label + " Q", skewed (0.1f, 10.0f, 1.0f), spec.q,
                               [] (float v) { return juce::String (v, 2); }, "How narrow the band is: higher touches less around it.");
        }
    }
    section ("Output");
    output = addFloat ("output", "Output", { -18.0f, 18.0f }, 0.0f, db, "How loud it comes out, after every band: to match how loud it was going in.");
}

EqPlugin::~EqPlugin()
{
    notifyListenersOfDeletion();
}

void EqPlugin::initialise (const te::PluginInitialisationInfo& info)
{
    rate = info.sampleRate;
    for (size_t i = 0; i < bands.size(); ++i)
    {
        auto& band = bands[i];
        for (auto* smoothed : { &band.logFrequency, &band.smoothedGain, &band.smoothedQ })
            smoothed->reset (rate / chunk, smoothingSeconds);   // stepped once per chunk
        const auto [logFrequency, gain, q] = targetsFor (i);
        band.logFrequency.setCurrentAndTargetValue (logFrequency);
        band.smoothedGain.setCurrentAndTargetValue (gain);
        band.smoothedQ.setCurrentAndTargetValue (q);
        band.engaged.reset (rate / chunk, smoothingSeconds);
        band.engaged.setCurrentAndTargetValue (! isCut (i) || isOn (i) ? 1.0f : 0.0f);
    }
    outputGain.reset (rate, smoothingSeconds);
    outputGain.setCurrentAndTargetValue (dsp::dbToGain (output->getCurrentValue()));
    reset();
    updateFilters (0);
}

void EqPlugin::reset()
{
    for (auto& band : bands)
        for (auto& stage : band.stages)
            stage.reset();
}

std::tuple<float, float, float> EqPlugin::targetsFor (size_t i) const
{
    const auto& band = bands[i];
    const auto& spec = bandSpecs[i];
    // Switching a shelf or bell off glides its gain to flat, so it doesn't click.
    const auto gain = spec.isCut || band.on->getCurrentValue() < 0.5f ? 0.0f : band.gain->getCurrentValue();
    return { std::log (band.frequency->getCurrentValue()), gain, band.q->getCurrentValue() };
}

void EqPlugin::updateFilters (int steps)
{
    for (size_t i = 0; i < bands.size(); ++i)
    {
        auto& band = bands[i];
        const auto [logFrequency, targetGain, targetQ] = targetsFor (i);
        band.logFrequency.setTargetValue (logFrequency);
        band.smoothedGain.setTargetValue (targetGain);
        band.smoothedQ.setTargetValue (targetQ);

        const auto frequency = std::exp ((double) band.logFrequency.skip (steps));
        const auto gain = (double) band.smoothedGain.skip (steps);
        const auto q = (double) band.smoothedQ.skip (steps);
        setStages (i, band.stages, rate, frequency, q, gain);
    }
}

int EqPlugin::setStages (size_t i, dsp::Biquad (&stages)[2], double atRate, double frequency, double q, double gain) const
{
    const auto& spec = bandSpecs[i];
    if (! spec.isCut)
    {
        stages[0].set (spec.shape, atRate, frequency, q, gain);
        return 1;
    }
    // A cut's slope, 0 to 1: Butterworth at 12 dB/oct, 4th-order Butterworth at 24. Between them only while it's switched.
    stages[0].set (spec.shape, atRate, frequency, 0.7071 + (0.5412 - 0.7071) * q, 0.0);
    stages[1].set (spec.shape, atRate, frequency, 1.3066, 0.0);
    return q > 0.0 ? 2 : 1;
}

double EqPlugin::responseDb (double frequency) const
{
    double total = 0.0;
    for (size_t i = 0; i < bands.size(); ++i)
    {
        if (! isOn (i))
            continue;
        const auto [logFrequency, gain, q] = targetsFor (i);
        dsp::Biquad stages[2];
        for (int s = 0, n = setStages (i, stages, rate, std::exp ((double) logFrequency), q, gain); s < n; ++s)
            total += stages[s].magnitudeDb (frequency, rate);
    }
    return total;
}

bool EqPlugin::isOn (size_t i) const
{
    return bands[i].on->getCurrentValue() >= 0.5f;
}

bool EqPlugin::isCut (size_t i)
{
    return bandSpecs[i].isCut;
}

void EqPlugin::applyToBuffer (const te::PluginRenderContext& fc)
{
    if (! stereo (fc))
        return;

    SCOPED_REALTIME_CHECK
    begin();
    cleanInput (fc);
    for (int start = 0; start < fc.bufferNumSamples; start += chunk)
    {
        const auto n = std::min (chunk, fc.bufferNumSamples - start);
        updateFilters (1);

        for (size_t i = 0; i < bands.size(); ++i)
        {
            auto& band = bands[i];
            const auto cut = isCut (i);
            band.engaged.setTargetValue (! cut || isOn (i) ? 1.0f : 0.0f);
            const auto was = band.engaged.getCurrentValue(), now = band.engaged.skip (1);
            if (was <= 0.0f && now <= 0.0f)   // off: it starts from silence when it's next switched on
            {
                for (auto& stage : band.stages)
                    stage.reset();
                continue;
            }
            const auto steepness = cut ? band.smoothedQ.getCurrentValue() : 0.0f;
            if (steepness <= 0.0f)
                band.stages[1].reset();
            for (int ch = 0; ch < 2; ++ch)
            {
                auto* data = fc.destBuffer->getWritePointer (ch, fc.bufferStartSample + start);
                for (int j = 0; j < n; ++j)
                {
                    auto y = band.stages[0].process (ch, data[j]);
                    if (steepness > 0.0f)
                        y += (band.stages[1].process (ch, y) - y) * steepness;
                    data[j] += (y - data[j]) * (was + (now - was) * (float) (j + 1) / (float) n);
                }
            }
        }
    }
    outputGain.setTargetValue (dsp::dbToGain (output->getCurrentValue()));
    if (outputGain.isSmoothing() || outputGain.getCurrentValue() != 1.0f)
        for (int j = 0; j < fc.bufferNumSamples; ++j)
        {
            const auto gain = outputGain.getNextValue();
            for (int ch = 0; ch < 2; ++ch)
                *fc.destBuffer->getWritePointer (ch, fc.bufferStartSample + j) *= gain;
        }
    levelOut.write (fc.destBuffer->getReadPointer (0, fc.bufferStartSample), fc.destBuffer->getReadPointer (1, fc.bufferStartSample), fc.bufferNumSamples);
    heard.write (fc.destBuffer->getReadPointer (0, fc.bufferStartSample), fc.destBuffer->getReadPointer (1, fc.bufferStartSample), fc.bufferNumSamples);
}

//==============================================================================
const char* CompressorPlugin::xmlTypeName = "wwdCompressor";

float CompressorPlugin::outputDb (float inputDb) const
{
    // The same gain applyToBuffer applies once the envelope settles: compressed and made up, then blended with the dry.
    const auto slope = 1.0f - 1.0f / ratio->getCurrentValue();
    const auto reduction = dsp::softKneeReduction (inputDb - threshold->getCurrentValue(), knee->getCurrentValue(), slope);
    const auto amount = mix->getCurrentValue() / 100.0f;
    return inputDb + dsp::gainToDb ((1.0f - amount) + amount * dsp::dbToGain (makeup->getCurrentValue() - reduction));
}

CompressorPlugin::CompressorPlugin (te::PluginCreationInfo info) : StockPlugin (info)
{
    // DRAFT defaults.
    threshold = addFloat ("threshold", "Threshold", { -60.0f, 0.0f }, -18.0f, db, "Sounds louder than this are turned down.");
    ratio = addFloat ("ratio", "Ratio", skewed (1.0f, 20.0f, 4.0f), 4.0f, [] (float v) { return juce::String (v, 1) + ":1"; }, "How firmly: at 4:1, four dB over the threshold comes out as one.");
    attack = addFloat ("attack", "Attack", skewed (0.1f, 100.0f, 10.0f), 10.0f, ms, "How fast it turns down. Slower lets the front of a hit through.");
    release = addFloat ("release", "Release", skewed (10.0f, 1000.0f, 100.0f), 100.0f, ms, "How fast it lets go again.");
    knee = addFloat ("knee", "Knee", { 0.0f, 12.0f }, 6.0f, db, "How gradually it starts working around the threshold.");
    makeup = addFloat ("makeup", "Makeup", { 0.0f, 24.0f }, 0.0f, db, "Turns the result back up.");
    mix = addFloat ("mix", "Mix", { 0.0f, 100.0f }, 100.0f, percent, "How much of the effect you hear against the untouched sound.");
}

CompressorPlugin::~CompressorPlugin()
{
    notifyListenersOfDeletion();
}

void CompressorPlugin::getChannelNames (juce::StringArray* ins, juce::StringArray* outs)
{
    if (ins != nullptr)
        *ins = { "Left", "Right", "Sidechain left", "Sidechain right" };
    if (outs != nullptr)
        *outs = { "Left", "Right" };
}

void CompressorPlugin::reset()
{
    envelope = reductionDb = 0.0f;
    gainReduction = 0.0f;
}

void CompressorPlugin::initialise (const te::PluginInitialisationInfo& info)
{
    rate = info.sampleRate;
    initialiseWithoutStopping (info);
    reset();
    makeupGain.reset (rate, smoothingSeconds);
    wet.reset (rate, smoothingSeconds);
    makeupGain.setCurrentAndTargetValue (dsp::dbToGain (makeup->getCurrentValue()));
    wet.setCurrentAndTargetValue (mix->getCurrentValue() / 100.0f);
}

void CompressorPlugin::initialiseWithoutStopping (const te::PluginInitialisationInfo&)
{
    // Read here, not on the audio thread. Picking a source rebuilds the playback graph, which calls this (and only
    // this, while the song is open: Tracktion runs initialise once per plugin until it's released).
    isKeyed = getSidechainSourceID().isValid();
}

void CompressorPlugin::applyToBuffer (const te::PluginRenderContext& fc)
{
    if (! stereo (fc))
        return;

    SCOPED_REALTIME_CHECK
    begin();
    cleanInput (fc);
    auto* left = fc.destBuffer->getWritePointer (0, fc.bufferStartSample);
    auto* right = fc.destBuffer->getWritePointer (1, fc.bufferStartSample);

    // With a sidechain source, Tracktion appends its two channels after ours (wires 2→2, 3→3, 0-based).
    const bool keyed = isKeyed.load() && fc.destBuffer->getNumChannels() >= 4;
    const auto* keyLeft = keyed ? fc.destBuffer->getReadPointer (2, fc.bufferStartSample) : left;
    const auto* keyRight = keyed ? fc.destBuffer->getReadPointer (3, fc.bufferStartSample) : right;
    detected.write (keyLeft, keyRight, fc.bufferNumSamples);
    const auto thresholdDb = threshold->getCurrentValue(), slope = 1.0f - 1.0f / ratio->getCurrentValue();
    const auto kneeDb = knee->getCurrentValue();
    const auto attackCoef = dsp::coefficient (rate, attack->getCurrentValue());
    const auto releaseCoef = dsp::coefficient (rate, release->getCurrentValue());
    makeupGain.setTargetValue (dsp::dbToGain (makeup->getCurrentValue()));
    wet.setTargetValue (mix->getCurrentValue() / 100.0f);
    float largest = 0.0f;

    for (int i = 0; i < fc.bufferNumSamples; ++i)
    {
        // Peak detector: jumps to a new peak, falls at the release rate, so a steady tone reads as its peak.
        const auto peak = std::max (std::abs (keyLeft[i]), std::abs (keyRight[i]));
        envelope = peak > envelope ? peak : envelope * releaseCoef;

        const auto target = dsp::softKneeReduction (dsp::gainToDb (envelope) - thresholdDb, kneeDb, slope);

        const auto coef = target > reductionDb ? attackCoef : releaseCoef;
        reductionDb = coef * reductionDb + (1.0f - coef) * target;
        largest = std::max (largest, reductionDb);

        const auto amount = wet.getNextValue();
        const auto gain = (1.0f - amount) + amount * dsp::dbToGain (-reductionDb) * makeupGain.getNextValue();
        left[i] *= gain;
        right[i] *= gain;
    }

    gainReduction = largest;
    levelOut.write (left, right, fc.bufferNumSamples);
}

//==============================================================================
const char* LimiterPlugin::xmlTypeName = "wwdLimiter";

LimiterPlugin::LimiterPlugin (te::PluginCreationInfo info) : StockPlugin (info)
{
    boost = addFloat ("boost", "Boost", { 0.0f, 24.0f }, 0.0f, db, "Turns the sound up before the limit: louder, never over the ceiling.");
    ceiling = addFloat ("ceiling", "Ceiling", { -12.0f, 0.0f }, -1.0f, db, "The loudest it ever gets.");   // DRAFT default
    release = addFloat ("release", "Release", skewed (1.0f, 500.0f, 50.0f), 50.0f, ms, "How fast it lets go after a peak.");
}

LimiterPlugin::~LimiterPlugin()
{
    notifyListenersOfDeletion();
}

double LimiterPlugin::getLatencySeconds()
{
    return isEnabled() ? lookahead / rate : 0.0;
}

void LimiterPlugin::initialise (const te::PluginInitialisationInfo& info)
{
    rate = info.sampleRate;
    lookahead = std::max (1, juce::roundToInt (lookaheadSeconds * rate));
    delayLine.setSize (2, lookahead);
    targets.resize ((size_t) lookahead + 1);
    minima.resize ((size_t) lookahead);
    boostGain.reset (rate, smoothingSeconds);
    boostGain.setCurrentAndTargetValue (dsp::dbToGain (boost->getCurrentValue()));
    reset();
}

void LimiterPlugin::reset()
{
    delayLine.clear();
    std::fill (targets.begin(), targets.end(), 1.0f);
    std::fill (minima.begin(), minima.end(), 1.0f);
    minimaSum = (double) minima.size();
    writePos = targetPos = 0;
    gain = 1.0f;
    gainReduction = 0.0f;
}

void LimiterPlugin::applyToBuffer (const te::PluginRenderContext& fc)
{
    if (! stereo (fc))
        return;

    SCOPED_REALTIME_CHECK
    begin();
    cleanInput (fc);
    auto* left = fc.destBuffer->getWritePointer (0, fc.bufferStartSample);
    auto* right = fc.destBuffer->getWritePointer (1, fc.bufferStartSample);
    auto* delayedL = delayLine.getWritePointer (0);
    auto* delayedR = delayLine.getWritePointer (1);
    const auto limit = dsp::dbToGain (ceiling->getCurrentValue());
    const auto releaseCoef = dsp::coefficient (rate, release->getCurrentValue());
    float smallestGain = 1.0f;
    boostGain.setTargetValue (dsp::dbToGain (boost->getCurrentValue()));

    for (int i = 0; i < fc.bufferNumSamples; ++i)
    {
        const auto pushed = boostGain.getNextValue();
        left[i] *= pushed;
        right[i] *= pushed;

        // The gain each incoming sample needs, then the smallest over the lookahead window...
        const auto peak = std::max (std::abs (left[i]), std::abs (right[i]));
        targets[(size_t) targetPos] = peak > limit ? limit / peak : 1.0f;
        targetPos = (targetPos + 1) % (int) targets.size();
        const auto smallest = *std::min_element (targets.begin(), targets.end());

        // ...averaged over the lookahead, so the gain ramps down in time and is never above what the delayed sample
        // needs: each of the last `lookahead` minima covers it.
        auto& oldest = minima[(size_t) writePos];
        minimaSum += smallest - oldest;
        oldest = smallest;
        const auto ramp = (float) (minimaSum / lookahead);
        gain = ramp < gain ? ramp : gain + (ramp - gain) * (1.0f - releaseCoef);
        smallestGain = std::min (smallestGain, gain);

        const auto outL = delayedL[writePos] * gain, outR = delayedR[writePos] * gain;
        delayedL[writePos] = left[i];
        delayedR[writePos] = right[i];
        left[i] = outL;
        right[i] = outR;
        if (++writePos == lookahead)
        {
            writePos = 0;
            minimaSum = std::accumulate (minima.begin(), minima.end(), 0.0);   // drop the running sum's rounding drift
        }
    }

    gainReduction = -dsp::gainToDb (smallestGain);
    levelOut.write (left, right, fc.bufferNumSamples);
}
} // namespace wwd
