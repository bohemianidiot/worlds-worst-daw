#pragma once

#include "AudioEngine.h"
#include "TakeJournal.h"
#include "Devices.h"

namespace wwd
{
class AudibilityWatcher;
class BeatPropertyWatcher;
class AutomationPasses;
class RemovedDevices;
class CellFollower;
class Recorder;

/** A song is a folder: <Name>/<Name>.wwdsong (Tracktion's Edit XML) plus <Name>/assets/ for recordings.
    Owns the Edit for that file. The file always exists on disk, so clip paths are stored relative to it.
    Autosave (docs/systems/export.md, 7.7): while there are unsaved changes, <Name>.wwdsong.autosave beside it is
    rewritten every minute (DRAFT), recording included; saving or closing deletes it, so one left behind means the
    app didn't close. Takes being recorded are journalled (docs/systems/recovery.md, 11.19) and come back as clips. */
class Song final : private te::TransportControl::Listener,
                   private juce::ValueTree::Listener,
                   private juce::Timer
{
public:
    static constexpr const char* extension = ".wwdsong";

    /** Opens `file`, or creates a new song there if it doesn't exist. A file that exists but can't be read is left
        untouched: a new Untitled song opens instead, and getLoadError() says why. A song with an autosave left behind
        opens from the autosave, with unsaved changes (the file itself is untouched until you save), and
        getLoadError() says so. A song with a take journal left behind gets those takes back as clips, unsaved.
        An autosave the song has been saved since, or another computer's, isn't opened: see getOtherVersion(). */
    Song (te::Engine&, const juce::File& file);

    /** An untitled song goes with its folder (the unsaved-changes prompt has already run): to the bin if it holds
        any audio, else for good. */
    ~Song();

    te::Edit& getEdit()                 { return *edit; }
    ControlLearn& getControlLearn()     { return *controlLearn; }
    Recorder& getRecorder()             { return *recorder; }
    juce::File getFile() const          { return file; }
    juce::String getName() const        { return file.getFileNameWithoutExtension(); }
    juce::File getAssetsFolder() const  { return file.getSiblingFile ("assets"); }
    bool hasUnsavedChanges() const;
    juce::String getLoadError() const   { return loadError; }

    /** Unsaved work found beside the song as it opened, which the song as saved doesn't go on from: an autosave from
        before a later save (put aside as a copy), or one another computer wrote (left where it is: it may be open there).
        None: no file. */
    juce::File getOtherVersion() const  { return otherVersion; }

    /** With the song closed: opening it next gives `other` (getOtherVersion()), unsaved; the song as saved is kept as a
        copy beside it. False, with both as they were, if it couldn't. */
    static bool openInstead (const juce::File& song, const juce::File& other);
    /** Puts the unsaved work beside `song` as a song of its own, "Name (unsaved ...)": what it's called, or {} if it couldn't be moved. */
    static juce::File setAside (const juce::File& song);

    /** The song has gone on as a copy beside itself, because it's open somewhere else too, or can't be autosaved: the message says so. */
    std::function<void (const juce::String&)> onNotice;

    /** Where songs without a name yet live, in the app's own folder: nothing reaches your songs until you save. */
    static juce::File untitledFolder (te::Engine&);

    /** Not named yet: the first save is a saveAs. */
    bool isUntitled() const             { return file.isAChildOf (untitledFolder (engine)); }

    /** If the file was saved by someone else since it was opened (another computer), or is open in another copy of the
        app, theirs stays and this song goes on as a copy beside it: getFile() is then the copy. */
    bool save();

    /** Writes the autosave now if there are unsaved changes (the timer does this every minute). False if there are
        changes it couldn't write: the disk is full, or an export is rendering. */
    bool autosave();

    /** The first of these songs that's still there and isn't open in another copy of the app; none: no file. */
    static juce::File firstFree (const juce::StringArray& songs);

    /** A song in `folder` (one level of song folders down) with an autosave, a take journal or a jam left behind, the newest;
        {} if none. A song open in another copy of the app isn't one. */
    static juce::File findUnfinished (const juce::File& folder);
    /** The same, wherever these songs are: ones kept outside the usual folder. */
    static juce::File findUnfinished (const juce::StringArray& recentSongs);

    /** Saves the song as `<parent>/<name>/<name>.wwdsong` with a copy of its assets/, and it carries on from there: the
        same open song, its undo steps too. The file it came from stays as last saved. False, with nothing changed, if
        it couldn't. Not while recording: a take's file is where it started. */
    bool saveAs (const juce::File& newFile);

    /** At launch: clears what's left of untitled songs. Ones since saved under a name go, and ones that held nothing;
        ones closed unsaved with audio in them go to the bin. Not one with an autosave, or open anywhere. */
    static void tidyUntitled (te::Engine&);

    /** A view borrows the transport's loop (the Beat view loops the beat clip it edits): the song's own loop is put
        aside (and the loop turned on) the first time, and the loop is set to `range`. Every save writes the song's own
        loop, so a borrowed one never reaches the file. returnLoop() puts the song's own back. A range set meanwhile
        is the song's own from then on: it's left alone, and nothing borrows the loop until it's been returned. */
    void borrowLoop (te::TimeRange range);
    void returnLoop();
    /** While a jam is recorded: the loop is off, and views can't borrow it. Not while recording a take. */
    void holdLoopOff (bool);

    /** A jam being recorded, as JamRecorder::onKeep gives it: kept in <Name>.wwdsong.jam beside the song, so it comes back
        as clips after a crash (recovery.md). An invalid one: its clips are in the song, so it's autosaved and the file goes. */
    void keepJam (const juce::ValueTree&);

    /** A new, unused song file: <folder>/Untitled/Untitled.wwdsong, then "Untitled 2", ... */
    static juce::File nextUntitled (const juce::File& folder);

    /** Where your songs are: Documents\WorldsWorstDAW, or for a run with settings of its own (`--settings`) the folder
        it was given, so it never finds, recovers or lists one of yours. */
    static juce::File defaultFolder();
    static void setDefaultFolder (const juce::File&);

private:
    te::Engine& engine;
    juce::File file;
    TakeJournal journal;
    bool openElsewhere = false; // another copy of the app, or another computer, has it open: its autosave and journal are not ours
    juce::String saveMark;      // which save of the file this goes on from
    bool olderFormat = false;   // the file was last saved by an older version of the app: kept as it was at the first save
    juce::File otherVersion;
    bool neverSaved = false;    // a copy made only to be safe: it goes if you close without saving
    std::unique_ptr<te::Edit> edit;
    std::unique_ptr<AudibilityWatcher> audibility;   // after the edit: it listens to it
    std::unique_ptr<BeatPropertyWatcher> beatProperties;   // so does this
    std::unique_ptr<RemovedDevices> removedDevices;        // and this
    std::unique_ptr<AutomationPasses> passes;              // and this (automation.md: a pass is its own undo step)
    std::unique_ptr<CellFollower> follower;                // what cells do once they've played (session.md)
    std::unique_ptr<Recorder> recorder;                    // takes, punch and adding (takes.md)
    std::unique_ptr<ControlLearn> controlLearn;            // touching a control to automate, pin or map it
    juce::String loadError;
    bool recovered = false;    // opened from an autosave left behind
    bool autosaveFails = false;   // said once, until one works
    juce::String lastAutosave; // what the autosave holds, so an unchanged song isn't rewritten every minute
    std::unique_ptr<juce::InterProcessLock> openLock;   // held while open: its autosave isn't a crash's

    juce::StringArray jamTracks;   // the kept jam's, already on disk
    bool jamKept = false;          // its file is ours
    bool jamEnded = false;         // its clips are in the song: its file goes once they're on disk
    std::map<te::EditItemID, juce::File> recordingTo;   // the file each track's or cell's latest take went to
    juce::Array<te::EditItemID> landed;   // so are these takes' (their tracks or cells): so do their journal entries
    void onDisk();                 // the song was just written, whole: what it now holds needs no other copy

    /** What a crash leaves beside `song`, any of which means it has something to bring back. */
    static juce::Array<juce::File> crashFiles (const juce::File& song);
    juce::File autosaveFile() const { return file.getSiblingFile (file.getFileName() + ".autosave"); }
    juce::File jamFile() const      { return file.getSiblingFile (file.getFileName() + ".jam"); }
    /** Every song in a song's folder: the one of its name and any copies beside it, also one of which only the crash files are left. */
    static juce::Array<juce::File> songsIn (const juce::File& folder);
    static juce::File newestUnfinished (const juce::Array<juce::File>& songFolders);
    static void deleteCrashFiles (const juce::File& song);
    void timerCallback() override { autosave(); }

    struct Loop { te::BeatRange beats; bool on; };   // in beats: a tempo change while it's aside leaves it on its bars
    std::optional<Loop> ownLoop;   // the song's own loop while a view borrows the transport's
    bool loopHeldOff = false;
    bool loopFollows = false;      // from a hold until the loop is the song's again: turned on or off, that's the song's loop
    bool loopOwed = false;         // to be returned once the recording ends: changing the loop would end it
    struct { te::TimeRange time; te::BeatRange beats; } lent;   // what the view borrowing it asked for
    bool loopStays = false;        // set by hand while borrowed: not borrowed again till it's returned
    te::TimeRange ownLoopRange() const;   // where its bars are now; only while borrowed
    void putLoopAside();
    void putLoopBack();
    bool loopSetMeanwhile() const;
    void keepLoopSetMeanwhile();

    /** The song as a save writes it: asks every device for its settings, outside undo. */
    juce::String collect (const juce::String& mark, bool forAutosave = false);

    bool goOnAsCopy();
    bool isElsewhere();
    bool keepApart();             // before anything is written beside a song that's open elsewhere
    bool changedOnDisk() const;   // someone else saved it since

    /** Writes the song's own loop into a copy of its state that's about to be saved, if a view has it borrowed. */
    void putOwnLoop (juce::ValueTree) const;

    void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override;   // the transport's
    void recordingAboutToStart (te::InputDeviceInstance&, te::EditItemID) override;
    void recordingAboutToStop (te::InputDeviceInstance&, te::EditItemID) override;
    void recordingStopped (te::SyncPoint, bool) override;
    void recordingFinished (te::InputDeviceInstance&, te::EditItemID, const juce::ReferenceCountedArray<te::Clip>&) override;
    void returnOwedLoop();
    /** The notes of a take into a cell so far, in the journal; none yet: the take is about to begin, so the cell is put
        on disk; an invalid tree: they're in the song. */
    void keepNotes (te::EditItemID slot, const juce::ValueTree&);

    JUCE_DECLARE_WEAK_REFERENCEABLE (Song)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Song)
};

/** A song read from `file` (its state) as a copy to take things from (SongParts.h): brought up to date as opening it
    would, but never played or saved, its plugins not loaded. Null if the state isn't a song's. */
std::unique_ptr<te::Edit> openForCopying (te::Engine&, const juce::ValueTree& state, const juce::File& file);

/** Undo and redo for the whole song. Tracktion restores a parameter's saved value on undo but not the value it plays;
    during these, each parameter whose saved value changes plays it at once (docs/systems/devices.md, "Undo restores
    what a parameter plays"). Known gap: a parameter whose first-ever move didn't come through a ParameterGesture (a
    MIDI-mapped controller) has no saved value to go back to, so undoing that move leaves it where it is. */
void undo (te::Edit&);
void redo (te::Edit&);

/** Removes whatever other clips on the same track lie under `clip` (splitting or trimming them), so the newest
    take or the clip just dropped is the one you hear. */
void overwriteUnder (te::Clip&);

/** Whether sounds can be dropped on a track in the arrangement: an audio track, not a MIDI, beat or bus track (DRAFT). */
bool takesSounds (te::AudioTrack&);

/** Sounds dropped on the arrangement (see docs/systems/browser.md): each file is copied into the song (importSample)
    and placed as an audio clip at its own speed (following the tempo if it states its own, time-and-pitch.md), end to end from `start`, replacing what it covers. With no track, a
    new audio track named after the first sound is added at the end. Joins the caller's undo step. Returns the first
    problem in plain words, or empty. */
juce::String dropAudioClips (te::Edit&, te::AudioTrack* track, te::TimePosition start, const juce::Array<juce::File>&);

/** The sample rate to offer the interface for these sounds: the first one's that isn't `current` and that the interface has;
    0 if there's none. */
double rateToOffer (te::Engine&, const juce::Array<juce::File>&, const juce::Array<double>& available, double current);

/** Where a clip's start can go when trimmed (seconds): not before its audio begins (or 0), and leaving at least
    `minLength`. `from` is the clip's position when the drag began. */
double trimmedStart (double proposed, const te::ClipPosition& from, double minLength);

/** Where a clip's end can go when trimmed: not past the end of its audio (`sourceLength` seconds), leaving at least
    `minLength`. */
double trimmedEnd (double proposed, const te::ClipPosition& from, double sourceLength, double minLength);

/** The song settings for a new song: 120 BPM, 4/4, metronome on at 70%. */
void applySongDefaults (te::Edit&);

/** Appends an audio track on the first mono input no other track uses (or none). */
te::AudioTrack* addAudioTrack (te::Edit&);

/** What a track is (docs/systems/arrangement.md, 7.1), stored on the track as our property `kind`, never guessed from
    its devices. A track without one (the master) reads as audio. */
enum class TrackKind { audio, midi, beat, bus };
TrackKind kindOf (te::Track&);
void setKind (te::Track&, TrackKind);

/** Songs from before 7.1: bus="1" and beat="1" become kinds, a track with an instrument is MIDI, the rest audio. */
void ensureTrackKinds (te::Edit&);

/** MIDI and beat tracks: they take MIDI inputs and play from the keys. */
bool playsMidi (te::Track&);

/** Appends a MIDI track named "MIDI N", on the first MIDI input, armed, with `instrument` on it (or none). */
te::AudioTrack* addMidiTrack (te::Edit&, te::Plugin::Ptr instrument);

/** Replaces the track's instruments with `instrument`, first in its chain, and returns it. Joins the caller's undo step. */
te::Plugin* setInstrument (te::Track&, te::Plugin::Ptr instrument);

/** Puts the track on the first MIDI input, armed, so the keys play it straight away (DRAFT). */
void connectKeys (te::AudioTrack&);

/** The track's input choices: index 0 is "No input", then each input that suits the track. Choosing a MIDI input
    arms the track, so the keys play it. */
juce::StringArray inputNames (te::AudioTrack&);
int getTrackInput (te::AudioTrack&);
void setTrackInput (te::AudioTrack&, int index);

bool isArmed (te::AudioTrack&);
/** It has an input to record and isn't frozen. */
bool canArm (te::AudioTrack&);
/** A frozen track can't be armed: a take would land on top of its file, with its devices off. */
void setArmed (te::AudioTrack&, bool);
/** A take is being recorded on it. Until it ends the track can't go, nor its input change: Tracktion would delete the take. */
bool isRecordingOn (te::AudioTrack&);

/** A click on a track's arm button (docs/systems/arrangement.md, 8.0): arms this track alone, disarming the others,
    or disarms it if it was the only one armed; `adding` (Ctrl-click, right-click > Arm) toggles it and leaves the rest
    alone. Beat tracks too (9.0b: they're MIDI tracks). Ignored while recording. */
void clickArm (te::AudioTrack&, bool adding);
/** Arms `track` and disarms the others (a new MIDI or beat track, or a MIDI input picked); during a take it only joins. */
void armAlone (te::AudioTrack&);

/** The rule behind clickArm, on each track's armed flag: what's armed after `clicked` is. */
std::vector<bool> armedAfterClick (std::vector<bool> armed, size_t clicked, bool adding);

bool isMonitoring (te::AudioTrack&);
void setMonitoring (te::AudioTrack&, bool);

/** The level of the audio input an armed track records from while it isn't monitored (so its own meter would show
    nothing); nullptr otherwise. Lets the strip meter show the input before recording. */
te::LevelMeasurer* unmonitoredInputLevel (te::AudioTrack&);
} // namespace wwd
