#pragma once

#include "Sampler.h"

namespace wwd
{
/** What the browser's preview strip shows about a sound. */
struct PreviewInfo
{
    juce::File file;
    std::shared_ptr<const Waveform> wave;   // of the decoded part
    double seconds = 0.0;                   // the whole file
    double decodedSeconds = 0.0;            // what plays: at most Preview::longest
    double rate = 44100.0;
    int channels = 0;
    int generation = 0;                     // which show() it answers
    double tempo = 0.0;                     // the file's own, if it states one
    double speed = 1.0;                     // how fast it plays: another than 1 when it was stretched to the song's tempo
};

/** A sound decoded for preview: the first Preview::longest seconds, stereo, at the file's rate, stretched if its speed
    isn't 1. */
struct PreviewSound
{
    SampleData data;
    PreviewInfo info;
};

/** Decodes `file` for preview, or nullptr if it can't be read. Reads the disk. */
std::unique_ptr<PreviewSound> loadPreview (const juce::File&);
/** Makes it play `speed` times as fast at the same pitch. Slow: never on the audio thread. */
void stretchPreview (PreviewSound&, double speed);

/** The sample browser's preview player (see docs/systems/browser.md): a second audio callback on the device manager,
    summed by JUCE after Tracktion's whole mix, so it skips the mixer, meters and bounces and plays whether or not a
    song is open. One voice, at the file's own speed or in time with the song (Sync), with a 5 ms fade in on start and out on a cut, and its gain
    smoothed over 20 ms. Sounds reach the audio thread through RealtimeSwap and requests through a lock-free FIFO; each
    play names the sound it's for, so the audio thread alone decides when to switch. */
class Preview final : public juce::AudioIODeviceCallback
{
public:
    static constexpr double longest = 30.0;   // DRAFT: longer files preview their start
    static constexpr float minGainDb = -60.0f, maxGainDb = 6.0f, defaultGainDb = -6.0f;   // DRAFT range and default

    /** Plays on `deviceManager`'s default output pair (nullptr: the first two outputs). */
    explicit Preview (te::DeviceManager* deviceManager);
    ~Preview() override;

    /** Message thread. Shows `file` in the strip (decoding it in the background) and plays it from the start when
        `andPlay`. The playing sound is cut with a short fade; showing the same file again restarts it. */
    void show (const juce::File&, bool andPlay);

    /** Message thread. Plays the shown sound from `seconds`, or stops it (with a short fade). */
    void playFrom (double seconds);
    void stop();

    void setGainDb (float);

    /** The song a preview keeps in time with (Main), called on the message thread. Each may be null: no song. */
    struct SongClock
    {
        std::function<double()> tempo;   // where the playhead is; 0: no song
        /** When the song's next beat is heard, in the device's stream time; negative while the song is stopped. */
        std::function<double()> nextBeat;
        std::function<double (const juce::File&)> tempoOf;   // a file's own, 0 if it states none; on browserThread()
    };
    SongClock clock;
    /** Whether a sound that states its tempo plays at the song's, starting on its next beat. */
    void setSync (bool);

    /** The shown sound, once decoded (nullptr before, or if it couldn't be read). Message thread. */
    const PreviewInfo* getInfo() const { return info.has_value() ? &*info : nullptr; }

    /** Called on the message thread when getInfo() changes. */
    std::function<void()> onChanged;

    /** Where the voice is in the shown sound, in seconds, or -1 while silent. Any thread. */
    double getPosition() const;

    /** The player itself, for the callback and for tests: prepare() for the device rate, then render() adds the next
        `n` samples to `left` and `right`, the first of them at `streamTime`. Audio thread. */
    void prepare (double deviceRate);
    void render (float* left, float* right, int n, double streamTime = 0.0);
    /** Plays the shown sound from `seconds` when the stream time gets to `at`. */
    void playAt (double seconds, double at);

    /** Hands a decoded sound to the audio thread as the newest one, for tests (show() decodes in the background). */
    void setSound (std::unique_ptr<PreviewSound>);

    // AudioIODeviceCallback
    void audioDeviceIOCallbackWithContext (const float* const*, int, float* const* outputs, int numOutputs, int numSamples,
                                           const juce::AudioIODeviceCallbackContext&) override;
    void audioDeviceAboutToStart (juce::AudioIODevice*) override;
    void audioDeviceStopped() override {}

private:
    struct Shared;
    std::shared_ptr<Shared> shared;   // also held by a decode in progress, which may outlive the player
    te::DeviceManager* devices;
    std::optional<PreviewInfo> info;
    juce::File requested;             // the file shown last, decoded or not
    double requestedTempo = 0.0;      // the song tempo it was asked for at; 0: its own speed
    bool sync = false;

    double tempoWanted() const;
    void load (bool andPlay, double seconds);
    void start (double seconds);

    // Audio thread only.
    enum class Stage { off, on, fadingOut };
    Stage stage = Stage::off;
    double position = 0.0, rate = 48000.0;
    float fade = 0.0f, fadeStep = 1.0f;
    const PreviewSound* voice = nullptr;            // what's playing; may be a replaced sound fading out
    struct Start { double seconds; int generation; double at; };
    std::optional<Start> next;                      // once nothing plays and the stream time is `at`
    juce::SmoothedValue<float> gain;
    int leftOut = 0, rightOut = 1;     // in the device's active output channels

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Preview)
};
} // namespace wwd
