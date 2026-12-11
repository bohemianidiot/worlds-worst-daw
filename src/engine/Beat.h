#pragma once

#include "RealtimeSwap.h"
#include "Sampler.h"

namespace wwd
{
/** A note the pattern player sends, at a time on the song's timeline. */
struct ScheduledNote
{
    double time;   // edit seconds
    int channel, note, velocity;
    bool on;
};
using Schedule = std::vector<ScheduledNote>;

/** The hidden first device on a beat track (see docs/systems/beat.md). Its state holds the track's patterns. It plays
    them from a schedule the message thread builds (handed over lock-free), routes the keys to the selected row, and
    plays audition notes the UI posts. */
class PatternPlayerPlugin final : public te::Plugin
{
public:
    explicit PatternPlayerPlugin (te::PluginCreationInfo);
    ~PatternPlayerPlugin() override;

    static const char* xmlTypeName;
    static const char* getPluginName() { return "Pattern player"; }

    juce::String getName() const override              { return getPluginName(); }
    juce::String getPluginType() override              { return xmlTypeName; }
    juce::String getSelectableDescription() override   { return getPluginName(); }
    bool takesMidiInput() override                     { return true; }
    bool takesAudioInput() override                    { return true; }
    bool producesAudioWhenNoAudioInput() override      { return true; }
    bool canBeDisabled() override                      { return false; }

    void initialise (const te::PluginInitialisationInfo&) override;
    void deinitialise() override {}
    void reset() override;
    void applyToBuffer (const te::PluginRenderContext&) override;

    /** Rebuilds the schedule from the patterns, clips and tempo. Runs by itself after any change to the song; tests
        call it directly. */
    void rebuildSchedule();

    /** Plays a note on a row now (a click on a row name or step). Message thread. */
    static constexpr int auditionNote = 60;   // the Sampler's Root key default: the sample as recorded
    void audition (int channel, int note = auditionNote, int velocity = 100);

private:
    struct Audition { int channel, note, velocity; };
    struct PendingOff { int channel = 0, note = 0; double secondsLeft = -1.0; };

    RealtimeSwap<Schedule> schedule;
    std::atomic<int> keysChannel { 1 };
    juce::AbstractFifo auditionFifo { 32 };
    std::array<Audition, 32> auditions {};
    std::array<PendingOff, 32> pendingOffs {};   // one per audition the FIFO can hold
    std::array<int, 128> keyChannels {};          // per key: the row channel its note-on went to
    bool wasPlaying = false;
    double lastEnd = 0.0;                          // where the last block ended, to notice jumps

    /** Rebuilds the schedule after any change to the song (but not the transport's position updates). */
    struct SongWatcher final : juce::ValueTree::Listener, juce::AsyncUpdater
    {
        explicit SongWatcher (PatternPlayerPlugin& p) : player (p) { player.edit.state.addListener (this); triggerAsyncUpdate(); }
        ~SongWatcher() override { player.edit.state.removeListener (this); cancelPendingUpdate(); }

        void valueTreePropertyChanged (juce::ValueTree& tree, const juce::Identifier&) override
        {
            if (! tree.hasType (te::IDs::TRANSPORT))
                triggerAsyncUpdate();
        }
        void valueTreeChildAdded (juce::ValueTree&, juce::ValueTree&) override        { triggerAsyncUpdate(); }
        void valueTreeChildRemoved (juce::ValueTree&, juce::ValueTree&, int) override { triggerAsyncUpdate(); }
        void valueTreeChildOrderChanged (juce::ValueTree&, int, int) override         { triggerAsyncUpdate(); }
        void handleAsyncUpdate() override                                             { player.rebuildSchedule(); }

        PatternPlayerPlugin& player;
    };
    SongWatcher watcher { *this };

    void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override;
};

//==============================================================================
/** A beat track is a MIDI-type track marked beat="1": a hidden pattern player, then one Sampler per row (row k on MIDI
    channel k + 1), then any effects. */
bool isBeatTrack (te::Track&);

/** Appends "Beat N" (lowest unused N) with 4 empty rows, Pattern 1 and one 4-bar pattern clip at bar 1, on the first
    MIDI input, armed. Joins the caller's undo step. */
te::AudioTrack* addBeatTrack (te::Edit&);

/** Beat tracks stay armed so the keys play them, except while recording: they don't record in this milestone. */
void setBeatTracksArmed (te::Edit&, bool armed);

PatternPlayerPlugin* playerOf (te::Track&);

/** The rows: the track's Samplers, in chain order. */
juce::Array<SamplerPlugin*> rowsOf (te::Track&);
/** A row's name wherever it's shown (the Beat view, the Notes panel): its sample's name, "Empty",
    or what's wrong with a missing sample. */
juce::String rowName (SamplerPlugin&);
/** A row's note outside the Beat view (a MIDI file, and later pads): the first row is 36 (C2), then one semitone a row,
    the note most drum pads and drum racks start from. */
constexpr int firstRowNote = 36;
constexpr int rowNote (int row) { return firstRowNote + row; }
constexpr int maxRows = 16;

/** Adds an empty row after the last one (nullptr at 16 rows). Each edit below joins the caller's undo step. */
SamplerPlugin* addRow (te::Track&);
void removeRow (SamplerPlugin&);

/** Audio files dropped on a beat track: onto a row, the first replaces its sample and the rest become new rows below
    it; with no row, one new row per file at the end. Stops at 16 rows. Returns the first problem in plain words, or
    empty. */
juce::String dropSamples (te::Track&, const juce::Array<juce::File>&, SamplerPlugin* onto);
void moveRow (SamplerPlugin&, int delta);

/** The row the keys play and the Beat view highlights (not undoable: it's a view setting). */
int selectedRow (te::Track&);
void setSelectedRow (te::Track&, int);

//==============================================================================
/** Patterns live in the player's state as PATTERN children, each with a ROW per row that has steps, keyed by the
    Sampler's item ID. A missing ROW means all steps off. */
constexpr int patternSteps = 16;
constexpr double stepBeats = 0.25;   // a 16th note

juce::ValueTree findPattern (te::Track&, int id);
juce::Array<juce::ValueTree> patternsOf (te::Track&);

/** The pattern the Beat view shows (the first one unless another was picked; not undoable, it's a view setting). */
juce::ValueTree currentPattern (te::Track&);
void setCurrentPattern (te::Track&, int id);

/** Adds the next "Pattern N", empty or a copy of `copyOf`'s steps and swing, and returns its id. Each edit below joins
    the caller's undo step. */
int addPattern (te::Track&, const juce::ValueTree& copyOf = {});
juce::String patternName (const juce::ValueTree& pattern);
int patternId (const juce::ValueTree& pattern);
void renamePattern (te::Track&, int id, const juce::String&);

/** How many pattern clips on the track play pattern `id`. */
int clipsUsing (te::Track&, int id);

/** Deletes a pattern no clip uses (never the last one). False if it can't. */
bool deletePattern (te::Track&, int id);

enum class StepValue { velocity, pitch, chance };
struct StepValueRange { int min, max, defaultValue; };
StepValueRange rangeOf (StepValue);

bool isStepOn (const juce::ValueTree& pattern, SamplerPlugin&, int step);
void setStepOn (juce::ValueTree pattern, SamplerPlugin&, int step, bool on, juce::UndoManager*);
int getStepValue (const juce::ValueTree& pattern, SamplerPlugin&, StepValue, int step);
void setStepValue (juce::ValueTree pattern, SamplerPlugin&, StepValue, int step, int value, juce::UndoManager*);

/** Swing, 0-100%: delays every second step, up to a triplet feel at 100%. */
float getSwing (const juce::ValueTree& pattern);
void setSwing (juce::ValueTree pattern, float percent, juce::UndoManager*);

//==============================================================================
/** Pattern clips are MidiClips with no notes and pattern="<id>" and chanceSeed properties. */
bool isPatternClip (te::Clip&);
int patternIdOf (te::Clip&);
te::MidiClip* addPatternClip (te::AudioTrack&, int patternId, te::TimeRange);

/** Where a new pattern clip placed at `time` goes: from the start of that bar, one pattern long. */
te::TimeRange patternClipRangeAt (te::Edit&, te::TimePosition time);

/** Points a pattern clip at another pattern. (The arrangement shows a pattern clip's pattern name, not its own.) */
void setClipPattern (te::Clip&, int patternId);

/** Gives a pattern clip its own copy of its pattern, so editing one doesn't change the others. */
void makeUnique (te::Clip&);

/** Picks a new seed: the clip's chance steps roll differently (one undo step joins the caller's). */
void newChanceRoll (te::Clip&);

/** The step under `time` in a pattern clip, or -1 if `time` is outside it. */
int stepAt (te::Clip&, te::TimePosition time);

/** Every note the track's pattern clips play, sorted by time (the player's schedule). */
Schedule buildSchedule (te::Track&);
} // namespace wwd
