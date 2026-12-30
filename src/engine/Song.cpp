#include "Song.h"
#include "AppSettings.h"
#include "Bounce.h"
#include "ClipTime.h"
#include "Session.h"
#include "Modulation.h"
#include "Racks.h"
#include "RowChannels.h"
#include "Recorder.h"
#include "FollowActions.h"
#include "Groove.h"
#include "Timeline.h"
#include "Automation.h"
#include "Controllers.h"
#include "Devices.h"
#include "Editing.h"
#include "Mixer.h"
#include "Beat.h"
#include "Sampler.h"
#include "WholeFile.h"

namespace wwd
{
namespace
{
constexpr int newSongTracks = 2;   // DRAFT

bool isMidi (te::InputDeviceInstance& input)
{
    const auto& device = input.getInputDevice();
    // The computer keyboard is a virtual input; Tracktion's own "All MIDI Ins" is another, which the app doesn't offer.
    return device.getDeviceType() == te::InputDevice::physicalMidiDevice
        || (device.getDeviceType() == te::InputDevice::virtualMidiDevice && device.getName() == computerKeyboardName);
}

/** The inputs a track can record from: audio inputs, then MIDI inputs. */
std::vector<te::InputDeviceInstance*> trackInputs (te::Edit& edit)
{
    std::vector<te::InputDeviceInstance*> audio, midi;
    for (auto* instance : edit.getAllInputDevices())
    {
        if (instance->getInputDevice().getDeviceType() == te::InputDevice::waveDevice)
            audio.push_back (instance);
        else if (isMidi (*instance))
            midi.push_back (instance);
    }
    // Real controllers first, so a new track picks one before the computer keyboard.
    std::stable_partition (midi.begin(), midi.end(), [] (auto* i) { return i->getInputDevice().getDeviceType() == te::InputDevice::physicalMidiDevice; });
    audio.insert (audio.end(), midi.begin(), midi.end());
    return audio;
}

/** The inputs that suit this track: MIDI inputs for a MIDI track, audio inputs otherwise. */
std::vector<te::InputDeviceInstance*> inputsFor (te::AudioTrack& track)
{
    auto inputs = trackInputs (track.edit);
    std::erase_if (inputs, [midi = playsMidi (track)] (auto* input) { return isMidi (*input) != midi; });
    return inputs;
}

te::InputDeviceInstance* inputOf (te::AudioTrack& track)
{
    for (auto* instance : trackInputs (track.edit))
        if (te::isOnTargetTrack (*instance, track, 0))
            return instance;
    return nullptr;
}

/** Puts the track on the first audio input no track uses, if any. */
void assignFreeInput (te::AudioTrack& track)
{
    for (auto* input : trackInputs (track.edit))
    {
        if (! isMidi (*input) && input->getTargets().isEmpty())
        {
            [[maybe_unused]] auto result = input->setTarget (track.itemID, false, &track.edit.getUndoManager(), 0);
            return;
        }
    }
}

/** What a song file holds that is specific to one machine (11.20), removed or made portable. A hosted plugin is saved by its bundle's file name ("Vital.vst3"), not the folder this machine keeps it in (11.20,
    docs/systems/portability.md): the folder is machine-specific, and the other OS finds the plugin by name and format.
    An AU's identifier ("AudioUnit:...") holds no folder and stays. Tracktion holds the machine-specific forms while
    the song is open, so this runs on every write and on every read (a song written before 11.20 has them). */
void makeStatePortable (juce::ValueTree state)
{
    // Clip and sample paths are relative to the song and use "/": Windows writes "\\", which the Mac can't resolve.
    // The login name of whoever saved it is machine-specific too (and noise in a diff).
    for (const auto& id : { te::IDs::source, otherWayID })
        if (state.hasProperty (id))
            state.setProperty (id, state[id].toString().replaceCharacter ('\\', '/'), nullptr);
    state.removeProperty (te::IDs::modifiedBy, nullptr);

    if (state.hasType (te::IDs::PLUGIN) && state[te::IDs::type] == te::ExternalPlugin::xmlTypeName)
    {
        const auto path = state[te::IDs::filename].toString();
        state.setProperty (te::IDs::filename, path.replaceCharacter ('\\', '/').fromLastOccurrenceOf ("/", false, false), nullptr);
    }

    for (auto child : state)
        makeStatePortable (child);
}

/** Ours, on a song file's root: which save this is, new with each. An autosave holds that of the save it goes on from, so
    one that differs from its song's was left behind by an older save, and a song file that differs from the one opened
    was saved by someone else (recovery.md "Two versions of a song"). None in songs saved before 2026-12-27. */
const juce::Identifier saveID ("wwdSave");
/** On an autosave: the computer that wrote it (a hash: a song names nobody). */
const juce::Identifier writerID ("wwdWriter");

/** Which version of the song format a file is in, raised when a song saved by this version holds what an older one would
    lose. The first save of an older song keeps the file as it was. None in songs saved before 2026-12-27. */
const juce::Identifier formatID ("wwdFormat");
constexpr int songFormat = 1;

juce::String thisComputer()
{
    static const auto id = juce::String::toHexString ((juce::SystemStats::getUniqueDeviceID() + "/" + juce::SystemStats::getLogonName()).hashCode64());
    return id;
}

/** A song file's root without what's in it; null if it can't be read. */
std::unique_ptr<juce::XmlElement> rootOf (const juce::File& song)
{
    return song.existsAsFile() ? juce::XmlDocument (song).getDocumentElement (true) : nullptr;
}

/** Whether an autosave is another computer's. */
bool isForeign (const juce::XmlElement* autosave)
{
    const auto writer = autosave != nullptr ? autosave->getStringAttribute (writerID) : juce::String();
    return writer.isNotEmpty() && writer != thisComputer();
}

/** A free name beside `song`, in its folder, so it plays the same sounds: "Name (unsaved 2026-12-27 14.05)". */
juce::File versionBeside (const juce::File& song, const juce::String& what, juce::Time when)
{
    const auto name = song.getFileNameWithoutExtension().upToFirstOccurrenceOf (" (" + what + " 2", false, false);
    return song.getSiblingFile (name + " (" + what + " " + when.formatted ("%Y-%m-%d %H.%M") + ")" + Song::extension).getNonexistentSibling (false);
}

juce::ValueTree read (te::Engine& engine, const juce::File& source) { return te::loadEditFromFile (engine, source, te::ProjectItemID()); }

/** A song's state (from its own file, or its autosave) as an Edit bound to `editFile`; null if it couldn't be read. */
std::unique_ptr<te::Edit> openEdit (te::Engine& engine, juce::ValueTree state, const juce::File& editFile, te::Edit::EditRole role = te::Edit::forEditing)
{
    if (! state.isValid())
        return nullptr;

    makeStatePortable (state);
    setAsideOldPatterns (state);   // songs made before 9.0b: their beats migrate once the song is open
    return te::Edit::createEdit ({ engine, state, te::ProjectItemID::fromProperty (state, te::IDs::projectID),
                                   role, nullptr, te::Edit::getDefaultNumUndoLevels(),
                                   [editFile] { return editFile; }, {} });
}

/** A lock held while a song is open, so another copy of the app (a second launch, a check with a temporary settings
    folder) knows the song's autosave belongs to a live song, not a crash. */
std::unique_ptr<juce::InterProcessLock> lockFor (const juce::File& file)
{
    return std::make_unique<juce::InterProcessLock> ("WorldsWorstDAW-song-" + juce::String::toHexString (file.getFullPathName().toLowerCase().hashCode64()));
}

bool isOpenElsewhere (const juce::File& file)
{
    auto lock = lockFor (file);
    return ! lock->enter (0);
}

bool holdsAudio (const juce::File& folder)
{
    return folder.getChildFile ("assets").getNumberOfChildFiles (juce::File::findFiles) > 0
           || folder.getChildFile ("assets").getNumberOfChildFiles (juce::File::findDirectories) > 0;
}

/** Marks an untitled song that was closed unsaved but holds audio. */
constexpr const char* unwanted = "unwanted";

/** An untitled song that wasn't wanted. One with audio waits for the next launch (tidyUntitled): clips copied from it
    still paste until then. */
void dropUntitled (const juce::File& folder)
{
    if (holdsAudio (folder))
        folder.getChildFile (unwanted).create();
    else
        folder.deleteRecursively();
}

/** What songs from earlier versions, and tracks Tracktion just made, need to be as this version has them. */
void bringUpToDate (te::Edit& edit)
{
    ensureTrackKinds (edit);     // songs made before 7.1, and a new song's first tracks
    ensureTrackColours (edit);   // songs made before 4.4, and a new song's first tracks
    adoptMuteAndSolo (edit);     // songs made before 9.0
    adoptOutputs (edit);         // and before 2026-12-23
    ensurePluginRoles (edit);    // songs made before 9.0, and the fader and meter Tracktion gives new tracks
    migrateBeats (edit);         // songs made before 9.0b
    migrateSwing (edit);         // songs made before 9.4b (after migrateBeats, whose clips carry swing)
    openSession (edit);          // nothing is launched yet, so every track plays its arrangement
}
} // namespace

//==============================================================================
Song::Song (te::Engine& e, const juce::File& f) : engine (e), file (f)
{
    openLock = lockFor (file);
    openElsewhere = ! openLock->enter (0);
    if (! openElsewhere)
        file.getSiblingFile (unwanted).deleteFile();   // opened again: it's wanted
    const auto recovery = autosaveFile();
    if (! openElsewhere)   // a kill in the middle of a save or an autosave leaves its temporary file behind
        for (const auto& stray : file.getParentDirectory().findChildFiles (juce::File::findFiles, false, "." + file.getFileName() + "_temp*;." + file.getFileNameWithoutExtension() + "_temp*"))
            stray.deleteFile();
    if (const auto left = openElsewhere ? nullptr : rootOf (recovery))
    {
        const auto saved = rootOf (file);
        const auto foreign = isForeign (left.get());   // open there now, or left by a crash there: its to bring back, or yours to ask for
        if (saved != nullptr && (foreign || left->getStringAttribute (saveID) != saved->getStringAttribute (saveID)))
        {
            otherVersion = foreign ? juce::File() : setAside (file);
            if (otherVersion == juce::File())   // not ours to move, or it can't be: it stays, and nothing here writes over it
            {
                openElsewhere = true;
                otherVersion = recovery;
            }
        }
    }
    if (recovery.existsAsFile() && ! openElsewhere)
    {
        // Load the autosave's content but keep the song's own file: saving writes there.
        edit = openEdit (engine, read (engine, recovery), file);
        if (edit != nullptr)
        {
            if (! file.existsAsFile())   // it never reached a full disk; recordings get relative paths from it
                recovery.copyFileTo (file);
            recovered = true;
            loadError = "Recovered unsaved changes from " + recovery.getLastModificationTime().toString (true, true, false)
                        + " (the app didn't close properly). Save to keep them.";
        }
        else if (! file.existsAsFile())   // it's all there is of the song: leave it be
        {
            loadError = "Couldn't read " + recovery.getFullPathName() + ". It's untouched; opened a new song instead.";
            file = nextUntitled (untitledFolder (engine));
        }
    }

    if (edit == nullptr && file.existsAsFile())
    {
        edit = openEdit (engine, read (engine, file), file);
        if (edit == nullptr)   // never bind an empty song to this path: saving would overwrite a recoverable file
        {
            loadError = "Couldn't read " + file.getFullPathName() + ". It's untouched; opened a new song instead.";
            file = nextUntitled (untitledFolder (engine));
        }
    }

    if (const auto root = rootOf (file))
    {
        saveMark = root->getStringAttribute (saveID);
        olderFormat = root->getIntAttribute (formatID) < songFormat;
    }
    journal = TakeJournal (file);   // the file may have changed above
    const bool isNew = edit == nullptr;
    if (isNew)
    {
        file.getParentDirectory().createDirectory();
        edit = te::createEmptyEdit (engine, file);
    }

    ensureMainChain (*edit);
    edit->playInStopEnabled = true;   // so monitoring works while stopped
    edit->getTransport().ensureContextAllocated();

    if (isNew)
    {
        applySongDefaults (*edit);
        edit->ensureNumberOfAudioTracks (newSongTracks);   // an empty Edit may already have one
        for (auto* track : te::getAudioTracks (*edit))
            assignFreeInput (*track);

        writeWhole (file, collect (saveMark = juce::Uuid().toString()));   // the file must exist so recordings get relative paths
    }

    bringUpToDate (*edit);
    audibility = std::make_unique<AudibilityWatcher> (*edit);
    removedDevices = std::make_unique<RemovedDevices> (*edit);
    beatProperties = std::make_unique<BeatPropertyWatcher> (*edit);
    controlLearn = std::make_unique<ControlLearn> (*edit);
    passes = std::make_unique<AutomationPasses> (*edit);

    if (! isNew && ! openElsewhere && journal.exists())   // a recording was cut off: its takes come back as clips
    {
        const auto takes = recoverTakes (*edit, journal);
        if (takes > 0)
        {
            edit->markAsChanged();
            for (const auto& take : journal.read())   // each goes once its clip is on disk
                landed.add (take.track);
            autosave();
            recovered = true;
            loadError = (loadError.isEmpty() ? juce::String() : loadError + " ")
                        + "Recovered " + juce::String (takes) + (takes == 1 ? " take" : " takes")
                        + " from a recording that was cut off. Save to keep " + (takes == 1 ? "it." : "them.");
        }
        else
        {
            journal.clear();
        }
    }
    if (! isNew && ! openElsewhere && jamFile().existsAsFile())   // so was a jam; after the takes, as when it ends by itself
    {
        const auto xml = juce::XmlDocument::parse (jamFile());
        const auto back = xml != nullptr && ! JamRecorder::recover (*edit, juce::ValueTree::fromXml (*xml)).isEmpty();
        recovered = recovered || back;
        loadError = (loadError.isEmpty() ? juce::String() : loadError + " ")
                    + (back ? "Recovered a jam that was cut off. Save to keep it." : "A jam was cut off, and couldn't be brought back.");
        if (back)
            edit->markAsChanged();
        jamEnded = true;
        autosave();   // the clips are on disk before the file goes
    }
    recorder = std::make_unique<Recorder> (*edit);
    recorder->getCells().onKeep = [this] (te::EditItemID slot, const juce::ValueTree& notes) { keepNotes (slot, notes); };
    follower = std::make_unique<CellFollower> (*edit);
    edit->getTransport().addListener (this);
    edit->getTransport().state.addListener (this);

    // Opening isn't a change (a recovery is: it's unsaved). The undo manager reports setup edits asynchronously, so
    // set the flag after those land.
    edit->getUndoManager().clearUndoHistory();
    juce::MessageManager::callAsync ([song = juce::WeakReference<Song> (this)]
    {
        if (song == nullptr)
            return;
        if (song->recovered)
            song->edit->markAsChanged();
        else
            song->edit->resetChangedStatus();
    });
    startTimer (60 * 1000);   // DRAFT: autosave every minute
}

Song::~Song()
{
    stopTimer();
    edit->getTransport().removeListener (this);
    edit->getTransport().state.removeListener (this);
    follower.reset();
    recorder.reset();
    edit->getTransport().stop (false, true);
    audibility.reset();
    removedDevices.reset();
    beatProperties.reset();
    controlLearn->stop();
    passes.reset();
    edit.reset();   // release the files before deleting them
    if (! isElsewhere())
        deleteCrashFiles (file);   // a clean close: the unsaved-changes prompt has already run

    const auto beside = songsIn (file.getParentDirectory());
    if (neverSaved)
        file.deleteFile();   // a copy made to be safe, and then not wanted; the folder is the other's
    else if (isUntitled() && ! openElsewhere && std::none_of (beside.begin(), beside.end(), [this] (const auto& song) { return song != file && isOpenElsewhere (song); }))
        dropUntitled (file.getParentDirectory());
    openLock.reset();
}

namespace
{
/** While an undo or redo runs, each parameter whose saved value it changes plays that value at once. Tracktion tells
    a parameter's listeners when its saved value changes (currentValueChanged, from the parameter's own tree listener,
    with the value already read); it doesn't move what the parameter plays, because outside undo that change comes
    from the parameter itself (automation, modulation) and following it would feed back. So the listener exists only
    for the length of an undo or redo. Setting the parameter writes the same saved value back, which changes nothing
    and records nothing. */
class ParametersFollowUndo final : private te::AutomatableParameter::Listener
{
public:
    explicit ParametersFollowUndo (te::Edit& edit)
    {
        keepBases (edit);   // so a control whose own setting the undo changes is seen to change
        for (auto* param : allControls (edit))
        {
            param->addListener (this);
            params.add (param);
        }
    }

    ~ParametersFollowUndo() override
    {
        for (auto& param : params)
            if (param != nullptr)
                param->removeListener (this);
    }

private:
    juce::Array<te::AutomatableParameter::Ptr> params;
    void currentValueChanged (te::AutomatableParameter& param) override  { param.updateFromAttachedValue(); }
    void curveHasChanged (te::AutomatableParameter&) override            {}
};
} // namespace

void undo (te::Edit& edit)
{
    if (isAnythingRecording (edit))   // it could take the track away with the take on it
        return;
    ParametersFollowUndo follow (edit);
    edit.getUndoManager().undo();
    restoreOutputs (edit);
    applyTempoMap (edit);   // a tempo edit undone plays the old map at once (timeline.md)
}

void redo (te::Edit& edit)
{
    if (isAnythingRecording (edit))
        return;
    ParametersFollowUndo follow (edit);
    edit.getUndoManager().redo();
    restoreOutputs (edit);
    applyTempoMap (edit);
    for (auto* track : te::getAudioTracks (edit))   // arming isn't in the undo: a freeze done again disarms again
        if (isFrozen (*track) && isArmed (*track))
            setArmed (*track, false);
}

void Song::recordingAboutToStart (te::InputDeviceInstance& input, te::EditItemID target)
{
    const auto wav = input.getRecordingFile (target);
    recordingTo[target] = wav;
    keepApart();   // before the journal: it's the other's too
    if (wav == juce::File())   // MIDI takes aren't files yet
        return;
    landed.removeAllInstancesOf (target);
    journal.add (wav, target, recorder->keeps());
    autosave();   // so the tracks the take belongs to are on disk too
}

void Song::recordingAboutToStop (te::InputDeviceInstance&, te::EditItemID target) { recorder->aboutToFinish (target); }
void Song::recordingStopped (te::SyncPoint, bool)
{
    recorder->ended();
    returnOwedLoop();
}

void Song::returnOwedLoop()
{
    if (loopOwed)
        juce::MessageManager::callAsync ([song = juce::WeakReference<Song> (this)] { if (song != nullptr && song->loopOwed) song->returnLoop(); });
}

void Song::recordingFinished (te::InputDeviceInstance&, te::EditItemID target, const juce::ReferenceCountedArray<te::Clip>& clips)
{
    recorder->finished (target, clips);
    if (clips.isEmpty())
    {
        journal.remove (target, recordingTo[target]);
    }
    else
    {
        landed.addIfNotAlreadyThere (target);
        edit->markAsChanged();   // Tracktion flags it later; the autosave below must see the clip now
        autosave();
    }
    returnOwedLoop();
}

void Song::keepNotes (te::EditItemID slot, const juce::ValueTree& notes)
{
    if (notes.isValid())
    {
        landed.removeAllInstancesOf (slot);
        if (notes.getNumChildren() > 0)
            return journal.add (notes, slot);
        edit->markAsChanged();
        autosave();
        return;
    }
    if (! journal.has (slot))
        return;
    landed.addIfNotAlreadyThere (slot);
    edit->markAsChanged();
    autosave();
}

bool Song::hasUnsavedChanges() const
{
    return edit->hasChangedSinceSaved();
}

void Song::borrowLoop (te::TimeRange range)
{
    if (loopHeldOff || isAnythingRecording (*edit))
        return;
    loopOwed = false;
    keepLoopSetMeanwhile();
    if (loopStays)
        return;
    auto& transport = edit->getTransport();
    if (! ownLoop.has_value())
    {
        putLoopAside();
        transport.looping = true;
    }
    if (transport.getLoopRange() != range)
        transport.setLoopRange (range);
    lent = { range, edit->tempoSequence.toBeats (range) };
}

void Song::putLoopAside()
{
    auto& transport = edit->getTransport();
    ownLoop = Loop { edit->tempoSequence.toBeats (transport.getLoopRange()), transport.looping.get() };
}

bool Song::loopSetMeanwhile() const
{
    if (! ownLoop.has_value() || loopHeldOff)
        return false;
    const auto now = edit->getTransport().getLoopRange();
    const auto beats = edit->tempoSequence.toBeats (now);
    const auto near = [] (double a, double b) { return std::abs (a - b) < 0.001; };
    // Its beats or its seconds: a tempo change keeps the one or the other, and neither is a loop someone set.
    return ! (near (now.getStart().inSeconds(), lent.time.getStart().inSeconds()) && near (now.getEnd().inSeconds(), lent.time.getEnd().inSeconds()))
        && ! (near (beats.getStart().inBeats(), lent.beats.getStart().inBeats()) && near (beats.getEnd().inBeats(), lent.beats.getEnd().inBeats()));
}

void Song::keepLoopSetMeanwhile()
{
    if (! loopSetMeanwhile())
        return;
    ownLoop.reset();
    loopStays = true;
}

te::TimeRange Song::ownLoopRange() const
{
    if (loopHeldOff)   // it's in the transport, only off
        return edit->getTransport().getLoopRange();
    const auto& tempo = edit->tempoSequence;
    return { tempo.toTime (ownLoop->beats.getStart()), tempo.toTime (ownLoop->beats.getEnd()) };
}

void Song::holdLoopOff (bool off)
{
    if (off == loopHeldOff)
        return;
    auto& transport = edit->getTransport();
    if (off)
    {
        if (isAnythingRecording (*edit))   // changing the loop would end it
            return;
        keepLoopSetMeanwhile();
        if (! ownLoop.has_value())
            putLoopAside();
        transport.setLoopRange (ownLoopRange());
        transport.looping = false;
        loopHeldOff = loopFollows = true;
        return;
    }
    ownLoop->beats = edit->tempoSequence.toBeats (transport.getLoopRange());   // what was set meanwhile is the song's
    lent = { transport.getLoopRange(), ownLoop->beats };   // if a take keeps it from going back now, it isn't one set by hand
    loopHeldOff = false;
    putLoopBack();
}

void Song::returnLoop()
{
    keepLoopSetMeanwhile();
    loopStays = false;   // the next view to show may borrow it again
    putLoopBack();
}

void Song::putLoopBack()
{
    if (! ownLoop.has_value() || loopHeldOff)
        return;
    if (isAnythingRecording (*edit))
    {
        loopOwed = true;
        return;
    }
    loopFollows = false;
    edit->getTransport().setLoopRange (ownLoopRange());
    edit->getTransport().looping = ownLoop->on;
    ownLoop.reset();
}

void Song::valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier& property)
{
    if (loopFollows && property == te::IDs::looping)
        ownLoop->on = edit->getTransport().looping.get();
}

void Song::putOwnLoop (juce::ValueTree state) const
{
    if (! ownLoop.has_value() || loopSetMeanwhile())
        return;
    auto transport = state.getOrCreateChildWithName (te::IDs::TRANSPORT, nullptr);
    const auto own = ownLoopRange();
    transport.setProperty (te::IDs::loopPoint1, own.getStart().inSeconds(), nullptr);
    transport.setProperty (te::IDs::loopPoint2, own.getEnd().inSeconds(), nullptr);
    transport.setProperty (te::IDs::looping, ownLoop->on, nullptr);
}

juce::String Song::collect (const juce::String& mark, bool forAutosave)
{
    keepBases (*edit);
    for (auto* plugin : te::getAllPlugins (*edit, true))
        collectState (*plugin);
    for (auto* track : te::getAllTracks (*edit))
        for (const auto& source : sourcesOf (*track))
            lastingIdOf (source);   // each has one from its first save
    for (auto* modifier : te::getAllModifiers (*edit))
        collectMovedControls (*modifier);
    for (auto* track : te::getAudioTracks (*edit))
        for (auto* clip : track->getClips())
            clip->flushStateToValueTree();
    numberOutputs (*edit);

    // Written straight from the state, not by EditFileOperations: that asks every plugin for everything again, and
    // through the undo manager, which takes Redo away. The song's own loop goes into the copy, not the transport, so
    // nothing is heard and a recording goes on.
    auto state = edit->state.createCopy();
    state.setProperty (te::IDs::appVersion, engine.getPropertyStorage().getApplicationVersion(), nullptr);
    putOwnLoop (state);
    makeStatePortable (state);
    state.setProperty (saveID, mark, nullptr);
    state.setProperty (formatID, olderFormat && forAutosave ? 0 : songFormat, nullptr);   // an autosave may be taken for the song when it comes back
    if (forAutosave)
        state.setProperty (writerID, thisComputer(), nullptr);
    else
        state.removeProperty (writerID, nullptr);
    return state.toXmlString();
}

bool Song::goOnAsCopy()
{
    const auto from = file;
    const auto own = versionBeside (from, "copy", juce::Time::getCurrentTime());
    const auto mark = juce::Uuid().toString();
    if (! writeWhole (own, collect (mark)))
        return false;
    if (! openElsewhere)
        autosaveFile().deleteFile();   // what it held is in the copy
    const auto jam = jamFile();
    file = own;
    if (std::exchange (jamEnded, false))
        jam.deleteFile();   // so are its clips
    else if (jamKept)
        jam.moveFileTo (jamFile());
    edit->editFileRetriever = [own] { return own; };   // in the same folder, so its sounds are where they were
    saveMark = mark;
    olderFormat = false;   // the file as it was stays
    lastAutosave = {};
    neverSaved = true;
    otherVersion = juce::File();
    journal.moveTo (file);   // a take still recording comes back in the copy
    openLock = lockFor (file);
    openElsewhere = ! openLock->enter (0);
    return true;
}

bool Song::isElsewhere()
{
    // Another computer's autosave can arrive in a shared folder at any time.
    openElsewhere = openElsewhere || isForeign (rootOf (autosaveFile()).get());
    return openElsewhere;
}

bool Song::keepApart()
{
    if (! isElsewhere())
        return true;
    const auto name = getName();
    if (! goOnAsCopy())
        return false;
    if (onNotice != nullptr)
        onNotice ("\"" + name + "\" is open somewhere else too, so your changes go in a copy beside it: \"" + getName() + "\"");
    return true;
}

bool Song::changedOnDisk() const
{
    if (! file.existsAsFile())
        return false;   // gone (a folder deleted, a drive away): writing it again loses nothing
    const auto root = rootOf (file);
    return root == nullptr || root->getStringAttribute (saveID) != saveMark;
}

bool Song::save()
{
    if (! keepApart() || (changedOnDisk() && ! goOnAsCopy()))
        return false;
    if (olderFormat && file.existsAsFile() && ! file.copyFileTo (versionBeside (file, "before update", file.getLastModificationTime())))
        return false;
    olderFormat = false;
    const auto mark = juce::Uuid().toString();
    if (! writeWhole (file, collect (mark)))   // a file beside it takes its place once it's whole
        return false;
    saveMark = mark;
    neverSaved = false;
    edit->resetChangedStatus();
    autosaveFile().deleteFile();
    lastAutosave = {};
    onDisk();
    return true;
}

bool Song::autosave()
{
    // Recording doesn't stop it (the take is journalled and comes back as a clip); an export rendering the song's devices does.
    if (! hasUnsavedChanges())
        return true;
    if (edit->isRendering())
        return false;

    const auto failed = [this]
    {
        if (! std::exchange (autosaveFails, true) && onNotice != nullptr)   // DRAFT wording
            onNotice ("Autosave isn't working: is the disk full? Save somewhere else, or a crash would lose your latest changes.");
        return false;
    };
    if (! keepApart())   // the autosave beside the song is the other's
        return failed();
    const auto text = collect (saveMark, true);
    if (text != lastAutosave)   // else nothing new since the last one
    {
        if (! writeWhole (autosaveFile(), text))
            return failed();
        lastAutosave = text;
    }
    autosaveFails = false;
    onDisk();
    return true;
}

void Song::onDisk()
{
    if (std::exchange (jamEnded, false))
        jamFile().deleteFile();
    for (const auto& target : std::exchange (landed, {}))
        journal.remove (target);
}

void Song::keepJam (const juce::ValueTree& jam)
{
    if (openElsewhere && ! keepApart() && jam.isValid())
        return;
    if (! jam.isValid())
    {
        jamEnded = std::exchange (jamKept, false) || jamEnded;
        jamTracks.clear();
        edit->markAsChanged();   // Tracktion flags it later; the autosave must see the clips now
        autosave();
        return;
    }
    const auto tracks = JamRecorder::tracksIn (jam);
    if (std::any_of (tracks.begin(), tracks.end(), [this] (const auto& id) { return ! jamTracks.contains (id); }))
    {
        edit->markAsChanged();
        if (autosave())   // so the tracks its cells play on are on disk too; if not, again the next time
            jamTracks = tracks;
    }
    jamKept = true;
    writeWhole (jamFile(), jam.toXmlString());
}

juce::Array<juce::File> Song::crashFiles (const juce::File& song)
{
    return { song.getSiblingFile (song.getFileName() + ".autosave"), TakeJournal::fileFor (song), song.getSiblingFile (song.getFileName() + ".jam") };
}

juce::File Song::setAside (const juce::File& song)
{
    const auto recovery = song.getSiblingFile (song.getFileName() + ".autosave");
    const auto aside = versionBeside (song, "unsaved", recovery.getLastModificationTime());
    return recovery.moveFileTo (aside) ? aside : juce::File();
}

bool Song::openInstead (const juce::File& song, const juce::File& other)
{
    const auto saved = rootOf (song);
    auto xml = juce::XmlDocument::parse (other);
    if (saved == nullptr || xml == nullptr)
        return false;
    const auto recovery = song.getSiblingFile (song.getFileName() + ".autosave");
    if (! song.copyFileTo (versionBeside (song, "saved", song.getLastModificationTime())))
        return false;
    // Now it goes on from the song as saved, and from here: opening the song brings it back like any autosave.
    xml->setAttribute (saveID, saved->getStringAttribute (saveID));
    xml->setAttribute (writerID, thisComputer());
    if (! writeWhole (recovery, xml->toString()))
        return false;
    if (other != recovery)
        other.deleteFile();
    return true;
}

void Song::deleteCrashFiles (const juce::File& song)
{
    for (const auto& left : crashFiles (song))
        left.deleteFile();
}

juce::File Song::firstFree (const juce::StringArray& songs)
{
    for (const auto& path : songs)
        if (juce::File::isAbsolutePath (path))
            if (const juce::File song (path); song.existsAsFile() && ! isOpenElsewhere (song))
                return song;
    return {};
}

juce::Array<juce::File> Song::songsIn (const juce::File& folder)
{
    juce::Array<juce::File> songs;
    for (const auto& f : folder.findChildFiles (juce::File::findFiles, false, juce::String ("*") + extension + "*"))
        songs.addIfNotAlreadyThere (folder.getChildFile (f.getFileName().upToLastOccurrenceOf (extension, true, false)));
    return songs;
}

juce::File Song::newestUnfinished (const juce::Array<juce::File>& songFolders)
{
    juce::File newest;
    juce::Time newestTime;
    for (const auto& folder : songFolders)
    {
        for (const auto& song : songsIn (folder))
        {
            juce::Time when;   // the newest thing a crash left
            for (const auto& f : crashFiles (song))
                if (f.existsAsFile())
                    when = std::max (when, f.getLastModificationTime());
            if (when <= newestTime)
                continue;
            // An autosave is enough: the song itself may never have reached a full disk. One another computer wrote is its own to find.
            const auto autosave = song.getSiblingFile (song.getFileName() + ".autosave");
            if ((song.existsAsFile() || autosave.existsAsFile()) && ! isForeign (rootOf (autosave).get()) && ! isOpenElsewhere (song))
            {
                newest = song;
                newestTime = when;
            }
        }
    }
    return newest;
}

juce::File Song::findUnfinished (const juce::File& folder) { return newestUnfinished (folder.findChildFiles (juce::File::findDirectories, false)); }

juce::File Song::findUnfinished (const juce::StringArray& recentSongs)
{
    juce::Array<juce::File> folders;
    for (const auto& path : recentSongs)
        if (juce::File::isAbsolutePath (path))
            folders.addIfNotAlreadyThere (juce::File (path).getParentDirectory());
    return newestUnfinished (folders);
}

bool Song::saveAs (const juce::File& newFile)
{
    const auto folder = newFile.getParentDirectory();
    if (folder.exists() || ! folder.createDirectory())
        return false;

    const auto from = file;
    const auto copyOnly = neverSaved;
    // Sounds are kept by their place beside the song file, so giving it a new place is all they need.
    const auto moveTo = [this] (const juce::File& place)
    {
        file = place;
        edit->editFileRetriever = [place] { return place; };
        edit->sendSourceFileUpdate();
    };

    if (getAssetsFolder().isDirectory() && ! getAssetsFolder().copyDirectoryTo (folder.getChildFile ("assets")))
    {
        folder.deleteRecursively();
        return false;
    }
    const auto wasUntitled = isUntitled(), wasElsewhere = isElsewhere(), wasOlder = olderFormat;
    openElsewhere = false;   // the new place is nobody else's
    olderFormat = false;     // the file it came from stays as it is
    moveTo (newFile);
    if (! save())
    {
        moveTo (from);
        openElsewhere = wasElsewhere;
        olderFormat = wasOlder;
        folder.deleteRecursively();
        return false;
    }

    if (! wasElsewhere)
    {
        deleteCrashFiles (from);   // a jam still going is kept beside the new file within a second
        if (wasUntitled || copyOnly)
            from.deleteFile();   // what's left of it goes once nothing plays from it (tidyUntitled)
    }
    journal = TakeJournal (file);
    openLock = lockFor (file);
    openElsewhere = ! openLock->enter (0);
    otherVersion = juce::File();
    return true;
}

juce::File Song::untitledFolder (te::Engine& engine)
{
    return engine.getPropertyStorage().getAppPrefsFolder().getChildFile ("Untitled songs");
}

void Song::tidyUntitled (te::Engine& engine)
{
    for (const auto& dir : untitledFolder (engine).findChildFiles (juce::File::findDirectories, false))
    {
        const auto song = dir.getChildFile (dir.getFileName() + extension);
        const auto named = ! song.existsAsFile();   // it was saved under a name, and its audio went along
        auto leftBehind = false, open = isOpenElsewhere (song);
        for (const auto& each : songsIn (dir))   // a copy beside it counts too
        {
            for (const auto& f : crashFiles (each))
                leftBehind = leftBehind || f.existsAsFile();
            open = open || isOpenElsewhere (each);
        }
        if (open)
            continue;
        if (dir.getChildFile (unwanted).existsAsFile() && ! leftBehind)
            dir.moveToTrash();   // it may hold a take that can't be played again: if the bin won't have it, it stays
        else if (! leftBehind && (named || ! holdsAudio (dir)))
            dir.deleteRecursively();
    }
}

juce::File Song::nextUntitled (const juce::File& folder)
{
    auto dir = folder.getChildFile ("Untitled");
    for (int n = 2; dir.exists(); ++n)
        dir = folder.getChildFile ("Untitled " + juce::String (n));
    return dir.getChildFile (dir.getFileName() + extension);
}

std::unique_ptr<te::Edit> openForCopying (te::Engine& engine, const juce::ValueTree& state, const juce::File& file)
{
    auto edit = state.isValid() ? openEdit (engine, state.createCopy(), file, te::Edit::forExamining) : nullptr;
    if (edit != nullptr)
        bringUpToDate (*edit);
    return edit;
}

static juce::File ownFolder;   // set once, as the app starts

void Song::setDefaultFolder (const juce::File& folder) { ownFolder = folder; }

juce::File Song::defaultFolder()
{
    return ownFolder != juce::File() ? ownFolder : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("WorldsWorstDAW");
}

//==============================================================================
void overwriteUnder (te::Clip& clip)
{
    auto* owner = clip.getParent();
    if (owner == nullptr)
        return;

    const auto range = clip.getEditTimeRange();
    juce::Array<te::Clip*> under;
    // Two clips in a crossfade overlap on purpose at one edge (editing.md, 7.4): leave that overlap alone. One inside
    // the other is never a crossfade.
    const auto crossfades = [&clip, range] (te::Clip& other)
    {
        auto* a = dynamic_cast<te::AudioClipBase*> (&clip);
        auto* b = dynamic_cast<te::AudioClipBase*> (&other);
        const auto otherRange = other.getEditTimeRange();
        return a != nullptr && b != nullptr && a->getAutoCrossfade() && b->getAutoCrossfade()
            && ! range.contains (otherRange) && ! otherRange.contains (range);
    };
    for (auto* other : owner->getClips())
        if (other != &clip && other->getEditTimeRange().overlaps (range) && ! crossfades (*other))
            under.add (other);

    for (auto* other : under)
        te::deleteRegion (*other, range);
}

bool takesSounds (te::AudioTrack& track)
{
    return kindOf (track) == TrackKind::audio && ! isFrozen (track);
}

juce::String dropAudioClips (te::Edit& edit, te::AudioTrack* track, te::TimePosition start, const juce::Array<juce::File>& files)
{
    juce::String problem;
    for (const auto& file : files)
    {
        const auto imported = importSample (edit, file);
        if (imported.error.isNotEmpty())
        {
            if (problem.isEmpty())
                problem = imported.error;
            continue;
        }

        const auto copy = songFolder (edit).getChildFile (imported.path);
        const auto length = te::AudioFile (edit.engine, copy).getLength();
        if (track == nullptr)
        {
            track = addAudioTrack (edit);
            track->setName (file.getFileNameWithoutExtension());
        }

        const te::ClipPosition position { { start, te::TimeDuration::fromSeconds (length) } };
        if (auto clip = te::insertWaveClip (*track, file.getFileNameWithoutExtension(), copy, position, te::DeleteExistingClips::no))
        {
            // A loop that says its tempo keeps to the song's (DRAFT, time-and-pitch.md).
            if (const auto tempo = tempoOfFile (edit.engine, file); tempo > 0.0)
            {
                setSoundTempo (*clip, tempo);
                setFollowsTempo (*clip, settingOf (edit.engine, settings::soundsFollow), false);
            }
            overwriteUnder (*clip);
            start = clip->getPosition().getEnd();
        }
    }
    return problem;
}

double rateToOffer (te::Engine& engine, const juce::Array<juce::File>& files, const juce::Array<double>& available, double current)
{
    for (const auto& file : files)
        if (const auto rate = te::AudioFile (engine, file).getSampleRate(); rate > 0.0 && rate != current && available.contains (rate))
            return rate;
    return 0.0;
}

double trimmedStart (double proposed, const te::ClipPosition& from, double minLength)
{
    const auto audioStart = from.getStart().inSeconds() - from.getOffset().inSeconds();
    return juce::jlimit (std::max (0.0, audioStart), from.getEnd().inSeconds() - minLength, proposed);
}

double trimmedEnd (double proposed, const te::ClipPosition& from, double sourceLength, double minLength)
{
    const auto audioStart = from.getStart().inSeconds() - from.getOffset().inSeconds();
    return juce::jlimit (from.getStart().inSeconds() + minLength, audioStart + sourceLength, proposed);
}

//==============================================================================
void applySongDefaults (te::Edit& edit)
{
    edit.tempoSequence.getTempo (0)->setBpm (120.0);
    edit.tempoSequence.getTimeSig (0)->setStringTimeSig ("4/4");
    edit.clickTrackEnabled = true;
    edit.clickTrackEmphasiseBars = true;   // high click on beat 1
    edit.clickTrackGain = 0.7f;            // set directly: Edit::setClickTrackVolume would remember it app-wide
}

te::AudioTrack* addAudioTrack (te::Edit& edit)
{
    auto tracks = te::getAudioTracks (edit);
    edit.ensureNumberOfAudioTracks (tracks.size() + 1);
    auto* track = te::getAudioTracks (edit).getLast();
    setKind (*track, TrackKind::audio);
    assignFreeInput (*track);
    ensureTrackColours (edit);
    return track;
}

namespace
{
const juce::Identifier kindID ("kind");   // our property on a TRACK
constexpr const char* kindNames[] { "audio", "midi", "beat", "bus" };
}

TrackKind kindOf (te::Track& track)
{
    const auto name = track.state[kindID].toString();
    for (int i = 0; i < (int) std::size (kindNames); ++i)
        if (name == kindNames[i])
            return (TrackKind) i;
    return TrackKind::audio;
}

void setKind (te::Track& track, TrackKind kind)
{
    track.state.setProperty (kindID, kindNames[(int) kind], &track.edit.getUndoManager());
}

void ensureTrackKinds (te::Edit& edit)
{
    static const juce::Identifier oldBusID ("bus"), oldBeatID ("beat");   // how 4.4 and 5.2 marked them
    for (auto* track : te::getAudioTracks (edit))
    {
        if (track->state.hasProperty (kindID))
            continue;
        const auto hasInstrument = std::any_of (track->pluginList.begin(), track->pluginList.end(), [] (auto* p) { return isInstrument (*p); });
        const auto kind = (bool) track->state[oldBusID]  ? TrackKind::bus
                        : (bool) track->state[oldBeatID] ? TrackKind::beat
                        : hasInstrument                  ? TrackKind::midi
                                                         : TrackKind::audio;
        track->state.setProperty (kindID, kindNames[(int) kind], nullptr);
        track->state.removeProperty (oldBusID, nullptr);
        track->state.removeProperty (oldBeatID, nullptr);
    }
}

bool playsMidi (te::Track& track)
{
    const auto kind = kindOf (track);
    return kind == TrackKind::midi || kind == TrackKind::beat;
}

te::Plugin* setInstrument (te::Track& track, te::Plugin::Ptr instrument)
{
    juce::String rack;   // the new one takes the old one's place in it
    for (auto* plugin : deviceChain (track))
        if (isInstrument (*plugin))
        {
            rack = rackOf (*plugin).id();
            if (auto* row = dynamic_cast<SamplerPlugin*> (plugin))
                removeRowChannel (*row);   // a beat row's own, if it has one
            plugin->deleteFromParent();
        }
    auto* made = insertDevice (track, instrument);
    if (made != nullptr && rack.isNotEmpty())
        putInRack (*made, rack);
    return made;
}

te::AudioTrack* addMidiTrack (te::Edit& edit, te::Plugin::Ptr instrument)
{
    edit.ensureNumberOfAudioTracks (te::getAudioTracks (edit).size() + 1);
    auto* track = te::getAudioTracks (edit).getLast();
    track->setName ("MIDI " + juce::String (te::getAudioTracks (edit).size()));
    setKind (*track, TrackKind::midi);
    if (instrument != nullptr)
        insertDevice (*track, instrument);
    connectKeys (*track);
    ensureTrackColours (edit);
    return track;
}

void connectKeys (te::AudioTrack& track)
{
    for (auto* input : trackInputs (track.edit))
    {
        if (isMidi (*input))
        {
            [[maybe_unused]] auto result = input->setTarget (track.itemID, false, &track.edit.getUndoManager(), 0);
            armAlone (track);
            return;
        }
    }
}

juce::StringArray inputNames (te::AudioTrack& track)
{
    juce::StringArray names { "No input" };
    for (auto* input : inputsFor (track))
        names.add (input->getInputDevice().getAlias());
    return names;
}

int getTrackInput (te::AudioTrack& track)
{
    const auto inputs = inputsFor (track);
    const auto it = std::find (inputs.begin(), inputs.end(), inputOf (track));
    return it == inputs.end() ? 0 : 1 + (int) (it - inputs.begin());   // an input of the wrong kind shows as none
}

void setTrackInput (te::AudioTrack& track, int index)
{
    if (isRecordingOn (track))
        return;
    auto* undo = &track.edit.getUndoManager();
    if (auto* current = inputOf (track))
        [[maybe_unused]] auto removed = current->removeTarget (track.itemID, undo);

    const auto inputs = inputsFor (track);
    if (index > 0 && index <= (int) inputs.size())
    {
        auto* input = inputs[(size_t) index - 1];
        [[maybe_unused]] auto result = input->setTarget (track.itemID, false, undo, 0);   // several tracks may share an input
        if (isMidi (*input))
            armAlone (track);   // an armed MIDI track plays from the keys
    }
}

bool isArmed (te::AudioTrack& track)
{
    auto* input = inputOf (track);
    return input != nullptr && input->isRecordingEnabled (track.itemID);
}

bool canArm (te::AudioTrack& track) { return ! isBus (track) && getTrackInput (track) > 0 && ! isFrozen (track); }

void setArmed (te::AudioTrack& track, bool armed)
{
    if (auto* input = inputOf (track))
        input->setRecordingEnabled (track.itemID, armed && ! isFrozen (track));
}

bool isRecordingOn (te::AudioTrack& track)
{
    if (auto* cells = CellRecorder::of (track.edit); cells != nullptr && cells->isRecording (track))
        return true;
    if (! track.edit.getTransport().isRecording())
        return false;
    for (auto* input : track.edit.getAllInputDevices())
        if (input->isRecordingEnabled (track.itemID))
            return true;
    return false;
}

std::vector<bool> armedAfterClick (std::vector<bool> armed, size_t clicked, bool adding)
{
    const bool wasArmed = armed[clicked];
    if (adding)
    {
        armed[clicked] = ! wasArmed;
        return armed;
    }
    const bool othersArmed = std::count (armed.begin(), armed.end(), true) > (wasArmed ? 1 : 0);
    std::fill (armed.begin(), armed.end(), false);
    armed[clicked] = othersArmed || ! wasArmed;
    return armed;
}

void armAlone (te::AudioTrack& track)
{
    if (! canArm (track))
        return;
    // One armed track (8.0); mid-take the others keep recording, so this one joins them.
    if (! isAnythingRecording (track.edit))
        for (auto* other : te::getAudioTracks (track.edit))
            if (other != &track && isArmed (*other))
                setArmed (*other, false);
    setArmed (track, true);
}

void clickArm (te::AudioTrack& track, bool adding)
{
    if (isAnythingRecording (track.edit) || ! canArm (track))   // a click mid-take mustn't stop other tracks recording
        return;
    juce::Array<te::AudioTrack*> tracks;
    std::vector<bool> armed;
    for (auto* t : te::getAudioTracks (track.edit))
    {
        tracks.add (t);
        armed.push_back (isArmed (*t));
    }
    const auto after = armedAfterClick (armed, (size_t) tracks.indexOf (&track), adding);
    for (int i = 0; i < tracks.size(); ++i)
        if (after[(size_t) i] != armed[(size_t) i])
            setArmed (*tracks[i], after[(size_t) i]);
}

bool isMonitoring (te::AudioTrack& track)
{
    auto* input = inputOf (track);
    return input != nullptr && input->getInputDevice().getMonitorMode() == te::InputDevice::MonitorMode::on;
}

te::LevelMeasurer* unmonitoredInputLevel (te::AudioTrack& track)
{
    auto* input = inputOf (track);
    if (input == nullptr || isMidi (*input) || ! isArmed (track) || isMonitoring (track))
        return nullptr;
    if (const auto& transport = track.edit.getTransport(); transport.isPlaying() && ! transport.isRecording())
        return nullptr;   // playing back: its clips are what's heard
    return &input->getInputDevice().levelMeasurer;
}

void setMonitoring (te::AudioTrack& track, bool on)
{
    // Off means "only while armed" for MIDI (the keys must play an armed track), and silent for audio.
    if (auto* input = inputOf (track))
        input->getInputDevice().setMonitorMode (on ? te::InputDevice::MonitorMode::on
                                                   : isMidi (*input) ? te::InputDevice::MonitorMode::automatic
                                                                     : te::InputDevice::MonitorMode::off);
}
} // namespace wwd
