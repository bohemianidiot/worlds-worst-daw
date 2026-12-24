#pragma once

#include "AudioEngine.h"

namespace wwd
{
/** The clip-launch grid (docs/systems/session.md): each track has a cell per scene, a cell holds one clip, and a track
    plays its cells or its arrangement, never both. Tracktion keeps the cells and times the launches; this is what the
    grid does with them. No UI here. Message thread only. Edits join the caller's undo step; launching isn't an edit. */

/** Whether a track has cells: audio, MIDI and beat tracks. */
bool hasCells (te::Track&);
/** Whether a clip is in a cell rather than on its track's timeline. */
bool isCell (te::Clip&);

/** Readies a song just opened: its scenes and cells are there before anything can be undone, and every track plays its
    arrangement (the song may have been saved mid-jam). */
void openSession (te::Edit&);

//==============================================================================
/** How many scenes the song has. The grid may show more empty ones; they're made when something is put in them. */
int numScenes (te::Edit&);
void ensureScenes (te::Edit&, int count);
juce::String sceneName (te::Edit&, int scene);   // empty: it hasn't one
juce::String sceneTitle (te::Edit&, int scene);  // its name, or "Scene 3"
void setSceneName (te::Edit&, int scene, const juce::String&);
/** A scene's colour, an index into the theme's track colours; -1: none. */
int sceneColour (te::Edit&, int scene);
void setSceneColour (te::Edit&, int scene, int index);
void insertScene (te::Edit&, int scene);
/** Copies a scene, its clips too, to right after it. */
void duplicateScene (te::Edit&, int scene);
void deleteScene (te::Edit&, int scene);

//==============================================================================
/** The clip in a cell, or nullptr. */
te::Clip* cellClip (te::AudioTrack&, int scene);
/** Where a clip in a cell is, or -1. */
int sceneOf (te::Clip&);
/** A new empty clip in a cell, one bar long and looping; nullptr on an audio track. */
te::MidiClip* addCell (te::AudioTrack&, int scene);
/** Copies a clip, from the timeline or another cell of this song, into a cell, replacing what's there; nullptr if the
    track doesn't take it. A MIDI clip loops there. */
te::Clip* copyToCell (te::Clip&, te::AudioTrack&, int scene);
/** Moves (or copies) cells' clips to other cells, one place each, replacing what's there. One can land where another came
    from. */
struct CellPlace { te::AudioTrack* track = nullptr; int scene = 0; };
juce::Array<te::Clip*> moveCells (const juce::Array<te::Clip*>&, const std::vector<CellPlace>&, bool copy);
/** Copies a cell's clip onto a track's timeline, replacing what it covers; nullptr if the track doesn't take it. */
te::Clip* copyToTimeline (te::Clip& cell, te::AudioTrack&, te::TimePosition);

/** Moves clips from the timeline into cells of the tracks they're on, each track's one below the other from `scene`, and
    returns them. How anything the timeline can take (sounds, MIDI files, a paste, a clip from another song) gets into the
    grid: put it at spareTime(), where nothing is replaced, then move it here. */
juce::Array<te::Clip*> moveIntoCells (const juce::Array<te::Clip*>&, int scene, const std::vector<int>& scenes = {});
te::TimePosition spareTime (te::Edit&);
/** Sounds on an audio track, MIDI files on a MIDI or beat track (a file's other parts on new tracks), one below the
    other from `scene`. `problem` is set to the first one, in plain words. */
juce::Array<te::Clip*> filesToCells (te::AudioTrack&, int scene, const juce::Array<juce::File>&, juce::String& problem);

//==============================================================================
/** What pressing a cell's button does: starts it; plays it while held; or starts and stops it in turn. */
enum class LaunchMode { trigger, gate, toggle };
/** What a launch can wait for, for the whole grid or one cell. */
struct LaunchChoice { te::LaunchQType type; const char* name; };
inline constexpr LaunchChoice launchChoices[] {
    { te::LaunchQType::none, "None" }, { te::LaunchQType::sixteenth, "1/16" }, { te::LaunchQType::eighth, "1/8" },
    { te::LaunchQType::quarter, "1/4" }, { te::LaunchQType::half, "1/2" }, { te::LaunchQType::bar, "1 bar" },
    { te::LaunchQType::twoBars, "2 bars" }, { te::LaunchQType::fourBars, "4 bars" }, { te::LaunchQType::eightBars, "8 bars" }
};
int launchChoiceOf (te::LaunchQType);   // -1: one the grid doesn't offer
/** What one cell waits for: one of launchChoices, or -1 for what the whole grid waits for. */
int launchAt (te::Clip&);
void setLaunchAt (te::Clip&, int choice);
LaunchMode launchMode (te::Clip&);
void setLaunchMode (te::Clip&, LaunchMode);
/** Legato: launched, it goes on from where the track's playing cell had got to, not from its top. */
bool isLegato (te::Clip&);
void setLegato (te::Clip&, bool);

enum class CellState { stopped, waiting, playing, stopping };
CellState cellState (te::Clip&);
/** How far round its loop (or through itself) a playing cell is, 0-1. */
double cellProgress (te::Clip&);
/** Where the playhead is for an editor showing a clip, on the clip's own stretch of the timeline: the song's playhead,
    or for a cell where it's playing; nothing while it isn't. */
std::optional<te::BeatPosition> playheadIn (te::Clip&);

/** Where a launch lands on the beat count that never goes back. Always a place, never Tracktion's "at once": its
    playback reads the place of a queued launch without checking there is one. */
struct LaunchPoint
{
    te::MonotonicBeat beat;
    te::BeatDuration wait;
    te::BeatPosition place;   // the song's beat there
    bool close = false;       // too soon to be sure playback hasn't passed it already
};
/** The next one as the whole grid has it, at least `ahead` seconds from now. The song has to be playing. `newBar`: after a
    song that's just been started from a bar, so at the next bar at the soonest. */
LaunchPoint nextLaunchPoint (te::Edit&, double ahead = 0.0, bool newBar = false);
/** Starts a stopped song from the start of the bar the playhead is in; false: it was playing. */
bool playFromBar (te::Edit&);

/** A cell's button going down and coming up, as its launch mode has it. */
void pressCell (te::Clip&);
void releaseCell (te::Clip&);
/** Starts a cell at the next launch point, its track's other cell stopping there; starts the song if it's stopped. */
void launchCell (te::Clip&);
/** The same at a place on the beat count that never goes back, for what knows it ahead of time. */
bool launchCellAt (te::Clip&, double count);
void stopCellsAt (te::AudioTrack&, double count);
/** Starts a cell as if it had been launched at `count`, which may be past: it comes in where it would have got to. */
void joinCell (te::Clip&, double count);
/** Starts a scene's clips; tracks with none there stop. `group`: only the tracks in it. */
void launchScene (te::Edit&, int scene, te::AudioTrack* group = nullptr);
/** Stops a track's cells at the next launch point. It stays silent until something is launched or it goes back. */
void stopCells (te::AudioTrack&);
void stopAllCells (te::Edit&);

/** Whether a track is playing its cells instead of its arrangement. */
bool playsCells (te::AudioTrack&);
bool anyPlaysCells (te::Edit&);
/** Stops its cells and plays its arrangement again, at once. */
void backToArrangement (te::AudioTrack&);
void backToArrangement (te::Edit&);

//==============================================================================
/** Records a jam: what cells play is written to the arrangement as clips, where they sounded. All in the beat count that
    never goes back, so a jump of the playhead or a loop meanwhile is written as heard: `places` says where the song was. */
class JamRecorder
{
public:
    explicit JamRecorder (te::Edit& e) : edit (e) {}

    /** From here, or from where playing began. */
    void start (bool fromPlay);
    bool isRecording() const { return recording; }
    /** Sees what has started and stopped since the last look. Call it often while recording (a cell that both starts and
        stops between two looks is still found). */
    void look();
    /** Ends the jam: the tracks go back to the arrangement. Then writes it, as one undo step: each track's part from its first launch on, until it went back to
        its arrangement, is replaced by what its cells played. Returns the clips made. While a take is being recorded it's only ended, and
        owed: written by the next call after the take has landed, so the take stays one undo step (DRAFT). */
    juce::Array<te::Clip*> finish();
    bool isOwed() const { return ! recording && ! held.empty(); }

    /** Given the jam so far to keep on disk (recovery.md): every second from its first launch, and when it's owed; then
        an invalid tree once its clips are written. */
    std::function<void (const juce::ValueTree&)> onKeep;
    /** Writes a jam that was kept, but never written because the app was cut off. Returns the clips made. */
    static juce::Array<te::Clip*> recover (te::Edit&, const juce::ValueTree& kept);
    /** The tracks a kept jam has cells of. */
    static juce::StringArray tracksIn (const juce::ValueTree& kept);

private:
    /** One go of one cell. `origin`: a beat of the song its rounds begin on. */
    struct Run
    {
        te::EditItemID track, clip;
        juce::ValueTree state;   // the clip as it was launched, in case it's changed or deleted since
        double origin = 0.0, start = 0.0, end = 0.0;
    };
    /** A stretch a track gave to its cells; open while it still does. */
    struct Held { te::EditItemID track; double start = 0.0; std::optional<double> end; };
    te::Edit& edit;
    bool recording = false;
    double from = 0.0, now = 0.0;
    std::vector<Run> runs;
    std::vector<Held> held;
    std::vector<std::pair<double, double>> places;   // from this count on, the song's beat is this much ahead of it
    std::map<te::EditItemID, std::optional<te::BeatRange>> lastSeen;   // each cell's last finished go, as already known
    juce::uint32 keptAt = 0;

    void seePlace();
    void keep();
    juce::ValueTree toState() const;
    void saw (te::AudioTrack&, te::Clip&, double origin, double start, double end);
    te::Clip* write (te::AudioTrack&, const Run&, double start, double end);
};
} // namespace wwd
