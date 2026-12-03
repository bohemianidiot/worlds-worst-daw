#include "Preview.h"
#include "Browser.h"

namespace wwd
{
namespace
{
constexpr double fadeSeconds = 0.005;
constexpr double smoothingSeconds = 0.02;

struct Command
{
    enum class Type { play, stop } type = Type::stop;
    double seconds = 0.0;
    int generation = 0;   // play: the sound it's for (a play for a sound not yet decoded does nothing)
};
} // namespace

struct Preview::Shared
{
    RealtimeSwap<PreviewSound> sound;
    std::atomic<int> generation { 0 };        // the newest sound asked for; older decodes are stale
    std::atomic<double> position { -1.0 };
    std::atomic<float> gain { 0.5f };
    std::function<void (PreviewInfo)> onLoaded;   // message thread only; cleared when the player goes

    // Single producer (message or loader thread, never both at once for one request), single consumer (audio).
    std::mutex pushLock;
    juce::AbstractFifo fifo { 32 };
    std::array<Command, 32> commands;

    void push (Command c)
    {
        const std::scoped_lock lock (pushLock);   // the writers' side only; the audio thread never takes it
        if (const auto scope = fifo.write (1); scope.blockSize1 > 0)
            commands[(size_t) scope.startIndex1] = c;
    }

    bool pop (Command& c)
    {
        const auto scope = fifo.read (1);
        if (scope.blockSize1 == 0)
            return false;
        c = commands[(size_t) scope.startIndex1];
        return true;
    }
};

std::unique_ptr<PreviewSound> loadPreview (const juce::File& file)
{
    const auto reader = openSample (file);
    if (reader == nullptr)
        return nullptr;

    auto data = readSample (*reader, std::min (reader->lengthInSamples, (juce::int64) (Preview::longest * reader->sampleRate)));
    auto sound = std::make_unique<PreviewSound>();
    sound->info = { file, summariseSample (*data), (double) reader->lengthInSamples / reader->sampleRate,
                    data->audio.getNumSamples() / data->rate, data->rate, (int) reader->numChannels };
    sound->data = std::move (*data);
    return sound;
}

Preview::Preview (te::DeviceManager* d) : shared (std::make_shared<Shared>()), devices (d)
{
    shared->onLoaded = [this] (PreviewInfo loaded)
    {
        if (loaded.file == requested)
        {
            info = std::move (loaded);
            if (onChanged != nullptr)
                onChanged();
        }
    };
    prepare (rate);
}

Preview::~Preview()
{
    shared->onLoaded = nullptr;
}

void Preview::show (const juce::File& file, bool andPlay)
{
    if (file == requested)
    {
        if (andPlay)
            playFrom (0.0);
        return;
    }

    requested = file;
    info.reset();
    if (onChanged != nullptr)
        onChanged();
    stop();

    const auto generation = ++shared->generation;
    browserThread().addJob ([s = shared, file, generation, andPlay]
    {
        auto sound = loadPreview (file);
        if (s->generation != generation)
            return;

        // The audio thread fades the old sound out before it starts this one.
        if (sound != nullptr)
            sound->info.generation = generation;
        const auto loaded = sound != nullptr ? std::optional<PreviewInfo> (sound->info) : std::nullopt;
        s->sound.set (std::move (sound));
        if (loaded.has_value() && andPlay)
            s->push ({ Command::Type::play, 0.0, generation });

        juce::MessageManager::callAsync ([weak = std::weak_ptr<Shared> (s), file, loaded]
        {
            if (auto shared = weak.lock(); shared != nullptr && shared->onLoaded != nullptr)
                shared->onLoaded (loaded.value_or (PreviewInfo { file }));
        });
    });
}

void Preview::playFrom (double seconds) { shared->push ({ Command::Type::play, std::max (0.0, seconds), shared->generation }); }
void Preview::stop()                    { shared->push ({ Command::Type::stop }); }
void Preview::setGainDb (float db)      { shared->gain = juce::Decibels::decibelsToGain (db, minGainDb); }
double Preview::getPosition() const     { return shared->position.load(); }

void Preview::setSound (std::unique_ptr<PreviewSound> sound)
{
    sound->info.generation = ++shared->generation;
    shared->sound.set (std::move (sound));
}

//==============================================================================
void Preview::prepare (double deviceRate)
{
    // A new rate only changes the playback ratio and ramps: the voice carries on.
    rate = deviceRate;
    fadeStep = (float) (1.0 / (fadeSeconds * rate));
    gain.reset (rate, smoothingSeconds);
    gain.setCurrentAndTargetValue (shared->gain.load());
}

void Preview::render (float* left, float* right, int n)
{
    // The voice may still be fading out a sound that has since been replaced: it keeps that one alive (keep() below).
    const auto* live = shared->sound.acquire();
    const auto start = [this] (const PreviewSound& sound, double seconds)
    {
        voice = &sound;
        stage = Stage::on;
        position = seconds * sound.data.rate;
        fade = 0.0f;
        restartAt.reset();
    };

    for (Command c; shared->pop (c);)
    {
        if (c.type == Command::Type::stop)
        {
            restartAt.reset();
            if (stage == Stage::on)
                stage = Stage::fadingOut;
        }
        else if (live != nullptr && live->info.generation == c.generation)
        {
            if (stage == Stage::off)
                start (*live, c.seconds);
            else
            {
                stage = Stage::fadingOut;   // cut what's playing with a short fade, then start
                restartAt = { c.seconds, c.generation };
            }
        }
    }

    gain.setTargetValue (shared->gain.load());
    int i = 0;
    for (; i < n && stage != Stage::off; ++i)
    {
        const auto& data = voice->data;
        const auto length = data.audio.getNumSamples();
        const auto increment = data.rate / rate;
        const auto index = (int) position;
        if (index >= length)
        {
            stage = Stage::off;
            break;
        }

        // The end of the decoded part fades out like a cut, so a long file stopped at 30 s doesn't click.
        const auto toEnd = (float) ((length - position) / increment);
        const auto f = (float) (position - index);
        const auto g = gain.getNextValue() * fade * std::min (1.0f, toEnd * fadeStep);
        left[i] += readCubic (data, 0, index, f) * g;
        right[i] += readCubic (data, 1, index, f) * g;
        position += increment;

        if (stage == Stage::on)
            fade = std::min (1.0f, fade + fadeStep);
        else if ((fade -= fadeStep) <= 0.0f)
        {
            fade = 0.0f;
            if (restartAt.has_value() && live != nullptr && live->info.generation == restartAt->second)
                start (*live, restartAt->first);
            else
                stage = Stage::off;
        }
    }
    gain.skip (n - i);

    if (stage == Stage::off)
        voice = nullptr;
    shared->position = voice != nullptr ? position / voice->data.rate : -1.0;
    shared->sound.keep (voice);
    shared->sound.release();
}

void Preview::audioDeviceIOCallbackWithContext (const float* const*, int, float* const* outputs, int numOutputs,
                                                int numSamples, const juce::AudioIODeviceCallbackContext&)
{
    // JUCE sums this callback's outputs into the device after Tracktion's, so write every channel.
    for (int ch = 0; ch < numOutputs; ++ch)
        if (outputs[ch] != nullptr)
            juce::FloatVectorOperations::clear (outputs[ch], numSamples);

    if (juce::isPositiveAndBelow (leftOut, numOutputs) && juce::isPositiveAndBelow (rightOut, numOutputs)
        && outputs[leftOut] != nullptr && outputs[rightOut] != nullptr && leftOut != rightOut)
        render (outputs[leftOut], outputs[rightOut], numSamples);
}

void Preview::audioDeviceAboutToStart (juce::AudioIODevice* device)
{
    prepare (device->getCurrentSampleRate());

    // The song's default output pair, as an index among the device's open outputs (the only ones the callback gets).
    int left = 0, right = 1;
    if (auto* out = devices != nullptr ? devices->getDefaultWaveOutDevice() : nullptr; out != nullptr && out->isStereoPair())
    {
        left = out->getLeftChannel();
        right = out->getRightChannel();
    }

    const auto active = device->getActiveOutputChannels();
    const auto indexAmongActive = [&] (int channel)
    {
        if (! active[channel])
            return -1;
        int n = 0;
        for (int i = 0; i < channel; ++i)
            n += active[i] ? 1 : 0;
        return n;
    };
    leftOut = indexAmongActive (left);
    rightOut = indexAmongActive (right);
    if (leftOut < 0 || rightOut < 0)
    {
        leftOut = 0;
        rightOut = 1;
    }
}
} // namespace wwd
