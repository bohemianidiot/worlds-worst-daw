#pragma once

#include "Session.h"

namespace wwd
{
/** Records what's played into an empty cell of an armed track, from a launch point to another, and then plays it round
    (docs/systems/session.md "Recording into a cell"). Part of Recorder, one per song; the grid's own functions find it by
    its song, so pressing another cell, Stop or a scene ends a take on that track. Message thread only: Tracktion's inputs
    do the recording. */
class CellRecorder final : private juce::Timer
{
public:
    explicit CellRecorder (te::Edit&);
    ~CellRecorder() override;
    static CellRecorder* of (te::Edit&);   // nullptr: the song is still opening

    /** Records into a cell from the next launch point, starting the song if it's stopped. `bars` 0: until it's ended.
        Returns what's wrong, in plain words, or nothing. */
    juce::String start (te::AudioTrack&, int scene, int bars);
    /** Its button again: it ends at the next launch point and plays round. Before it has begun, it's called off. */
    void press (te::AudioTrack&);
    /** Something else happens on its track at a place on the beat count: it ends there, and doesn't play. */
    void end (te::AudioTrack&, double count);
    /** Ends every take now (or one track's), keeping what was played. */
    void endNow (te::AudioTrack* = nullptr);

    bool isRecording() const { return ! takes.empty(); }
    bool isRecording (te::AudioTrack&) const;
    /** How a cell's take stands: beats played so far (below 0: still to come), and how many it will have (0: until ended). */
    struct Progress { double beats = 0.0, length = 0.0; };
    std::optional<Progress> progress (te::AudioTrack&, int scene) const;

    /** Sees to starts, ends and notes. The timer calls it often. */
    void look();
    /** One played message at a place on the beat count (tests use it). */
    void play (te::AudioTrack&, const juce::MidiMessage&, double count);

    /** For Recorder: an input's recording for a cell has ended, ours to put right. */
    bool owns (te::EditItemID slot) const { return find (slot) != nullptr; }
    void aboutToFinish (te::EditItemID slot);
    void finished (te::EditItemID slot, const juce::ReferenceCountedArray<te::Clip>&);
    /** Given the notes so far to keep on disk (recovery.md), about every second: none as a take begins, and an invalid tree
        once they're in the song. */
    std::function<void (te::EditItemID slot, const juce::ValueTree&)> onKeep;

    /** Each goes in the cell, or the next empty one below if something's there. Puts a recorded sound, or notes as they're kept, into a cell, looping: `beats` long, or, `cutOff`, the whole bars of
        it. With no `beats`, notes cut off by a crash: as far as they were kept. */
    static te::Clip* putSound (te::AudioTrack&, int scene, const juce::File&, double bpm, double beats, bool cutOff);
    static te::Clip* putNotes (te::AudioTrack&, int scene, const juce::ValueTree& kept, double beats = 0.0, bool cutOff = true);

    /** What was heard live while a take ran, for the jam recorder: each take since the last call that became a clip. */
    struct Heard { te::EditItemID track, clip; double origin = 0.0, start = 0.0, end = 0.0; };
    std::vector<Heard> takeHeard() { return std::exchange (heard, {}); }

private:
    struct Take
    {
        te::EditItemID track, slot;
        std::vector<te::InputDeviceInstance*> inputs;
        bool notes = false;                  // or a sound
        double start = 0.0, place = 0.0;     // on the beat count, and the song's beat there
        std::optional<double> end;
        bool plays = true, cutOff = false;   // cutOff: ended anywhere, not at a launch point
        juce::ValueTree under;               // what was put in the cell meanwhile, which Tracktion's own clip would replace
        te::EditItemID clip;                 // once its notes are in the cell
        juce::ValueTree kept { "notes" };    // notes and controllers, in beats from its start
        std::map<int, std::pair<double, int>> held;   // by note: when, and how hard
        juce::uint32 keptAt = 0;
    };
    te::Edit& edit;
    std::vector<std::unique_ptr<Take>> takes;
    std::vector<Heard> heard;
    std::optional<double> ahead;   // how far the song was ahead of the count at the last look
    double lastCount = 0.0;
    std::unique_ptr<te::Edit::UndoTransactionInhibitor> oneUndoStep;

    Take* find (te::EditItemID slot) const;
    Take* takeOn (te::AudioTrack&) const;
    void drain (Take&, const te::SyncPoint&);
    void play (Take&, const juce::MidiMessage&, double count);
    void land (Take&);        // its notes, into the cell
    void stopInputs (Take&, bool discard);   // the take is gone after it
    void endTake (Take&, double count);
    void endHere (Take&);     // it's cut off now, unless it has had its end
    void drop (te::EditItemID slot);
    void timerCallback() override { look(); }
};

/** Whether anything is being recorded, on the timeline or into a cell. */
bool isAnythingRecording (te::Edit&);
} // namespace wwd
