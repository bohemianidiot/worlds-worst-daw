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
    static te::TimeRange anywhere() { return { te::TimePosition(), te::Edit::getMaximumEditEnd() }; }

    TakeJournal() = default;
    explicit TakeJournal (const juce::File& songFile);

    /** The take now recording from `track` into `wav` (a file inside the song folder). The file may hold more than the
        take: the count-in, or the edges of a punch. `keeps` is the part of the song it may replace. */
    void add (const juce::File& wav, te::EditItemID track, te::TimeRange keeps = anywhere());

    /** The notes played so far into a cell (session.md "Recording into a cell"), in place of what it had of them. */
    void add (const juce::ValueTree& notes, te::EditItemID slot);
    bool has (te::EditItemID target) const;

    /** The takes on `track` have become clips. Deletes the journal when none are left. */
    void remove (te::EditItemID track);

    /** One take has nothing in it (`wav` is none for notes): others on its track, whose clips may not be on disk yet, stay. */
    void remove (te::EditItemID track, const juce::File& wav);

    /** The song goes on as `songFile`: what was added here goes along, and what was there before (another copy's) stays. */
    void moveTo (const juce::File& songFile);

    /** Deletes the journal. */
    void clear();

    struct Take { juce::File file; te::EditItemID track; juce::ValueTree notes {}; te::TimeRange keeps = anywhere(); };   // `track`: or a cell. A sound, or notes

    /** Every take the journal lists, but a sound only if its file is still there. */
    std::vector<Take> read() const;

    bool exists() const         { return journalFile.existsAsFile(); }

    static juce::File fileFor (const juce::File& songFile);

private:
    juce::File journalFile, folder;
    std::vector<Take> added;   // by this one, and not removed since

    void removeIf (const std::function<bool (const Take&)>&);

    void write (const std::vector<Take>&) const;
};

/** A take cut off mid-recording: its WAV header still says the length it had at the last flush (or 0), but the
    audio the engine wrote after that is on disk. Rewrites the header to cover the whole file and cuts a part-written
    frame. Returns the take's start in the song (from the file's own timestamp) and length, or nothing if the file
    holds no audio or isn't a WAV this can read. */
struct RepairedTake { te::TimePosition start; te::TimeDuration length; };
std::optional<RepairedTake> repairTake (const juce::File& wav);

/** Puts every take in `journal` back as a clip: in the cell it was for, looping its whole bars, or on its track (a new track if that one is gone), overwriting what
    lies under it like a fresh recording does. A take a clip already uses is left alone. Returns how many were
    recovered. The journal stays: the caller deletes it once the clips are on disk. */
int recoverTakes (te::Edit&, TakeJournal& journal);
} // namespace wwd
