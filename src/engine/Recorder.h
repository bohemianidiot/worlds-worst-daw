#pragma once

#include "CellRecorder.h"
#include "Takes.h"

namespace wwd
{
/** What Rec does beyond Tracktion's own recording (docs/systems/takes.md): round the loop, every pass is a take;
    punched, only the loop range records; adding, the notes you play go straight into the clip under the playhead and
    sound from the next time round. One per Song, on the message thread; Transport starts and stops it. */
class Recorder final : private juce::Timer
{
public:
    explicit Recorder (te::Edit&);
    ~Recorder() override;

    /** Rec only between the loop range's ends, saved with the song. */
    bool isPunchOn() const;
    void setPunch (bool);
    /** Notes add to the clips that are there rather than making a new take, saved with the song. Beat tracks always
        add: their clip is a pattern being built. */
    bool isAdding() const;
    void setAdding (bool);

    /** Starts recording from the playhead, or joins in while playing. */
    void start();
    /** Stops recording (not playback), keeping everything. */
    void stop();
    /** The part of the song the take being started may replace: a punch's range, or from the end of the count-in on. */
    te::TimeRange keeps() const;
    /** Recording ended, by stop() or by Tracktion itself (a device unplugged, its settings changed): puts back what
        start() set. For Song, which hears of both. */
    void ended();

    /** For Song, as an input's recording ends: the clips on its track before the new one lands, then the new clips. The
        second puts them where they belong (takes, or the clip itself, replacing what it covers) and returns what plays. */
    void aboutToFinish (te::EditItemID track);
    juce::Array<te::Clip*> finished (te::EditItemID track, const juce::ReferenceCountedArray<te::Clip>&);

    /** Puts one played message into a track's clips at a song time, making a clip where there's none (tests use it). */
    void add (te::AudioTrack&, const juce::MidiMessage&, te::TimePosition);

    /** What was just played on the keys, not recorded, as a clip on each armed MIDI track they play, or in the pattern
        of a beat track. Returns the clips. */
    juce::Array<te::Clip*> capture();

    /** Recording into the Session grid's cells. */
    CellRecorder& getCells() { return cells; }

private:
    te::Edit& edit;
    CellRecorder cells { edit };
    std::optional<te::TimeRange> loop;      // while recording round the loop
    std::optional<te::TimeRange> punched;   // while punching: the part of the range there's time to record
    std::map<te::EditItemID, std::vector<juce::ValueTree>> before;
    bool loopWasOn = false;                                              // punching turns it off meanwhile
    std::unique_ptr<te::Edit::UndoTransactionInhibitor> oneUndoStep;     // or each pause in the playing starts another

    /** The inputs whose notes go straight into clips, and the notes being held. */
    struct Adding
    {
        te::InputDeviceInstance* input;
        te::EditItemID track;
        std::map<int, std::pair<te::TimePosition, int>> held;   // by note: when, and how hard
    };
    std::vector<Adding> adding;
    bool isAddingTo (te::EditItemID) const;
    void addNote (te::AudioTrack&, int note, int velocity, te::TimePosition from, te::TimePosition to);
    /** Puts the notes of a captured clip into a beat track's pattern instead, where they were heard. Returns the clips they're in. */
    juce::Array<te::Clip*> addToPattern (te::AudioTrack&, te::MidiClip& played);
    /** The clip a time falls in, or a new one round it; and that time's beat in its content. */
    te::MidiClip* clipFor (te::AudioTrack&, te::TimePosition);
    static double contentBeat (te::MidiClip&, te::TimePosition);
    void setHearClipsUnder (bool);
    void setSilencesUnder (bool);
    std::optional<te::TimePosition> countedInTo;   // where the take starts, if it's recorded from the count-in on
    bool rollInToLoop();
    void recordCountIn();
    void timerCallback() override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Recorder)
};
} // namespace wwd
