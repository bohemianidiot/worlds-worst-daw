# Sample browser (roadmap 6.1–6.3)

Status: **Approved by Stephen**, 2026-12-02 (drafted by Claude per decisions.md "Pace"). Stephen chose: a side panel that shows itself when you're working with samples, only folders he picks (added in the panel or in Settings), select-to-preview through the main output, search over those folders only, and the drop targets below. Taste details still marked DRAFT.

A panel inside the app for finding sounds without leaving it, behaving like Ableton's browser (behaviour only: no names, look or art copied). Pick the folders you keep samples in as **places** (only those: it never browses the whole PC), walk them as a folder tree, hear a sound as soon as you select it, search those places by name, and drag a sound onto a beat row, a Sampler, or the arrangement. The Explorer drops that beat rows and Sampler cards already take keep working, and the arrangement learns to take them too.

## What Stephen will notice

### The panel (6.1)
- **A side panel on the left** of the window, beside the view, between the transport strip and the device panel (DRAFT side). Not a view tab of its own.
- **It shows itself when you're working with samples** (Stephen, 2026-12-02): in the Beat view, and whenever the selected track has a Sampler on it (a MIDI track playing a Sampler; later a drum instrument). Elsewhere it stays out of the way.
- *View ▸ Browser* and **Ctrl+B** (DRAFT) show or hide it by hand. The app remembers two choices: one for sample work (starts shown) and one for everything else (starts hidden), and Ctrl+B changes the one you're in. So hiding it in the Beat view keeps it hidden there, and showing it in the Arrangement (to drag a sound onto an audio track) keeps it showing there.
- It is sized like any docked panel, by the divider beside it (docking.md); the width is the workspace's. Both choices are remembered between launches.
- **Top to bottom:**
  1. a **search box** (6.2);
  2. **Places**: your folders in the order you added them, then **+ Add folder…**. With none yet, the panel reads `Add a folder of samples to browse it here` (DRAFT) above the button;
  3. the **folder tree** of the selected place: folders first, then sounds, both A–Z. Click a folder's arrow (or double-click its name) to open it in place; open folders stay open while the app runs;
  4. the **preview strip** at the bottom: the selected sound's waveform with a line moving through it while it plays, its name, length and format (`kick.wav · 0.4 s · 44.1 kHz stereo`), the **Preview** switch and the **preview volume** dial.
- **Places:**
  - **+ Add folder…** picks a folder (Windows' folder picker). The place is named after the folder; its tooltip shows the full path.
  - Right-click a place: *Move up*, *Move down*, *Remove from places* (removes the shortcut, never the folder), *Show in Explorer*.
  - Right-click a folder in the tree: *Add to places*, *Show in Explorer*.
  - **Settings ▸ Sounds** lists the same places, with **Add folder…**, **Remove** and **Move up / down**, for managing them all in one spot. Changes show in the panel at once.
  - **Stock sounds**, **My presets** and **Songs** (the folder new songs are kept in) are always first. A song opens in the tree like a folder: [song-parts.md](song-parts.md).
  - Places are **yours, not the song's**: they live in the app's preferences (on each PC separately), so opening a song never changes them.
  - A place whose folder is gone (unplugged drive, renamed) stays in the list, reads `Missing` in the warning colour, and comes back when the folder does.
- **What it lists:** folders, and sounds the Sampler can load (WAV, AIFF, FLAC, OGG, MP3). Hidden and system files are skipped. Big folders and slow drives list in the background, showing `Loading…` under the folder until they're done; the app never freezes on them.
- **Keys** (when the panel has focus; DRAFT): Up/Down move the selection (and preview, see below), Right opens a folder, Left closes it or jumps to its parent, Enter loads the sound (see 6.3), Esc stops the preview. Space still plays and stops the song.

### Preview (6.1)
- **Selecting a sound plays it** (click it, or arrow onto it), when **Preview** is on (default on). Selecting another sound cuts the first off with a short fade; selecting the same one again restarts it. It plays once. With **Sync** on (default, under the Preview switch), a sound that states its tempo plays at the song's, and starts on the song's next beat while it plays (time-and-pitch.md, 15.2); any other plays at its own speed, at once. The strip shows a stated tempo.
- Clicking the waveform in the preview strip plays from that point.
- **Through the main output** (the Scarlett's outputs 1–2, the same pair the song plays on), whether the song is playing or stopped. It skips the mixer: the Main fader, the mastering devices and the meters don't touch it, and it's never in a bounce or recording. Its level is the **preview volume** dial (−60…+6 dB, default −6 dB, DRAFT), remembered between launches.
- Preview works with no song tracks at all, and keeps playing across a song change.
- Long files preview their first 30 seconds (DRAFT); the strip says `Preview: first 30 s`.

### Search (6.2)
- **Type in the search box** (Ctrl+F jumps to it, DRAFT) and the tree is replaced by a flat list of matching sounds **from every place**, and nothing outside them, updating as you type. Esc or the ✕ clears it and the tree comes back as it was.
- **Matching:** every word you type must appear in the sound's name or in a folder name on its path inside the place, in any order, ignoring case. `kick 808` finds `808 Kit/Kick Hard.wav`. Sounds whose name starts with a word come first, then the rest, A–Z.
- **Each result** shows its name, and under it, dimmer, the place and folder it's in (`Splice · 808 Kit`). Selecting a result previews it, the same as in the tree. Right-click: *Show in folder* (clears the search and opens the tree at it), *Show in Explorer*.
- Results show the first 500 (DRAFT), with `500 of 1,240 — type more to narrow it` at the bottom.
- **The search reads an index** the app builds in the background: at launch, when a place is added, and when the panel's *Refresh* (right-click any place, or F5 in the panel) is used. Searching never touches the disk, so it's instant. While the index builds the search box reads `Indexing… 12,400 sounds`. Sounds added to a place outside the app show up in the tree straight away (it lists the folder when opened) and in search after the next refresh. A place that was Missing is indexed again when its folder comes back.

### Dragging sounds in (6.3)
Drag a sound (or several, Ctrl/Shift-click to select more) out of the browser, or out of Explorer, and drop it:
- **On a beat row** in the Beat view: replaces that row's sound; extra sounds become new rows below it. **Under the rows**: one new row per sound. (Exactly what Explorer drops do today, beat.md 5.3.)
- **On a Sampler's card** in the device panel: loads it (what Explorer drops do today).
- **On an audio track's lane** in the arrangement: makes an audio clip there, its start snapped to the beat (Alt: no snap, like moving clips), overwriting what it covers like a moved clip does. Several sounds go one after another on that track (DRAFT).
- **Under the last track**: a new audio track named after the first sound, with the clips on it.
- While dragging, the target is outlined, or a line shows where new rows or a new track would go, and a ghost of the clips' length shows on a lane. Anywhere else nothing lights up and a drop does nothing (Explorer drags get Windows' no-drop cursor only outside the views that take sounds; JUCE has no such cursor for drags inside the app).
- MIDI, beat and bus lanes don't take sounds (DRAFT; a beat lane could add a row later).
- **Every drop copies the sound into the song** (`assets/samples/`, reusing an identical copy, as the Sampler does), so the song folder stays self-contained. One undo step per drop.
- Clips play at the sound's own speed; matching them to the song's tempo comes with warping (later).
- **Enter / double-click** on a sound loads it where you're working (DRAFT): in the Beat view, onto the selected row; in the Arrangement, as a clip at the playhead on the selected audio track; otherwise nothing.
- **File ▸ Import audio file…** (Ctrl+I, DRAFT): a file dialog (several files allowed) for people who don't drag. The sounds go at the playhead, end to end, on the selected audio track if it takes sounds, otherwise on a new audio track named after the first. Same copy-into-the-song and one undo step as a drop.

## Keeping and seeing sounds (22.4, away week, DRAFT)
**Prior art** (22.4's table): Live 12 keeps what you like by tags and collections and lists the current project's folder as a place; Bitwig has collections and favourite stars; FL's browser has a project folder. From memory, not re-checked: Splice and most sample apps use one heart or star per sound. We take one star (no tags or colours: one list is enough for two people) and the song as a place.

- **The places start with two that aren't folders:** ***This song*** and ***Favourites***, side by side above the folders (one row). The tree keeps 60% of the panel under the search box (the room rule): the places scroll in the rest. They can't be moved or removed, and aren't searched or indexed (search covers the folders).
- ***This song*** lists the song's own sounds: every sound in its `assets/` folder, subfolders too (recordings, copies of what was dragged in, renders), flat, A–Z. It follows the open song, and picks up new ones by itself within a few seconds. With none it reads `No sounds in this song yet`.
- **A star** keeps a sound, preset, MIDI file or song. It's at the right of a row: filled when kept, an outline on the selected row; click it to keep or drop. Right-click says the same (*Add to favourites* / *Remove from favourites*), in the tree, the search results and on a song. Folders have no star (*Add to places* is theirs).
- ***Favourites*** lists what's kept, A–Z by name, wherever it lives. One whose file is gone (unplugged drive) isn't listed, and comes back with it. With none it reads `Star a sound to keep it here`.
- Favourites are **yours, not the song's**, like places: in the app's preferences as `browserFavourites`, one path per line.
- **Arrow keys play as you go:** Up and Down in the tree or the results preview what they land on (Preview on); Down from the search box steps into the results.

The star is an icon the theme can redraw (`icons.star`), in `roles.accent` when kept and `roles.text.faint` when not.

## Technical design
- **UI:** `BrowserPanel` (`src/ui/BrowserPanel.{h,cpp}`), owned by `MainComponent` beside the views (not per song, so it survives song changes; it reads the current song only for Enter). `MainComponent` decides visibility from one question, "is this sample work?" (Beat view showing, or the selected track has a `SamplerPlugin`), and the matching preference (`browserShownSamples`, `browserShownOther`). `BrowserSection` in the Settings window edits the same `Places`. Since docking (11.3a) it is the Sounds panel: "shown" means open in the current workspace, and its width is the layout's (docking.md). The tree is a JUCE `TreeView` with our own items, drawn from theme tokens; the result list a `ListBox`.
- **File model** (`src/engine/Browser.{h,cpp}`, UI-free so it's testable):
  - `Places`: the list of folder paths, stored in the app preferences as `browserPlaces` (one path per line), plus `browserShownSamples`, `browserShownOther`, `previewOn`, `previewGain`. Both the panel and Settings listen to `Places` for changes.
  - `listFolder (dir)`: folders and supported sounds, sorted, hidden/system attributes skipped. Run on a shared background thread (`juce::ThreadPool` with one thread, also used for place checks and preview decoding; the index walks on a thread of its own so a big walk never holds up opening a folder); results come back to the message thread with `MessageManager::callAsync` guarded by a `SafePointer`/alive flag.
  - `SoundIndex`: per place, a flat array of `{relative path, lower-cased search text}` built by a background walk (cap 200,000 sounds per place, DRAFT, with a notice past it). Rebuilt whole per place on refresh; swapped in on the message thread, so search reads it with no locking. `search (index, query) → ranked results`, pure function.
  - The supported extensions come from the Sampler's own list (`Sampler.h`), so the two never disagree.
- **Preview** (`src/engine/Preview.{h,cpp}`): **not part of the song's graph.** It's a second `juce::AudioIODeviceCallback` added to the device manager Tracktion uses; JUCE sums every registered callback into the outputs, so the preview lands on the same output pair as the song's default output, after Tracktion's whole mix (hence no fader, meter or bounce). The callback reads which output pair that is from the engine's default wave output each time the device starts.
  - Selecting a sound decodes it on the background thread (first 30 s, to stereo float at the file's rate) into a `SampleData`-like buffer and makes its waveform summary (reuse the Sampler's loader code, not a copy of it). The buffer reaches the audio callback through `RealtimeSwap`, as the Sampler's sample does; old buffers are freed off the audio thread.
  - The callback plays one voice with the Sampler's cubic interpolation at `fileRate / deviceRate`, a 5 ms fade-in on start and fade-out on cut, and the preview gain smoothed over 20 ms. Play position is published as an atomic for the strip's moving line. Start/stop/seek requests reach it through a small lock-free FIFO. **Audio-thread code: call it out in the 6.1 commit.** No allocation, locks or logging in the callback.
  - Device restarts (Settings → Audio) remove and re-add the callback with the device; a change of sample rate just changes the playback ratio.
- **Drops:** one `SoundDropTarget` helper (`src/ui/SoundDrop.{h,cpp}`), so the browser and Explorer behave identically: it is both a `juce::FileDragAndDropTarget` (Explorer) and a `juce::DragAndDropTarget` (the browser, whose drag description is an array of paths; `MainComponent` is the `DragAndDropContainer`), keeps only sound files, and calls the target's `soundsOver` / `soundsGone` / `dropSounds`. The Beat view, Sampler cards and the arrangement implement those. Beat rows and Sampler cards keep calling the existing `dropSamples` / `loadSample`.
- **Arrangement drop** (new): `dropAudioClips (edit, track or nullptr, time, files)` in `Song.cpp` imports each file (`importSample`), inserts a `WaveAudioClip` per file end to end from `time`, calls `overwriteUnder` for each, and creates the track first when it's `nullptr`, all in one undo transaction. Tested without UI.
- **Not reused:** Tracktion's own browser bits and JUCE's `FileBrowserComponent` (a file-dialog look, no places, no preview, no async listing).

## Theme tokens added (DRAFT values)
| Token | Graphite | Use |
| --- | --- | --- |
| `size.browser.width` | 260 | unused since docking (the preset's width); kept so saved themes load without notices, a simplify-session question |
| `size.browser.widthMin` / `widthMax` | 180 / 600 | unused since docking |
| `size.browser.row` | 22 | tree, place and result row height |
| `size.browser.result` | 40 | search result row height (name and place · folder) |
| `size.browser.indent` | 14 | indent per folder level |
| `size.browser.preview` | 80 | preview strip height |
| `roles.browser.bg` | `n2` | panel background (one step lighter than the view behind it) |
| `roles.browser.folder` | `text.muted` | folder names (their arrows use `text.faint`) |
| `roles.browser.sound` | `text.primary` | sound names |
| `roles.browser.path` | `text.muted` | the place · folder line under a search result |
| `roles.browser.wave` | `roles.clip.wave` | preview waveform |
| `roles.browser.position` | `text.primary` | preview play line |

Selection and focus use the existing accent rules; *Missing* uses the warning colour.

## Tests
- **Favourites and This song:** a star round-trips through the preferences and unstarring removes it; the song's sounds are found in every subfolder of `assets/`, sorted, other files left out.
- **Listing:** a temp folder with sounds, a `.txt`, a hidden file and a subfolder lists the folder then the sounds, A–Z, and skips the rest.
- **Search:** `kick 808` matches `808 Kit/Kick Hard.wav` and not `Kick.wav` in another folder; case-insensitive; names starting with a word rank first; 500-result cap reports the total.
- **Index:** built from a temp tree, it counts every sound; a missing place gives an empty index and the place reads missing; the place list round-trips through the preferences.
- **Preview player:** rendering the callback with a known buffer at 44.1 kHz into a 48 kHz device gives the expected length (±2 samples) at the set gain, with no clicks at start or cut (first and last 5 ms ramp).
- **Arrangement drop:** dropping two files on a track at bar 2 makes two clips end to end from bar 2, files copied into `assets/samples/`, overwriting a clip underneath; dropping with no track makes one named after the first file; one undo removes all of it; save and reopen keeps it.

## Steps
- **6.1** Panel and when it shows itself, places (panel and Settings → Browser), folder tree with background listing, preview player and strip, keys. Audio-thread change: the preview callback.
- **6.2** Search: background index, ranked results, refresh.
- **6.3** Drag from the browser onto beat rows and Sampler cards; drop sounds (browser or Explorer) onto the arrangement as audio clips or a new track; Enter/double-click to load.

## Out of scope (later)
Colour tags and collections, browsing plugins, presets and devices in the same panel, previewing through a separate headphone output (the 2i2 has only one pair), dropping onto MIDI or beat lanes, and a waveform/sample editor.
