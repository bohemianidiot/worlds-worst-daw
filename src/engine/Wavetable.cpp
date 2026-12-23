#include "Wavetable.h"

#include <juce_dsp/juce_dsp.h>

namespace wwd
{
using namespace stock;

namespace
{
constexpr float pi = juce::MathConstants<float>::pi, twoPi = juce::MathConstants<float>::twoPi;
constexpr int tableCount = 8;
constexpr int step16 = 16;   // pitch, filter and links are worked out this often, the sound every sample

float wrap (float phase) { return phase - std::floor (phase); }

/** A harmonic's strength in the tables made of harmonics (Shapes, Pulse, Sweep, Vowels, Bells, Drawbars). `t`: 0..1. */
float harmonic (int table, float t, int h)
{
    const auto n = (float) h;
    const auto odd = h % 2 == 1;
    switch (table)
    {
        case 0:   // sine, triangle, saw, square
        {
            const auto of = [&] (int shape)
            {
                switch (shape)
                {
                    case 0:  return h == 1 ? 1.0f : 0.0f;
                    case 1:  return odd ? (h % 4 == 1 ? 0.81f : -0.81f) / (n * n) : 0.0f;
                    case 2:  return 0.64f / n;
                    default: return odd ? 1.27f / n : 0.0f;
                }
            };
            const auto at = t * 3.0f;
            const auto first = std::min (2, (int) at);
            return std::lerp (of (first), of (first + 1), at - (float) first);
        }
        case 1: return std::sin (pi * n * (0.5f - 0.47f * t)) / n;                       // a square thinning to a needle
        case 2:                                                                          // one band of harmonics climbing
        {
            const auto centre = std::exp2 (t * 5.0f);
            return std::exp (-juce::square ((n - centre) / (0.6f + centre * 0.18f)));
        }
        case 3:   // a, e, i, o, u over a 130 Hz voice
        {
            constexpr float formants[5][3] { { 730, 1090, 2440 }, { 530, 1840, 2480 }, { 270, 2290, 3010 }, { 570, 840, 2410 }, { 300, 870, 2240 } };
            const auto at = t * 4.0f;
            const auto first = std::min (3, (int) at);
            auto level = 0.02f;
            for (int f = 0; f < 3; ++f)
            {
                const float centre = std::lerp (formants[first][f], formants[first + 1][f], at - (float) first);
                level += std::exp (-juce::square ((n * 130.0f - centre) / (90.0f + centre * 0.06f))) / (float) (f + 1);
            }
            return level / std::sqrt (n);
        }
        case 4:   // a few far-apart harmonics, brighter as it goes
        {
            constexpr int rings[] { 1, 3, 7, 12, 19, 27, 38, 51 };
            for (int i = 0; i < 8; ++i)
                if (rings[i] == h)
                    return std::pow (0.25f + 0.7f * t, (float) i) * (i % 2 == 0 ? 1.0f : -1.0f);
            return 0.0f;
        }
        default:  // an organ's drawbars, pulled one after another
        {
            constexpr int bars[] { 1, 2, 3, 4, 6, 8, 10, 12, 16 };
            for (int i = 0; i < 9; ++i)
                if (bars[i] == h)
                    return i == 0 ? 1.0f : juce::jlimit (0.0f, 1.0f, t * 9.0f - (float) i + 0.5f) * 0.8f;
            return 0.0f;
        }
    }
}

/** The tables drawn as a wave: Folds, a sine turned back on itself, and Steps, a sine in ever fewer steps. */
float drawn (int table, float t, float phase)
{
    const auto s = std::sin (twoPi * phase);
    if (table == 5)
        return std::sin (s * pi * (0.5f + 4.0f * t));
    const auto stairs = std::round (24.0f * std::pow (1.0f / 12.0f, t));
    return std::round (std::sin (twoPi * std::floor (phase * stairs * 2.0f) / (stairs * 2.0f) + pi / (stairs * 2.0f)) * stairs) / stairs;
}
} // namespace

//==============================================================================
const juce::StringArray& WaveBank::names()
{
    static const juce::StringArray all { "Shapes", "Pulse", "Sweep", "Vowels", "Bells", "Folds", "Steps", "Drawbars" };
    return all;
}

const WaveBank& WaveBank::get()
{
    static const WaveBank bank;
    return bank;
}

WaveBank::WaveBank() : data ((size_t) (tableCount * frames * layers) * (length + 1))
{
    juce::dsp::FFT fft (11);
    static_assert (1 << 11 == length);
    std::vector<float> spectrum (length * 2), work (length * 2);
    for (int table = 0; table < tableCount; ++table)
        for (int frame = 0; frame < frames; ++frame)
        {
            const auto t = (float) frame / (float) (frames - 1);
            std::fill (spectrum.begin(), spectrum.end(), 0.0f);
            if (table == 5 || table == 6)
            {
                for (int i = 0; i < length; ++i)
                    spectrum[(size_t) i] = drawn (table, t, (float) i / (float) length);
                fft.performRealOnlyForwardTransform (spectrum.data(), true);
            }
            else
            {
                for (int h = 1; h <= 512; ++h)
                    spectrum[(size_t) h * 2 + 1] = -harmonic (table, t, h);   // sines
            }

            auto level = 0.0f;
            for (int layer = 0; layer < layers; ++layer)
            {
                const auto most = 512 >> layer;
                std::fill (work.begin(), work.end(), 0.0f);
                for (int h = 1; h <= most; ++h)   // no steady offset either: bin 0 stays empty
                {
                    const auto re = spectrum[(size_t) h * 2], im = spectrum[(size_t) h * 2 + 1];
                    work[(size_t) h * 2] = re;
                    work[(size_t) h * 2 + 1] = im;
                    work[(size_t) (length - h) * 2] = re;
                    work[(size_t) (length - h) * 2 + 1] = -im;
                }
                fft.performRealOnlyInverseTransform (work.data());
                if (layer == 0)   // every shape about as loud, none far past full
                {
                    auto sum = 0.0, peak = 0.0;
                    for (int i = 0; i < length; ++i)
                    {
                        sum += juce::square ((double) work[(size_t) i]);
                        peak = std::max (peak, (double) std::abs (work[(size_t) i]));
                    }
                    level = peak > 0.0 ? (float) std::min (0.55 / std::sqrt (sum / length), 1.4 / peak) : 0.0f;
                }
                auto* out = data.data() + (size_t) ((table * frames + frame) * layers + layer) * (length + 1);
                for (int i = 0; i < length; ++i)
                    out[i] = work[(size_t) i] * level;
                out[length] = out[0];
            }
        }
}

int WaveBank::layerFor (float step)
{
    // The highest harmonic may pass half the rate a little: what folds back lands in the top octave, where it's masked,
    // and the layers' steps are less heard.
    int layer = 0;
    for (auto harmonics = 512.0f; layer < layers - 1 && harmonics * step > 0.62f; harmonics *= 0.5f)
        ++layer;
    return layer;
}

namespace
{
struct Reading
{
    const float *from, *to;
    float mix;
    float at (float phase) const
    {
        const auto p = phase * (float) WaveBank::length;
        const auto i = (int) p & (WaveBank::length - 1);
        const auto f = p - std::floor (p);
        const auto a = from[i] + f * (from[i + 1] - from[i]), b = to[i] + f * (to[i + 1] - to[i]);
        return a + mix * (b - a);
    }
};

Reading readingAt (const WaveBank& bank, int table, float place, int layer)
{
    const auto at = juce::jlimit (0.0f, 1.0f, place) * (float) (WaveBank::frames - 1);
    const auto first = std::min (WaveBank::frames - 2, (int) at);
    return { bank.wave (table, first, layer), bank.wave (table, first + 1, layer), at - (float) first };
}

/** One sample of a warped wave. `other`: the other oscillator's last sample. */
float warped (const Reading& r, int warp, float amount, float phase, float other)
{
    switch (warp)
    {
        case WavetablePlugin::bend:
        {
            const auto middle = 0.5f + 0.46f * amount;
            return r.at (phase < middle ? phase * 0.5f / middle : 0.5f + (phase - middle) * 0.5f / (1.0f - middle));
        }
        case WavetablePlugin::sync:   // starts again faster than the note, fading at the note's own end so it doesn't click
        {
            const auto fade = 1.0f - std::min (1.0f, amount * 10.0f) * (1.0f - std::min (1.0f, (1.0f - phase) * 16.0f));
            return r.at (wrap (phase * (1.0f + 7.0f * amount))) * fade;
        }
        case WavetablePlugin::mirror: return r.at (std::lerp (phase, 1.0f - std::abs (2.0f * phase - 1.0f), amount));
        case WavetablePlugin::fold:
        {
            const auto x = r.at (phase);
            return std::lerp (x, 0.8f * std::sin (x * (1.0f + 7.0f * amount) * pi * 0.5f), std::min (1.0f, amount * 4.0f));
        }
        case WavetablePlugin::cross:  return r.at (wrap (phase + other * amount * amount * 0.8f));
        default:                      return r.at (phase);
    }
}

/** How much faster than the note a warp makes its wave move, at most: it reads a layer with that many fewer harmonics. */
float warpSpeed (int warp, float amount)
{
    switch (warp)
    {
        case WavetablePlugin::bend:   return 0.5f / (0.5f - 0.46f * amount);
        case WavetablePlugin::sync:   return 1.0f + 7.0f * amount;
        case WavetablePlugin::mirror: return 1.0f + amount;
        case WavetablePlugin::fold:
        case WavetablePlugin::cross:  return 1.0f + 3.0f * amount;
        default:                      return 1.0f;
    }
}
} // namespace

float WaveBank::read (int table, float place, float phase, int layer) const { return readingAt (*this, table, place, layer).at (phase); }

//==============================================================================
WavetablePlugin::WavetablePlugin (te::PluginCreationInfo info) : InstrumentPlugin (info)
{
    WaveBank::get();   // made here, never on the audio thread
    const auto seconds = [] (float centre) { return skewed (0.0f, 10.0f, centre); };
    for (int o = 0; o < 2; ++o)
    {
        const auto a = o == 0;
        const juce::String id = a ? "A" : "B", other = a ? "B" : "A";
        section ("Oscillator " + id);
        auto& osc = oscillators[(size_t) o];
        osc.table = addFloat ("table" + id, "Waves", steps (tableCount), a ? 0.0f : 1.0f, stock::names (WaveBank::names()), "The set of shapes this oscillator moves through.");
        osc.place = addFloat ("place" + id, "Position", { 0.0f, 100.0f }, a ? 60.0f : 0.0f, percent, "Which shape of the set is heard. Move it for a sound that changes.");
        osc.warp = addFloat ("warp" + id, "Warp", steps (6), 0.0f, stock::names ({ "None", "Bend", "Sync", "Mirror", "Fold", "Cross" }),
                             "Reshapes the wave: Bend leans it, Sync restarts it faster, Mirror turns it back, Fold folds its peaks, Cross lets oscillator " + other + " shake it.");
        osc.amount = addFloat ("amount" + id, "Warp amount", { 0.0f, 100.0f }, 0.0f, percent, "How strong the warp is.");
        osc.semitones = addFloat ("pitch" + id, "Pitch", { -36.0f, 36.0f, 1.0f }, 0.0f, semis, "This oscillator's pitch, in semitones.");
        osc.fine = addFloat ("fine" + id, "Fine", { -100.0f, 100.0f }, 0.0f, cents, "A small difference in pitch, in hundredths of a semitone.");
        osc.level = addFloat ("level" + id, "Level", { 0.0f, 100.0f }, a ? 80.0f : 0.0f, percent, "How loud this oscillator is. At 0 it still shakes the other with Cross.");
    }
    section ("Thickness");
    unison = addFloat ("unison", "Copies", { 1.0f, (float) maxUnison, 1.0f }, 1.0f, whole, "Detuned copies of both oscillators, for a wide, thick sound.");
    detune = addFloat ("detune", "Detune", { 0.0f, 100.0f }, 18.0f, cents, "How far apart in pitch the copies are.");
    spread = addFloat ("spread", "Spread", { 0.0f, 100.0f }, 70.0f, percent, "How far apart left to right the copies are.");
    sub = addFloat ("sub", "Sub", { 0.0f, 100.0f }, 0.0f, percent, "A sine an octave below, for weight.");
    noise = addFloat ("noise", "Noise", { 0.0f, 100.0f }, 0.0f, percent, "White noise, for breath and hits.");
    section ("Filter");
    filterType = addFloat ("filterType", "Type", steps (6), 1.0f, stock::names ({ "Low 12", "Low 24", "Band", "High", "Notch", "Off" }), "Which part of the sound gets through. 24 cuts twice as steeply as 12.");
    cutoff = addFloat ("cutoff", "Cutoff", skewed (20.0f, 20000.0f, 900.0f), 2500.0f, hz, "Where the filter works.");
    resonance = addFloat ("resonance", "Resonance", { 0.0f, 100.0f }, 15.0f, percent, "A peak at the cutoff.");
    drive = addFloat ("drive", "Drive", { 0.0f, 24.0f }, 0.0f, db, "Pushes the oscillators into the filter for grit.");
    filterKeys = addFloat ("filterKeys", "Follow keys", { 0.0f, 100.0f }, 30.0f, percent, "Higher notes open the filter, so they stay as bright.");
    section ("Volume");
    attack = addFloat ("attack", "Attack", seconds (0.5f), 0.004f, secs, "How long a note takes to fade in.");
    decay = addFloat ("decay", "Decay", seconds (0.8f), 1.0f, secs, "How long it takes to fall to Sustain.");
    sustain = addFloat ("sustain", "Sustain", { 0.0f, 100.0f }, 80.0f, percent, "The level held while a key is down.");
    release = addFloat ("release", "Release", seconds (0.8f), 0.3f, secs, "How long it fades out after you let go.");
    velocity = addFloat ("velocity", "Velocity", { 0.0f, 100.0f }, 50.0f, percent, "How much quieter softer notes are.");
    volume = addFloat ("volume", "Volume", { -60.0f, 12.0f }, -6.0f, db, "The synth's level.");
    section ("Envelope 2", true);
    attack2 = addFloat ("attack2", "Attack", seconds (0.5f), 0.002f, secs, "How long the second envelope takes to rise. Links say what it moves.");
    decay2 = addFloat ("decay2", "Decay", seconds (0.8f), 0.6f, secs, "How long it takes to fall to Sustain.");
    sustain2 = addFloat ("sustain2", "Sustain", { 0.0f, 100.0f }, 25.0f, percent, "Where it rests while a key is down.");
    release2 = addFloat ("release2", "Release", seconds (0.8f), 0.3f, secs, "How long it takes to fall away after you let go.");
    for (int i = 0; i < 2; ++i)
    {
        const auto n = juce::String (i + 1);
        auto& lfo = lfos[(size_t) i];
        section ("LFO " + n, true);
        lfo.wave = addFloat ("lfoWave" + n, "Wave", steps (5), 0.0f, stock::names ({ "Sine", "Triangle", "Saw", "Square", "Random" }), "The shape it moves in. Random jumps to a new place each cycle. Links say what it moves.");
        lfo.sync = addFloat ("lfoSync" + n, "Timing", { 0.0f, 1.0f, 1.0f }, 0.0f, [] (float v) { return v >= 0.5f ? "Song" : "Free"; }, "Song: it follows the tempo, set by Note. Free: it's set by Speed.");
        lfo.speed = addFloat ("lfoSpeed" + n, "Speed", skewed (0.02f, 30.0f, 3.0f), i == 0 ? 0.4f : 5.0f, slow, "How fast it moves (when Timing is Free).");
        lfo.note = addFloat ("lfoNote" + n, "Note", rhythm::range(), (float) rhythm::quarter, rhythm::name, "One cycle as a note length (when Timing is Song).");
        lfo.restart = addFloat ("lfoRestart" + n, "Start", { 0.0f, 1.0f, 1.0f }, 1.0f, [] (float v) { return v >= 0.5f ? "Each note" : "Runs on"; }, "Each note: it begins again with every note. Runs on: all notes share it.");
        lfo.rise = addFloat ("lfoRise" + n, "Rise", seconds (0.8f), 0.0f, secs, "How long after a note starts until it moves in full.");
        either (lfo.sync, lfo.note, lfo.speed);
    }
    const auto from = stock::names ({ "Off", "Envelope 2", "LFO 1", "LFO 2", "Velocity", "Key", "Mod wheel", "Pressure", "Slide", "Chance" });
    const auto to = stock::names ({ "Position A", "Warp A", "Level A", "Position B", "Warp B", "Level B", "Pitch", "Noise", "Cutoff", "Resonance", "Volume", "Pan", "LFO 2 speed" });
    section ("Links", true, 3);
    for (int i = 0; i < (int) links.size(); ++i)
    {
        const auto n = juce::String (i + 1);
        auto& link = links[(size_t) i];
        const auto usual = i == 0 ? std::tuple ((float) envelope2, (float) cutoffTarget, 35.0f) : i == 1 ? std::tuple ((float) lfo1, (float) placeA, 20.0f)
                                                                                                         : std::tuple ((float) off, (float) placeA, 0.0f);
        link.from = addFloat ("from" + n, "From " + n, steps (sources), std::get<0> (usual), from, "What moves the control: each note has its own. Chance is a new value for every note.");
        link.to = addFloat ("to" + n, "To " + n, steps (targets), std::get<1> (usual), to, "The control it moves.");
        link.amount = addFloat ("by" + n, "Amount " + n, { -100.0f, 100.0f }, std::get<2> (usual), percent, "How far, up or down. All the way moves pitch an octave and the cutoff six.");
    }
    section ("Playing");
    mono = addFloat ("mono", "Voices", { 0.0f, 1.0f, 1.0f }, 0.0f, [] (float v) { return v >= 0.5f ? "Mono" : "Poly"; }, "Poly: chords. Mono: one note at a time, sliding without a new attack while keys overlap.");
    glide = addFloat ("glide", "Glide", skewed (0.0f, 2.0f, 0.2f), 0.0f, secs, "How long the pitch takes to slide from the last note.");
}

float WavetablePlugin::valueOf (Eased e) const
{
    switch (e)
    {
        case easedCutoff:  return std::log2 (cutoff->getCurrentValue());
        case easedPlaceA:  return share (oscillators[0].place);
        case easedPlaceB:  return share (oscillators[1].place);
        case easedAmountA: return share (oscillators[0].amount);
        case easedAmountB: return share (oscillators[1].amount);
        case easedLevelA:  return share (oscillators[0].level);
        default:           return share (oscillators[1].level);
    }
}

void WavetablePlugin::prepare()
{
    gain.reset (rate, smoothingSeconds);
    gain.setCurrentAndTargetValue (dsp::dbToGain (volume->getCurrentValue()));
    for (int e = 0; e < easedCount; ++e)
    {
        eased[(size_t) e].reset (rate / step16, smoothingSeconds);
        eased[(size_t) e].setCurrentAndTargetValue (valueOf ((Eased) e));
    }
}

void WavetablePlugin::startNote (int note, float hit, int channel)
{
    voices.start (note, hit, channel, on (mono), glide->getCurrentValue() > 0.0f, bends, [this] (Voice& v, bool silent)
    {
        v.random = random.nextFloat() * 2.0f - 1.0f;
        v.seconds = 0.0f;
        for (size_t i = 0; i < 2; ++i)
        {
            v.lfoPhase[i] = 0.0f;
            v.lfoHeld[i] = random.nextFloat() * 2.0f - 1.0f;
        }
        if (! silent)
            return;
        for (auto& phases : v.phase)
            for (auto& p : phases)
                p = random.nextFloat();
        v.phase[0][0] = v.phase[1][0] = v.subPhase = 0.0f;   // one copy: every note starts the same
        v.last = {};
        std::memset (v.low, 0, sizeof (v.low));
        std::memset (v.band, 0, sizeof (v.band));
        v.settled = false;
    });
}

void WavetablePlugin::releaseNote (int note) { voices.release (note, on (mono), bends); }

float WavetablePlugin::shownPlace (int o) const
{
    const auto heard = heardPlace[(size_t) o].load (std::memory_order_relaxed);
    return heard >= 0.0f && isEnabled() ? heard : share (oscillators[(size_t) o].place);
}

float WavetablePlugin::shape (int o, float place, float phase) const
{
    const auto& osc = oscillators[(size_t) o];
    const auto warp = juce::roundToInt (osc.warp->getCurrentValue());
    return warped (readingAt (WaveBank::get(), juce::roundToInt (osc.table->getCurrentValue()), place, 3), warp, share (osc.amount), phase, 0.0f);
}

void WavetablePlugin::render (float* left, float* right, int samples)
{
    const auto& bank = WaveBank::get();
    const auto copies = juce::jlimit (1, maxUnison, juce::roundToInt (unison->getCurrentValue()));
    const int table[2] { juce::roundToInt (oscillators[0].table->getCurrentValue()), juce::roundToInt (oscillators[1].table->getCurrentValue()) };
    const int warp[2] { juce::roundToInt (oscillators[0].warp->getCurrentValue()), juce::roundToInt (oscillators[1].warp->getCurrentValue()) };
    float tuned[2];
    for (size_t o = 0; o < 2; ++o)
        tuned[o] = oscillators[o].semitones->getCurrentValue() + oscillators[o].fine->getCurrentValue() / 100.0f;
    const auto scale = 0.5f / std::sqrt ((float) copies);
    const auto push = dsp::dbToGain (drive->getCurrentValue());
    const auto type = juce::roundToInt (filterType->getCurrentValue());
    const auto subLevel = share (sub), hiss = share (noise), wide = share (spread);
    const auto slide = glide->getCurrentValue() > 0.0f ? 1.0f - (float) std::exp (-step16 * 5.0 / (rate * glide->getCurrentValue())) : 1.0f;

    float detuneBy[maxUnison], panLeft[maxUnison], panRight[maxUnison];
    for (int i = 0; i < copies; ++i)
    {
        const auto place = copies == 1 ? 0.0f : 2.0f * (float) i / (float) (copies - 1) - 1.0f;   // -1 to 1
        detuneBy[i] = std::exp2 (place * detune->getCurrentValue() / 1200.0f);
        const auto angle = (place * wide + 1.0f) * pi / 4.0f;
        panLeft[i] = std::cos (angle) * scale * 1.414f;
        panRight[i] = std::sin (angle) * scale * 1.414f;
    }

    struct Wire { int from, to; float amount; };
    std::array<Wire, 8> wires;
    size_t wired = 0;
    for (const auto& link : links)
        if (const auto from = juce::roundToInt (link.from->getCurrentValue()); from != off && link.amount->getCurrentValue() != 0.0f)
            wires[wired++] = { from, juce::roundToInt (link.to->getCurrentValue()), share (link.amount) };

    struct Turn { int wave; bool shared; double step; float rise; };
    std::array<Turn, 2> turns;
    for (size_t i = 0; i < 2; ++i)
    {
        const auto beats = rhythm::at (lfos[i].note->getCurrentValue()).beats;
        const auto synced = on (lfos[i].sync);
        turns[i] = { juce::roundToInt (lfos[i].wave->getCurrentValue()), ! on (lfos[i].restart),
                     synced ? bpm / 60.0 / beats / rate : lfos[i].speed->getCurrentValue() / rate, lfos[i].rise->getCurrentValue() };
        if (turns[i].shared && synced && playing)
            sharedPhase[i] = (float) (beat / beats - std::floor (beat / beats));
    }
    // Moves an LFO on, and gives where it is: -1 to 1.
    const auto turn = [this] (const Turn& t, float& phase, float& held, int n, float speed)
    {
        phase += (float) (t.step * n) * speed;
        if (phase >= 1.0f)
        {
            phase = wrap (phase);
            held = random.nextFloat() * 2.0f - 1.0f;
        }
        return t.wave == 4 ? held : simpleWave (t.wave, phase);
    };

    for (auto& v : voices)
    {
        v.amp.set (rate, attack->getCurrentValue(), decay->getCurrentValue(), share (sustain), release->getCurrentValue());
        v.second.set (rate, attack2->getCurrentValue(), decay2->getCurrentValue(), share (sustain2), release2->getCurrentValue());
    }
    gain.setTargetValue (dsp::dbToGain (volume->getCurrentValue()));
    for (int e = 0; e < easedCount; ++e)
        eased[(size_t) e].setTargetValue (valueOf ((Eased) e));

    juce::uint64 newest = 0;
    float heard[2] { -1.0f, -1.0f };
    for (int start = 0; start < samples; start += step16)
    {
        const auto n = std::min (step16, samples - start);
        float set[easedCount];
        for (int e = 0; e < easedCount; ++e)
            set[e] = eased[(size_t) e].getNextValue();
        // How much faster links make LFO 2 go. One that runs on is every note's, so only what every note shares counts.
        const auto speedUp = [&] (const float* from, bool shared)
        {
            auto by = 0.0f;
            for (size_t i = 0; i < wired; ++i)
                if (const auto f = wires[i].from; wires[i].to == speed2 && f != lfo2 && (! shared || f == wheel || f == pressureSource || f == slideSource || (f == lfo1 && turns[0].shared)))
                    by += from[f] * wires[i].amount;
            return by != 0.0f ? std::exp2 (by * 3.0f) : 1.0f;
        };
        float common[sources] {};
        common[wheel] = modWheel;
        common[pressureSource] = pressure[1];
        common[slideSource] = slideUp[1];
        common[lfo1] = turn (turns[0], sharedPhase[0], sharedHeld[0], n, 1.0f);
        common[lfo2] = turn (turns[1], sharedPhase[1], sharedHeld[1], n, speedUp (common, true));
        float mixL[step16] {}, mixR[step16] {};

        for (auto& v : voices)
        {
            if (! v.sounding())
                continue;
            v.pitch += (v.target - v.pitch) * slide;
            v.seconds += (float) (n / rate);

            // What the links bring.
            float from[sources] {}, by[targets] {};
            from[envelope2] = v.second.level;
            from[hitSource] = v.hit;
            from[key] = (v.pitch - 60.0f) / 48.0f;
            from[wheel] = modWheel;
            from[pressureSource] = touchOf (pressure, v.channel);
            from[slideSource] = touchOf (slideUp, v.channel);
            from[chance] = v.random;
            const auto risen = [&] (const Turn& t) { return t.rise > 0.0f ? std::min (1.0f, v.seconds / t.rise) : 1.0f; };
            from[lfo1] = (turns[0].shared ? common[lfo1] : turn (turns[0], v.lfoPhase[0], v.lfoHeld[0], n, 1.0f)) * risen (turns[0]);
            from[lfo2] = (turns[1].shared ? common[lfo2] : turn (turns[1], v.lfoPhase[1], v.lfoHeld[1], n, speedUp (from, false))) * risen (turns[1]);
            for (size_t i = 0; i < wired; ++i)
                by[wires[i].to] += from[wires[i].from] * wires[i].amount;

            const float place[2] { juce::jlimit (0.0f, 1.0f, set[easedPlaceA] + by[placeA]), juce::jlimit (0.0f, 1.0f, set[easedPlaceB] + by[placeB]) };
            const float amount[2] { juce::jlimit (0.0f, 1.0f, set[easedAmountA] + by[warpA]), juce::jlimit (0.0f, 1.0f, set[easedAmountB] + by[warpB]) };
            const float level[2] { juce::jlimit (0.0f, 1.0f, set[easedLevelA] + by[levelA]), juce::jlimit (0.0f, 1.0f, set[easedLevelB] + by[levelB]) };
            if (v.age >= newest)
            {
                newest = v.age;
                heard[0] = place[0];
                heard[1] = place[1];
            }

            const auto note = v.pitch + v.bend.advance (bends, n, rate) + 12.0f * by[pitch];
            float steps_[2][maxUnison];
            Reading reading[2];
            bool plays[2];
            for (int o = 0; o < 2; ++o)
            {
                const auto base = (float) (hertz (note + tuned[o]) / rate);
                for (int i = 0; i < copies; ++i)
                    steps_[o][i] = std::min (0.45f, base * detuneBy[i]);
                reading[o] = readingAt (bank, table[o], place[o], WaveBank::layerFor (base * warpSpeed (warp[o], amount[o])));
                plays[o] = level[o] > 0.0f || (warp[1 - o] == cross && level[1 - o] > 0.0f);
            }
            const auto below = (float) (hertz (note - 12.0f) / rate);
            const auto breath = juce::jlimit (0.0f, 1.0f, hiss + by[noiseLevel]) * 0.6f;

            const auto octaves = set[easedCutoff] + 6.0f * by[cutoffTarget] + share (filterKeys) * (v.pitch - 60.0f) / 12.0f;
            const auto g = std::tan (pi * juce::jlimit (20.0f, (float) rate * 0.45f, std::exp2 (octaves)) / (float) rate);
            const auto k = 2.0f - 1.94f * juce::jlimit (0.0f, 1.0f, share (resonance) + by[resonanceTarget]);
            const auto d = 1.0f / (1.0f + g * (g + k)), d2 = 1.0f / (1.0f + g * (g + 1.414f));

            const auto loud = (1.0f - share (velocity) * (1.0f - v.hit * v.hit)) * juce::jlimit (0.0f, 2.0f, 1.0f + by[volumeTarget]);
            const auto side = juce::jlimit (-1.0f, 1.0f, by[pan]);
            const float target[2] { loud * std::min (1.0f, 1.0f - side), loud * std::min (1.0f, 1.0f + side) };
            if (! std::exchange (v.settled, true))
                std::copy_n (target, 2, v.gain);
            const float ease[2] { (target[0] - v.gain[0]) / (float) n, (target[1] - v.gain[1]) / (float) n };

            for (int s = 0; s < n; ++s)
            {
                float in[2] {};
                for (int i = 0; i < copies; ++i)
                {
                    const auto c = (size_t) i;
                    const auto wasA = v.last[0][c], wasB = v.last[1][c];
                    if (plays[0])
                        v.last[0][c] = warped (reading[0], warp[0], amount[0], v.phase[0][c], wasB);
                    if (plays[1])
                        v.last[1][c] = warped (reading[1], warp[1], amount[1], v.phase[1][c], wasA);
                    const auto x = v.last[0][c] * level[0] + v.last[1][c] * level[1];
                    in[0] += x * panLeft[i];
                    in[1] += x * panRight[i];
                    for (int o = 0; o < 2; ++o)
                        if ((v.phase[(size_t) o][c] += steps_[o][i]) >= 1.0f)
                            v.phase[(size_t) o][c] -= 1.0f;
                }
                const auto extra = (subLevel > 0.0f ? std::sin (twoPi * v.subPhase) * subLevel * 0.5f : 0.0f) + (breath > 0.0f ? (random.nextFloat() - 0.5f) * breath : 0.0f);
                v.subPhase += below; if (v.subPhase >= 1.0f) v.subPhase -= 1.0f;

                v.second.next();
                const auto level_ = v.amp.next();
                float* out[] { mixL, mixR };
                for (int ch = 0; ch < 2; ++ch)
                {
                    v.gain[ch] += ease[ch];
                    auto x = push > 1.001f ? std::tanh ((in[ch] + extra) * push) : in[ch] + extra;
                    if (type != 5)
                    {
                        const auto high = (x - (g + k) * v.band[0][ch] - v.low[0][ch]) * d;
                        const auto band = high * g + v.band[0][ch];
                        const auto low = band * g + v.low[0][ch];
                        v.band[0][ch] = high * g + band;
                        v.low[0][ch] = band * g + low;
                        x = type <= 1 ? low : type == 2 ? band * k : type == 3 ? high : high + low;
                        if (type == 1)
                        {
                            const auto high2 = (x - (g + 1.414f) * v.band[1][ch] - v.low[1][ch]) * d2;
                            const auto band2 = high2 * g + v.band[1][ch];
                            x = band2 * g + v.low[1][ch];
                            v.band[1][ch] = high2 * g + band2;
                            v.low[1][ch] = band2 * g + x;
                        }
                    }
                    out[ch][s] += x * level_ * v.gain[ch];
                }
            }
        }
        for (int s = 0; s < n; ++s)
        {
            const auto g = gain.getNextValue();
            left[start + s] += mixL[s] * g;
            right[start + s] += mixR[s] * g;
        }
    }
    for (size_t o = 0; o < 2; ++o)
        heardPlace[o].store (heard[o], std::memory_order_relaxed);
}
} // namespace wwd
