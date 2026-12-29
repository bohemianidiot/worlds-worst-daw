#pragma once

#include "engine/ClipTime.h"

namespace wwd
{
/** A clip's picture, kept in `kept`: made the first time, and again once the clip plays another file (it was reversed). */
inline te::SmartThumbnail& thumbnailOf (std::unique_ptr<te::SmartThumbnail>& kept, te::WaveAudioClip& clip, juce::Component& shownIn)
{
    if (kept == nullptr || kept->file != clip.getAudioFile())
        kept = std::make_unique<te::SmartThumbnail> (clip.edit.engine, clip.getAudioFile(), shownIn, &clip.edit);
    return *kept;
}

/** Draws `content` of an audio clip's sound (song seconds from the file's start) across `area`, in the current colour, as
    its tempo and markers have it. Every picture of a clip is drawn here, so they agree. */
inline void drawSound (juce::Graphics& g, te::SmartThumbnail& thumbnail, const te::AudioClipBase& clip, juce::Rectangle<int> area, te::TimeRange content)
{
    const auto x = [&] (te::TimePosition at) { return area.getX() + juce::roundToInt ((at - content.getStart()) / content.getLength() * area.getWidth()); };
    for (const auto& piece : filePieces (clip, content))
        if (const auto part = area.withLeft (x (piece.content.getStart())).withRight (x (piece.content.getEnd())); ! part.isEmpty() && g.clipRegionIntersects (part))
            thumbnail.drawChannels (g, part, piece.file, juce::Decibels::decibelsToGain (clip.getGainDB()));
}
} // namespace wwd
