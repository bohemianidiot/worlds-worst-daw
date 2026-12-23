#pragma once

#include <juce_audio_formats/juce_audio_formats.h>
#include <atomic>
#include <vector>

namespace wwd
{
/** Where hits start in a sound, in seconds, to the millisecond: a sudden rise in its level, or in its brightness (a hat
    over a kick's tail). At least 50 ms apart. Reads the whole file: not on the message thread. `stop` ends it early. */
std::vector<double> findOnsets (juce::AudioFormatReader&, const std::atomic<bool>& stop);
} // namespace wwd
