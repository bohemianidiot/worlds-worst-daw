#include "Preview.h"
#include "AppSettings.h"
#include "Browser.h"
#include <rubberband/rubberband/RubberBandStretcher.h>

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
    double at = 0.0;      // play: the stream time to start at (past: at once)
};
} // namespace

struct Preview::Shared
{
    RealtimeSwap<PreviewSound> sound;
    std::atomic<int> generation { 0 };        // the newest sound asked for; older decodes are stale
    std::atomic<bool> playWanted { false };   // still to be played once decoded: stop() takes it back
    std::atomic<double> position { -1.0 };
    std::atomic<float> gain { 0.5f };
    std::function<void (PreviewInfo)> onLoaded;   // message thread only; cleared when the player goes, as is:
    std::function<void (double seconds)> start;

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

void stretchPreview (PreviewSound& sound, double speed)
{
    auto& from = sound.data.audio;
    const auto channels = from.getNumChannels(), length = from.getNumSamples();
    juce::AudioBuffer<float> to (channels, juce::roundToInt (length / speed));
    RubberBand::RubberBandStretcher stretcher ((size_t) juce::roundToInt (sound.data.rate), (size_t) channels, RubberBand::RubberBandStretcher::OptionProcessRealTime);
    stretcher.setTimeRatio (1.0 / speed);

    juce::AudioBuffer<float> block;
    std::vector<float*> out ((size_t) channels);
    for (int read = 0, made = 0; made < to.getNumSamples();)
    {
        const auto wanted = (int) stretcher.getSamplesRequired();
        const auto there = juce::jlimit (0, wanted, length - read);
        block.setSize (channels, std::max (1, wanted), false, true, true);   // silence after its end
        block.clear();
        for (int ch = 0; ch < channels && there > 0; ++ch)
            block.copyFrom (ch, 0, from, ch, read, there);
        read += there;
        stretcher.process (block.getArrayOfReadPointers(), (size_t) wanted, false);
        for (int ch = 0; ch < channels; ++ch)
            out[(size_t) ch] = to.getWritePointer (ch, made);
        made += (int) stretcher.retrieve (out.data(), (size_t) std::min (stretcher.available(), to.getNumSamples() - made));
    }
    from = std::move (to);
    sound.info.speed = speed;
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
    shared->start = [this] (double seconds) { start (seconds); };
    prepare (rate);
}

Preview::~Preview()
{
    shared->onLoaded = nullptr;
    shared->start = nullptr;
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
    load (andPlay, 0.0);
}

/** Whether a sound plays at the song's tempo: it states its own, and could be stretched that far. */
static bool inTime (const PreviewInfo& sound, double songTempo)
{
    return songTempo > 0.0 && std::abs (sound.tempo * sound.speed - songTempo) < 0.05;
}

double Preview::tempoWanted() const { return sync && clock.tempo != nullptr ? clock.tempo() : 0.0; }

void Preview::load (bool andPlay, double seconds)
{
    stop();
    shared->playWanted = andPlay;
    requestedTempo = tempoWanted();
    const auto generation = ++shared->generation;
    browserThread().addJob ([s = shared, file = requested, generation, seconds, songTempo = requestedTempo, tempoOf = clock.tempoOf]
    {
        auto sound = loadPreview (file);
        if (s->generation != generation)
            return;
        if (sound != nullptr && tempoOf != nullptr)
            sound->info.tempo = tempoOf (file);
        if (sound != nullptr && songTempo > 0.0 && sound->info.tempo > 0.0)
            if (const auto speed = songTempo / sound->info.tempo; speed >= 0.25 && speed <= 4.0 && std::abs (speed - 1.0) > 1.0e-4)
                stretchPreview (*sound, speed);
        if (s->generation != generation)
            return;

        // The audio thread fades the old sound out before it starts this one.
        if (sound != nullptr)
            sound->info.generation = generation;
        const auto loaded = sound != nullptr ? std::optional<PreviewInfo> (sound->info) : std::nullopt;
        s->sound.set (std::move (sound));
        const auto waits = loaded.has_value() && inTime (*loaded, songTempo);   // for a beat, which only the message thread can tell
        if (loaded.has_value() && s->playWanted && ! waits)
            s->push ({ Command::Type::play, seconds, generation });
        if (! s->playWanted)
            s->push ({ Command::Type::stop });   // stopped between the two lines above

        juce::MessageManager::callAsync ([weak = std::weak_ptr<Shared> (s), file, loaded, generation, seconds, waits]
        {
            auto shared = weak.lock();
            if (shared == nullptr || shared->onLoaded == nullptr || shared->generation != generation)
                return;
            shared->onLoaded (loaded.value_or (PreviewInfo { file }));
            if (waits && shared->playWanted)
                shared->start (seconds);
        });
    });
}

void Preview::setSync (bool on) { sync = on; }

void Preview::playFrom (double seconds)
{
    if (info.has_value() && std::abs (tempoWanted() - requestedTempo) > 1.0e-3)
        return load (true, seconds);   // the song's tempo or the switch changed since
    start (seconds);
}

void Preview::start (double seconds)
{
    auto at = 0.0;
    if (info.has_value() && inTime (*info, requestedTempo) && clock.nextBeat != nullptr)
        if (at = clock.nextBeat(); at > 0.0)
            seconds = std::floor (seconds * info->tempo / 60.0) * 60.0 / info->tempo;   // a beat of the sound on the song's
    playAt (seconds, at);
}

void Preview::playAt (double seconds, double at) { shared->push ({ Command::Type::play, std::max (0.0, seconds), shared->generation, at }); }
void Preview::stop()
{
    shared->playWanted = false;
    shared->push ({ Command::Type::stop });
}

void Preview::setGainDb (float db)      { shared->gain = juce::Decibels::decibelsToGain (db, (float) settings::previewGain.min); }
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

void Preview::render (float* left, float* right, int n, double streamTime)
{
    // The voice may still be fading out a sound that has since been replaced: it keeps that one alive (keep() below).
    const auto* live = shared->sound.acquire();

    for (Command c; shared->pop (c);)
    {
        if (c.type == Command::Type::stop)
        {
            next.reset();
            if (stage == Stage::on)
                stage = Stage::fadingOut;
        }
        else if (live != nullptr && live->info.generation == c.generation)
        {
            next = { c.seconds, c.generation, c.at };
            if (stage == Stage::on)
                stage = Stage::fadingOut;   // cut what's playing with a short fade, then start
        }
    }

    gain.setTargetValue (shared->gain.load());
    if (next.has_value() && (live == nullptr || live->info.generation != next->generation))
        next.reset();
    constexpr auto longestWait = 10.0;   // a beat is never this far off: the device started its clock again
    const auto startsAt = ! next.has_value() || next->at - streamTime > longestWait ? 0 : (int) std::ceil (std::max (0.0, next->at - streamTime) * rate);
    int i = 0;
    for (; i < n && (stage != Stage::off || next.has_value()); ++i)
    {
        if (stage == Stage::off)
        {
            if (i < startsAt)
            {
                gain.getNextValue();
                continue;
            }
            voice = live;
            stage = Stage::on;
            position = next->seconds / live->info.speed * live->data.rate;
            fade = 0.0f;
            next.reset();
        }
        const auto& data = voice->data;
        const auto length = data.audio.getNumSamples();
        const auto increment = data.rate / rate;
        const auto index = (int) position;
        if (index >= length)
        {
            stage = Stage::off;
            gain.getNextValue();
            continue;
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
            stage = Stage::off;
        }
    }
    gain.skip (n - i);

    if (stage == Stage::off)
        voice = nullptr;
    shared->position = voice != nullptr ? position / voice->data.rate * voice->info.speed : -1.0;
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
    {
        // Tracktion's callback ran first (it was added first), so its stream time is already this block's end.
        const auto end = devices != nullptr ? devices->getCurrentStreamTime() : 0.0;
        render (outputs[leftOut], outputs[rightOut], numSamples, end - numSamples / rate);
    }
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
