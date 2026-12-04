#pragma once

#include "engine/Song.h"

namespace wwd
{
/** The `--snapshot` audit's song (theme-adoption.md "An audit you can rerun"), DRAFT content: five audio tracks with
    clips, a MIDI track with a clip, a beat track of eight rows, an EQ and a compressor on track 1, and a bus fed by a
    send. Fills a new song's Edit; the sounds it makes are written into `folder`. */
void buildDemoSong (te::Edit&, const juce::File& folder);
} // namespace wwd
