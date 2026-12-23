#pragma once

#include "Instruments.h"

namespace wwd
{
/** What a synth's voice has at least: the note, its pitch on the way to `target` (glide), and two envelopes. */
struct SynthVoice
{
    int note = -1, channel = 1;
    bool held = false;
    VoiceBend bend;
    float hit = 1.0f, pitch = 60.0f, target = 60.0f;   // hit: how hard it was played, 0..1
    juce::uint64 age = 0;
    Envelope amp, second;

    bool sounding() const { return amp.stage != Envelope::Stage::off; }
};

/** How much of the way a voice's loudness goes in `samples`: all but there in 10 ms, so a key struck again harder swells
    up instead of clicking. */
inline float swell (int samples, double rate) { return 1.0f - (float) std::exp (-samples / (rate * 0.003)); }

/** Which voice plays which key, for every synth of ours: chords over the free voices, taking the oldest when there are
    none; or one voice sliding between overlapping keys (mono), going back to the key still down. Audio thread. */
template <typename Voice, size_t count>
class VoicePool
{
public:
    VoicePool() { keys.reserve (128); }

    auto begin() { return voices.begin(); }
    auto end()   { return voices.end(); }

    void silence()
    {
        voices.fill ({});
        keys.clear();
    }

    /** `fresh (voice, wasSilent)` sets up a voice whose envelopes start again. One still sounding keeps its phase and
        level, so it doesn't click. */
    template <typename Fresh>
    void start (int note, float hit, int channel, bool mono, bool glides, const ChannelBends& bends, Fresh&& fresh)
    {
        Voice* pick = &voices[0];
        auto retrigger = true;
        if (mono)
        {
            std::erase_if (keys, [&] (auto& k) { return k.note == note && k.channel == channel; });
            retrigger = keys.empty() || ! pick->sounding();
            if (keys.size() < keys.capacity())
                keys.push_back ({ note, channel });
            for (size_t i = 1; i < count; ++i)
                voices[i].amp.let_go();
        }
        else   // the same key again, else a free voice, else the oldest one let go, else the oldest
        {
            const auto rank = [&] (const Voice& v) { return v.sounding() && v.note == note && v.channel == channel ? -1 : ! v.sounding() ? 0 : v.held ? 2 : 1; };
            pick = &*std::min_element (voices.begin(), voices.end(), [&] (auto& a, auto& b) { return std::pair (rank (a), a.age) < std::pair (rank (b), b.age); });
        }
        move (*pick, { note, channel }, bends);
        if (retrigger)
        {
            pick->age = ++started;
            pick->hit = hit;
            pick->pitch = glides ? lastPitch : pick->target;
            const auto silent = ! pick->sounding();
            if (silent)
                pick->amp.level = pick->second.level = 0.0f;
            fresh (*pick, silent);
            pick->amp.start();
            pick->second.start();
        }
        lastPitch = pick->target;
    }

    void release (int note, int channel, bool mono, const ChannelBends& bends)
    {
        const auto isIt = [&] (const auto& k) { return k.note == note && k.channel == channel; };
        std::erase_if (keys, isIt);
        if (mono && ! keys.empty())
        {
            if (isIt (voices[0]))   // back to the key still down
            {
                move (voices[0], keys.back(), bends);
                lastPitch = voices[0].target;
            }
            return;
        }
        for (auto& v : voices)
            if (v.held && isIt (v))
                letGo (v);
    }

    void releaseAll()
    {
        keys.clear();
        for (auto& v : voices)
            letGo (v);
    }

private:
    struct Key { int note, channel; };
    std::array<Voice, count> voices;
    std::vector<Key> keys;   // mono: the keys down, newest last (reserved, never grows)
    juce::uint64 started = 0;
    float lastPitch = 60.0f;

    void move (Voice& v, Key key, const ChannelBends& bends)
    {
        for (auto& other : voices)
            other.bend.noteStarts (key.channel, other.held);
        v.bend.start (key.channel, bends);
        v.note = key.note;
        v.channel = key.channel;
        v.held = true;
        v.target = (float) key.note;
    }

    static void letGo (Voice& v)
    {
        v.held = false;
        v.amp.let_go();
        v.second.let_go();
    }
};
} // namespace wwd
