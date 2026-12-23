#include "Instruments.h"

namespace wwd
{
using namespace stock;

namespace
{
constexpr float pi = juce::MathConstants<float>::pi, twoPi = juce::MathConstants<float>::twoPi;
const juce::NormalisableRange<float> toggle { 0.0f, 1.0f, 1.0f };

juce::String secs (float v) { return v < 1.0f ? juce::String (juce::roundToInt (v * 1000.0f)) + " ms" : juce::String (v, 2) + " s"; }
juce::String hz (float v)   { return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz"; }
juce::String slow (float v) { return juce::String (v, 2) + " Hz"; }
juce::String cents (float v) { return juce::String (juce::roundToInt (v)) + " ct"; }
juce::String semis (float v) { return (v > 0 ? "+" : "") + juce::String (juce::roundToInt (v)) + " st"; }
juce::String whole (float v) { return juce::String (juce::roundToInt (v)); }
std::function<juce::String (float)> names (juce::StringArray list)
{
    return [list] (float v) { return list[juce::jlimit (0, list.size() - 1, juce::roundToInt (v))]; };
}
juce::NormalisableRange<float> steps (int count) { return { 0.0f, (float) count - 1.0f, 1.0f }; }
bool on (const te::AutomatableParameter::Ptr& p) { return p->getCurrentValue() >= 0.5f; }
float share (const te::AutomatableParameter::Ptr& p) { return p->getCurrentValue() / 100.0f; }
double hertz (float note) { return 440.0 * std::exp2 ((note - 69.0) / 12.0); }

/** Rounds a jump in a wave over the two samples beside it, so it doesn't alias. */
float blep (float phase, float step)
{
    if (phase < step)        { const auto x = phase / step;                return x + x - x * x - 1.0f; }
    if (phase > 1.0f - step) { const auto x = (phase - 1.0f) / step;       return x * x + x + x + 1.0f; }
    return 0.0f;
}

enum Wave { sine, triangle, saw, square };
float oscillator (int wave, float phase, float step, float pulse)
{
    switch (wave)
    {
        case sine:     return std::sin (twoPi * phase);
        case triangle: return 4.0f * std::abs (phase - 0.5f) - 1.0f;
        case saw:      return 2.0f * phase - 1.0f - blep (phase, step);
        default:
        {
            auto other = phase + 1.0f - pulse;
            other -= std::floor (other);
            return (phase < pulse ? 1.0f : -1.0f) + blep (phase, step) - blep (other, step);
        }
    }
}
} // namespace

//==============================================================================
void InstrumentPlugin::initialise (const te::PluginInitialisationInfo& info)
{
    rate = info.sampleRate;
    position = std::make_unique<te::tempo::Sequence::Position> (te::createPosition (edit.tempoSequence));
    prepare();
    reset();
}

void InstrumentPlugin::reset()
{
    down.fill (false);
    pedalled.fill (false);
    pedal = false;
    modWheel = 0.0f;
    bends.centre();
    silence();
}

void InstrumentPlugin::handle (const juce::MidiMessage& m)
{
    const auto note = m.getNoteNumber();
    if (m.isNoteOn())
    {
        down[(size_t) note] = true;
        pedalled[(size_t) note] = false;
        startNote (note, m.getFloatVelocity(), m.getChannel());
    }
    else if (m.isNoteOff())
    {
        down[(size_t) note] = false;
        if (pedal)
            pedalled[(size_t) note] = true;
        else
            releaseNote (note);
    }
    else if (m.isSustainPedalOn())
    {
        pedal = true;
    }
    else if (m.isSustainPedalOff())
    {
        pedal = false;
        for (int n = 0; n < 128; ++n)
            if (std::exchange (pedalled[(size_t) n], false) && ! down[(size_t) n])
                releaseNote (n);
    }
    else if (m.isAllNotesOff() || m.isAllSoundOff())
    {
        down.fill (false);
        pedalled.fill (false);
        pedal = false;
        releaseAll();
    }
    else if (m.isControllerOfType (1))
    {
        modWheel = (float) m.getControllerValue() / 127.0f;
    }
    else
    {
        bends.handle (m);
    }
}

void InstrumentPlugin::applyToBuffer (const te::PluginRenderContext& fc)
{
    if (fc.destBuffer == nullptr || fc.destBuffer->getNumChannels() < 2)
        return;

    SCOPED_REALTIME_CHECK
    position->set (fc.editTime.getStart());
    bpm = position->getTempo();
    beat = position->getBeats().inBeats();
    playing = fc.isPlaying;

    auto* left = fc.destBuffer->getWritePointer (0, fc.bufferStartSample);
    auto* right = fc.destBuffer->getWritePointer (1, fc.bufferStartSample);
    auto* midi = fc.bufferForMidiMessages;
    if (midi != nullptr && midi->isAllNotesOff)
        handle (juce::MidiMessage::allNotesOff (1));

    // Renders up to each event, then plays it: events at or past the block's end play on its last sample.
    int done = 0;
    if (midi != nullptr)
        for (const auto& event : *midi)
        {
            const auto at = juce::jlimit (done, std::max (done, fc.bufferNumSamples - 1), juce::roundToInt (event.getTimeStamp() * rate));
            if (at > done)
                render (left + done, right + done, at - done);
            done = at;
            handle (event);
        }
    if (done < fc.bufferNumSamples)
        render (left + done, right + done, fc.bufferNumSamples - done);
}

//==============================================================================
void Envelope::set (double rate, float attackTime, float decayTime, float sustainLevel, float releaseTime)
{
    // Decay and release fall as a charge does; the time is until 60 dB down (at least 1 ms, so nothing clicks).
    const auto fall = [rate] (float seconds) { return (float) std::exp (-6.9 / (rate * std::max (0.004f, seconds))); };
    attackStep = (float) (1.0 / (rate * std::max (0.001f, attackTime)));
    decayRate = fall (decayTime);
    sustain = sustainLevel;
    releaseRate = fall (releaseTime);
}

float Envelope::next()
{
    switch (stage)
    {
        case Stage::attack:
            if ((level += attackStep) >= 1.0f)
            {
                level = 1.0f;
                stage = Stage::decay;
            }
            break;
        case Stage::decay:   level = sustain + (level - sustain) * decayRate; break;
        case Stage::release:
            if ((level *= releaseRate) < 0.0005f)
            {
                level = 0.0f;
                stage = Stage::off;
            }
            break;
        case Stage::off: break;
    }
    return level;
}

//==============================================================================
SynthPlugin::SynthPlugin (te::PluginCreationInfo info) : InstrumentPlugin (info)
{
    const auto waves = names ({ "Sine", "Triangle", "Saw", "Square" });
    section ("Oscillators");
    wave1 = addFloat ("wave1", "Wave 1", steps (4), saw, waves, "The first oscillator's wave.");
    octave1 = addFloat ("octave1", "Octave 1", { -3.0f, 3.0f, 1.0f }, 0.0f, [] (float v) { return (v > 0 ? "+" : "") + whole (v); }, "The first oscillator's octave.");
    level1 = addFloat ("level1", "Level 1", { 0.0f, 100.0f }, 100.0f, percent, "How loud the first oscillator is.");
    wave2 = addFloat ("wave2", "Wave 2", steps (4), saw, waves, "The second oscillator's wave.");
    pitch2 = addFloat ("pitch2", "Pitch 2", { -36.0f, 36.0f, 1.0f }, 0.0f, semis, "The second oscillator's pitch against the first, in semitones.");
    fine2 = addFloat ("fine2", "Fine 2", { -100.0f, 100.0f }, 7.0f, cents, "A small difference in pitch, in hundredths of a semitone: the two beat against each other.");
    level2 = addFloat ("level2", "Level 2", { 0.0f, 100.0f }, 60.0f, percent, "How loud the second oscillator is.");
    pulse = addFloat ("pulse", "Pulse width", { 5.0f, 95.0f }, 50.0f, percent, "The shape of the Square wave: thinner away from 50%.");
    sub = addFloat ("sub", "Sub", { 0.0f, 100.0f }, 0.0f, percent, "A sine an octave below, for weight.");
    noise = addFloat ("noise", "Noise", { 0.0f, 100.0f }, 0.0f, percent, "White noise, for breath and hits.");
    section ("Unison");
    unison = addFloat ("unison", "Copies", { 1.0f, (float) maxUnison, 1.0f }, 1.0f, whole, "Detuned copies of both oscillators, for a wide, thick sound.");
    detune = addFloat ("detune", "Detune", { 0.0f, 100.0f }, 20.0f, cents, "How far apart in pitch the copies are.");
    spread = addFloat ("spread", "Spread", { 0.0f, 100.0f }, 70.0f, percent, "How far apart left to right the copies are.");
    section ("Filter");
    filterType = addFloat ("filterType", "Type", steps (3), 0.0f, names ({ "Low pass", "Band pass", "High pass" }), "Which part of the sound gets through.");
    cutoff = addFloat ("cutoff", "Cutoff", skewed (20.0f, 20000.0f, 900.0f), 4000.0f, hz, "Where the filter works.");
    resonance = addFloat ("resonance", "Resonance", { 0.0f, 100.0f }, 15.0f, percent, "A peak at the cutoff.");
    drive = addFloat ("drive", "Drive", { 0.0f, 24.0f }, 0.0f, db, "Pushes the oscillators into the filter for grit.");
    filterEnv = addFloat ("filterEnv", "Envelope", { -100.0f, 100.0f }, 25.0f, percent, "How far the filter's envelope moves the cutoff, up to six octaves.");
    filterKeys = addFloat ("filterKeys", "Follow keys", { 0.0f, 100.0f }, 30.0f, percent, "Higher notes open the filter, so they stay as bright.");
    filterAttack = addFloat ("filterAttack", "Attack", skewed (0.0f, 10.0f, 0.5f), 0.002f, secs, "How long the filter takes to open.");
    filterDecay = addFloat ("filterDecay", "Decay", skewed (0.0f, 10.0f, 0.8f), 0.6f, secs, "How long it takes to fall to Sustain.");
    filterSustain = addFloat ("filterSustain", "Sustain", { 0.0f, 100.0f }, 30.0f, percent, "Where it rests while a key is down.");
    filterRelease = addFloat ("filterRelease", "Release", skewed (0.0f, 10.0f, 0.8f), 0.3f, secs, "How long it takes to close after you let go.");
    section ("Volume");
    attack = addFloat ("attack", "Attack", skewed (0.0f, 10.0f, 0.5f), 0.003f, secs, "How long a note takes to fade in.");
    decay = addFloat ("decay", "Decay", skewed (0.0f, 10.0f, 0.8f), 0.8f, secs, "How long it takes to fall to Sustain.");
    sustain = addFloat ("sustain", "Sustain", { 0.0f, 100.0f }, 80.0f, percent, "The level held while a key is down.");
    release = addFloat ("release", "Release", skewed (0.0f, 10.0f, 0.8f), 0.25f, secs, "How long it fades out after you let go.");
    velocity = addFloat ("velocity", "Velocity", { 0.0f, 100.0f }, 50.0f, percent, "How much quieter softer notes are.");
    volume = addFloat ("volume", "Volume", { -60.0f, 12.0f }, -6.0f, db, "The synth's level.");
    section ("LFO");
    lfoWave = addFloat ("lfoWave", "Wave", steps (4), sine, waves, "The LFO's wave.");
    lfoSync = addFloat ("lfoSync", "Timing", toggle, 0.0f, [] (float v) { return v >= 0.5f ? "Song" : "Free"; }, "Song: the LFO follows the tempo, set by Note. Free: it's set by Speed.");
    lfoSpeed = addFloat ("lfoSpeed", "Speed", skewed (0.02f, 20.0f, 3.0f), 5.0f, slow, "How fast it moves (when Timing is Free).");
    lfoNote = addFloat ("lfoNote", "Note", rhythm::range(), (float) rhythm::quarter, rhythm::name, "One cycle as a note length (when Timing is Song).");
    lfoPitch = addFloat ("lfoPitch", "To pitch", { 0.0f, 100.0f }, 0.0f, cents, "How far the LFO moves the pitch. The mod wheel adds up to 50 ct.");
    lfoCutoff = addFloat ("lfoCutoff", "To cutoff", { 0.0f, 100.0f }, 0.0f, percent, "How far the LFO moves the filter, up to three octaves.");
    lfoLevel = addFloat ("lfoLevel", "To volume", { 0.0f, 100.0f }, 0.0f, percent, "How far the LFO moves the volume.");
    section ("Playing");
    mono = addFloat ("mono", "Voices", toggle, 0.0f, [] (float v) { return v >= 0.5f ? "Mono" : "Poly"; }, "Poly: chords. Mono: one note at a time, sliding without a new attack while keys overlap.");
    glide = addFloat ("glide", "Glide", skewed (0.0f, 2.0f, 0.2f), 0.0f, secs, "How long the pitch takes to slide from the last note.");
    heldNotes.reserve (128);
    either (lfoSync, lfoNote, lfoSpeed);
}

void SynthPlugin::prepare()
{
    gain.reset (rate, smoothingSeconds);
    gain.setCurrentAndTargetValue (dsp::dbToGain (volume->getCurrentValue()));
    smoothCutoff.reset (rate / 16.0, smoothingSeconds);
    smoothCutoff.setCurrentAndTargetValue (std::log2 (cutoff->getCurrentValue()));
}

void SynthPlugin::silence()
{
    for (auto& v : voices)
    {
        v.amp = {};
        v.filter = {};
        v.note = -1;
        v.held = false;
    }
    heldNotes.clear();
}

void SynthPlugin::begin (Voice& v, HeldKey key, float hit, bool retrigger)
{
    for (auto& other : voices)
        other.bend.noteStarts (key.channel, other.held);
    v.bend.start (key.channel, bends);
    v.note = key.note;
    v.held = true;
    v.target = (float) key.note;
    if (retrigger)
    {
        v.age = ++started;
        v.velocity = 1.0f - share (velocity) * (1.0f - hit * hit);
        v.pitch = glide->getCurrentValue() > 0.0f ? lastPitch : v.target;
        if (v.amp.stage == Envelope::Stage::off)   // a voice still sounding keeps its phase and level: no click
        {
            for (int i = 0; i < maxUnison; ++i)
            {
                v.phase1[i] = random.nextFloat();
                v.phase2[i] = random.nextFloat();
            }
            v.subPhase = 0.0f;
            v.s1[0] = v.s1[1] = v.s2[0] = v.s2[1] = 0.0f;
            v.amp.level = v.filter.level = 0.0f;
        }
        v.amp.start();
        v.filter.start();
    }
    lastPitch = v.target;
}

void SynthPlugin::startNote (int note, float hit, int channel)
{
    if (on (mono))
    {
        std::erase_if (heldNotes, [note] (auto& k) { return k.note == note; });
        const auto legato = ! heldNotes.empty();
        if (heldNotes.size() < heldNotes.capacity())
            heldNotes.push_back ({ note, channel });
        for (size_t i = 1; i < voices.size(); ++i)
            voices[i].amp.let_go();
        return begin (voices[0], { note, channel }, hit, ! legato || voices[0].amp.stage == Envelope::Stage::off);
    }

    // The same key again, else a free voice, else the oldest one let go, else the oldest.
    Voice* pick = nullptr;
    for (auto& v : voices)
        if (v.amp.stage != Envelope::Stage::off && v.note == note)
            pick = &v;
    const auto rank = [] (const Voice& v) { return v.amp.stage == Envelope::Stage::off ? 0 : v.held ? 2 : 1; };
    if (pick == nullptr)
        pick = &*std::min_element (voices.begin(), voices.end(), [&] (auto& a, auto& b) { return std::pair (rank (a), a.age) < std::pair (rank (b), b.age); });
    begin (*pick, { note, channel }, hit, true);
}

void SynthPlugin::releaseNote (int note)
{
    std::erase_if (heldNotes, [note] (auto& k) { return k.note == note; });
    if (on (mono) && ! heldNotes.empty())
    {
        if (voices[0].note == note)   // back to the key still down
            begin (voices[0], heldNotes.back(), 1.0f, false);
        return;
    }
    for (auto& v : voices)
        if (v.held && v.note == note)
        {
            v.held = false;
            v.amp.let_go();
            v.filter.let_go();
        }
}

void SynthPlugin::releaseAll()
{
    heldNotes.clear();
    for (auto& v : voices)
    {
        v.held = false;
        v.amp.let_go();
        v.filter.let_go();
    }
}

void SynthPlugin::render (float* left, float* right, int samples)
{
    const auto copies = juce::jlimit (1, maxUnison, juce::roundToInt (unison->getCurrentValue()));
    const auto shape1 = juce::roundToInt (wave1->getCurrentValue()), shape2 = juce::roundToInt (wave2->getCurrentValue());
    const auto width = share (pulse), wide = share (spread);
    const auto one = share (level1), two = share (level2), low = share (sub), hiss = share (noise);
    const auto scale = 0.35f / std::sqrt ((float) copies);
    const auto push = dsp::dbToGain (drive->getCurrentValue());
    const auto k = 2.0f - 1.94f * share (resonance);
    const auto which = juce::roundToInt (filterType->getCurrentValue());
    const auto toPitch = (lfoPitch->getCurrentValue() + modWheel * 50.0f) / 100.0f, toCutoff = share (lfoCutoff) * 3.0f, toLevel = share (lfoLevel);
    const auto lfoShape = juce::roundToInt (lfoWave->getCurrentValue());
    const auto lfoBeats = rhythm::at (lfoNote->getCurrentValue()).beats;
    const auto lfoStep = on (lfoSync) ? bpm / 60.0 / lfoBeats / rate : lfoSpeed->getCurrentValue() / rate;
    if (on (lfoSync) && playing)
        lfo.phase = beat / lfoBeats - std::floor (beat / lfoBeats);
    const auto slide = glide->getCurrentValue() > 0.0f ? 1.0f - (float) std::exp (-16.0 * 5.0 / (rate * glide->getCurrentValue())) : 1.0f;

    float detuneBy[maxUnison], panLeft[maxUnison], panRight[maxUnison];
    for (int i = 0; i < copies; ++i)
    {
        const auto place = copies == 1 ? 0.0f : 2.0f * (float) i / (float) (copies - 1) - 1.0f;   // -1 to 1
        detuneBy[i] = std::exp2 (place * detune->getCurrentValue() / 1200.0f);
        const auto angle = (place * wide + 1.0f) * pi / 4.0f;
        panLeft[i] = std::cos (angle) * scale * 1.414f;
        panRight[i] = std::sin (angle) * scale * 1.414f;
    }
    for (auto& v : voices)
    {
        v.amp.set (rate, attack->getCurrentValue(), decay->getCurrentValue(), share (sustain), release->getCurrentValue());
        v.filter.set (rate, filterAttack->getCurrentValue(), filterDecay->getCurrentValue(), share (filterSustain), filterRelease->getCurrentValue());
    }
    gain.setTargetValue (dsp::dbToGain (volume->getCurrentValue()));
    smoothCutoff.setTargetValue (std::log2 (cutoff->getCurrentValue()));

    // Pitch and filter are worked out every 16 samples, the sound every sample.
    for (int start = 0; start < samples; start += 16)
    {
        const auto n = std::min (16, samples - start);
        lfo.advance (lfoStep * n);
        const auto wave = oscillator (lfoShape, (float) lfo.phase, 1.0e-6f, 0.5f);
        const auto centre = smoothCutoff.getNextValue();
        float mixL[16] {}, mixR[16] {};

        for (auto& v : voices)
        {
            if (v.amp.stage == Envelope::Stage::off)
                continue;
            v.pitch += (v.target - v.pitch) * slide;
            const auto pitch = v.pitch + v.bend.advance (bends, n, rate) + wave * toPitch;
            const auto base = (float) (hertz (pitch + 12.0f * octave1->getCurrentValue()) / rate);
            const auto second = (float) (hertz (pitch + pitch2->getCurrentValue() + fine2->getCurrentValue() / 100.0f) / rate);
            const auto below = (float) (hertz (pitch - 12.0f) / rate);
            float step1[maxUnison], step2[maxUnison];
            for (int i = 0; i < copies; ++i)
            {
                step1[i] = std::min (0.45f, base * detuneBy[i]);
                step2[i] = std::min (0.45f, second * detuneBy[i]);
            }
            const auto octaves = centre + share (filterEnv) * 6.0f * v.filter.level + share (filterKeys) * (v.pitch - 60.0f) / 12.0f + wave * toCutoff;
            const auto g = std::tan (pi * juce::jlimit (20.0f, (float) rate * 0.45f, std::exp2 (octaves)) / (float) rate);
            const auto d = 1.0f / (1.0f + g * (g + k));

            for (int s = 0; s < n; ++s)
            {
                float in[2] {};
                for (int i = 0; i < copies; ++i)
                {
                    const auto x = oscillator (shape1, v.phase1[i], step1[i], width) * one + oscillator (shape2, v.phase2[i], step2[i], width) * two;
                    in[0] += x * panLeft[i];
                    in[1] += x * panRight[i];
                    v.phase1[i] += step1[i]; if (v.phase1[i] >= 1.0f) v.phase1[i] -= 1.0f;
                    v.phase2[i] += step2[i]; if (v.phase2[i] >= 1.0f) v.phase2[i] -= 1.0f;
                }
                const auto extra = (low > 0.0f ? std::sin (twoPi * v.subPhase) * low * 0.5f : 0.0f) + (hiss > 0.0f ? (random.nextFloat() - 0.5f) * hiss * 0.6f : 0.0f);
                v.subPhase += below; if (v.subPhase >= 1.0f) v.subPhase -= 1.0f;

                v.filter.next();
                const auto level = v.amp.next() * v.velocity * (1.0f - toLevel * 0.5f * (1.0f - wave));
                float* out[] { mixL, mixR };
                for (int ch = 0; ch < 2; ++ch)
                {
                    const auto x = push > 1.001f ? std::tanh ((in[ch] + extra) * push) : in[ch] + extra;
                    const auto high = (x - (g + k) * v.s1[ch] - v.s2[ch]) * d;
                    const auto band = high * g + v.s1[ch];
                    const auto lowPass = band * g + v.s2[ch];
                    v.s1[ch] = high * g + band;
                    v.s2[ch] = band * g + lowPass;
                    out[ch][s] += (which == 0 ? lowPass : which == 1 ? band * k : high) * level;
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
}

//==============================================================================
KeysPlugin::KeysPlugin (te::PluginCreationInfo info) : InstrumentPlugin (info)
{
    section ("Sound");
    kind = addFloat ("kind", "Type", steps (5), piano, names ({ "Piano", "Electric", "Organ", "Clav", "Mallets" }), "Which keyboard it is. New notes use it.");
    tone = addFloat ("tone", "Tone", { -100.0f, 100.0f }, 0.0f, percent, "Darker or brighter.");
    hammer = addFloat ("hammer", "Hammer", { 0.0f, 100.0f }, 35.0f, percent, "The knock at the start of a note (on the organ, its click).");
    length = addFloat ("length", "Ring", { 25.0f, 300.0f }, 100.0f, percent, "How long a held note rings.");
    release = addFloat ("release", "Release", skewed (0.02f, 4.0f, 0.4f), 0.18f, secs, "How long it fades out after you let go.");
    section ("Movement");
    tremolo = addFloat ("tremolo", "Tremolo", { 0.0f, 100.0f }, 0.0f, percent, "The sound swings left and right, as an electric piano's does.");
    tremoloSpeed = addFloat ("tremoloSpeed", "Speed", skewed (0.2f, 12.0f, 4.0f), 4.5f, slow, "How fast it swings.");
    width = addFloat ("width", "Width", { 0.0f, 100.0f }, 60.0f, percent, "How far low and high notes sit apart.");
    section ("Playing");
    velocity = addFloat ("velocity", "Velocity", { 0.0f, 100.0f }, 80.0f, percent, "How much softer and duller soft notes are (not the organ).");
    tune = addFloat ("tune", "Tune", { -100.0f, 100.0f }, 0.0f, cents, "Fine pitch, in hundredths of a semitone.");
    volume = addFloat ("volume", "Volume", { -60.0f, 12.0f }, -6.0f, db, "The instrument's level.");
}

void KeysPlugin::prepare()
{
    gain.reset (rate, smoothingSeconds);
    gain.setCurrentAndTargetValue (dsp::dbToGain (volume->getCurrentValue()));
}

void KeysPlugin::silence()
{
    for (auto& v : voices)
        v.partials = 0;
}

void KeysPlugin::startNote (int note, float hit, int channel)
{
    // The same key fades quickly under the new note; a full house loses its oldest.
    Voice* pick = nullptr;
    for (auto& v : voices)
        if (v.partials > 0 && v.note == note)
            let_go (v, 0.03f);
    for (auto& v : voices)
        if (pick == nullptr || std::pair (v.partials > 0, v.age) < std::pair (pick->partials > 0, pick->age))
            pick = &v;

    auto& v = *pick;
    const auto type = (Kind) juce::roundToInt (kind->getCurrentValue());
    const auto soft = type == organ ? 0.0f : share (velocity) * (1.0f - hit);   // 0 at full strength
    const auto f0 = hertz ((float) note + tune->getCurrentValue() / 100.0f);
    const auto keyed = ((float) note - 60.0f) / 12.0f;                           // octaves from middle C
    const auto bright = share (tone) - soft * 0.9f;
    const auto ring = share (length);

    for (auto& other : voices)
        other.bend.noteStarts (channel, other.held);
    v.bend.start (channel, bends);
    v.note = note;
    v.held = true;
    v.age = ++started;
    v.sustains = type == organ;
    v.level = (1.0f - soft * 0.85f) * (1.0f - soft * 0.4f) * 0.22f;
    v.fade = 1.0f;
    v.fadeStep = 0.0f;
    v.attack = 0.0f;
    v.attackStep = (float) (1.0 / (rate * (type == organ ? 0.006 : 0.0015)));
    v.knock = share (hammer) * (type == organ ? 0.05f : 0.35f) * (1.0f - soft * 0.7f);
    v.knockFall = dsp::coefficient (rate, type == piano ? 9.0 : 3.0);
    v.knockTone = type == piano ? 0.12f : 0.4f;
    v.partials = 0;

    const auto place = juce::jlimit (0.1f, 0.9f, 0.5f + keyed * 0.13f * share (width));
    const auto add = [&] (float ratio, float level, float seconds, float pan)
    {
        const auto f = f0 * ratio;
        if (f > rate * 0.45 || v.partials >= maxPartials || std::abs (level) < 1.0e-5f)
            return;
        auto& p = v.sines[(size_t) v.partials++];
        const auto w = juce::MathConstants<double>::twoPi * f / rate;
        const auto fall = seconds <= 0.0f ? 1.0 : std::exp (-6.9 / (rate * seconds * ring));
        p.re = 0.0f;
        p.im = level * std::exp2 (bright * 0.75f * std::log2 (std::max (1.0f, ratio)));
        p.cosine = (float) (std::cos (w) * fall);
        p.sine = (float) (std::sin (w) * fall);
        p.pan = pan;
    };

    switch (type)
    {
        case electric:
        {
            const auto length_ = 5.0f * std::exp2 (-keyed * 0.6f);
            add (1.0f, 1.0f, length_, place);
            add (2.0f, 0.28f * (1.0f - soft * 0.6f), length_ * 0.55f, place);
            add (3.0f, 0.12f * (1.0f - soft * 0.8f), length_ * 0.35f, place);
            add (4.0f, 0.05f * (1.0f - soft), length_ * 0.25f, place);
            add (7.1f, 0.10f * (1.0f - soft * 0.8f), 0.35f, place);   // the tine's bell
            add (14.3f, 0.05f * (1.0f - soft * 0.8f), 0.18f, place);
            break;
        }
        case organ:
        {
            // Drawbars 88 8000 004 with a touch of the third (DRAFT).
            constexpr float bars[][2] { { 0.5f, 0.8f }, { 1.5f, 0.55f }, { 1.0f, 0.9f }, { 2.0f, 0.45f }, { 3.0f, 0.25f }, { 4.0f, 0.18f }, { 8.0f, 0.12f } };
            for (const auto& [ratio, level] : bars)
                add (ratio, level * 0.55f, 0.0f, place);
            break;
        }
        case clav:
            for (int n = 1; n <= maxPartials; ++n)   // plucked near the end, picked up near the bridge
                add ((float) n * std::sqrt (1.0f + 0.0002f * (float) (n * n)), std::sin (pi * (float) n * 0.13f) * std::sin (pi * (float) n * 0.21f) * 2.2f / std::sqrt ((float) n),
                     2.2f * std::exp2 (-keyed * 0.5f) / (1.0f + 0.22f * (float) n), place);
            break;
        case mallets:
            add (1.0f, 1.0f, 3.2f * std::exp2 (-keyed * 0.7f), place);
            add (3.99f, 0.32f * (1.0f - soft * 0.5f), 0.9f * std::exp2 (-keyed * 0.5f), place);
            add (9.9f, 0.10f * (1.0f - soft * 0.7f), 0.25f, place);
            break;
        case piano:
        default:
        {
            // Stiff strings run sharp as they go up, and upper partials die sooner. The lowest three have a second
            // string a hair away, which makes the slow beating.
            const auto stiffness = 0.00022f * std::exp2 (keyed * 1.1f);
            const auto length_ = 9.0f * std::exp2 (-keyed * 0.75f);
            const auto roll = 1.25f + std::max (0.0f, keyed) * 0.25f;
            for (int n = 1; n <= maxPartials - 3; ++n)
            {
                const auto ratio = (float) n * std::sqrt ((1.0f + stiffness * (float) (n * n)) / (1.0f + stiffness));
                const auto struck = std::abs (std::sin (pi * (float) n / 8.3f)) + 0.08f;   // the hammer hits an eighth along
                const auto level = 1.6f * struck / std::pow ((float) n, roll) * (n == 1 && keyed < -1.5f ? 0.6f : 1.0f);
                const auto pan = juce::jlimit (0.0f, 1.0f, place + (n & 1 ? 0.1f : -0.1f) * share (width));
                const auto seconds = length_ / (1.0f + 0.16f * (float) (n - 1));
                if (n <= 3)
                {
                    add (ratio, level * 0.6f, seconds, pan);
                    add (ratio * 1.0004f, level * 0.4f, seconds * 1.5f, 1.0f - pan);
                }
                else
                {
                    add (ratio, level, seconds, pan);
                }
            }
            break;
        }
    }
}

void KeysPlugin::let_go (Voice& v, float seconds)
{
    v.held = false;
    v.fadeStep = std::max (v.fadeStep, (float) (1.0 / (rate * std::max (0.005f, seconds))));
}

void KeysPlugin::releaseNote (int note)
{
    for (auto& v : voices)
        if (v.partials > 0 && v.held && v.note == note)
            let_go (v, v.sustains ? std::min (0.05f, release->getCurrentValue()) : release->getCurrentValue());
}

void KeysPlugin::releaseAll()
{
    for (auto& v : voices)
        if (v.partials > 0)
            let_go (v, 0.05f);
}

void KeysPlugin::render (float* left, float* right, int samples)
{
    gain.setTargetValue (dsp::dbToGain (volume->getCurrentValue()));
    const auto swing = share (tremolo), step = tremoloSpeed->getCurrentValue() / (float) rate;

    for (int start = 0; start < samples; start += 32)
    {
        const auto n = std::min (32, samples - start);
        float mixL[32] {}, mixR[32] {};
        for (auto& v : voices)
        {
            if (v.partials == 0)
                continue;
            const auto bend = v.bend.advance (bends, n, rate);
            const auto bent = bend != 0.0f ? twoPi * (std::exp2 (bend / 12.0f) - 1.0f) : 0.0f;
            float l[32] {}, r[32] {}, loudest = 0.0f;
            for (int i = 0; i < v.partials; ++i)
            {
                auto& p = v.sines[(size_t) i];
                auto c = p.cosine, s = p.sine;
                if (bent != 0.0f)   // pitch bend turns every partial a little further
                {
                    const auto extra = std::atan2 (s, c) * bent / twoPi, ce = std::cos (extra), se = std::sin (extra);
                    c = p.cosine * ce - p.sine * se;
                    s = p.sine * ce + p.cosine * se;
                }
                const auto gl = 1.0f - p.pan, gr = p.pan;
                auto re = p.re, im = p.im;
                for (int k = 0; k < n; ++k)
                {
                    const auto next = re * c - im * s;
                    im = re * s + im * c;
                    re = next;
                    l[k] += re * gl;
                    r[k] += re * gr;
                }
                p.re = re;
                p.im = im;
                loudest = std::max (loudest, std::abs (re) + std::abs (im));
            }
            for (int k = 0; k < n; ++k)
            {
                v.attack = std::min (1.0f, v.attack + v.attackStep);
                v.fade = std::max (0.0f, v.fade - v.fadeStep);
                v.knockMemory += ((random.nextFloat() - 0.5f) * v.knock - v.knockMemory) * v.knockTone;
                v.knock *= v.knockFall;
                const auto level = v.level * v.attack * v.fade * v.fade * 2.0f;
                mixL[k] += (l[k] + v.knockMemory) * level;
                mixR[k] += (r[k] + v.knockMemory) * level;
            }
            if (v.fade <= 0.0f || (loudest < 1.0e-4f && v.knock < 1.0e-4f))
                v.partials = 0;
        }
        for (int k = 0; k < n; ++k)
        {
            const auto g = gain.getNextValue();
            const auto move = swing * 0.7f * std::sin (twoPi * (float) wobble.advance (step));
            left[start + k] += mixL[k] * g * (1.0f - move);
            right[start + k] += mixR[k] * g * (1.0f + move);
        }
    }
}
} // namespace wwd
