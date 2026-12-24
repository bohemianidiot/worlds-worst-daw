#pragma once

#include <juce_core/juce_core.h>

namespace wwd
{
/** Writes a file whole or not at all: into one beside it, which takes its place only once every byte is on disk. False:
    it couldn't be, and what was there before is as it was. Everything kept for the user is written with this, never
    with juce::File::replaceWithText, which puts a half-written file in place when the disk is full. */
inline bool writeWhole (const juce::File& file, const std::function<bool (juce::OutputStream&)>& write)
{
    const juce::TemporaryFile temp (file, juce::TemporaryFile::useHiddenFile);
    {
        juce::FileOutputStream out (temp.getFile());
        if (! out.openedOk() || ! write (out))
            return false;
        out.flush();
        if (out.getStatus().failed())
            return false;
    }
    return temp.overwriteTargetFileWithTemporary();
}

inline bool writeWhole (const juce::File& file, const juce::String& text)
{
    return writeWhole (file, [&text] (juce::OutputStream& out) { return out.writeText (text, false, false, "\r\n"); });
}
} // namespace wwd
