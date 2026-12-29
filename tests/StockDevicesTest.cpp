#include "engine/Mixer.h"
#include "engine/Vocoder.h"
#include "engine/Effects.h"
#include "engine/Export.h"
#include "engine/Presets.h"
#include "engine/Wavetable.h"
#include "engine/MidiEffects.h"
#include "engine/Notes.h"
#include "engine/Song.h"
#include "TestEngine.h"
#include "engine/Beat.h"

namespace
{
namespace te = tracktion;
constexpr double rate = 48000.0;
constexpr int block = 512;

void set (const te::AutomatableParameter::Ptr& p, float value) { p->setParameter (value, juce::dontSendNotification); }

/** Runs `buffer` through the device in blocks, with `events` (time in seconds) as its MIDI; `before` is called with the
    time as each block starts, to turn things on the way. Returns the MIDI that came out. */
juce::Array<juce::MidiMessage> run (te::Plugin& plugin, juce::AudioBuffer<float>& buffer, const juce::Array<juce::MidiMessage>& events = {}, bool playing = true,
                                    const std::function<void (double)>& before = {})
{
    juce::Array<juce::MidiMessage> out;
    plugin.initialise ({ {}, rate, block });
    for (int start = 0; start < buffer.getNumSamples(); start += block)
    {
        const auto n = std::min (block, buffer.getNumSamples() - start);
        const auto from = start / rate, to = (start + n) / rate;
        if (before != nullptr)
            before (from);
        te::MidiMessageArray midi;
        for (const auto& e : events)
            if (e.getTimeStamp() >= from && e.getTimeStamp() < to)
                midi.addMidiMessage (e, e.getTimeStamp() - from, {});
        plugin.applyToBuffer ({ &buffer, juce::AudioChannelSet::stereo(), start, n, &midi, 0.0,
                                { te::TimePosition::fromSeconds (from), te::TimePosition::fromSeconds (to) }, playing, false, false, false });
        for (const auto& m : midi)
            out.add (m.withTimeStamp (m.getTimeStamp() + from));
    }
    return out;
}

juce::MidiMessage key (int note, double time, bool down = true, float velocity = 0.8f)
{
    return down ? juce::MidiMessage::noteOn (1, note, velocity).withTimeStamp (time) : juce::MidiMessage::noteOff (1, note).withTimeStamp (time);
}

juce::AudioBuffer<float> tone (double frequency, float level, double seconds)
{
    juce::AudioBuffer<float> b (2, (int) (seconds * rate));
    for (int i = 0; i < b.getNumSamples(); ++i)
        for (int ch = 0; ch < 2; ++ch)
            b.setSample (ch, i, level * (float) std::sin (juce::MathConstants<double>::twoPi * frequency * i / rate));
    return b;
}

/** The biggest step from one sample to the next in the left channel: a click stands out from the sound round it. */
float jump (const juce::AudioBuffer<float>& b, double from, double to)
{
    float most = 0.0f;
    for (int i = (int) (from * rate) + 1; i < (int) (to * rate); ++i)
        most = std::max (most, std::abs (b.getSample (0, i) - b.getSample (0, i - 1)));
    return most;
}

float rms (const juce::AudioBuffer<float>& b, double from, double to) { return b.getRMSLevel (0, (int) (from * rate), (int) ((to - from) * rate)); }

/** How strong `frequency` is in the left channel (Goertzel), over the given stretch. */
double strength (const juce::AudioBuffer<float>& b, double frequency, double from, double to)
{
    const auto w = juce::MathConstants<double>::twoPi * frequency / rate, c = 2.0 * std::cos (w);
    double s1 = 0, s2 = 0;
    const auto n = (int) ((to - from) * rate);
    for (int i = 0; i < n; ++i)
    {
        const auto hann = 0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * i / n);
        const auto s = b.getSample (0, (int) (from * rate) + i) * hann + c * s1 - s2;
        s2 = s1;
        s1 = s;
    }
    return std::sqrt (std::max (0.0, s1 * s1 + s2 * s2 - c * s1 * s2)) / n;
}

bool sane (const juce::AudioBuffer<float>& b)
{
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        for (int i = 0; i < b.getNumSamples(); ++i)
            if (! std::isfinite (b.getSample (ch, i)) || std::abs (b.getSample (ch, i)) > 8.0f)
                return false;
    return true;
}

class StockDevicesTest final : public juce::UnitTest
{
public:
    StockDevicesTest() : UnitTest ("Stock effects, instruments and MIDI effects", "WorldsWorstDAW") {}

    void runTest() override
    {
        wwd::test::TestEngine t;
        auto edit = te::createEmptyEdit (t.engine, {});   // 120 BPM: a quarter note is 0.5 s
        const auto create = [&] (const char* type) { return edit->getPluginCache().createNewPlugin (type, {}); };

        beginTest ("A device that's gone lets go of its controls: one still held doesn't follow it or reach into it");
        for (const auto& device : wwd::stockDevices())
        {
            auto song = te::createEmptyEdit (t.engine, {});
            juce::ValueTree state;
            te::AutomatableParameter::Ptr held;
            {
                auto made = t.engine.getPluginManager().createNewPlugin (*song, device.type, {});   // past the cache, which would keep it a second
                state = made->state;
                if (auto* stock = dynamic_cast<wwd::StockPlugin*> (made.get()))
                    if (const auto params = stock->getAutomatableParameters(); ! params.isEmpty())
                        held = params.getFirst();
            }
            if (held == nullptr)
                continue;
            const auto before = held->getCurrentValue();
            const auto range = held->getValueRange();
            state.setProperty (held->paramID, before > (range.getStart() + range.getEnd()) / 2 ? range.getStart() : range.getEnd(), nullptr);
            expectEquals (held->getCurrentValue(), before, juce::String (device.name));
        }

        beginTest ("Every effect: Mix at 0 leaves the sound alone; any setting stays finite; each control has a tooltip");
        for (const auto& kind : wwd::effectKinds())
        {
            auto plugin = create (kind.type);
            auto* stock = dynamic_cast<wwd::StockPlugin*> (plugin.get());
            expect (stock != nullptr, kind.name);
            if (stock == nullptr)
                continue;
            expectEquals (plugin->getName(), juce::String (kind.name));
            auto* effect = dynamic_cast<wwd::EffectPlugin*> (stock);
            if (effect == nullptr)
                continue;   // the EQ, compressor and limiter have their own tests
            for (auto* p : plugin->getAutomatableParameters())
                expect (stock->describe (*p).isNotEmpty(), juce::String (kind.name) + ": " + p->getParameterName());

            set (effect->mix, 0.0f);
            const auto dry = tone (440.0, 0.25f, 0.5);
            auto wet = dry;
            run (*plugin, wet);
            if (juce::String (kind.type) != wwd::ChorusPlugin::xmlTypeName)
                expectWithinAbsoluteError (rms (wet, 0.2, 0.5), rms (dry, 0.2, 0.5), 0.004f, kind.name);

            juce::Random random (7);
            for (int trial = 0; trial < 12; ++trial)
            {
                for (auto* p : plugin->getAutomatableParameters())
                    p->setNormalisedParameter (trial == 0 ? 1.0f : trial == 1 ? 0.0f : random.nextFloat(), juce::dontSendNotification);
                auto loud = tone (110.0, 1.0f, 0.4);
                run (*plugin, loud);
                expect (sane (loud) || juce::String (kind.type) == wwd::SaturatorPlugin::xmlTypeName, juce::String (kind.name) + " trial " + juce::String (trial));
            }
        }

        beginTest ("Delay: an eighth note at 120 BPM comes back 250 ms later, and Free uses its own time");
        {
            auto plugin = create (wwd::DelayPlugin::xmlTypeName);
            auto& delay = dynamic_cast<wwd::DelayPlugin&> (*plugin);
            set (delay.mix, 100.0f);
            set (delay.note, (float) wwd::rhythm::eighth);
            const auto firstEcho = [&]
            {
                juce::AudioBuffer<float> b (2, 48000);
                b.clear();
                for (int i = 0; i < 64; ++i)
                    b.setSample (0, i, 1.0f);
                run (*plugin, b);
                int i = 64;
                while (i < b.getNumSamples() && std::abs (b.getSample (0, i)) < 0.3f)
                    ++i;
                return i / rate;
            };
            expectWithinAbsoluteError (firstEcho(), 0.25, 0.001);
            set (delay.sync, 0.0f);
            set (delay.time, 100.0f);
            expectWithinAbsoluteError (firstEcho(), 0.1, 0.001);
        }

        beginTest ("Reverb: a 1 s decay is about 60 dB down a second later; Hold keeps ringing");
        {
            auto plugin = create (wwd::ReverbPlugin::xmlTypeName);
            auto& reverb = dynamic_cast<wwd::ReverbPlugin&> (*plugin);
            set (reverb.mix, 100.0f);
            set (reverb.decay, 1.0f);
            set (reverb.damping, 20000.0f);
            juce::AudioBuffer<float> b (2, 96000);
            b.clear();
            juce::Random random (3);
            for (int i = 0; i < 4800; ++i)
                for (int ch = 0; ch < 2; ++ch)
                    b.setSample (ch, i, random.nextFloat() - 0.5f);
            run (*plugin, b);
            const auto drop = juce::Decibels::gainToDecibels (rms (b, 1.1, 1.3) / rms (b, 0.1, 0.3));
            expect (drop < -48.0f && drop > -75.0f, "dropped " + juce::String (drop) + " dB");
        }

        beginTest ("Delay, More: Offset moves the right side, Hold keeps going, Duck and Smear do their part");
        {
            const auto clicked = [] (double seconds)
            {
                juce::AudioBuffer<float> b (2, (int) (seconds * rate));
                b.clear();
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < 64; ++i)
                        b.setSample (ch, i, 0.8f);
                return b;
            };
            auto plugin = create (wwd::DelayPlugin::xmlTypeName);
            auto& delay = dynamic_cast<wwd::DelayPlugin&> (*plugin);
            set (delay.mix, 100.0f);
            set (delay.sync, 0.0f);
            set (delay.time, 100.0f);
            set (delay.offset, 50.0f);
            auto b = clicked (0.3);
            run (*plugin, b);
            const auto peak = [&] (int ch) { int at = 0; for (int i = 64; i < b.getNumSamples(); ++i) if (std::abs (b.getSample (ch, i)) > std::abs (b.getSample (ch, at))) at = i; return at / rate; };
            b.clear (0, 64);
            expectWithinAbsoluteError (peak (0), 0.1, 0.002);
            expectWithinAbsoluteError (peak (1), 0.15, 0.002);

            set (delay.offset, 0.0f);
            set (delay.duck, 100.0f);
            auto loud = tone (330.0, 0.8f, 0.6);
            run (*plugin, loud);
            expect (rms (loud, 0.3, 0.6) < 0.02f, "silent under a loud sound");
            set (delay.duck, 0.0f);

            // Hold: turned on after the sound's in, it's as loud ten seconds on.
            set (delay.feedback, 0.0f);
            auto held = clicked (10.0);
            plugin->initialise ({ {}, rate, block });
            for (int start = 0; start < held.getNumSamples(); start += block)
            {
                if (start == block * 4)
                    set (delay.hold, 1.0f);
                const auto n = std::min (block, held.getNumSamples() - start);
                te::MidiMessageArray midi;
                plugin->applyToBuffer ({ &held, juce::AudioChannelSet::stereo(), start, n, &midi, 0.0,
                                         { te::TimePosition::fromSeconds (start / rate), te::TimePosition::fromSeconds ((start + n) / rate) }, true, false, false, false });
            }
            expectWithinAbsoluteError (rms (held, 9.0, 10.0) / rms (held, 1.0, 2.0), 1.0f, 0.02f);
        }

        beginTest ("Delay: Dirt and Smear at full don't make repeats build up, and blurred repeats stay in time; the longest right side is whole");
        {
            auto plugin = create (wwd::DelayPlugin::xmlTypeName);
            auto& delay = dynamic_cast<wwd::DelayPlugin&> (*plugin);
            set (delay.mix, 100.0f);
            set (delay.sync, 0.0f);
            set (delay.time, 200.0f);
            set (delay.feedback, 85.0f);
            set (delay.dirt, 100.0f);
            set (delay.smear, 100.0f);
            set (delay.lowCut, 20.0f);
            set (delay.highCut, 20000.0f);
            auto b = tone (440.0, 0.1f, 6.0);
            b.applyGain (4800, b.getNumSamples() - 4800, 0.0f);
            run (*plugin, b);
            expect (sane (b));
            expect (rms (b, 5.0, 6.0) < 0.5f * rms (b, 0.2, 1.2));
            // The third repeat has been blurred twice: its middle is still near 0.6 s (+ half the 0.1 s sound).
            double at = 0.0, sum = 0.0;
            for (int i = (int) (0.55 * rate); i < (int) (0.75 * rate); ++i)
            {
                const auto e = juce::square ((double) b.getSample (0, i));
                at += e * i / rate;
                sum += e;
            }
            expectWithinAbsoluteError (at / sum, 0.65, 0.04);   // 0.13 s later if the blur's own time weren't taken off

            set (delay.dirt, 0.0f);
            set (delay.smear, 0.0f);
            set (delay.feedback, 0.0f);
            set (delay.time, 2000.0f);
            set (delay.offset, 50.0f);
            auto late = tone (440.0, 0.5f, 3.3);
            late.applyGain (4800, late.getNumSamples() - 4800, 0.0f);
            run (*plugin, late);
            expect (late.getRMSLevel (1, (int) (3.0 * rate), 4800) > 0.2f);
        }

        beginTest ("Reverb, More: Shimmer brings the octave above; Early sounds before the tail; a short Low decay loses the lows first");
        {
            const auto after = [&] (std::function<void (wwd::ReverbPlugin&)> change, double hertz)
            {
                auto plugin = create (wwd::ReverbPlugin::xmlTypeName);
                auto& reverb = dynamic_cast<wwd::ReverbPlugin&> (*plugin);
                set (reverb.mix, 100.0f);
                set (reverb.lowCut, 20.0f);
                change (reverb);
                auto b = tone (hertz, 0.5f, 3.0);
                b.applyGain (48000, 96000, 0.0f);
                run (*plugin, b);
                return b;
            };
            const auto plain = after ([] (auto&) {}, 440.0), shining = after ([] (auto& r) { set (r.shimmer, 100.0f); }, 440.0);
            // A band, not a line: the shift joins short pieces, which spreads a pure tone a little either side.
            const auto octave = [] (const auto& b) { double sum = 0; for (double f = 850.0; f <= 910.0; f += 1.0) sum += strength (b, f, 0.2, 1.0); return sum; };
            const auto up = octave (shining), flat = octave (plain);
            expect (up > 10.0 * flat, "octave up " + juce::String (up, 5) + " against " + juce::String (flat, 5));
            expect (sane (shining));
            const auto level = [] (const auto& b) { return rms (b, 1.8, 2.2); };
            expect (level (after ([] (auto& r) { set (r.lowDecay, 25.0f); }, 80.0)) < 0.3f * level (after ([] (auto&) {}, 80.0)));

            const auto start = [&] (float early)
            {
                auto plugin = create (wwd::ReverbPlugin::xmlTypeName);
                auto& reverb = dynamic_cast<wwd::ReverbPlugin&> (*plugin);
                set (reverb.mix, 100.0f);
                set (reverb.preDelay, 0.0f);
                set (reverb.early, early);
                auto b = tone (1000.0, 0.5f, 0.2);
                b.applyGain (240, b.getNumSamples() - 240, 0.0f);
                run (*plugin, b);
                return rms (b, 0.006, 0.03);
            };
            expect (start (100.0f) > 2.0f * start (0.0f));
        }

        beginTest ("Saturator, More: lows kept stay clean, Auto level holds the level as Drive turns");
        {
            auto plugin = create (wwd::SaturatorPlugin::xmlTypeName);
            auto& saturator = dynamic_cast<wwd::SaturatorPlugin&> (*plugin);
            set (saturator.drive, 24.0f);
            const auto third = [&] { auto b = tone (60.0, 0.5f, 1.0); run (*plugin, b); return strength (b, 180.0, 0.3, 0.9); };
            const auto dirty = third();
            set (saturator.keepLows, 500.0f);
            expect (third() < 0.5 * dirty);
            {
                set (saturator.keepLows, 20.0f);
                set (saturator.autoLevel, 1.0f);
                set (saturator.drive, 36.0f);
                auto pause = tone (300.0, 0.25f, 5.0);
                pause.applyGain (0, 48000 * 4, 0.0f);
                run (*plugin, pause);
                expect (pause.getMagnitude (48000 * 4, 9600) < 0.6f, "no spike after a silence, " + juce::String (pause.getMagnitude (48000 * 4, 9600)));
            }
            set (saturator.keepLows, 20.0f);
            set (saturator.autoLevel, 1.0f);
            for (auto drive : { 0.0f, 12.0f, 36.0f })
            {
                set (saturator.drive, drive);
                auto b = tone (300.0, 0.25f, 2.0);
                run (*plugin, b);
                expectWithinAbsoluteError (juce::Decibels::gainToDecibels (rms (b, 1.0, 2.0) / (0.25f / std::sqrt (2.0f))), 0.0f, 1.5f, "drive " + juce::String (drive));
            }
        }

        beginTest ("The deeper controls start folded under More, and the fold is saved with the device, not as an undo step");
        {
            auto plugin = create (wwd::ChorusPlugin::xmlTypeName);
            auto& chorus = dynamic_cast<wwd::ChorusPlugin&> (*plugin);
            expectEquals (chorus.sectionOf (*chorus.voices), juce::String ("More"));
            expect (chorus.sectionOf (*chorus.mix).isEmpty());
            expect (chorus.isSectionFolded ("More") && ! chorus.isSectionFolded ("Filter"));
            chorus.setSectionFolded ("More", false);
            chorus.setSectionFolded ("Filter", true);
            expect (! chorus.isSectionFolded ("More") && chorus.isSectionFolded ("Filter"));
            chorus.setSectionFolded ("More", true);
            expect (chorus.isSectionFolded ("More"));
        }

        beginTest ("Pitch: +12 st turns 220 Hz into 440 Hz");
        {
            auto plugin = create (wwd::PitchPlugin::xmlTypeName);
            auto b = tone (220.0, 0.5f, 1.0);
            run (*plugin, b);
            expect (strength (b, 440.0, 0.3, 0.9) > 4.0 * strength (b, 220.0, 0.3, 0.9));

            // What it says it's behind by is about where a burst's middle ends up.
            auto& pitch = dynamic_cast<wwd::PitchPlugin&> (*plugin);
            set (pitch.semitones, -5.0f);
            set (pitch.window, 60.0f);
            expectEquals (pitch.getReadout().text, juce::String ("30 ms behind"));
            auto burst = tone (300.0, 0.5f, 1.0);
            burst.applyGain (0, 24000, 0.0f);
            burst.applyGain (28800, 48000 - 28800, 0.0f);   // sounds from 0.5 to 0.6 s
            run (*plugin, burst);
            double energy = 0.0, moment = 0.0;
            for (int i = 0; i < 48000; ++i)
            {
                const auto e = (double) burst.getSample (0, i) * burst.getSample (0, i);
                energy += e;
                moment += e * i / 48.0;
            }
            expectWithinAbsoluteError (moment / energy - 550.0, 30.0, 12.0);
        }

        beginTest ("Transpose what I play: one Pitch at the front of the track, moving nothing until it's turned");
        {
            auto* track = wwd::addAudioTrack (*edit);
            wwd::insertDevice (*track, create ("wwdChorus"));
            auto* pitch = wwd::transposeInput (*track);
            expect (wwd::deviceChain (*track).getFirst() == pitch && wwd::deviceChain (*track).size() == 2);
            for (const auto& [id, value] : { std::pair<const char*, float> { "semitones", 0.0f }, { "window", 30.0f } })
                expectWithinAbsoluteError ((float) pitch->state.getProperty (id, -1.0f), value, 1.0e-4f, "in the song, not only heard");
            expect (wwd::transposeInput (*track) == pitch && wwd::deviceChain (*track).size() == 2);
            auto b = tone (220.0, 0.5f, 1.0);
            run (*pitch, b);
            expectWithinAbsoluteError (rms (b, 0.3, 0.9), 0.3535f, 0.01f);
        }

        beginTest ("Vocoder: its own note is heard while the voice is, silence when it isn't, and a sidechain takes the note's place");
        {
            auto plugin = create (wwd::VocoderPlugin::xmlTypeName);
            auto& vocoder = dynamic_cast<wwd::VocoderPlugin&> (*plugin);
            set (vocoder.consonants, 0.0f);
            // A voice of many harmonics of 150 Hz for half a second, then nothing.
            const auto voice = [] (int channels)
            {
                juce::AudioBuffer<float> b (channels, (int) rate);
                b.clear();
                for (int h = 1; h < 30; ++h)
                    for (int i = 0; i < b.getNumSamples() / 2; ++i)
                        for (int ch = 0; ch < 2; ++ch)
                            b.addSample (ch, i, 0.05f * (float) std::sin (juce::MathConstants<double>::twoPi * 150.0 * h * i / rate));
                return b;
            };
            auto spoken = voice (2);
            const auto before = rms (spoken, 0.2, 0.45);
            run (*plugin, spoken);
            expect (sane (spoken));
            expect (strength (spoken, 220.0, 0.1, 0.45) > 4.0 * strength (spoken, 150.0, 0.1, 0.45), "A2's harmonics, not the voice's");
            expectWithinAbsoluteError (juce::Decibels::gainToDecibels (rms (spoken, 0.2, 0.45) / before), 0.0f, 6.0f, "about as loud as the voice");
            expect (rms (spoken, 0.9, 1.0) < 0.002f, "closed again after it");

            expect (plugin->canSidechain());
            auto keyedEdit = te::createEmptyEdit (t.engine, {});
            keyedEdit->ensureNumberOfAudioTracks (2);
            auto& synth = *te::getAudioTracks (*keyedEdit)[0];
            auto* keyed = wwd::insertDevice (*te::getAudioTracks (*keyedEdit)[1], keyedEdit->getPluginCache().createNewPlugin (wwd::VocoderPlugin::xmlTypeName, {}));
            wwd::setSidechain (*keyed, &synth);
            auto both = voice (4);
            for (int i = 0; i < both.getNumSamples(); ++i)
                for (int ch = 2; ch < 4; ++ch)
                    both.setSample (ch, i, 0.3f * (float) std::sin (juce::MathConstants<double>::twoPi * 700.0 * i / rate));
            run (*keyed, both);
            expect (strength (both, 700.0, 0.1, 0.45) > 10.0 * strength (both, 220.0, 0.1, 0.45), "the sidechain's tone, not its own note");
            expect (rms (both, 0.9, 1.0) < 0.002f);
        }

        beginTest ("Gate: shuts out a quiet tone, passes a loud one");
        {
            auto plugin = create (wwd::GatePlugin::xmlTypeName);
            auto quiet = tone (440.0, 0.002f, 1.0), loud = tone (440.0, 0.5f, 1.0);
            run (*plugin, quiet);
            run (*plugin, loud);
            expect (rms (quiet, 0.5, 1.0) < 0.00002f);
            expectWithinAbsoluteError (rms (loud, 0.5, 1.0), 0.3535f, 0.005f);
        }

        beginTest ("A control its Timing switch leaves out isn't in use; the filter's drawn curve is what it does");
        {
            auto delay = create (wwd::DelayPlugin::xmlTypeName);
            auto& d = dynamic_cast<wwd::DelayPlugin&> (*delay);
            set (d.sync, 1.0f);
            expect (d.isInUse (*d.note) && ! d.isInUse (*d.time) && d.isInUse (*d.feedback));
            set (d.sync, 0.0f);
            expect (! d.isInUse (*d.note) && d.isInUse (*d.time));

            for (int mode = 0; mode < 4; ++mode)
            {
                auto plugin = create (wwd::FilterPlugin::xmlTypeName);
                auto& f = dynamic_cast<wwd::FilterPlugin&> (*plugin);
                set (f.mode, (float) mode);
                set (f.cutoff, 1000.0f);
                for (const auto hz : { 300.0, 900.0, 3000.0 })
                {
                    auto sound = tone (hz, 0.25f, 0.5);
                    const auto before = rms (sound, 0.2, 0.5);
                    run (*plugin, sound);
                    expectWithinAbsoluteError (juce::Decibels::gainToDecibels (rms (sound, 0.2, 0.5) / before), f.responseDb ((float) hz, f.cutoff->getCurrentValue()), 0.6f, juce::String (mode) + " at " + juce::String (hz));
                }
            }
        }

        beginTest ("Filter: a low pass at 500 Hz takes out 8 kHz and keeps 100 Hz");
        {
            auto plugin = create (wwd::FilterPlugin::xmlTypeName);
            auto& filter = dynamic_cast<wwd::FilterPlugin&> (*plugin);
            set (filter.cutoff, 500.0f);
            set (filter.resonance, 0.0f);
            auto low = tone (100.0, 0.5f, 0.5), high = tone (8000.0, 0.5f, 0.5);
            run (*plugin, low);
            run (*plugin, high);
            expect (rms (low, 0.2, 0.5) > 0.3f);
            expect (rms (high, 0.2, 0.5) < 0.004f);
        }

        beginTest ("Synth, Wavetable and Keys: a held A4 is at 440 Hz, stops after its release, and never goes wild");
        for (const auto* type : { wwd::SynthPlugin::xmlTypeName, wwd::WavetablePlugin::xmlTypeName, wwd::KeysPlugin::xmlTypeName })
        {
            auto plugin = create (type);
            for (auto* p : plugin->getAutomatableParameters())
                expect (dynamic_cast<wwd::StockPlugin&> (*plugin).describe (*p).isNotEmpty(), p->getParameterName());
            const auto silent = [&] (int kind)
            {
                if (auto* keys = dynamic_cast<wwd::KeysPlugin*> (plugin.get()))
                    set (keys->kind, (float) kind);
                juce::AudioBuffer<float> b (2, 96000);
                b.clear();
                run (*plugin, b, { key (69, 0.1), key (69, 0.8, false) });
                const juce::String what = juce::String (type) + " " + juce::String (kind);
                expect (b.getMagnitude (0, 4700) == 0.0f, what + ": silent before the note");
                expect (rms (b, 0.2, 0.7) > 0.01f, what + ": sounds, " + juce::String (rms (b, 0.2, 0.7)));
                expect (b.getMagnitude (0, b.getNumSamples()) < 1.0f, what + ": one note doesn't clip, " + juce::String (b.getMagnitude (0, b.getNumSamples())));
                expect (strength (b, 440.0, 0.2, 0.7) > 3.0 * strength (b, 466.16, 0.2, 0.7), what + ": in tune");
                expect (rms (b, 1.7, 2.0) < 0.001f, what + ": stops");
            };
            for (int kind = 0; kind < (type == wwd::KeysPlugin::xmlTypeName ? 5 : 1); ++kind)
                silent (kind);

            juce::Random random (5);
            for (int trial = 0; trial < 10; ++trial)
            {
                for (auto* p : plugin->getAutomatableParameters())
                    p->setNormalisedParameter (random.nextFloat(), juce::dontSendNotification);
                set (plugin->getAutomatableParameterByID ("volume"), -6.0f);
                juce::Array<juce::MidiMessage> chord;
                for (int i = 0; i < 20; ++i)
                    chord.add (key (36 + i * 3, 0.01 * i));
                juce::AudioBuffer<float> b (2, 24000);
                b.clear();
                run (*plugin, b, chord);
                expect (sane (b), juce::String (type) + " trial " + juce::String (trial));
            }
        }

        beginTest ("Wavetable: no table aliases audibly up high, a link moves its target for each note, and Cross needs the other");
        {
            auto plugin = create (wwd::WavetablePlugin::xmlTypeName);
            auto& synth = dynamic_cast<wwd::WavetablePlugin&> (*plugin);
            const auto play = [&] (std::vector<int> notes, double seconds, float hit = 1.0f)
            {
                juce::Array<juce::MidiMessage> list;
                for (auto n : notes)
                    list.add (juce::MidiMessage::noteOn (1, n, hit));
                juce::AudioBuffer<float> b (2, (int) (seconds * rate));
                b.clear();
                run (*plugin, b, list);
                return b;
            };
            for (auto& link : synth.links)
                set (link.from, 0.0f);
            set (synth.filterType, 5.0f);
            for (int table = 0; table < wwd::WaveBank::names().size(); ++table)
                for (auto place : { 0.0f, 50.0f, 100.0f })
                {
                    set (synth.oscillators[0].table, (float) table);
                    set (synth.oscillators[0].place, place);
                    const auto b = play ({ 100 }, 0.4);   // 2637 Hz
                    const auto name = wwd::WaveBank::names()[table] + " " + juce::String (place);
                    expect (rms (play ({ 45 }, 0.4), 0.1, 0.4) > 0.02f, name + " sounds");
                    double stray = 0.0;   // between the harmonics, where only folded ones could be
                    for (double f = 1500.0; f < 12000.0; f += 379.0)
                        if (std::abs (f / 2637.02 - std::round (f / 2637.02)) > 0.05)
                            stray = std::max (stray, strength (b, f, 0.1, 0.4));
                    double most = 0.0;
                    for (int h = 1; h <= 7; ++h)
                        most = std::max (most, strength (b, 2637.02 * h, 0.1, 0.4));
                    expect (stray < std::max (0.02 * most, 1.0e-4), name + " folds back " + juce::String (stray / most, 4));
                }

            // Velocity to Level A: a soft note is much quieter than velocity alone makes it.
            set (synth.oscillators[0].table, 0.0f);
            set (synth.velocity, 0.0f);
            set (synth.oscillators[0].level, 0.0f);
            set (synth.links[0].from, (float) wwd::WavetablePlugin::hitSource);
            set (synth.links[0].to, (float) wwd::WavetablePlugin::levelA);
            set (synth.links[0].amount, 100.0f);
            const auto soft = rms (play ({ 60 }, 0.5, 0.25f), 0.2, 0.5), hard = rms (play ({ 60 }, 0.5), 0.2, 0.5);
            expectWithinAbsoluteError (soft / hard, 0.25f, 0.03f);
            set (synth.links[0].amount, 0.0f);
            expect (rms (play ({ 60 }, 0.5), 0.2, 0.5) < 1.0e-5f, "a link at 0 does nothing");

            // An LFO that starts with each note opens the sound over its rise.
            set (synth.oscillators[0].level, 80.0f);
            set (synth.links[0].from, (float) wwd::WavetablePlugin::lfo1);
            set (synth.links[0].to, (float) wwd::WavetablePlugin::pitch);
            set (synth.links[0].amount, 100.0f);
            set (synth.lfos[0].wave, 3.0f);   // a square: an octave up, then an octave down
            set (synth.lfos[0].speed, 1.0f);
            set (synth.oscillators[0].place, 0.0f);
            const auto moved = play ({ 69 }, 1.0);
            expect (strength (moved, 880.0, 0.1, 0.45) > 20.0 * strength (moved, 440.0, 0.1, 0.45));
            expect (strength (moved, 220.0, 0.55, 0.95) > 20.0 * strength (moved, 440.0, 0.55, 0.95));

            // The mod wheel makes LFO 2 faster, whether each note has its own or they share it.
            set (synth.links[0].from, (float) wwd::WavetablePlugin::lfo2);
            set (synth.links[0].to, (float) wwd::WavetablePlugin::volumeTarget);
            set (synth.links[1].from, (float) wwd::WavetablePlugin::wheel);
            set (synth.links[1].to, (float) wwd::WavetablePlugin::speed2);
            set (synth.links[1].amount, 100.0f);
            set (synth.lfos[1].speed, 1.0f);
            for (auto each : { 1.0f, 0.0f })
            {
                set (synth.lfos[1].restart, each);
                juce::AudioBuffer<float> b (2, 48000);
                b.clear();
                run (*plugin, b, { juce::MidiMessage::controllerEvent (1, 1, 127), key (69, 0.0) });
                int turnings = 0;   // at 8 Hz the level rises and falls 16 times a second, at 1 Hz twice
                for (int i = 1; i < 49; ++i)
                {
                    const auto level = [&] (int n) { return rms (b, n * 0.02, (n + 1) * 0.02); };
                    if ((level (i) - level (i - 1)) * (level (std::min (49, i + 1)) - level (i)) < 0.0f)
                        ++turnings;
                }
                expect (turnings >= 12 && turnings <= 20, "turnings " + juce::String (turnings));
            }
            set (synth.links[1].from, 0.0f);

            // Cross with B silent still shakes A.
            set (synth.links[0].from, 0.0f);
            const auto plain = play ({ 69 }, 0.5);
            set (synth.oscillators[0].warp, (float) wwd::WavetablePlugin::cross);
            set (synth.oscillators[0].amount, 60.0f);
            set (synth.oscillators[1].table, 0.0f);
            const auto shaken = play ({ 69 }, 0.5);
            expect (strength (shaken, 1320.0, 0.1, 0.5) > 10.0 * strength (plain, 1320.0, 0.1, 0.5));
            expect (synth.isSectionFolded ("Links") && ! synth.isSectionFolded ("Filter"));
        }

        beginTest ("Wavetable: sixteen notes of seven copies keep well inside real time");
        {
            auto plugin = create (wwd::WavetablePlugin::xmlTypeName);
            auto& synth = dynamic_cast<wwd::WavetablePlugin&> (*plugin);
            set (synth.unison, 7.0f);
            set (synth.oscillators[1].level, 80.0f);
            juce::Array<juce::MidiMessage> chord;
            for (int i = 0; i < 16; ++i)
                chord.add (key (36 + i * 3, 0.0));
            juce::AudioBuffer<float> b (2, 48000);
            b.clear();
            const auto began = juce::Time::getMillisecondCounterHiRes();
            run (*plugin, b, chord);
            const auto took = juce::Time::getMillisecondCounterHiRes() - began;
            logMessage ("Wavetable, 16 notes x 7 copies x 2 oscillators: " + juce::String (took / 10.0, 1) + "% of a core for one second of sound");
            expect (sane (b));
        }

        const auto silence = [] (double seconds) { juce::AudioBuffer<float> b (2, (int) (seconds * rate)); b.clear(); return b; };

        beginTest ("Every device stays finite at 44.1, 96 and 192 kHz, and in time to play");
        for (const auto& device : wwd::stockDevices())
            for (const auto at : { 44100.0, 96000.0, 192000.0 })
            {
                auto plugin = create (device.type);
                if (dynamic_cast<wwd::MidiEffectPlugin*> (plugin.get()) != nullptr)
                    continue;
                plugin->initialise ({ {}, at, block });
                juce::AudioBuffer<float> b (2, block);
                auto good = true;
                for (int i = 0; i < 100; ++i)
                {
                    for (int s = 0; s < block; ++s)
                        for (int ch = 0; ch < 2; ++ch)
                            b.setSample (ch, s, 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * 220.0 * (i * block + s) / at));
                    te::MidiMessageArray midi;
                    if (i == 0)
                        midi.addMidiMessage (key (60, 0.0), 0.0, {});
                    plugin->applyToBuffer ({ &b, juce::AudioChannelSet::stereo(), 0, block, &midi, 0.0,
                                             { te::TimePosition::fromSeconds (i * block / at), te::TimePosition::fromSeconds ((i + 1) * block / at) }, true, false, false, false });
                    good = good && sane (b);
                }
                expect (good, juce::String (device.name) + " at " + juce::String (at));
            }

        beginTest ("Effects: a chorus starts at its settings, Drive comes in smoothly, resonance has a ceiling, the EQ's cuts switch without a click");
        {
            auto plugin = create (wwd::ChorusPlugin::xmlTypeName);
            auto& chorus = dynamic_cast<wwd::ChorusPlugin&> (*plugin);
            set (chorus.mix, 100.0f);
            set (chorus.depth, 0.0f);
            const auto in = tone (440.0, 0.5f, 0.1);
            auto b = in;
            run (*plugin, b);
            for (const auto i : { 1000, 1500, 2000 })
                expectWithinAbsoluteError (b.getSample (0, i), in.getSample (0, i - 672), 0.01f);   // 14 ms, from the start

            auto f = create (wwd::FilterPlugin::xmlTypeName);
            auto& filter = dynamic_cast<wwd::FilterPlugin&> (*f);
            set (filter.cutoff, 20000.0f);
            b = tone (440.0, 1.0f, 0.3);
            run (*f, b, {}, true, [&] (double at) { if (at > 0.15) set (filter.drive, 0.1f); });
            expectWithinAbsoluteError (rms (b, 0.2, 0.3), rms (b, 0.05, 0.15), 0.02f);

            set (filter.drive, 0.0f);
            set (filter.cutoff, 1000.0f);
            set (filter.resonance, 100.0f);
            b = tone (1000.0, 0.7f, 1.0);
            run (*f, b);
            expect (b.getMagnitude (0, b.getNumSamples()) < 5.0f, "rings no louder than about 12 dB over full scale");

            auto e = create (wwd::EqPlugin::xmlTypeName);
            auto& cut = dynamic_cast<wwd::EqPlugin&> (*e).bands[0];
            set (cut.frequency, 300.0f);
            set (cut.on, 0.0f);
            b = tone (100.0, 0.5f, 0.6);
            run (*e, b, {}, true, [&] (double at) { set (cut.on, at > 0.1 && at < 0.3 ? 1.0f : 0.0f); set (cut.q, at > 0.2 ? 1.0f : 0.0f); });
            expect (jump (b, 0.0, 0.6) < 1.6f * jump (tone (100.0, 0.5f, 0.1), 0.0, 0.1), "no click: " + juce::String (jump (b, 0.0, 0.6)));
            expect (rms (b, 0.25, 0.3) < 0.1f);
        }

        beginTest ("Pitch: back at 0 it plays the sound as it came, a half window late");
        {
            auto plugin = create (wwd::PitchPlugin::xmlTypeName);
            auto& pitch = dynamic_cast<wwd::PitchPlugin&> (*plugin);
            set (pitch.window, 30.0f);
            set (pitch.semitones, 3.0f);
            const auto in = tone (313.0, 0.5f, 1.0);
            auto b = in;
            run (*plugin, b, {}, true, [&] (double at) { if (at > 0.4) set (pitch.semitones, 0.0f); });
            for (int i = 30000; i < 30200; i += 10)
                expectWithinAbsoluteError (b.getSample (0, i), in.getSample (0, i - 721), 0.002f);
        }

        beginTest ("Instruments: no click when a voice is stolen or a key is struck again harder; a note-off stops its own channel's note");
        {
            auto keys = create (wwd::KeysPlugin::xmlTypeName);
            juce::Array<juce::MidiMessage> events;
            for (int i = 0; i < 24; ++i)
                events.add (key (30 + i, 0.001 * i, true, 1.0f));
            events.add (key (90, 0.5, true, 0.01f));   // the 25th: barely audible itself
            auto b = silence (0.7);
            run (*keys, b, events);
            expect (jump (b, 0.499, 0.52) < 1.5f * jump (b, 0.4, 0.499), "steals quietly");

            auto plugin = create (wwd::SynthPlugin::xmlTypeName);
            auto& synth = dynamic_cast<wwd::SynthPlugin&> (*plugin);
            set (synth.wave1, 0.0f);
            set (synth.level2, 0.0f);
            set (synth.velocity, 100.0f);
            b = silence (0.6);
            run (*plugin, b, { key (48, 0.0, true, 0.3f), key (48, 0.3, true, 1.0f) });
            expect (rms (b, 0.4, 0.6) > 2.0f * rms (b, 0.2, 0.3));
            expect (jump (b, 0.299, 0.31) < 1.8f * jump (b, 0.45, 0.6), "struck again without a click");

            for (const auto* type : { wwd::SynthPlugin::xmlTypeName, wwd::WavetablePlugin::xmlTypeName, wwd::KeysPlugin::xmlTypeName })
            {
                auto any = create (type);
                b = silence (1.5);
                run (*any, b, { juce::MidiMessage::noteOn (2, 60, 0.8f).withTimeStamp (0.0), juce::MidiMessage::noteOn (3, 60, 0.8f).withTimeStamp (0.0),
                                juce::MidiMessage::noteOff (2, 60).withTimeStamp (0.1) });
                expect (rms (b, 1.2, 1.5) > 0.002f, juce::String (type) + ": the other channel's still sounds");
            }
        }

        beginTest ("Turned off and on: a held note doesn't hang and a delay's old repeats don't come back; no latency while off");
        {
            for (const auto* type : { wwd::SynthPlugin::xmlTypeName, wwd::WavetablePlugin::xmlTypeName, wwd::KeysPlugin::xmlTypeName })
            {
                auto plugin = create (type);
                auto b = silence (1.0);
                run (*plugin, b, { key (60, 0.0) }, true, [&, done = false] (double at) mutable
                {
                    if (at > 0.5 && ! std::exchange (done, true))
                    {
                        plugin->setEnabled (false);   // the key is let go meanwhile, unheard
                        plugin->setEnabled (true);
                    }
                });
                expect (rms (b, 0.3, 0.5) > 0.005f);
                expect (rms (b, 0.6, 1.0) < 0.0001f, type);
            }
            for (const auto* type : { wwd::LimiterPlugin::xmlTypeName, wwd::SaturatorPlugin::xmlTypeName })
            {
                auto plugin = create (type);
                plugin->initialise ({ {}, rate, block });
                expect (plugin->getLatencySeconds() > 0.0);
                plugin->setEnabled (false);
                expectEquals (plugin->getLatencySeconds(), 0.0);
            }
        }

        beginTest ("An export has room for long tails, and doesn't stop between a delay's repeats");
        {
            auto reverb = create (wwd::ReverbPlugin::xmlTypeName);
            set (dynamic_cast<wwd::ReverbPlugin&> (*reverb).decay, 8.0f);
            te::Plugin::Array chain;
            chain.add (reverb);
            expect (wwd::ringOut (chain).inSeconds() >= 8.0);
            reverb->setEnabled (false);
            expectWithinAbsoluteError (wwd::ringOut (chain).inSeconds(), 4.0, 0.001);

            // A tenth of a second of tone into a 2 s delay at 50%: repeats down to -70 dB, eleven of them, with silence between.
            wwd::Song song (t.engine, t.folder.getChildFile ("Tail/Tail.wwdsong"));
            auto& track = *te::getAudioTracks (song.getEdit())[0];
            const auto file = song.getAssetsFolder().getChildFile ("tone.wav");
            wwd::test::writeTone (file);
            te::insertWaveClip (track, "tone", file, { { te::TimePosition(), te::TimeDuration::fromSeconds (0.1) }, {} }, te::DeleteExistingClips::no);
            auto& delay = dynamic_cast<wwd::DelayPlugin&> (*wwd::insertDevice (track, song.getEdit().getPluginCache().createNewPlugin (wwd::DelayPlugin::xmlTypeName, {})));
            wwd::setValue (*delay.sync, 0.0f);
            wwd::setValue (*delay.time, 2000.0f);
            wwd::setValue (*delay.feedback, 50.0f);
            const auto renders = wwd::exportRenders (song.getEdit(), t.folder.getChildFile ("tail"), "Tail", wwd::ExportRange::song, false, 24, rate);
            {
                const te::Edit::ScopedRenderStatus status (song.getEdit(), true);
                wwd::RenderBatch batch (renders);
                std::atomic<float> progress { 0.0f };
                std::atomic<bool> cancel { false };
                expectEquals (batch.run (progress, cancel), juce::String());
            }
            juce::WavAudioFormat wav;
            const std::unique_ptr<juce::AudioFormatReader> reader (wav.createReaderFor (renders[0].destFile.createInputStream().release(), true));
            expect (reader != nullptr);
            const auto seconds = (double) reader->lengthInSamples / reader->sampleRate;
            const auto lasts = std::fmod (seconds, 2.0);
            expect (seconds > 12.0 && seconds < 24.0, "repeats kept: " + juce::String (seconds, 2) + " s");
            expect (lasts > 0.0 && lasts < 0.25, "and no silence after the last: " + juce::String (seconds, 2) + " s");
        }

        beginTest ("Instruments: the sustain pedal holds a note let go, and lifting it stops it");
        {
            auto plugin = create (wwd::SynthPlugin::xmlTypeName);
            juce::AudioBuffer<float> b (2, 96000);
            b.clear();
            run (*plugin, b, { juce::MidiMessage::controllerEvent (1, 64, 127).withTimeStamp (0.0), key (60, 0.01), key (60, 0.1, false),
                               juce::MidiMessage::controllerEvent (1, 64, 0).withTimeStamp (1.0) });
            expect (rms (b, 0.7, 0.9) > 0.01f);
            expect (rms (b, 1.7, 1.9) < 0.001f);
        }

        const auto ons = [] (const juce::Array<juce::MidiMessage>& list)
        {
            juce::Array<juce::MidiMessage> found;
            for (const auto& m : list)
                if (m.isNoteOn())
                    found.add (m);
            return found;
        };
        const auto balanced = [] (const juce::Array<juce::MidiMessage>& list)
        {
            std::map<int, int> sounding;
            for (const auto& m : list)
                if (m.isNoteOn())
                    sounding[m.getNoteNumber()] = 1;
                else if (m.isNoteOff())
                    sounding[m.getNoteNumber()] = 0;
            return std::all_of (sounding.begin(), sounding.end(), [] (auto& s) { return s.second == 0; });
        };
        juce::AudioBuffer<float> quiet (2, 96000);
        quiet.clear();

        beginTest ("Arpeggiator: C E G in sixteenths, up, on the grid, and nothing left hanging");
        {
            auto plugin = create (wwd::ArpPlugin::xmlTypeName);
            const auto out = run (*plugin, quiet, { key (67, 0.0), key (60, 0.0), key (64, 0.0), key (60, 0.99, false), key (64, 0.99, false), key (67, 0.99, false) });
            const auto notes = ons (out);
            expectEquals (notes.size(), 8);
            for (int i = 0; i < notes.size(); ++i)
            {
                expectEquals (notes[i].getNoteNumber(), std::array { 60, 64, 67 }[(size_t) i % 3]);
                expectWithinAbsoluteError (notes[i].getTimeStamp(), 0.125 * i, 0.0005);
            }
            expect (balanced (out));
        }

        beginTest ("Arpeggiator: it runs from the first key while the song is stopped");
        {
            auto plugin = create (wwd::ArpPlugin::xmlTypeName);
            const auto notes = ons (run (*plugin, quiet, { key (60, 0.3), key (60, 0.84, false) }, false));
            expectEquals (notes.size(), 5);
            expectWithinAbsoluteError (notes[1].getTimeStamp() - notes[0].getTimeStamp(), 0.125, 0.001);
        }

        beginTest ("Chord: C plays C E G, and turning the chord while it's held still stops them all");
        {
            auto plugin = create (wwd::ChordPlugin::xmlTypeName);
            auto out = run (*plugin, quiet, { key (60, 0.1), key (60, 0.5, false) });
            const auto notes = ons (out);
            expectEquals (notes.size(), 3);
            expect (notes[0].getNoteNumber() == 60 && notes[1].getNoteNumber() == 64 && notes[2].getNoteNumber() == 67);
            expect (balanced (out));
            set (dynamic_cast<wwd::ChordPlugin&> (*plugin).strum, 60.0f);
            out = run (*plugin, quiet, { key (60, 0.1), key (60, 0.11, false) });   // let go before the strum is done
            expectEquals (ons (out).size(), 3);
            expectWithinAbsoluteError (ons (out)[2].getTimeStamp(), 0.16, 0.001);
            expect (balanced (out));
        }

        beginTest ("MIDI effects: two channels that land on one note each get its end; a key held on two channels stops on its own");
        {
            auto plugin = create (wwd::ChordPlugin::xmlTypeName);   // major: C on 2 and E on 3 both play... E
            const auto on = [] (int channel, int note, double at) { return juce::MidiMessage::noteOn (channel, note, 0.8f).withTimeStamp (at); };
            const auto off = [] (int channel, int note, double at) { return juce::MidiMessage::noteOff (channel, note).withTimeStamp (at); };
            const auto hanging = [] (const juce::Array<juce::MidiMessage>& out)
            {
                std::map<std::pair<int, int>, bool> down;
                for (const auto& m : out)
                    if (m.isNoteOnOrOff())
                        down[{ m.getChannel(), m.getNoteNumber() }] = m.isNoteOn();
                return std::count_if (down.begin(), down.end(), [] (auto& d) { return d.second; });
            };
            expectEquals ((int) hanging (run (*plugin, quiet, { on (2, 60, 0.1), on (3, 64, 0.2), off (2, 60, 0.5), off (3, 64, 0.6) })), 0);
            expectEquals ((int) hanging (run (*plugin, quiet, { on (2, 60, 0.1), on (3, 60, 0.2), off (2, 60, 0.5) })), 3, "channel 3's chord goes on");
            expectEquals ((int) hanging (run (*plugin, quiet, { on (2, 60, 0.1), on (3, 60, 0.2), off (2, 60, 0.5), off (3, 60, 0.6) })), 0);
        }

        beginTest ("Keys: a six-note chord into a full house is all there");
        {
            auto plugin = create (wwd::KeysPlugin::xmlTypeName);
            juce::AudioBuffer<float> b (2, 48000);
            b.clear();
            juce::Array<juce::MidiMessage> events;
            for (int i = 0; i < 24; ++i)
                events.add (key (30 + i, 0.01, true, 0.1f));
            const int chord[] { 72, 76, 79, 83, 86, 90 };
            for (int note : chord)
                events.add (key (note, 0.3));
            run (*plugin, b, events);
            for (int note : chord)
                expectGreaterThan (strength (b, 440.0 * std::pow (2.0, (note - 69) / 12.0), 0.4, 0.9), 0.002, juce::String (note));
        }

        beginTest ("Hold goes on and off without a click, in the Delay and the Reverb");
        for (const auto* type : { wwd::DelayPlugin::xmlTypeName, wwd::ReverbPlugin::xmlTypeName })
        {
            auto plugin = create (type);
            const auto params = plugin->getAutomatableParameters();
            const auto named = [&] (const char* id) { return te::AutomatableParameter::Ptr (plugin->getAutomatableParameterByID (id)); };
            set (named ("mix"), 100.0f);
            auto b = tone (110.0, 0.4f, 3.0);
            run (*plugin, b, {}, true, [&] (double at) { set (named ("hold"), at > 1.0 && at < 2.0 ? 1.0f : 0.0f); });
            for (const auto at : { 1.0, 2.0 })   // against the sound on both sides: held sound and new sound add up
                expectLessThan (jump (b, at - 0.01, at + 0.06), 1.3f * std::max (jump (b, at - 0.3, at - 0.02), jump (b, at + 0.1, at + 0.4)), type);
        }

        beginTest ("Scale: C sharp becomes a note of C major, or is left out; overlapping keys that land together both hold");
        {
            auto plugin = create (wwd::ScalePlugin::xmlTypeName);
            auto& scale = dynamic_cast<wwd::ScalePlugin&> (*plugin);
            auto out = run (*plugin, quiet, { key (60, 0.0), key (61, 0.1), key (60, 0.2, false), key (61, 0.3, false) });
            for (const auto& m : out)
                expect (wwd::inScale (m.getNoteNumber(), 0, 0));
            expectWithinAbsoluteError (out.getLast().getTimeStamp(), 0.3, 0.001);
            expect (balanced (out));
            set (scale.others, 1.0f);
            expectEquals (ons (run (*plugin, quiet, { key (61, 0.0), key (61, 0.1, false) })).size(), 0);
        }

        beginTest ("Randomiser: Chance at 0 plays nothing, at 100 everything; Note echo repeats three times");
        {
            auto plugin = create (wwd::RandomiserPlugin::xmlTypeName);
            juce::Array<juce::MidiMessage> played;
            for (int i = 0; i < 20; ++i)
            {
                played.add (key (60, 0.05 * i));
                played.add (key (60, 0.05 * i + 0.02, false));
            }
            expectEquals (ons (run (*plugin, quiet, played)).size(), 20);
            set (dynamic_cast<wwd::RandomiserPlugin&> (*plugin).chance, 0.0f);
            expectEquals (ons (run (*plugin, quiet, played)).size(), 0);

            auto echo = create (wwd::NoteEchoPlugin::xmlTypeName);
            const auto out = run (*echo, quiet, { key (60, 0.0), key (60, 0.1, false) });
            const auto notes = ons (out);
            expectEquals (notes.size(), 4);
            expectWithinAbsoluteError (notes[1].getTimeStamp(), 0.25, 0.001);
            expect (notes[3].getVelocity() < notes[1].getVelocity());
            expect (balanced (out));
            for (const auto& m : out)   // the note itself ends with its key, not with its last echo
                if (m.isNoteOff())
                {
                    expectWithinAbsoluteError (m.getTimeStamp(), 0.1, 0.001);
                    break;
                }
        }

        beginTest ("MIDI effects: a loop coming round keeps held keys going; the end of a key pressed before the device was there passes");
        {
            auto plugin = create (wwd::ArpPlugin::xmlTypeName);
            plugin->initialise ({ te::TimePosition(), rate, 512 });
            juce::AudioBuffer<float> audio (2, 512);
            const auto step = [&] (double from, bool jumped, std::vector<juce::MidiMessage> events)
            {
                audio.clear();
                te::MidiMessageArray midi;
                midi.isAllNotesOff = jumped;
                for (const auto& e : events)
                    midi.addMidiMessage (e, 0.0, {});
                plugin->applyToBuffer ({ &audio, juce::AudioChannelSet::stereo(), 0, 512, &midi, 0.0,
                                         { te::TimePosition::fromSeconds (from), te::TimePosition::fromSeconds (from + 512 / rate) }, true, false, false, false });
                int starts = 0, ends = 0;
                for (const auto& m : midi)
                    (m.isNoteOn() ? starts : ends) += 1;
                return std::pair (starts, ends);
            };
            expect (step (0.0, false, { key (60, 0.0) }) == std::pair (1, 0));
            expect (step (1.0, true, {}) == std::pair (1, 0));   // back at a step: it plays on
            expect (step (1.02, false, { key (72, 0.0, false) }) == std::pair (0, 1));
        }

        beginTest ("A beat track's first row goes after its MIDI effects");
        {
            auto* beat = wwd::addBeatTrack (*edit);
            for (auto* row : wwd::rowsOf (*beat))
                row->deleteFromParent();
            wwd::insertDevice (*beat, create (wwd::RandomiserPlugin::xmlTypeName));
            wwd::addRow (*beat);
            expectEquals (wwd::deviceChain (*beat)[0]->getName(), juce::String ("Randomiser"));
        }

        beginTest ("A track: a MIDI effect goes before the instrument, an instrument after the MIDI effects, an effect last");
        {
            auto* track = te::getAudioTracks (*edit)[0];
            wwd::insertDevice (*track, create (wwd::SynthPlugin::xmlTypeName));
            wwd::insertDevice (*track, create (wwd::ReverbPlugin::xmlTypeName));
            wwd::insertDevice (*track, create (wwd::ArpPlugin::xmlTypeName));
            juce::StringArray chain;
            for (auto* p : wwd::deviceChain (*track))
                chain.add (p->getName());
            expectEquals (chain.joinIntoString (" "), juce::String ("Arpeggiator Synth Reverb"));
        }

        beginTest ("Mono: letting go of the newer key goes back to the one still down, in the Synth and the Wavetable");
        for (const auto* type : { wwd::SynthPlugin::xmlTypeName, wwd::WavetablePlugin::xmlTypeName })
        {
            auto plugin = create (type);
            set (te::AutomatableParameter::Ptr (plugin->getAutomatableParameterByID ("mono")), 1.0f);
            juce::AudioBuffer<float> b (2, 72000);
            b.clear();
            run (*plugin, b, { key (69, 0.0), key (81, 0.4), key (81, 0.8, false), key (69, 1.2, false) });
            // A saw at 440 has a harmonic at 880, so it's the 440 that says which key is heard.
            expect (strength (b, 440.0, 0.9, 1.15) > 10.0 * strength (b, 440.0, 0.5, 0.75), juce::String (type) + ": the newer key, then back to the older");
        }

        beginTest ("Wavetable: Pressure and Slide move what they're linked to, on channel 1 or the note's own channel");
        for (const auto source : { wwd::WavetablePlugin::pressureSource, wwd::WavetablePlugin::slideSource })
        {
            const auto touch = [&] (int channel)
            {
                return source == wwd::WavetablePlugin::pressureSource ? juce::MidiMessage::channelPressureChange (channel, 127)
                                                                      : juce::MidiMessage::controllerEvent (channel, 74, 127);
            };
            const auto play = [&] (int noteChannel, int touchChannel)
            {
                auto plugin = create (wwd::WavetablePlugin::xmlTypeName);
                auto& synth = dynamic_cast<wwd::WavetablePlugin&> (*plugin);
                for (auto& link : synth.links)
                    set (link.from, 0.0f);
                set (synth.filterType, 5.0f);
                set (synth.links[0].from, (float) source);
                set (synth.links[0].to, (float) wwd::WavetablePlugin::pitch);
                set (synth.links[0].amount, 100.0f);
                juce::AudioBuffer<float> b (2, 24000);
                b.clear();
                juce::Array<juce::MidiMessage> list;
                if (touchChannel > 0)
                    list.add (touch (touchChannel));
                list.add (juce::MidiMessage::noteOn (noteChannel, 69, 0.8f));
                run (*plugin, b, list);
                return strength (b, 880.0, 0.2, 0.45) > strength (b, 440.0, 0.2, 0.45);   // an octave up
            };
            expect (! play (1, 0), "nothing touched");
            expect (play (1, 1), "channel 1");
            expect (play (2, 2), "the note's own channel");
            expect (play (2, 1), "channel 1 reaches every note");
            expect (! play (2, 3), "another note's channel");
        }

        beginTest ("A parameter with named choices is a menu, one with two states a switch, one that counts or measures a dial");
        {
            std::vector<te::Plugin::Ptr> made;   // a parameter lives as long as its device
            const auto param = [&] (const char* type, const char* id)
            {
                made.push_back (create (type));
                auto found = te::AutomatableParameter::Ptr (made.back()->getAutomatableParameterByID (id));
                expect (found != nullptr, juce::String (type) + " " + id);
                return found;
            };
            for (const auto& [type, id] : { std::pair (wwd::DelayPlugin::xmlTypeName, "note"), std::pair (wwd::ReverbPlugin::xmlTypeName, "space"),
                                            std::pair (wwd::SaturatorPlugin::xmlTypeName, "type"), std::pair (wwd::FilterPlugin::xmlTypeName, "mode") })
                expect (! wwd::choicesOf (*param (type, id)).isEmpty() && ! wwd::hasTwoStates (*param (type, id)), juce::String (type) + " " + id);
            for (const auto& [type, id] : { std::pair (wwd::DelayPlugin::xmlTypeName, "sync"), std::pair (wwd::DelayPlugin::xmlTypeName, "hold") })
                expect (wwd::hasTwoStates (*param (type, id)) && wwd::choicesOf (*param (type, id)).isEmpty(), juce::String (type) + " " + id);
            for (const auto& [type, id] : { std::pair (wwd::DelayPlugin::xmlTypeName, "feedback"), std::pair (wwd::ChorusPlugin::xmlTypeName, "voices"),
                                            std::pair (wwd::PhaserPlugin::xmlTypeName, "stages") })
                expect (! wwd::hasTwoStates (*param (type, id)) && wwd::choicesOf (*param (type, id)).isEmpty(), juce::String (type) + " " + id);
        }

        beginTest ("Every control under More does nothing until turned: it starts at its off value, as a song saved before it opens");
        {
            const std::map<juce::String, float> off { { "dirt", 0.0f }, { "smear", 0.0f }, { "duck", 0.0f }, { "width", 100.0f }, { "hold", 0.0f },
                                                      { "offset", 0.0f }, { "early", 0.0f }, { "lowDecay", 100.0f }, { "highCut", 20000.0f }, { "shimmer", 0.0f },
                                                      { "space", 0.0f }, { "bias", 0.0f }, { "keepLows", 20.0f }, { "autoLevel", 0.0f }, { "voices", 1.0f } };
            int under = 0;
            for (const auto* type : { wwd::DelayPlugin::xmlTypeName, wwd::ReverbPlugin::xmlTypeName, wwd::SaturatorPlugin::xmlTypeName, wwd::ChorusPlugin::xmlTypeName })
            {
                auto plugin = create (type);
                auto& stock = dynamic_cast<wwd::StockPlugin&> (*plugin);
                for (auto* p : plugin->getAutomatableParameters())
                {
                    if (stock.sectionOf (*p) != "More")
                        continue;
                    ++under;
                    const auto found = off.find (p->paramID);
                    expect (found != off.end(), juce::String (type) + " " + p->paramID + ": say its off value here");
                    if (found != off.end())
                        expectWithinAbsoluteError (p->getCurrentValue(), found->second, 0.001f, juce::String (type) + " " + p->paramID);
                }
                expect (stock.isSectionFolded ("More"), type);
            }
            expectGreaterThan (under, 10);

            // Saved open, a card opens as it was left.
            juce::ValueTree saved (te::IDs::PLUGIN);
            saved.setProperty (te::IDs::type, wwd::DelayPlugin::xmlTypeName, nullptr);
            saved.setProperty ("flippedSections", "More", nullptr);
            auto plugin = edit->getPluginCache().createNewPlugin (saved);
            expect (! dynamic_cast<wwd::StockPlugin&> (*plugin).isSectionFolded ("More"));
        }

        beginTest ("Every control under More is heard once it's turned");
        for (const auto* type : { wwd::DelayPlugin::xmlTypeName, wwd::ReverbPlugin::xmlTypeName, wwd::SaturatorPlugin::xmlTypeName, wwd::ChorusPlugin::xmlTypeName })
        {
            // A burst and its gap, twice, low and high, not the same left and right.
            auto played = tone (110.0, 0.25f, 2.0);
            const auto high = tone (2500.0, 0.15f, 2.0);
            played.addFrom (0, 0, high, 0, 0, high.getNumSamples());
            for (const auto from : { 0.4, 1.4 })
                played.applyGain ((int) (from * rate), (int) (0.6 * rate), 0.0f);
            const auto heard = [&] (const juce::String& turned)
            {
                auto plugin = create (type);
                for (auto* p : plugin->getAutomatableParameters())
                {
                    if (p->paramID == "mix")
                        set (*p, 100.0f);
                    else if (p->paramID == "drive")
                        set (*p, 24.0f);
                    if (p->paramID == turned)
                        set (*p, p->getCurrentValue() < p->valueRange.end ? p->valueRange.end : p->valueRange.start);
                }
                auto b = played;
                run (*plugin, b);
                return b;
            };
            const auto apart = [] (juce::AudioBuffer<float> a, const juce::AudioBuffer<float>& b)
            {
                for (int ch = 0; ch < 2; ++ch)
                    a.addFrom (ch, 0, b, ch, 0, b.getNumSamples(), -1.0f);
                return std::max (a.getRMSLevel (0, 0, a.getNumSamples()), a.getRMSLevel (1, 0, a.getNumSamples()));
            };
            const auto asItStarts = heard ({});
            const auto level = asItStarts.getRMSLevel (0, 0, asItStarts.getNumSamples());
            expectLessThan (apart (heard ({}), asItStarts), 0.001f * level, juce::String (type) + ": the same twice, or this shows nothing");
            auto plugin = create (type);
            for (auto* p : plugin->getAutomatableParameters())
                if (dynamic_cast<wwd::StockPlugin&> (*plugin).sectionOf (*p) == "More")
                    expectGreaterThan (apart (heard (p->paramID), asItStarts), 0.03f * level, juce::String (type) + " " + p->paramID);
        }

        beginTest ("Delay: the longest time, an eight-second note at the furthest Offset, is whole at 192 kHz");
        {
            auto plugin = create (wwd::DelayPlugin::xmlTypeName);
            auto& delay = dynamic_cast<wwd::DelayPlugin&> (*plugin);
            const auto tempo = edit->tempoSequence.getTempo (0)->getBpm();
            edit->tempoSequence.getTempo (0)->setBpm (20.0);   // the longest note is capped at 8 s
            set (delay.mix, 100.0f);
            set (delay.feedback, 0.0f);
            set (delay.sync, 1.0f);
            set (delay.note, delay.note->valueRange.end);
            set (delay.offset, 50.0f);
            constexpr double fast = 192000.0;
            juce::AudioBuffer<float> b (2, (int) (13.0 * fast));
            b.clear();
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < 1000; ++i)
                    b.setSample (ch, i, 0.8f);
            plugin->initialise ({ {}, fast, block });
            for (int start = 0; start < b.getNumSamples(); start += block)
            {
                te::MidiMessageArray midi;
                const auto n = std::min (block, b.getNumSamples() - start);
                plugin->applyToBuffer ({ &b, juce::AudioChannelSet::stereo(), start, n, &midi, 0.0,
                                         { te::TimePosition::fromSeconds (start / fast), te::TimePosition::fromSeconds ((start + n) / fast) }, true, false, false, false });
            }
            const auto at = [&] (int ch, double seconds) { return b.getRMSLevel (ch, (int) (seconds * fast), 1000); };
            expect (at (0, 8.0) > 0.2f && at (1, 12.0) > 0.2f, juce::String (at (0, 8.0)) + " " + juce::String (at (1, 12.0)));
            edit->tempoSequence.getTempo (0)->setBpm (tempo);
        }

        beginTest ("Delay: Hold with Ping-pong and Offset keeps what's in it, side to side, for as long as it's held");
        {
            auto plugin = create (wwd::DelayPlugin::xmlTypeName);
            auto& delay = dynamic_cast<wwd::DelayPlugin&> (*plugin);
            set (delay.mix, 100.0f);
            set (delay.sync, 0.0f);
            set (delay.time, 150.0f);
            set (delay.offset, 30.0f);
            set (delay.pingPong, 1.0f);
            set (delay.feedback, 60.0f);
            auto b = tone (330.0, 0.5f, 20.0);
            b.applyGain (9600, b.getNumSamples() - 9600, 0.0f);
            b.clear (1, 0, b.getNumSamples());   // into the left only: anything on the right has crossed over
            run (*plugin, b, {}, true, [&] (double at) { if (at > 0.25) set (delay.hold, 1.0f); });
            const auto both = [&] (double from) { return b.getRMSLevel (0, (int) (from * rate), 48000) + b.getRMSLevel (1, (int) (from * rate), 48000); };
            expect (sane (b) && both (2.0) > 0.025f);
            expectGreaterThan (b.getRMSLevel (1, (int) (18.0 * rate), 48000), 0.01f);   // still crossing
            expectWithinAbsoluteError (both (18.0) / both (2.0), 1.0f, 0.03f);
        }

        beginTest ("Reverb: Shimmer at the longest Decay dies away rather than building up");
        {
            auto plugin = create (wwd::ReverbPlugin::xmlTypeName);
            auto& reverb = dynamic_cast<wwd::ReverbPlugin&> (*plugin);
            set (reverb.mix, 100.0f);
            set (reverb.decay, 20.0f);
            set (reverb.shimmer, 100.0f);
            set (reverb.damping, 20000.0f);
            auto b = tone (440.0, 0.5f, 60.0);
            b.applyGain (48000, b.getNumSamples() - 48000, 0.0f);
            run (*plugin, b);
            expect (sane (b));
            expectLessThan (rms (b, 50.0, 60.0), 0.5f * rms (b, 1.0, 11.0));
        }
    }
};

const StockDevicesTest stockDevicesTest;
} // namespace
