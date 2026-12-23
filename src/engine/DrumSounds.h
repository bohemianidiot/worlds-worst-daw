#pragma once

#include <juce_audio_formats/juce_audio_formats.h>

namespace wwd::drums
{
/** One drum, made from scratch (no recordings, so nothing to license): a pitched body that falls to its note, filtered
    noise, a metal ring of clashing square waves, or any mix of them. DRAFT sounds. */
struct Hit
{
    const char* name;
    int note;   // the row it answers, by the General MIDI drum map
    float body = 0.0f, from = 200.0f, to = 50.0f, fall = 0.03f, bodyDecay = 0.2f;        // level, Hz, Hz, s, s
    float noise = 0.0f, low = 200.0f, high = 12000.0f, noiseDecay = 0.1f;               // level, Hz, Hz, s
    float metal = 0.0f, metalDecay = 0.1f;                                              // level, s
    int bursts = 1;                                                                     // a clap's hands
    float drive = 1.0f, peak = 0.9f;
};

struct Kit { const char* name; std::vector<Hit> hits; };
const std::vector<Kit>& kits();

/** Mono at 48 kHz, the same every time. */
juce::AudioBuffer<float> render (const Hit&);
/** Renders it to a 24-bit WAV. */
bool write (const juce::File&, const Hit&);
} // namespace wwd::drums
