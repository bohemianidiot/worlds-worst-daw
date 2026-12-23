#include "SoundDrop.h"
#include "engine/Presets.h"

namespace wwd
{
juce::Array<juce::File> SoundDropTarget::soundsIn (const juce::StringArray& paths) const
{
    juce::Array<juce::File> files;
    for (const auto& path : paths)
        if (juce::File::isAbsolutePath (path) && takesFile (juce::File (path)))
            files.add (juce::File (path));

    // One kind at a time: with sounds or MIDI files among them the presets stay behind, and presets go one by one.
    if (std::all_of (files.begin(), files.end(), isPresetFile))
        files.removeRange (1, files.size());
    else
        files.removeIf (isPresetFile);
    return files;
}

juce::Array<juce::File> SoundDropTarget::soundsIn (const juce::var& drag) const
{
    juce::StringArray paths;
    if (const auto* list = drag.getArray())
        for (const auto& path : *list)
            paths.add (path.toString());
    return soundsIn (paths);
}

juce::var SoundDropTarget::soundsDrag (const juce::Array<juce::File>& files)
{
    juce::Array<juce::var> paths;
    for (const auto& file : files)
        paths.add (file.getFullPathName());
    return paths;
}

bool SoundDropTarget::take (const juce::Array<juce::File>& files)
{
    return ! files.isEmpty() && wantsSounds (files);
}

void SoundDropTarget::hoverSounds (const juce::Array<juce::File>& files, juce::Point<int> position)
{
    if (! files.isEmpty())
        soundsOver (files, position);
}

void SoundDropTarget::drop (const juce::Array<juce::File>& files, juce::Point<int> position)
{
    if (! files.isEmpty() && soundsOver (files, position))   // empty: what's under it changed mid-drag
        dropSounds (files, position);
    soundsGone();
}

bool SoundDropTarget::isInterestedInFileDrag (const juce::StringArray& paths)            { return take (soundsIn (paths)); }
void SoundDropTarget::fileDragEnter (const juce::StringArray& paths, int x, int y)       { hoverSounds (soundsIn (paths), { x, y }); }
void SoundDropTarget::fileDragMove (const juce::StringArray& paths, int x, int y)        { hoverSounds (soundsIn (paths), { x, y }); }
void SoundDropTarget::fileDragExit (const juce::StringArray&)                            { soundsGone(); }
void SoundDropTarget::filesDropped (const juce::StringArray& paths, int x, int y)        { drop (soundsIn (paths), { x, y }); }

bool SoundDropTarget::isInterestedInDragSource (const SourceDetails& d)
{
    if (const auto part = SongPart::fromDrag (d.description))
        return wantsSongPart (*part);
    return take (soundsIn (d.description));
}
void SoundDropTarget::itemDragEnter (const SourceDetails& d)            { itemDragMove (d); }
void SoundDropTarget::itemDragMove (const SourceDetails& d)
{
    if (const auto part = SongPart::fromDrag (d.description))
        songPartOver (*part, d.localPosition);
    else
        hoverSounds (soundsIn (d.description), d.localPosition);
}
void SoundDropTarget::itemDragExit (const SourceDetails&)               { soundsGone(); }
void SoundDropTarget::itemDropped (const SourceDetails& d)
{
    if (const auto part = SongPart::fromDrag (d.description))
    {
        if (songPartOver (*part, d.localPosition))
            dropSongPart (*part, d.localPosition);
        soundsGone();
        return;
    }
    drop (soundsIn (d.description), d.localPosition);
}
} // namespace wwd
