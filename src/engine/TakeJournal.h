#pragma once

#include "AudioEngine.h"

namespace wwd
{
/** What recording leaves on disk so a crash can't lose a take (docs/systems/recovery.md, 11.19).
    While a take records, the engine appends audio to a WAV in assets/ and rewrites its header every few seconds;
    this journal, <Name>.wwdsong.takes beside the song, says which file belongs to which track. It's written when a
    take starts and each entry is removed when its clip lands in the song, so a journal left behind means a take
    was cut off. */
class TakeJournal
{
public:
    TakeJournal() = default;
    explicit TakeJournal (const juce::File& songFile);

    /** The take now recording from `track` into `wav` (a file inside the song folder). */
    void add (const juce::File& wav, te::EditItemID track);

    /** The take on `track` has become a clip (or has nothing in it). Deletes the journal when none are left. */
    void remove (te::EditItemID track);

    /** Deletes the journal. */
    void clear();

    struct Take { juce::File file; te::EditItemID track; };

    /** Every take the journal lists whose file is still there. */
    std::vector<Take> read() const;

    bool exists() const         { return journalFile.existsAsFile(); }

    static juce::File fileFor (const juce::File& songFile);

private:
    juce::File journalFile, folder;

    void write (const std::vector<Take>&) const;
};

/** A take cut off mid-recording: its WAV header still says the length it had at the last flush (or 0), but the
    audio the engine wrote after that is on disk. Rewrites the header to cover the whole file and cuts a part-written
    frame. Returns the take's start in the song (from the file's own timestamp) and length, or nothing if the file
    holds no audio or isn't a WAV this can read. */
struct RepairedTake { te::TimePosition start; te::TimeDuration length; };
std::optional<RepairedTake> repairTake (const juce::File& wav);

/** Puts every take in `journal` back as a clip on its track (a new track if that one is gone), overwriting what
    lies under it like a fresh recording does. A take a clip already uses is left alone. Returns how many were
    recovered. The journal stays: the caller deletes it once the clips are on disk. */
int recoverTakes (te::Edit&, TakeJournal& journal);
} // namespace wwd
