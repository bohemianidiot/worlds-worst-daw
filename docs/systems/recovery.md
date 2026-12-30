# Crash-safe recording (roadmap 11.19)

**Status: approved by Stephen's brief ("The floor before docking", decisions.md 2026-12-08); drafted from the roadmap line, no interview.**

A crash, a power cut or a killed process in the middle of a take must not lose the take. Stephen records on a Scarlett 2i2 on Windows and on a MacBook on the go.

## What happens today, and why it's enough to build on
- Tracktion writes each armed track's audio straight into a WAV in `assets/` while recording (a writer thread, nothing of ours on the audio thread). It rewrites the WAV header every 288,000 samples (6 s at 48 kHz) and stamps the take's start position in the file (a BWAV time reference). So a killed take is on disk, but its header still describes the last flush, or 0 samples if the first flush never came.
- The clip only exists when recording stops, and autosave used to skip while recording, so nothing in the song file or its autosave pointed at the take.

## Behaviour
- **Takes are durable while recording.** Nothing to do for the audio: it's on disk as it arrives. At most the last ~0.1 s (the writer's 8 KB buffer) can be lost.
- **A take journal** `<Name>.wwdsong.takes` beside the song lists each take now recording: its WAV (relative to the song) and its track. It's written the moment a take starts and an entry is removed only once the clip is on disk, in a save or an autosave that worked (or the take turns out empty), so there's no gap after Stop, and a full disk leaves the entry where it is; entries that recovery has brought back go the same way; the file goes with the last entry. One left behind means a take was cut off. Closing the song deletes it.
- **Autosave keeps running while recording** (the one-minute timer, and once right when a take starts, so tracks and changes made since the last save are on disk before audio is). It still waits while an export renders.
- **At launch, takes no clip refers to come back.** `Song::findUnfinished` treats a journal like an autosave, so the song opens at launch. Opening a song with a journal: each take's WAV header is repaired to cover everything on disk, and a clip is put on its track at the stamped start, overwriting what's under it like a fresh recording. If the track is gone (it was added after the last save and no autosave caught it) the take goes on a new track named *Recovered*. A take a clip already uses is skipped. The song opens unsaved with the notice *Recovered N takes from a recording that was cut off. Save to keep them.* No dialog: the clips are simply back, and deleting one you don't want is ordinary editing. An untitled song comes back untitled, and its first Save takes the recovered audio along; closed without saving, its audio goes to the bin.
- **So does a take into a Session cell** (2026-12-23): the journal names the cell instead of the track, and it comes back there, looping its whole bars (in the next empty cell below, if something is in it). **Its notes** are in the journal itself, rewritten about every second from the first one, so at most the last second is lost, and a note still held. The song is autosaved as the take is asked for, in the wait before it begins, so the pause a save makes never falls in the playing. Moving the playhead ends the take and keeps its whole bars.
- **A jam comes back too** (2026-12-23). While a jam is recorded (session.md), `<Name>.wwdsong.jam` beside the song holds it so far: each cell as it was launched, when each go of it sounded, and which tracks were playing cells. It's rewritten every second from the first launch, so at most the last second is lost (DRAFT). A jam turned off mid-take stays on disk while it waits for the take to end. It goes once the clips are in an autosave, or with a clean close. The first time a track plays a cell the song is autosaved, so the track is on disk. Opening a song with one writes the jam as ending it would have, after any takes, with the notice *Recovered a jam that was cut off. Save to keep it.*, or, if its tracks are gone, that it couldn't be brought back.
- A song open in another copy of the app is left alone (its journal is live).

### Two versions of a song (22.1, 2026-12-27)
Stephen and his friend use two computers and a shared folder, so a song file can change under an open song, and unsaved work can be older than the song beside it. A lock can only see this computer. So **every save has a mark of its own** in the file (`wwdSave`, a random id: a plain count could be the same on two computers that each saved once), and an autosave holds the mark of the save it goes on from, and a hash of the computer that wrote it.
- **An autosave comes back by itself only if the song hasn't been saved since.** If it has, the song opens as saved, the unsaved work is put beside it as *Name (unsaved 2026-12-27 14.05)*, and the app asks which to open. Choosing the unsaved work opens it unsaved, and the song as saved is kept as *Name (saved …)*, with any takes that came back into it. Esc keeps the saved song.
- **Unsaved work from another computer** may be open there right now, so it's left where it is, and the same question is asked. It isn't opened at launch by itself. If it's only a leftover, *Put it aside* makes it *Name (unsaved …)* and the question doesn't come again. One that arrives while the song is open here counts too: it's looked for before anything is written or tidied away.
- **Saving looks first.** If the file isn't the one that was opened, it stays as it is, yours is saved beside it as *Name (copy …)*, a message says so, and you go on in the copy.
- **A song that's open somewhere else** (another copy of the app, or another computer's unsaved work beside it): looking changes nothing. The first change to be written goes on as a copy in the same way, with a notice. Closed without saving, that copy goes again.
- **A take or a jam still going** when the song goes on as a copy goes along with it: after a crash it comes back in the copy, never in the other version.
- Copies sit in the song's own folder, so they play the same sounds and nothing is copied twice. Names and wording are DRAFT.
- **A song from an older version** is kept as it was, once: the first save puts the old file beside it as *Name (before update …)*, as Bitwig 6 does. The file says which version of the format it's in (`wwdFormat`); it goes up when a save holds what an older version would lose.
- **Not covered:** joining two versions into one (M21). A shared folder that hasn't caught up yet: both computers then save the same file, and the folder's own service (OneDrive, Dropbox) decides, usually with a conflict copy, which opens as a song.
- **A file is written whole or not at all** (`writeWhole`, `src/engine/WholeFile.h`): the song, its autosave, the journal, the jam, and every preset, theme, workspace, groove and MIDI file go to a file beside the old one, which is replaced only once every byte is on disk. When the disk is full, Save says it couldn't, and the last good file is still there. If the autosave can't be written, a notice says so once, until it works again.

- Opening a song also deletes the temporary file a save or an autosave leaves behind if the app is killed mid-write (`.<Name>_temp<hex>.wwdsong`, `.<Name>.wwdsong_temp<hex>.autosave`).

## Not covered (known gaps)
- **Unused WAVs in `assets/` aren't offered back.** Takes you recorded over or deleted on purpose are also unused, so scanning for them would resurrect them on every open; only journalled takes come back.
- **More than 100 MIDI messages while the app is stuck.** Notes played into a cell, and notes added by a loop's rounds, wait in Tracktion's queue of 100 until the app next looks (50 times a second). If the app stalls for a good part of a second while a bend or a wheel is moving, some can be lost. The queue's length is fixed inside Tracktion.
- **MIDI takes on the timeline** are notes in memory until Stop, so a crash loses them. They're small; journalling them is a later step.
- **The passes of a loop recording** aren't cut into takes after a crash: they come back as one long clip, which runs on past the loop. (A punch, and a take with a count-in, come back only in the part of the song they may replace: the journal says which.)
- The recovered clip has the engine's input-latency compensation already applied (the engine trims it from the file), so it sits where the take would have.

## Implementation
- `src/engine/TakeJournal.{h,cpp}`: `TakeJournal` (add / remove / read / clear), `repairTake (wav)` (walks the RIFF chunks, sets the data and RIFF sizes from the file size, cuts a part-written frame, reads the BWAV start), `recoverTakes (edit, journal)`.
- `Song` listens for `recordingAboutToStart` (journal entry + autosave) and `recordingFinished` (entry removed); the constructor calls `recoverTakes`; `~Song` clears the journal.
- `JamRecorder::onKeep` hands the jam to `Song::keepJam`; `JamRecorder::recover` writes one back through the same `finish()`. `Song::crashFiles` lists what a crash can leave (autosave, take journal, jam).
- No audio-thread code changed. All of it runs on the message thread.

## Tests (`tests/RecoveryTest.cpp`)
- A WAV whose header is stale (flushed at 1 s of 5, and never flushed) is repaired to its full length with its start read back; a non-audio file is refused.
- Three tracks cut off mid-take, with starts 0, 0.5 and 1 s: `findUnfinished` finds the song from the journal alone; opening gives one clip per track at its start and length; the song renders sound; saving and reopening shows no recovery again.
- A take a clip already uses isn't added twice; a take whose track is gone goes on *Recovered*.
- A take cut off in an untitled song comes back, and goes along when the song is named.
- A jam: the test program starts a copy of itself (`--jam=`) that records one, kills it mid-jam and opens what's left: the clips are where they sounded, and saving and reopening shows no recovery again. One owed after a take is written the same from disk as from memory (`TakesTest`).
- For takes the "kill" is simulated on disk (the file as a killed writer leaves it), since tests open no audio device. The real thing is Stephen's playtest: record on the Scarlett, end the app from Task Manager mid-take, relaunch.
