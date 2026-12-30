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

/** `name` as both Windows and macOS can have it: a song is opened on either. A Mac allows most of what's replaced here.
    Everything else stays, `#` and commas too (juce::File::createLegalFileName takes those out). */
inline juce::String portableName (const juce::String& name)
{
    auto clean = name.replaceCharacters ("\\/:*?\"<>|", "_________").removeCharacters (juce::String::fromUTF8 ("\x01\x02\x03\x04\x05\x06\x07\x08\t\n\r")).trim();
    while (clean.endsWithChar ('.') || clean.endsWithChar (' '))
        clean = clean.dropLastCharacters (1);
    const auto device = clean.upToFirstOccurrenceOf (".", false, false);
    const auto numbered = (device.startsWithIgnoreCase ("COM") || device.startsWithIgnoreCase ("LPT")) && device.length() == 4 && device[3] >= '1' && device[3] <= '9';
    if (clean.isEmpty() || numbered || juce::StringArray { "CON", "PRN", "AUX", "NUL" }.contains (device, true))   // Windows keeps these for itself
        clean = "_" + clean;
    return clean;
}

/** A file of the user's that can't be read steps aside, "name (unreadable).json", so the next save doesn't write over it.
    False: it couldn't, and nothing may be written there. */
inline bool setUnreadableAside (const juce::File& file)
{
    return ! file.existsAsFile() || file.moveFileTo (file.getSiblingFile (file.getFileNameWithoutExtension() + " (unreadable)" + file.getFileExtension()).getNonexistentSibling());
}

inline bool writeWhole (const juce::File& file, const juce::String& text)
{
    return writeWhole (file, [&text] (juce::OutputStream& out) { return out.writeText (text, false, false, "\r\n"); });
}
} // namespace wwd
