#pragma once

#include "MixDevices.h"
#include "NoteBends.h"
#include "RealtimeSwap.h"

namespace wwd
{
/** A decoded sample: stereo audio (a mono file in both channels) at the file's own rate. */
struct SampleData
{
    juce::AudioBuffer<float> audio;
    double rate = 44100.0;
    std::shared_ptr<const SampleData> whole;   // the decoded file, when `audio` only refers to it (Samplers playing one file share it)
};

/** A sample's shape for drawing: min/max per slice, left to right. */
using Waveform = std::vector<juce::Range<float>>;
constexpr int waveformBins = 256;

/** The folder holding the song file (relative sample paths start here). */
juce::File songFolder (te::Edit&);

/** Copies an audio file into the song's assets/samples/ (see docs/systems/beat.md): an identical file already there
    is reused, a different one with the same name becomes "name 2.ext". `path` is relative to the song folder, with
    forward slashes; on failure `error` says why, in plain words, and nothing is copied. `forSampler`: no longer than a
    Sampler holds (clips play from the disk, however long). */
struct SampleImport
{
    juce::String path, error;
};
SampleImport importSample (te::Edit&, const juce::File&, bool forSampler = true);

/** The audio files a Sampler takes, by extension, as a file chooser's pattern. */
constexpr const char* sampleFilePattern = "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3";
bool isSampleFile (const juce::File&);

/** A reader for an audio file the Sampler can play; nullptr if it's missing, unreadable or empty. */
std::unique_ptr<juce::AudioFormatReader> openSample (const juce::File&);

/** Decodes the first `length` samples of `reader` into stereo audio. */
std::unique_ptr<SampleData> readSample (juce::AudioFormatReader&, juce::int64 length);

/** A sample's shape for drawing. */
std::shared_ptr<const Waveform> summariseSample (const SampleData&);

/** Channel `ch` of `sample` at `index + fraction`, by 4-point (Catmull-Rom) interpolation: exact on whole positions.
    `index` must be inside the sample. */
inline float readCubic (const SampleData& sample, int ch, int index, float fraction)
{
    const auto length = sample.audio.getNumSamples();
    const auto* d = sample.audio.getReadPointer (ch);
    const auto at = [&] (int i) { return d[juce::jlimit (0, length - 1, i)]; };
    const auto y0 = at (index - 1), y1 = d[index], y2 = at (index + 1), y3 = at (index + 2);
    const auto c1 = 0.5f * (y2 - y0);
    const auto c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
    const auto c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
    return ((c3 * fraction + c2) * fraction + c1) * fraction + y1;
}

/** The stock Sampler: plays one sample, pitched by the note, with an ADSR envelope, velocity and up to 16 voices.
    Its sample is a path relative to the song folder; a missing or unreadable file plays silence and keeps every
    setting. Output is its input plus its voices, so Samplers in series sum (a beat track's rows). */
class SamplerPlugin final : public StockPlugin
{
public:
    explicit SamplerPlugin (te::PluginCreationInfo);
    ~SamplerPlugin() override;

    static const char* xmlTypeName;
    static const char* getPluginName() { return "Sampler"; }
    static constexpr int maxVoices = 16;   // DRAFT

    juce::String getName() const override  { return getPluginName(); }
    juce::String getPluginType() override  { return xmlTypeName; }
    bool isSynth() override                       { return true; }
    bool takesMidiInput() override                { return true; }
    bool takesAudioInput() override               { return true; }
    bool producesAudioWhenNoAudioInput() override { return true; }
    double getTailLength() const override;
    Readout getReadout() override;

    void initialise (const te::PluginInitialisationInfo&) override;
    void initialiseWithoutStopping (const te::PluginInitialisationInfo&) override { findChokers(); }
    void reset() override;
    void applyToBuffer (const te::PluginRenderContext&) override;

    /** Where the newest note is in the sample, 0..1, or -1 with none playing: for the card's waveform. */
    float getPlayPosition() const { return playPosition.load(); }
    /** How long the sample is as it plays now, faster or slower for Tune and Fine tune (0 with none). */
    double getSecondsTuned() const;

    /** Points at a sample already in the song folder and names it (joins the caller's undo step). */
    void setSample (const juce::String& relativePath, const juce::String& name);
    juce::String getSamplePath() const;

    /** The name shown for the sound: the sample file's name unless renamed. */
    juce::String getSampleName() const;
    void setSampleName (const juce::String&);

    enum class Status { empty, loading, ready, missing };
    Status getStatus() const;

    /** The loaded sample's shape (nullptr with no sample). Any thread but the audio thread. */
    std::shared_ptr<const Waveform> getWaveform() const;

    /** A beat row's note (docs/systems/beat.md): 0-127, it answers only that note (any channel) and plays it at the
        pitch a C4 would, shifted by the note's Pitch; -1 (the default), an instrument pitched by the key. */
    void setRowNote (int);
    int getRowNote() const;

    /** Choke groups, for beat rows: a hit on another row of the track in the same group stops this one (a closed hat
        stops the open one). Reads the other rows, on the message thread, into a set of notes the audio thread checks. */
    void findChokers();

    /** How a note's Pitch reaches a row: a polyphonic aftertouch for the row's note, value 64 + Pitch, just before its
        note-on on the same sample. A controller's pressure comes after its note-on, so keys and pads play at Pitch 0. */
    static constexpr int pitchCentre = 64;

    te::AutomatableParameter::Ptr noteLength, volume, pan, tune, fineTune, rootKey, start, end, loop, loopStart, reverse, choke, attack, decay, sustain, release, velocity;

private:
    struct Shared;
    std::shared_ptr<Shared> shared;   // also held by a load in progress, which may outlive the plugin

    struct Voice
    {
        enum class Stage { off, attack, decay, sustain, release };
        Stage stage = Stage::off;
        int channel = 0, note = 0;
        double position = 0.0, increment = 1.0;
        float gain = 1.0f, level = 0.0f, sustainLevel = 1.0f, step = 0.0f;   // `step`: the level change per sample
        float fade = 1.0f;          // 1 unless the voice was stolen or stopped: then falls to 0 over 5 ms
        bool held = false;          // As played: until note-off
        bool isDown = false;        // its key is
        VoiceBend bend;
        double bentBy = 1.0;        // its speed for that bend
        juce::uint64 age = 0;
    };

    std::array<Voice, 2 * maxVoices> voices;   // room for 16 playing while stolen ones fade out
    juce::uint64 notesStarted = 0;
    ChannelBends bends;
    std::atomic<int> rowNote { -1 };
    std::array<std::atomic<juce::uint64>, 2> chokers {};   // a bit per note that stops this row
    std::atomic<float> playPosition { -1.0f };

    /** The part that plays, in samples, worked out once a block so a loop can be tuned by ear while it sounds. */
    struct Region
    {
        double first = 0.0, last = 0.0, loopFrom = 0.0, crossfade = 0.0;
        bool looping = false, backwards = false, cutStart = false, cutEnd = false;   // cut: the edge is inside the sound
    };
    Region regionOf (const SampleData&) const;

    double rate = 48000.0;
    float fadeStep = 1.0f;
    const SampleData* lastSample = nullptr;
    juce::SmoothedValue<float> leftGain, rightGain;

    void startLoad();
    void setGainTargets();
    void noteOn (const SampleData&, const Region&, int midiChannel, int note, int velocityValue, float pitchedAs);
    void noteOff (int midiChannel, int note);
    void letGo (Voice&);
    void fadeOut (Voice&);
    void renderVoice (Voice&, const SampleData&, const Region&, float& left, float& right);
    void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override;
};

/** Imports `file` and points the Sampler at the copy (joins the caller's undo step). Returns an error in plain words,
    or empty. */
juce::String loadSample (SamplerPlugin&, const juce::File& file);
} // namespace wwd
