# Clip editing II, fades, grid and snap (roadmap 7.3–7.5)

Status: **Draft by Claude**, 2026-12-03, per decisions.md "Pace" and Stephen's "just build it; save it for the playtest". Taste choices (shortcuts, looks, defaults) are DRAFT.

The arrangement's clip editing grows to what finishing a song needs: selecting several clips, splitting, duplicating, copy and paste, clip gain, fades and crossfades on audio clips, and a grid you can set. Everything goes through the session's `Selection` (arrangement.md, 7.2) and Tracktion's clip calls, so undo, save and every view follow for free.

## What Stephen will notice

### Selecting and editing several clips (7.3)
- **Click** a clip selects it alone. **Shift-click** adds or removes it (a drag that starts on it still moves it). **Shift-drag on empty lane space** draws a selection box that adds every clip it touches. **Ctrl+A** selects every clip. Click empty space (without dragging) to deselect and put the **edit cursor** there (12.4).
- **The edit cursor and time ranges** (12.4; Live's way, and the Notes panel's). A click on empty lane space puts the cursor on that track, on the grid (Alt free); the playhead stays where it is: only the bar numbers move it. **Dragging** from empty space selects a stretch of time on the tracks it crosses, and the clips it touches. Delete, Cut, Copy and Duplicate then act on exactly that stretch, cutting clips at its ends; Split cuts at both ends; Loop it plays round it; Bounce writes it. Duplicate keeps the stretch's full length, silence included, and moves the selection to the copy, so repeating it builds a run. Selecting anything else drops the range. It isn't saved. Automation in the stretch stays where it is (not covered yet).
- **The playhead lands on the grid** (10.2): a click or drag in the bar numbers snaps it, Alt puts it exactly there; Settings ▸ Playback ▸ *Clicks in the bar numbers land on the grid* turns snapping off, in the Notes panel (its ruler and lanes) too. *Play from* there chooses whether Play starts exactly at the playhead (the default) or on the beat or bar line before it.
- **Delete on a track's header** just clicked, with nothing else selected, deletes the track (10.2). Pressed again it does nothing: the next track isn't taken for picked.
- **Move** drags every selected clip together, keeping their spacing and their tracks relative to each other (dragging down a track moves them all down one, where each lands on a track that takes it). From 9.4a, **Shift** pressed once the drag has begun locks the axis moved less: dragging between tracks with Shift keeps the clips' time ([midi-tools.md](midi-tools.md); the same rule as notes and automation points). **Trim** an edge trims just that clip.
- **Delete** removes every selected clip.
- **Split** (**Ctrl+E**, DRAFT; *Edit ▸ Split*): splits the selected clips at the playhead, or, with none selected, every clip under the playhead on the selected track. Both halves stay selected.
- **Duplicate** (**Ctrl+D**, DRAFT): copies the selected clips to right after the last one ends, keeping their layout; the copies become the selection.
- **Copy / Cut / Paste** (**Ctrl+C / Ctrl+X / Ctrl+V**): copies the selected clips; Paste puts them at the edit cursor (or a range's start) if there is one, and moves the cursor to their end so pasting again follows on; otherwise at the playhead. The first one goes on the selected track and the rest on the tracks below in the same layout, replacing what they cover (like a move). Pasted clips become the selection. The clipboard belongs to the app, so it works across songs (a pasted audio clip's file is copied into the new song's `assets/`). **One clipboard** (10.2): automation points copied from a lane share it, so Paste means whatever was copied last (points go to the lane last clicked). A beat clip brings the sounds of rows the track it lands on hasn't got.
- **Clip gain** (audio clips): a thin line across each audio clip at its gain (0 dB a fifth of the way down, −48 dB at the bottom, DRAFT). Drag it up or down to set the gain (−inf…+12 dB, DRAFT), Ctrl for fine moves, double-click for 0 dB; the clip's name shows the gain while it isn't 0 dB (`Vox  −3.5 dB`). The waveform follows the gain.

### Fades and crossfades (7.4, audio clips)
- **Across a tempo change,** a clip that is moved, duplicated or pasted lasts as many beats as it did if it plays in beats (notes, a sound that follows the tempo), else as many seconds.
- **Fade handles:** hovering an audio clip shows a small square at each top corner. Drag one inward to fade in or out; the fade shows as a shaded curve over the clip. Double-click a handle to remove its fade. Fades are equal-power curves (DRAFT), no clicks at clip edges even without one: every clip gets a 2 ms edge fade, as Tracktion already does. **Up or down while dragging changes its shape** (10.2), a row's height each: *Even power*, *Straight*, *S curve*, *Slow start*; the clip's right-click has the same list for each fade.
- **Crossfades:** where two audio clips touch on a track (one ends where the next starts), the join gets a handle at the top. Drag it sideways to make a crossfade that long, centred on the join: both clips grow into each other (as far as their audio goes) and fade across the overlap. Double-click the join handle to remove it. A crossfade needs spare audio: a clip trimmed shorter than its file can grow into the join; a clip that already plays its whole file can't grow on that side. A crossfade is two clips overlapping on purpose, so moving or trimming a crossfaded clip keeps the overlap instead of cutting it; everything else still replaces what it covers.

### Grid and snap (7.5)
- **Grid button** at the arrangement's top-left, over the track headers (DRAFT place): it reads the grid (`1/16`, `1/8T`, `Bar`, `Auto`, `Auto T`, `Off`) and opens a menu: *Auto (follows zoom)*, *Bar*, *1/2*, *1/4*, *1/8*, *1/16*, *1/32*, *1/64*, a custom one when it's chosen, *Triplets* and *Dotted* (ticks that change any value), *Snap to the grid* (9.12; off, the button reads `Off` and the value stays, so Quantize still uses it). Any other division is typed in the Notes panel's Properties (`1/5`, `5 per beat`, properties-portal.md "Notes settings"). Default **Auto** (DRAFT).
- **Right-click** in the arrangement's ruler or empty lane space, or in the Notes panel's ruler, opens the same grid menu where the mouse is (with the Style items every right-click menu has); right-clicking the Notes panel's grid already has it as its *Grid* submenu (9.0; Live and Bitwig offer grid settings on a right-click in the editor). A right-click on a clip keeps the clip's menu.
- **Auto** picks the finest grid whose lines are at least `size.gridStep` apart (DRAFT 12 px) at the current zoom, so zooming in snaps finer.
- Moving, trimming, the loop band, pasting and dropped sounds snap to the grid; **Alt** turns snapping off for one drag, as before. Lanes draw a line per grid step (bars stronger, `roles.grid` / `roles.gridBar`).
- The grid setting saves with the song (DRAFT), since a song in triplets wants to stay in triplets.

## Technical design
- **Selection gestures** live in `ArrangementView`; `Selection` (src/ui) holds the result. A box selection is a `Drag::box` mode drawing an accent-outlined rectangle filled with `roles.selection.box`.
- **Edits are free functions in `src/engine/Editing.{h,cpp}`**, testable without UI, each joining the caller's undo step:
  - `moveClips (clips, delta seconds, track offset)`, then `overwriteUnder` per clip (crossfade-aware, below).
  - `splitClips (clips, time)` → the right-hand halves (wraps `ClipTrack::splitClip`).
  - `duplicateClips (clips)` → the copies (wraps `te::duplicateClip`, placed after the last end).
  - **Clipboard:** `ClipClipboard` holds the copied clips' `ValueTree` states, each clip's track offset and start offset, and each audio clip's source file; `paste (edit, firstTrack, time)` adds them (new item IDs via `EditItemID::remapIDs`) and imports audio files into the target song's `assets/` (`importSample`). App-wide, owned by `MainComponent`.
  - **Clip gain:** `te::AudioClipBase::setGainDB`.
- **Fades:** `setFadeIn` / `setFadeOut` with `AudioFadeCurve::convex` (equal power). **Crossfade** = `crossfade (left, right, join, length)`: extends `left`'s end and `right`'s start by the same amount, up to half each, around a fixed `join` (`joinOf`, taken when the drag begins), as far as their audio allows and never past each other, sets convex curves and `autoCrossfade` on both; Tracktion then fades across the overlap itself (`AudioClipBase::updateAutoCrossfades`). `overwriteUnder` leaves a partial edge overlap alone when both clips have `autoCrossfade` (one clip inside the other is still replaced; two unrelated crossfaded clips dropped edge over edge also keep their overlap, a known limit), which is what makes a crossfade survive moves.
- **Grid** (`src/engine/Grid.{h,cpp}`): `struct Grid { Value value; Feel feel; bool snap; Division custom; }`, stored as our property `grid` on the Edit as its name (e.g. `"1/16t"`, `"1/8."`, `"1/5"`, `"5 per beat"`, `"off 1/8"`), read by `parseGrid`, which also reads typed grids. `gridBeats (grid, tempo, time, pixelsPerSecond, minPixels)` → beats per step; `snapToGrid (time, grid, tempo, …)` replaced `snapToBeat`, through `ArrangementView::snapped` (Alt: free) for moves, trims, the loop band, drops and paste. Grid lines draw only while steps stay `size.gridStep` apart, so a fine grid zoomed out still snaps without filling the lanes. Snapping works in beats, so it follows tempo changes; steps count from the start of the bar at the position, and steps of a bar or more are whole bars, so the grid follows time-signature changes too (9.3, timeline.md).
- Tokens: `size.gridStep` (12), `roles.gridBar` (bar lines), `roles.clip.fade` (fade shading), `roles.clip.gain` (gain line), `roles.selection.box` (box fill), `size.fadeHandle` (7).
- **Handles** show only on the hovered clip (the join's diamond when either clip of the join is hovered); join handles are hit-tested before fade handles, since a crossfade's join sits over both.

## Tests
- Move two clips on two tracks by +1 beat and one track down: both land one track down, spacing kept; undo puts both back.
- Split two selected clips at 1.5 s: four clips, the right halves start at 1.5 s, audio continuous (offsets).
- Duplicate two clips (0–1 s and 2–3 s): copies at 3–4 s and 5–6 s.
- Copy two clips on tracks 1 and 2, paste at 8 s on track 2: they land on tracks 2 and 3 at the same spacing; pasting into another song copies the audio into its `assets/`.
- Fade in 100 ms: a rendered constant tone rises from silence and reaches full level at 100 ms.
- Crossfade 20 ms at a join: both clips overlap by 20 ms, both have autoCrossfade and convex curves, moving the right clip later then back keeps the overlap, and an over-long crossfade never takes a clip past the other.
- Grid: 1/16 at 120 BPM snaps 0.14 s to 0.125 s; 1/8 triplets snaps 0.18 s to 0.1667 s; Auto at 60 px/s and 120 BPM picks 1/8 (a beat is 30 px, so 1/8 is 15 px and 1/16 under 12 px); the grid saves with the song.

## Steps
- **7.3** Multi-select (Ctrl-click, box, Ctrl+A), moving several, delete, split, duplicate, copy/cut/paste, clip gain.
- **7.4** Fade handles and curves; crossfades at joins; crossfade-aware overwrite.
- **7.5** Grid setting and button, Auto, triplets, grid lines, snapping everywhere through `Grid`.
