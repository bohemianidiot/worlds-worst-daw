# Export, autosave and crash recovery (roadmap 7.7)

Status: **Draft by Claude**, 2026-12-03, per decisions.md "Pace". Defaults, names and the shortcut are DRAFT.

A finished song has to leave the app, and an unfinished one must never be lost. Export writes the song or the loop as WAV, as one mix or as stems; autosave keeps a copy of unsaved work beside the song, and a song whose autosave was left behind (the app crashed or was killed) comes back with that work.

## What Stephen will notice

### Export
- **File ▸ Export…** (**Ctrl+Shift+E**, DRAFT) asks four things and goes:
  - **What:** *Mix* (everything through Main, Main's devices included) or *Stems*.
  - **Range:** *Whole song* (from the start to where the last clip ends, plus 4 to 30 s for reverbs and delays to ring out, as long as the devices in the song need, with the silence at the end cut off) or *Loop* (exactly what's looping now, no tail, so it loops cleanly; with the Beat view showing, that's the beat clip it loops).
  - **Sections** (timeline.md "Export a section", 9.3): after *Loop*, each section of the song by name and bars (`Section: Chorus (bars 17–24)`, a name used twice numbered `Chorus 2`), rendered exactly like *Loop*; its file is `<song> - <section>.wav` (stems in `<song> - <section> stems`).
  - **Sample rate** (22.1, 2026-12-27): the interface's (default, it says which), 44.1, 48 or 96 kHz. With no interface connected, the first of the three.
  - **Format:** 24-bit (default), 16-bit or 32-bit float WAV. 16-bit is dithered: a whisper of noise in place of the crackle a quiet fade would end in.
- **Stems** are one file per thing Main hears: each track that outputs to Main, and each bus with everything routed into it (a vocal routed to a vocal bus is in that bus's stem, not in one of its own). Each stem has its track's devices and fader; Main's devices are left out. A track with nothing on it still gets its stem, silent, so stems line up when imported elsewhere.
- **Sends are in their bus's stem** (12.6): a reverb return's stem is the reverb alone, the track that feeds it silent in it, and a device keyed by another track is keyed in its stem too. Stems played together are the mix before Main's devices.
- Files go in the song's **`exports/`** folder: `My Song.wav` for a mix, `My Song stems/02 Vox.wav` for stems (numbered in track order). Nothing is overwritten: a second export is `My Song 2.wav`.
- While it renders, a progress window with **Cancel** sits over the app: playback stops, and the song can't play or change until it's done (Tracktion renders with the song's own devices). When it's done Explorer opens with the file selected. A cancelled or failed export leaves no files behind, and one the disk had no room for says so instead of leaving a short file.
- *Nothing to export* if no track plays into Main.
- *Set a loop first* in the status strip if *Loop* is chosen with no loop.

### Opening and Save As
- Both start where the last song's folder is, else in Documents\WorldsWorstDAW.

### Autosave and crash recovery
- While a song has unsaved changes, it's written to `<Song>.wwdsong.autosave` beside the song file every minute (DRAFT), not while exporting (while recording it keeps running; a cut-off take comes back from its journal, see [recovery.md](recovery.md)), and not again until something changes. It's written quietly: no wait cursor, nothing heard. The song file itself is only written by Save.
- Saving, or closing the song (after the unsaved-changes prompt, whatever you answered), deletes the autosave. So an autosave that's still there means the app didn't close properly. That holds with no song file beside it (a new song that never reached a full disk): it's found, opened and put back as the song file, and an untitled song with an autosave or a take journal left behind is never tidied away.
- **Opening a song with an autosave left behind opens it if the song hasn't been saved since** (recovery.md "Two versions of a song"): it opens the autosave's content**, marked unsaved, with a notice: *Recovered unsaved changes from <time> (the app didn't close properly). Save to keep them.* Saving keeps them; closing without saving throws them away and leaves the song file as it was.
- **At launch**, if any song in Documents\WorldsWorstDAW, among the untitled ones or, wherever it's kept, among the songs opened last has an autosave left behind, it opens (recovered; an untitled one first, then the newest in Documents\WorldsWorstDAW, then the newest elsewhere) instead of a new song, or of the last one (Settings ▸ Opening and saving ▸ *When the app opens*, which skips a song another copy has open). No dialog: the work is back, and nothing is written until you save. A recovered Untitled that was never saved is still tidied away if you close it without saving.
- **A song open in another copy of the app is never "recovered":** an open song holds a system lock, and both the launch's search and opening a song skip recovery for a song whose lock is taken.

## Technical design
- **`src/engine/Export.{h,cpp}`**:
  - `songRange (edit)`: 0 to the last clip's end (4 beats if there are none).
  - `exportRenders (edit, folder, name, range, stems, bitDepth, sampleRate)` → `te::Renderer::Parameters`, one per file. Stereo always; `checkNodesForAudio` off (silent stems still render); `endAllowance` 4 s for the song range, none for the loop; `useMasterPlugins` for the mix only.
  - `ExportRange` is the song, the loop or a section (by its arranger clip's ID): `timeIn (edit)` gives its time (none for a section that's gone), `fileName` the files' name; `sectionRanges (edit)` builds the window's section items.
  - Tracks to render are bits by index in `te::getAllTracks`. The mix sets every bit (an empty set renders nothing, despite Tracktion's comment). Stems set one bit each and skip tracks whose output is a bus: Tracktion renders a bus with whatever feeds it, and a track routed into a bus that isn't rendered is silent. (`te::toBitSet` isn't used: in 3.2.0 it sets every track's bit.)
  - `RenderRoutes`: while each render's graph is built, sources outside it that send to or key something in it go to a temporary silent bus, because Tracktion renders a send or key only along with its source. The bus is gone from the song before anything can be drawn or saved.
  - `RenderBatch (renders)`: makes the folders and builds every render task (`te::render_utils::createRenderTask`) on the message thread, as `te::EditRenderer` does (building one calls back to the message thread, which would deadlock against a join). `run (progress, cancel)` runs them in turn on whatever thread calls it, freeing each when it's done; a batch that didn't write every file deletes them, and the folders it made, as it goes. Tests run it directly.
  - `Exporter`: a `RenderBatch` run on a thread, holding an `Edit::ScopedRenderStatus`; both begin and end on the message thread, before the result is given. Tracktion's render waits for the message thread as it starts and ends, and `cancel()` waits for the render from there, so it's a `juce::Thread`: its signal to exit ends Tracktion's wait. (A plain thread froze the app on every Cancel, until 2026-12-29.) A cancelled export leaves no files, even in its last moment, and its result never arrives.
  - **Nothing else touches the song while it renders**: `MainComponent` holds a modal progress window (`juce::AlertWindow`, Cancel) for the whole export, `Transport::play` / `toggleRecord` refuse while `edit.isRendering()` (MIDI-learned transport buttons included), and autosave waits. `MainComponent` re-allocates the playback context when it's done.
- **Autosave** in `Song`: a `juce::Timer` calls `autosave()`: `flushState`, then a copy of the state (the song's own loop patched into the copy's transport) written as XML, unless it's the same text as last time. It doesn't clear the unsaved flag. `save()` and `~Song` delete the autosave. The constructor loads an autosave's state when one exists, binding the Edit to the song's own file (`Edit::Options::editFileRetriever`) and marks it changed. `Song::findUnfinished (folder)` looks in each song folder one level down for `<Name>.wwdsong` with its autosave beside it, and returns the newest. Each open `Song` holds a `juce::InterProcessLock` named from its path; `findUnfinished` skips songs whose lock is taken, and the constructor doesn't recover one. (Not a single-instance app: Tracktion's plugin scanner runs as a second copy of the exe.)

## Tests
- Mix of a 1 s clip: `Song.wav`, at least 1 s and under 5 s long, not silent. A second export is `Song 2.wav`.
- Loop 0.25–0.75 s: a 0.5 s file.
- A section over bar 1: a 2 s file called `Song - Chorus.wav`; a second Chorus is listed as `Chorus 2`.
- Stems with tracks *Track 1, Vox (to Bus 1), Bass (empty), Bus 1*: files `01 Track 1`, `03 Bass`, `04 Bus 1` in `Song stems/`; Bass silent; the bus stem has Vox in it.
- A track with a send to a bus: its stem is dry, the bus's has what was sent, once; the song's tracks and outputs are unchanged after.
- 16 bits: the file has them, dithered, at 44.1 and at 96 kHz; 24 bits aren't dithered.
- A cancelled export leaves none of its files. Cancel comes back at once while the render waits for the message thread, and part way through; `--check-themes` presses the window's own Cancel.
- Autosave: not written without changes, nor rewritten when nothing changed since; a clean close deletes it; one left behind is found by `findUnfinished` and opens with its content, bound to the song file; saving deletes it and the song file then has the content. A recovered never-saved song closed without saving is tidied away.

## Steps
- **7.7** Export (mix, stems, song or loop range, formats), autosave and crash recovery.

## Playtest (Stephen)
- Export the whole song as a mix: Explorer opens on it; it plays in another player as it did in the app, reverb tail included.
- Export stems, drop them in another DAW at 0: they line up and together sound like the mix (minus anything on Main).
- Loop export of a 4-bar loop: loops cleanly in another player.
- Make changes, wait a minute, kill the app in Task Manager, relaunch: the song opens with the changes and the notice.
