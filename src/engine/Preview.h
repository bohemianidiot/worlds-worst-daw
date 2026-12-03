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
};

/** A sound decoded for preview: the first Preview::longest seconds, stereo, at the file's rate. */
struct PreviewSound
{
    SampleData data;
    PreviewInfo info;
};

/** Decodes `file` for preview, or nullptr if it can't be read. Reads the disk. */
std::unique_ptr<PreviewSound> loadPreview (const juce::File&);

/** The sample browser's preview player (see docs/systems/browser.md): a second audio callback on the device manager,
    summed by JUCE after Tracktion's whole mix, so it skips the mixer, meters and bounces and plays whether or not a
    song is open. One voice, at the file's own speed, with a 5 ms fade in on start and out on a cut, and its gain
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

    /** The shown sound, once decoded (nullptr before, or if it couldn't be read). Message thread. */
    const PreviewInfo* getInfo() const { return info.has_value() ? &*info : nullptr; }

    /** Called on the message thread when getInfo() changes. */
    std::function<void()> onChanged;

    /** Where the voice is in the shown sound, in seconds, or -1 while silent. Any thread. */
    double getPosition() const;

    /** The player itself, for the callback and for tests: prepare() for the device rate, then render() adds the next
        `n` samples to `left` and `right`. Audio thread. */
    void prepare (double deviceRate);
    void render (float* left, float* right, int n);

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

    // Audio thread only.
    enum class Stage { off, on, fadingOut };
    Stage stage = Stage::off;
    double position = 0.0, rate = 48000.0;
    float fade = 0.0f, fadeStep = 1.0f;
    const PreviewSound* voice = nullptr;            // what's playing; may be a replaced sound fading out
    std::optional<std::pair<double, int>> restartAt;   // after a fade out: start this generation at these seconds
    juce::SmoothedValue<float> gain;
    int leftOut = 0, rightOut = 1;     // in the device's active output channels

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Preview)
};
} // namespace wwd
