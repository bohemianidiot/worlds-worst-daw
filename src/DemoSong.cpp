#include "DemoSong.h"
#include "engine/Automation.h"
#include "engine/Beat.h"
#include "engine/Clips.h"
#include "engine/Devices.h"
#include "engine/Effects.h"
#include "engine/Instruments.h"
#include "engine/MidiEffects.h"
#include "engine/MixDevices.h"
#include "engine/Mixer.h"
#include "engine/Timeline.h"

namespace wwd
{
namespace
{
constexpr double rate = 44100.0;

/** Writes `seconds` of `sound (t)` as a mono WAV. */
juce::File writeSound (const juce::File& folder, const juce::String& name, double seconds, std::function<float (double)> sound)
{
    const auto file = folder.getChildFile (name + ".wav");
    juce::AudioBuffer<float> buffer (1, (int) (seconds * rate));
    for (int i = 0; i < buffer.getNumSamples(); ++i)
        buffer.setSample (0, i, sound ((double) i / rate));
    file.deleteFile();   // FileOutputStream appends
    std::unique_ptr<juce::AudioFormatWriter> writer (juce::WavAudioFormat().createWriterFor (new juce::FileOutputStream (file), rate, 1, 16, {}, 0));
    if (writer != nullptr)
        writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
    return file;
}

float noise()                        { return juce::Random::getSystemRandom().nextFloat() * 2.0f - 1.0f; }
float sine (double hz, double t)     { return (float) std::sin (juce::MathConstants<double>::twoPi * hz * t); }
float decay (double t, double time)  { return (float) std::exp (-t / time); }

te::TimePosition at (te::Edit& edit, double bar)
{
    te::tempo::BarsAndBeats position;
    position.bars = (int) bar;
    position.beats = te::BeatDuration::fromBeats ((bar - (int) bar) * 4.0);
    return edit.tempoSequence.toTime (position);
}
} // namespace

void buildDemoSong (te::Edit& edit, const juce::File& folder)
{
    folder.createDirectory();

    // Audio tracks: a sound each, with clips of different lengths and gains (bar, length in bars, gain in dB).
    struct Lane { const char* name; std::function<float (double)> sound; std::vector<std::array<double, 3>> clips; };
    const std::vector<Lane> lanes {
        { "Bass", [] (double t) { return 0.7f * sine (55.0 + 3.0 * std::sin (t * 2.0), t) * (0.6f + 0.4f * sine (2.0, t)); },
          { { 0, 4, 0 }, { 4, 4, -3 }, { 8, 8, 0 } } },
        { "Guitar", [] (double t) { const auto beat = std::fmod (t, 0.5); return 0.6f * decay (beat, 0.15) * (sine (196.0, t) + 0.5f * sine (392.0, t)) * 0.7f; },
          { { 2, 6, 0 }, { 10, 6, -6 } } },
        { "Vox", [] (double t) { return 0.5f * sine (330.0 + 20.0 * std::sin (t * 5.0), t) * (float) std::abs (std::sin (t * 1.7)); },
          { { 4, 3, 0 }, { 9, 5, -2 } } },
        { "Pad", [] (double t) { return 0.35f * (sine (220.0, t) + sine (277.2, t) + sine (329.6, t)) / 3.0f * (0.5f + 0.5f * sine (0.25, t)); },
          { { 0, 16, -4 } } },
        { "Perc", [] (double t) { const auto beat = std::fmod (t, 0.25); return 0.5f * decay (beat, 0.03) * noise(); },
          { { 0, 2, -8 }, { 6, 2, 0 }, { 12, 4, -3 } } },
    };

    for (size_t i = 0; i < lanes.size(); ++i)
    {
        auto tracks = te::getAudioTracks (edit);   // a new song's first tracks are used first
        auto* track = (int) i < tracks.size() ? tracks[(int) i] : addAudioTrack (edit);
        track->setName (lanes[i].name);
        double longest = 0;
        for (const auto& clip : lanes[i].clips)
            longest = std::max (longest, clip[1]);
        const auto sound = writeSound (folder, juce::String (lanes[i].name).toLowerCase(), longest * 2.0, lanes[i].sound);   // 120 BPM: 2 s a bar
        for (const auto& [bar, length, gain] : lanes[i].clips)
        {
            dropAudioClips (edit, track, at (edit, bar), { sound });
            if (auto* clip = dynamic_cast<te::WaveAudioClip*> (track->getClips().getLast()))
            {
                clip->setLength (at (edit, length) - te::TimePosition(), true);
                clip->setGainDB ((float) gain);
            }
        }
    }

    // A stock EQ and compressor on track 1.
    auto* first = te::getAudioTracks (edit).getFirst();
    insertDevice (*first, edit.getPluginCache().createNewPlugin (EqPlugin::xmlTypeName, {}));
    insertDevice (*first, edit.getPluginCache().createNewPlugin (CompressorPlugin::xmlTypeName, {}));

    // A MIDI track with a clip of chords.
    if (auto* keys = addMidiTrack (edit, createStock (edit, SynthPlugin::xmlTypeName)))
    {
        insertDevice (*keys, createStock (edit, ArpPlugin::xmlTypeName));
        insertDevice (*keys, createStock (edit, DelayPlugin::xmlTypeName));
        keys->setName ("Keys");
        if (auto clip = keys->insertMIDIClip ({ at (edit, 0), at (edit, 8) }, nullptr))
        {
            clip->setName ("Keys");
            auto& notes = clip->getSequence();
            const int chords[][3] { { 57, 60, 64 }, { 53, 57, 60 }, { 55, 59, 62 }, { 52, 55, 59 } };
            for (int bar = 0; bar < 8; ++bar)
                for (int pitch : chords[bar % 4])
                    for (int beat : { 0, 2 })
                        notes.addNote (pitch, te::BeatPosition::fromBeats (bar * 4 + beat), te::BeatDuration::fromBeats (1.5), 90, 0, nullptr);
        }
    }

    // A beat track of eight rows, each a short drum sound, and a one-bar beat in its first clip.
    if (auto* drums = addBeatTrack (edit))
    {
        drums->setName ("Drums");
        addClip (*drums, { te::TimePosition(), edit.tempoSequence.toTime (te::tempo::BarsAndBeats { 4 }) });
        const std::pair<const char*, std::function<float (double)>> hits[] {
            { "kick", [] (double t) { return 0.9f * decay (t, 0.12) * sine (50.0 + 120.0 * decay (t, 0.03), t); } },
            { "snare", [] (double t) { return 0.7f * decay (t, 0.08) * (0.6f * noise() + 0.4f * sine (180.0, t)); } },
            { "hat closed", [] (double t) { return 0.4f * decay (t, 0.02) * noise(); } },
            { "hat open", [] (double t) { return 0.4f * decay (t, 0.15) * noise(); } },
            { "clap", [] (double t) { return 0.6f * (decay (t, 0.01) + decay (std::max (0.0, t - 0.02), 0.06)) * noise() * 0.5f; } },
            { "tom", [] (double t) { return 0.7f * decay (t, 0.2) * sine (110.0 - 30.0 * t, t); } },
            { "rim", [] (double t) { return 0.6f * decay (t, 0.015) * sine (900.0, t); } },
            { "shaker", [] (double t) { return 0.3f * decay (std::abs (t - 0.05), 0.04) * noise(); } },
        };
        juce::Array<juce::File> files;
        for (const auto& [name, sound] : hits)
            files.add (writeSound (folder, name, 0.5, sound));

        auto rows = rowsOf (*drums);   // a new beat track's empty rows take the first sounds; the rest are added
        juce::Array<juce::File> rest;
        for (int i = 0; i < files.size(); ++i)
            if (i < rows.size())
                dropSamples (*drums, { files[i] }, rows[i]);
            else
                rest.add (files[i]);
        dropSamples (*drums, rest, nullptr);

        rows = rowsOf (*drums);
        auto* clip = dynamic_cast<te::MidiClip*> (drums->getClips().getFirst());
        const char* steps[] { "x...x...x...x...", "....x.......x...", "x.x.x.x.x.x.x.x.", "..x...x...x...x.",
                              "............x...", "..............xx", "...x.....x......", "x.xxx.xxx.xxx.xx" };
        for (int row = 0; clip != nullptr && row < rows.size() && row < 8; ++row)
            for (int step = 0; step < 16; ++step)
                if (steps[row][step] == 'x')
                    setStepOn (*clip, rows[row]->getRowNote(), step, true);
    }

    // A bus fed by a send from the vocal.
    if (auto* bus = addBus (edit))
    {
        bus->setName ("Reverb");
        insertDevice (*bus, createStock (edit, ReverbPlugin::xmlTypeName));
        addSend (*te::getAudioTracks (edit)[2], *bus);
    }

    // Automation (automation.md): track 1's pan sweeps with a bent segment, and Main fades out over the last two bars,
    // both with their lanes open.
    auto& pan = *faderOf (*first)->panParam;
    addPoint (pan, at (edit, 0), -0.6f);
    addPoint (pan, at (edit, 4), 0.6f);
    addPoint (pan, at (edit, 6), 0.0f);
    bendSegment (ParameterLane (pan), 0, 0.0f, 0.3f);
    showLane (pan);
    auto& main = *faderOf (mainTrack (edit))->volParam;
    addPoint (main, at (edit, 6), te::decibelsToVolumeFaderPosition (0.0f));
    addPoint (main, at (edit, 8), 0.0f);
    showLane (main);

    // The timeline (timeline.md): two sections, two markers (one named) and a tempo change, so every ruler row shows.
    addSection (edit, te::TimeRange (at (edit, 0), at (edit, 4)));
    addSection (edit, te::TimeRange (at (edit, 4), at (edit, 8)));
    addMarker (edit, at (edit, 0));
    addMarker (edit, at (edit, 4))->setName ("Drop");
    setTempoAt (edit, addTempoChange (edit, at (edit, 6)).getStartTime(), 128.0);
}
} // namespace wwd
