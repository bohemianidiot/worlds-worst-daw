#include "Vocoder.h"

namespace wwd
{
using namespace stock;

namespace
{
constexpr double lowest = 90.0, highest = 9000.0;   // Hz: where speech is
constexpr float quiet = 0.002f;                     // a carrier band under this isn't turned up to meet the voice (it's noise)

struct Shape { const char* name; std::array<int, 4> semitones; int notes; };
constexpr std::array<Shape, 6> shapes { { { "One note", { 0 }, 1 }, { "Octaves", { -12, 0, 12 }, 3 }, { "Fifth", { 0, 7, 12 }, 3 },
                                         { "Minor", { 0, 3, 7, 12 }, 4 }, { "Major", { 0, 4, 7, 12 }, 4 }, { "Minor 7", { 0, 3, 7, 10 }, 4 } } };

/** Each semitone from an octave down to an octave up, as a ratio. */
const std::array<double, 25> noteRatios = []
{
    std::array<double, 25> r {};
    for (int i = 0; i < 25; ++i)
        r[(size_t) i] = std::pow (2.0, (i - 12) / 12.0);
    return r;
}();

/** A saw with its corner rounded over one sample either side, so high notes don't fold back as harshly. */
float saw (double phase, double step)
{
    auto x = 2.0 * phase - 1.0;
    if (phase < step)
        x -= (phase / step) * (2.0 - phase / step) - 1.0;
    else if (phase > 1.0 - step)
    {
        const auto t = (phase - 1.0) / step;
        x -= t * t + 2.0 * t + 1.0;
    }
    return (float) x;
}
} // namespace

VocoderPlugin::VocoderPlugin (te::PluginCreationInfo info) : EffectPlugin (info)
{
    // DRAFT ranges and defaults.
    section ("Voice");
    bands = addFloat ("bands", "Bands", { 4.0f, (float) mostBands, 1.0f }, 20.0f, [] (float v) { return juce::String (juce::roundToInt (v)); },
                      "How finely the voice is copied: few sound like a robot, many are easier to understand.");
    formant = addFloat ("formant", "Formant", { -12.0f, 12.0f }, 0.0f, [] (float v) { return (v > 0.0f ? "+" : "") + juce::String (v, 1) + " st"; },
                        "Moves the voice's character down (bigger) or up (smaller) without changing the notes.");
    attack = addFloat ("attack", "Attack", skewed (0.5f, 100.0f, 10.0f), 4.0f, [] (float v) { return juce::String (v, 1) + " ms"; }, "How fast each band opens when the voice comes in.");
    release = addFloat ("release", "Release", skewed (5.0f, 1000.0f, 100.0f), 50.0f, [] (float v) { return juce::String (juce::roundToInt (v)) + " ms"; },
                        "How slowly each band closes after the voice: longer smears words into a pad.");
    consonants = addFloat ("consonants", "Consonants", { 0.0f, 100.0f }, 35.0f, percent, "Lets the voice's own s, t and k through, so words stay clear.");
    section ("Own sound");
    note = addFloat ("note", "Note", { 24.0f, 72.0f, 1.0f }, 45.0f, [] (float v) { return juce::MidiMessage::getMidiNoteName (juce::roundToInt (v), true, true, 4); },
                     "The note it plays. Pick a track as the sidechain, such as a synth, to play that through the voice instead.");
    chord = addFloat ("chord", "Chord", { 0.0f, (float) shapes.size() - 1.0f, 1.0f }, 0.0f,
                      [] (float v) { return juce::String (shapes[(size_t) juce::jlimit (0, (int) shapes.size() - 1, juce::roundToInt (v))].name); }, "The notes it plays from Note up.");
    noise = addFloat ("noise", "Noise", { 0.0f, 100.0f }, 0.0f, percent, "Notes at 0%, a whisper at 100%.");
    section ("Out");
    output = addFloat ("output", "Output", { -24.0f, 24.0f }, 0.0f, db, "How loud the effect is.");
    addMix (100.0f);
}

void VocoderPlugin::getChannelNames (juce::StringArray* ins, juce::StringArray* outs)
{
    if (ins != nullptr)
        *ins = { "Left", "Right", "Sidechain left", "Sidechain right" };
    if (outs != nullptr)
        *outs = { "Left", "Right" };
}

void VocoderPlugin::Band::set (double sampleRate, double frequency, double q)
{
    const auto w = juce::MathConstants<double>::twoPi * std::min (frequency, sampleRate * 0.45) / sampleRate;
    const auto alpha = std::sin (w) / (2.0 * q), a0 = 1.0 + alpha;
    b0 = alpha / a0;   // unity at the centre; b1 is 0 and b2 is -b0
    a1 = -2.0 * std::cos (w) / a0;
    a2 = (1.0 - alpha) / a0;
}

float VocoderPlugin::Band::process (int channel, float in)
{
    double x = in;
    for (auto& s : z[channel])
    {
        const auto y = b0 * x + s[0];
        s[0] = s[1] - a1 * y;
        s[1] = -b0 * x - a2 * y;
        x = y;
    }
    return (float) x;
}

void VocoderPlugin::setFilters (int count, float shift)
{
    const auto step = std::pow (highest / lowest, 1.0 / (count - 1));
    const auto q = 1.0 / (std::sqrt (step) - 1.0 / std::sqrt (step)) * 0.8;   // neighbours meet; 0.8: two in a row are narrower than one
    const auto by = std::pow (2.0, shift / 12.0);
    for (int i = 0; i < count; ++i)
    {
        const auto frequency = lowest * std::pow (step, i);
        voiceBands[(size_t) i].set (rate, frequency, q);
        carrierBands[(size_t) i].set (rate, frequency * by, q);
    }
    if (count != filtersFor)
        reset();
    filtersFor = count;
    shiftFor = shift;
}

void VocoderPlugin::reset()
{
    for (auto* list : { &voiceBands, &carrierBands })
        for (auto& band : *list)
            band.clear();
    voiceLevel.fill (0.0f);
    carrierLevel.fill (0.0f);
    for (auto& level : levels)
        level = 0.0f;
    hiss.reset();
}

void VocoderPlugin::prepare()
{
    readKey();
    filtersFor = 0;
    setFilters (bandCount(), formant->getCurrentValue());
    hiss.set (dsp::Biquad::Shape::highPass, rate, 5000.0, 0.707, 0.0);
    phases = { 0.0, 0.25, 0.5, 0.75 };
    pitch.reset (rate, 0.03);
    pitch.setCurrentAndTargetValue (note->getCurrentValue());
    gain.reset (rate, smoothingSeconds);
    gain.setCurrentAndTargetValue (dsp::dbToGain (output->getCurrentValue()));
}

void VocoderPlugin::process (float* left, float* right, int samples)
{
    const auto count = bandCount();
    if (const auto shift = formant->getCurrentValue(); count != filtersFor || ! juce::approximatelyEqual (shift, shiftFor))
        setFilters (count, shift);
    const auto open = 1.0f - dsp::coefficient (rate, attack->getCurrentValue()), shut = 1.0f - dsp::coefficient (rate, release->getCurrentValue());
    const auto carrierRise = 1.0f - dsp::coefficient (rate, 5.0), carrierFall = 1.0f - dsp::coefficient (rate, 30.0);
    const auto& shape = shapes[(size_t) juce::jlimit (0, (int) shapes.size() - 1, juce::roundToInt (chord->getCurrentValue()))];
    const auto whisper = noise->getCurrentValue() / 100.0f, own = consonants->getCurrentValue() / 100.0f;
    pitch.setTargetValue (note->getCurrentValue());
    gain.setTargetValue (dsp::dbToGain (output->getCurrentValue()));

    const auto* keyLeft = keyed.load() ? key (0) : nullptr;
    const auto* keyRight = keyed.load() ? key (1) : nullptr;
    const auto channels = keyLeft != nullptr && keyRight != nullptr ? 2 : 1;   // its own sound is mono
    for (int i = 0; i < samples; ++i)
    {
        const auto voice = 0.5f * (left[i] + right[i]);
        float carrier[2] {};
        if (channels == 2)
        {
            carrier[0] = keyLeft[i];
            carrier[1] = keyRight[i];
        }
        else
        {
            const auto base = 440.0 * std::pow (2.0, (pitch.getNextValue() - 69.0) / 12.0) / rate;
            for (int n = 0; n < shape.notes; ++n)
            {
                const auto step = base * noteRatios[(size_t) (shape.semitones[(size_t) n] + 12)];
                auto& phase = phases[(size_t) n];
                phase += step;
                phase -= std::floor (phase);
                carrier[0] += saw (phase, step);
            }
            carrier[0] = blend (carrier[0] * 0.5f / (float) shape.notes, random.nextFloat() - 0.5f, whisper);
        }

        float out[2] {};
        for (size_t b = 0; b < (size_t) count; ++b)
        {
            const auto level = std::abs (voiceBands[b].process (0, voice));
            voiceLevel[b] += (level - voiceLevel[b]) * (level > voiceLevel[b] ? open : shut);
            float band[2] {};
            for (int ch = 0; ch < channels; ++ch)
                band[ch] = carrierBands[b].process (ch, carrier[ch]);
            const auto carried = std::max (std::abs (band[0]), std::abs (band[1]));
            carrierLevel[b] += (carried - carrierLevel[b]) * (carried > carrierLevel[b] ? carrierRise : carrierFall);
            // As loud as the voice is here, however bright or dull the carrier.
            const auto up = voiceLevel[b] / std::max (carrierLevel[b], quiet);
            for (int ch = 0; ch < channels; ++ch)
                out[ch] += band[ch] * up;
        }
        if (channels == 1)
            out[1] = out[0];

        const auto s = hiss.process (0, voice) * own;
        const auto loud = gain.getNextValue(), amount = wet.getNextValue();
        left[i] = blend (left[i], std::tanh ((out[0] + s) * loud * 0.5f) * 2.0f, amount);    // a runaway peak bends rather than clips
        right[i] = blend (right[i], std::tanh ((out[1] + s) * loud * 0.5f) * 2.0f, amount);
    }
    for (size_t b = 0; b < (size_t) mostBands; ++b)
        levels[b].store (b < (size_t) count ? voiceLevel[b] : 0.0f, std::memory_order_relaxed);
}
} // namespace wwd
