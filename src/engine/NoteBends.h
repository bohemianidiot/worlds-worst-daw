#pragma once

#include "AudioEngine.h"

namespace wwd
{
/** How far each MIDI channel's pitch wheel is turned, in semitones, as MIDI and MPE have it: channel 1's bends every
    note, another's only the notes on it, each over the range that channel was told (2 semitones until then). A note with
    a pitch line plays on a channel of its own (docs/systems/note-lines.md). Audio thread. */
class ChannelBends
{
public:
    /** Takes a pitch wheel, or a bend range (RPN 0; RPN 6 on channel 1 begins MPE's 48 semitones on the others). */
    void handle (const juce::MidiMessage& m)
    {
        const auto ch = (size_t) juce::jlimit (1, 16, m.getChannel());
        if (m.isPitchWheel())
            wheel[ch] = ((float) m.getPitchWheelValue() - 8192.0f) / 8192.0f;
        else if (m.isControllerOfType (101))
            coarse[ch] = m.getControllerValue();
        else if (m.isControllerOfType (100))
            fine[ch] = m.getControllerValue();
        else if (m.isControllerOfType (6) && coarse[ch] == 0 && fine[ch] == 0)
            range[ch] = (float) m.getControllerValue();
        else if (m.isControllerOfType (6) && coarse[ch] == 0 && fine[ch] == 6 && ch == 1)
            for (size_t c = 2; c < range.size(); ++c)
                range[c] = m.getControllerValue() > 0 ? 48.0f : 2.0f;
    }

    /** Every wheel to its centre; the ranges stay, as a synth's do. */
    void centre() { wheel.fill (0.0f); }

    float everyNote() const { return wheel[1] * range[1]; }
    float channelsOwn (int channel) const { return channel > 1 && channel <= 16 ? wheel[(size_t) channel] * range[(size_t) channel] : 0.0f; }

private:
    static constexpr std::array<float, 17> usualRange() { std::array<float, 17> r {}; r.fill (2.0f); return r; }
    static constexpr std::array<int, 17> unset() { std::array<int, 17> r {}; r.fill (127); return r; }
    std::array<float, 17> wheel {}, range = usualRange();
    std::array<int, 17> coarse = unset(), fine = unset();
};

/** A sounding note's bend: its channel's and everyone's, eased over a few ms so steps in the wheel aren't heard. */
class VoiceBend
{
public:
    void start (int onChannel, const ChannelBends& bends)
    {
        channel = onChannel;
        follows = true;
        own = bends.channelsOwn (channel);
        now = own + bends.everyNote();
    }

    /** A new note starts on `other`: one let go there keeps the bend it has. */
    void noteStarts (int other, bool stillHeld) { follows = follows && (stillHeld || other != channel); }

    /** The bend `samples` later, in semitones. */
    float advance (const ChannelBends& bends, int samples, double rate)
    {
        if (follows)
            own = bends.channelsOwn (channel);
        const auto target = own + bends.everyNote();
        if (now != target)
        {
            now += (target - now) * (1.0f - std::exp ((float) -samples / (float) (rate * 0.003)));
            if (std::abs (target - now) < 1.0e-4f)
                now = target;
        }
        return now;
    }

private:
    int channel = 1;
    bool follows = true;
    float own = 0.0f, now = 0.0f;
};
} // namespace wwd
