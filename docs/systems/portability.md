# Portability: a song opens the same on Windows and macOS (roadmap 11.20)

Status: approved by the handoff brief; no taste items (nothing here is seen or heard except the Mac playtest).

## Purpose
Stephen records on Windows and on a MacBook, and a friend will join. A song folder saved on one OS must open on the other with the same audio, samples, plugin (with its settings) and automation, and nothing in the song file may name a machine's folders. Without it a moved song opens with missing audio or a silent plugin, and nobody finds out until it matters. It also keeps the song file diff-friendly: a file that holds `C:/Program Files/...` changes on every machine that saves it.

## Pillars served
8 (never lose work: songs open on Windows and the Mac with no machine's paths; a missing plugin never crashes the app or loses its settings), 10 (collaboration-ready folder), 9 (nothing machine-specific hard-coded). Pillar numbers as rewritten 2026-12-16. Pitch platform line: "A song folder opens on either OS with no machine-specific paths."

## Prior art (searched 2026-12-09; behaviour only)
- **Ableton Live:** a plain Save stores references to files where they are; *Collect All and Save* copies every used sample into the project folder so it "can be moved freely without the samples becoming unlinked". Third-party plugins are never collected. ([Collect All and Save](https://help.ableton.com/hc/en-us/articles/209775645), [Managing Files and Sets](https://www.ableton.com/en/live-manual/11/managing-files-and-sets/)). **Borrow:** the folder is self-contained by construction (assets are copied in at import, 5.x/7.x), no manual collect step. **Don't:** references to files outside the folder.
- **Reaper:** media is found relative to the project folder; Windows drive-letter paths show as missing on a Mac; plugin state belongs to the platform's plugin build; freezing a track keeps it playable where a plugin is missing ([Sound on Sound: Reaper project on Mac](https://www.soundonsound.com/sound-advice/q-if-swap-windows-mac-can-still-open-my-old-reaper-projects), [Media Path Checker](https://flaviocopes.com/apps/media-path-checker-for-reaper/)). **Borrow:** relative-only paths. **Lesson:** an old song carrying absolute or backslash paths must still open (we accept them on read, never write them).
- **Pro Tools:** *Save Copy In* with "Audio Files" ticked gathers every used file into the new session folder wherever it came from ([Sound on Sound: moving Pro Tools projects](https://www.soundonsound.com/techniques/moving-pro-tools-projects)). **Borrow:** our `saveCopyAs` already copies `assets/`. **Don't:** the manual tick-box; ours is always on.
- **Bitwig:** same idea as Ableton (project folder with its samples); not searched separately.
- **Plugin identity (VST3, AU):** a VST3 is identified by a 16-byte class ID, and its byte order is shuffled on Windows for COM compatibility, so the numeric ID JUCE derives from it can differ between OSes ([VST3 developer portal FAQ](https://steinbergmedia.github.io/vst3_dev_portal/pages/FAQ/Miscellaneous.html), [JUCE forum](https://forum.juce.com/t/how-to-get-vst3-class-id-aka-cid-aka-component-id/41041)). An AU is identified by type, subtype and manufacturer four-character codes and its identifier (`AudioUnit:...`) holds no folder. **So:** the *path* and the *numeric ID* cannot be the cross-OS key; **name + manufacturer + format** can. We borrow that (it is what Tracktion's fallback already does) and make the path portable.

## Behaviour
1. **Song file holds no machine-specific path.** Clips and samples are relative to the song file with `/` separators (already so; the test now proves it). The path of a hosted plugin is stored as its bundle's file name only (`Vital.vst3`), never its install folder. The saving machine's login name (`modifiedBy`) is not written. AU identifiers are already folder-free and are left alone. This applies to every write: Save, Save as copy, and the autosave.
2. **Finding the plugin on the other OS.** Tracktion matches a saved plugin by file path, then by ID, then by name and format (the suffix `.vst3` selects VST3). With a bare file name only the name match applies, and it finds the plugin wherever this machine keeps it. Because the numeric ID is OS-dependent for VST3, the song file may hold the saving OS's value; it is never used as the sole key and is rewritten on the next save.
3. **A missing plugin** keeps its name, manufacturer, format, parameters state (`state` blob) and automation, plays silence, and saves back unchanged. It is not a crash and not a data loss (pillar 8). **It's said once** (22.1, 2026-12-27): opening a song whose plugins aren't here lists each with the tracks it's on, and says that freezing a track on the other computer brings its sound along. It waits for the look for new plugins to finish, and comes again for that song only when something else is missing. A frozen track's plugins aren't listed. The song is open behind it.
   **Names fit both systems** (22.1): Save As and imported samples put `_` for what Windows can't have in a file name (`Kick: hard?` is `Kick_ hard_`), drop dots and spaces from the end, and put `_` before the names Windows keeps for itself (`con`). `#` and commas stay.
4. **Old songs** (written before this step, or by hand) with a full plugin path or backslashes in paths still open; the next save writes the portable form.
5. **Customisation (pillar 9):** nothing to configure; the format is the format.

## Not covered
- Freezing a track so a missing plugin still sounds (separate roadmap item, pitch pillar 10).
- Plugin state compatibility between the Windows and Mac builds of one plugin (up to the plugin; Reaper-style caveat).
- Moving audio outside `assets/` into the folder (nothing writes such clips today; imports always copy).
- A relink UI for missing plugins.

## Tests (`tests/PortabilityTest.cpp`, run on both OSes in CI)
- A song with an audio clip, a Sampler sample, a hosted (missing) instrument carrying a settings blob, and a volume automation curve is saved three ways (Save, Save a copy, autosave). None of the files holds a backslash, drive letter, user name, song-folder path, `/Library`, `/Users`, `Program Files` or `modifiedBy`, and the plugin is saved as `Gone Synth.vst3`.
- The folder is moved and opened: tempo, clip position and length, source file, sample path, automation points, plugin (found at this machine's path) and settings blob, and one second of rendered audio are identical.
- "The other OS's song" is a committed fixture written the way that OS writes it: `tests/data/windows-song.wwdsong` (backslash clip path, `C:\Program Files\...` plugin path, a login name) and `tests/data/mac-song.wwdsong` (`/Library/Audio/Plug-Ins/...` plugin path, a different numeric ID, a login name). Each OS's CI job opens both: the audio is found, the plugin is found by name and format at this machine's path, and the song saves portable. This replaces passing a live song between CI jobs (the jobs run in parallel and would need a third job and artifacts to prove less than the fixtures do).

Findings from building it: Windows Tracktion wrote `source="assets\tone.wav"` (a Mac can't resolve it) and `modifiedBy="<login name>"`; both are fixed on every write and every read. A real Mac-written song is Stephen's playtest.

Playtest (Stephen, once): open a Windows-saved song on the MacBook (and back) and check it by ear and eye.
