# Notes: the piano roll (roadmap 8.1–8.3)

Status: **Draft by Claude**, 2026-12-10, built straight away (decisions.md "Pace"; Stephen: decide, build, list the taste items for the playtest). Taste choices are marked DRAFT and listed at the end.

## Purpose
MIDI clips can be recorded from the KeyLab, but a wrong note can't be fixed, a part can't be drawn in by hand, and velocity can't even be seen. Stephen (Pro Tools trained) needs to fix and tighten what he played; his friend (Ableton and FL beat-making) writes parts and drums with the mouse. Without a piano roll every MIDI mistake means re-recording, beat rows can only be programmed on 16 on/off buttons, and nothing gets a MIDI file in or out of the song.

## Pillars served
- **5 (arrangement):** writing and fixing the parts that the arrangement plays.
- **4 (FL-style beats):** a beat row opens in the piano roll, as a channel does in FL.
- **9 (customizable):** every key and click is a named action or a setting; the grid, quantize amount and scale are the song's, not hard-coded.
- **1 (sleek UI):** a new docking panel whose every visual is a theme style.

## Prior art
Behaviour only (CLAUDE.md "Legal"). Searches run 2026-12-10; sources at the end.

**Which piano rolls are rated best.** Producer forums (KVR's "Which DAW has the most advanced piano roll", "Best DAW for piano roll edit", "What makes a DAW's MIDI editor good?") name **FL Studio** most often, as the fastest and smoothest for drawing ("paint-like"), with **Cubase** next as the most complete MIDI editor, then **Logic** (looks and velocity editing) and **Bitwig** (basic roll, strong note FX). Ableton Live's own forum has long threads asking for FL's piano roll ("Upgrade piano roll to match FL's", "Piano roll petition"); Live's defenders say its editor is built for notes you've played in, and is quick for that.

**What users praise and complain about:**
- *FL Studio:* praised for drawing speed: left-click adds a note at the last-used length, right-click (and right-drag) deletes, the note under the mouse previews its sound, ghost notes from other channels, scale helpers, slide notes. Complaints: odd shortcuts, the many tools.
- *Ableton Live:* praised for its velocity (and chance) lanes under the notes, folding to used rows, scale highlighting with a stronger root (K toggles), editing several clips at once, and Ctrl+drag duplicates. Complaints: a separate Draw mode (B) instead of one smart tool, no split-note tool, fewer features.
- *Cubase (Key Editor):* praised as the most complete: controller lanes, several parts at once with the others greyed, quantize panel (strength, swing, catch range), logical editor. Complaints: dense and slow to learn.
- *Logic:* praised for looks, velocity colouring of notes, the time-handles, and quick velocity tool. Complaints: tools on a menu.
- *Pro Tools (Stephen's):* the MIDI Editor and the Edit window share the Smart Tool (move, trim, select by where you grab) and the Pencil (draw notes; its shapes draw velocity lines); velocity "stalks" in a lane below, drawn with the pencil or moved with the grabber; Quantize is an Event Operation with a dialog (strength, swing, include within) and an Input Quantize setting for recording.

**What makes a piano roll work at all** (what every good one shares, so nothing basic is missed for extras): a keyboard down the side that plays the pitch you click; rows for every pitch, black-key rows shaded; a grid that snaps starts and lengths and can be turned off for one drag; add, select (click, box, add-to), move (time and pitch), resize from the end (and start), delete; velocity seen on the notes and edited in a lane; undo; copy, paste, duplicate; arrow keys to nudge and transpose; quantize; hearing notes as you place them; zoom and scroll both ways. Extras that most leaders have, which this spec includes: ghost notes from other clips, scale highlighting, and quantize of recorded input. Extras left out are in *Not covered*.

**Our users' DAWs:** Pro Tools (Smart Tool, velocity stalks, Input Quantize) for Stephen; Ableton (velocity lane, scale highlighting, follow-the-selected-clip) and FL (click to draw, right-click to delete, last length, ghost notes, the channel's steps in the piano roll) for his friend.

**Standard MIDI File** (for 8.3): chunks `MThd` (format, track count, division) and `MTrk`; format 0 is one track, format 1 several, played together, the first conventionally holding tempo and time signature (the "tempo map"); the division's high bit clear means ticks per quarter note (PPQ). Unknown chunk types must be skipped. We write format 1 at 960 PPQ (a common DAW resolution) and read 0 and 1 (2 is rare: read its first track).

**Borrowed:** FL's one-tool drawing (click adds at the last length, right-click deletes), the note playing as you place it, ghost notes, a beat row's steps as notes; Live's velocity lane under the notes, the panel following the selected clip, scale highlighting with a stronger root; Pro Tools' stalks and input quantize; Cubase's quantize amount. **Not borrowed:** separate tool modes (Live's Draw mode, FL's tool palette, Pro Tools' pencil shapes): one smart tool covers the core; a quantize dialog: the amount lives in the grid menu.

**What the user can change (pillar 9):** the grid (shared with the arrangement), the quantize amount, input quantize, the scale and its root, whether ghost notes show, the note length new notes take (by drawing one), every shortcut (named actions), and every colour and size (theme tokens and styles).

Sources: [KVR: Which DAW has the most advanced piano roll editor?](https://www.kvraudio.com/forum/viewtopic.php?p=8533609), [KVR: Best DAW for piano roll edit](https://www.kvraudio.com/forum/viewtopic.php?p=8717443), [KVR: What makes a DAW's MIDI editor good?](https://www.kvraudio.com/forum/viewtopic.php?p=6480662), [Ableton forum: Upgrade piano roll to match FL's](https://forum.ableton.com/viewtopic.php?p=1769595), [Ableton forum: Piano roll petition](https://forum.ableton.com/viewtopic.php?p=1769116), [Ableton Live 12 manual: Editing MIDI](https://ableton.com/en/live-manual/12/editing-midi), [FL Studio manual: Piano roll](https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/pianoroll.htm), [Sound On Sound: MIDI editing in Pro Tools](https://www.soundonsound.com/techniques/midi-editing-pro-tools), [Pro Tools help: Using the Pencil tool](https://apps.avid.com/protoolsfirsthelp/version12.3/enu/Pro%20Tools%20First%20Help/MIDI1.EditMIDI.29.011.html), [Standard MIDI File format (McGill)](https://www.music.mcgill.ca/~ich/classes/mumt306/StandardMIDIfileformat.html), [Standard MIDI File structure (CCRMA)](https://ccrma.stanford.edu/~craig/14q/midifile/MidiFileFormat.html).

## What Stephen will notice

### The Notes panel (8.1)
- **A new panel, *Notes*** (id `notes`), in the View menu like the others. Shipped presets (DRAFT): a tab beside **Devices** in Arrange, Essentials and Beatmaking, that row 240 px tall (it was 200) (Ableton's clip view sits where the devices are); closed in Mixing and Mastering. Workspaces saved before 8.1 don't have it; View ▸ Notes opens it (floating, or docked where it was last).
- **What it shows follows the selection** (Live): the first selected MIDI clip; a selected pattern clip shows its pattern's selected row (8.3); with no clip selected and a beat track selected, that track's current pattern and selected row. Otherwise it reads `Select a MIDI clip, or double-click one` (DRAFT). **Double-click a MIDI clip** in the arrangement selects it and brings the Notes panel forward (opening it if closed). A pattern clip's double-click still opens the Beat view.
- **Layout:** the **grid button** in the corner above the keyboard (as the arrangement's sits over its headers), the **ruler** (song bars, so bar 5 is the arrangement's bar 5) with the clip's name at its right end, the **keyboard strip** down the left, the **note grid**, and the **velocity lane** below it (at most a quarter of the panel, so a short panel still shows notes). Quantize and the scale are in the right-click menu (8.2); no header row of its own, since the panel's tab already names it (first look at 200 px tall left a 50 px grid).
- **Rows:** one per pitch, C-1 to G9; black-key rows shaded (`notes.rowBlack`), and each C labelled on the keyboard (`C3`, Middle C = C4 = MIDI 60, as the Sampler's Root key names it). A Sampler track marks the Sampler's Root key on the keyboard (`notes.root`).
- **Outside the clip** (before its start or after its end) the grid is dimmed (`notes.outside`); notes there are kept, dimmed, and don't play, as Tracktion trims them.
- **Scroll and zoom:** wheel scrolls pitch, Shift+wheel scrolls time, Ctrl+wheel zooms time around the mouse, Ctrl+Shift+wheel zooms pitch (row height) (DRAFT). Opening a clip zooms to fit it and scrolls to its notes (or to C3–C5 when it's empty).
- **Keyboard strip:** click a key to hear it on the track's instrument; drag down the keys to hear each.
- **Ruler:** click or drag to move the playhead, as in the arrangement.

### Editing notes (8.1, one smart tool, DRAFT)
- **Click empty grid** adds a note at that pitch, snapped to the grid, as long as the **last note you drew or resized** (one grid step to start), velocity 100 (DRAFT); keep dragging right to make it longer. The note plays as it's placed.
- **Click a note** selects it alone (outlined; one of several selected stays all selected while you drag them); **Ctrl-click** adds or removes it; **Ctrl-drag on empty grid** draws a selection box (DRAFT: Ctrl, as FL, because a plain drag draws a note). **Ctrl+A** with the panel focused selects every note. Click empty grid without dragging deselects (and adds a note: the click is a draw).
- **Drag a note's body** moves every selected note (the clicked one joins the selection) in time and pitch, snapped (Alt: free). The moved notes play their new pitch when it changes.
- **Drag a note's right edge** (within `size.edgeGrab`) changes the length of every selected note by the same amount, snapped; the **left edge** moves the start, keeping the end. Never shorter than one grid step (1/64 note with the grid off).
- **Right-click a note** deletes it; **right-drag** deletes every note it crosses (FL). **Delete** deletes the selected notes. Right-click on empty grid opens the panel menu (grid, quantize, scale, ghost notes; ux-backlog "Grid settings where the grid is").
- **Arrow keys** (panel focused, DRAFT): Up/Down transpose the selection a semitone, Shift+Up/Down an octave; Left/Right move it one grid step.
- **Copy, Cut, Paste, Duplicate** (Ctrl+C/X/V/D) act on notes while the Notes panel is focused: Paste puts the notes at the playhead (snapped), Duplicate right after the last selected note ends, rounded up to the grid so a bar's notes repeat on the next bar. They act on clips everywhere else, as before.
- **Undo:** every gesture is one undo step, in the song's undo.

### Velocity (8.1)
- **The velocity lane** under the grid (`size.notes.velocity`, DRAFT 64 px, at most a quarter of the panel) has a **stalk** per note at its start, as tall as its velocity (1–127), the selected ones lit. Drag a stalk up or down: it, and every selected note if it's one of them, change by the same amount; Ctrl for fine moves; the value shows beside the stalk while dragging. Stalks are grabbed within `size.edgeGrab`. Drag across empty lane space draws a line: every note it crosses takes the line's value there (Pro Tools' pencil).
- **Notes show their velocity** as their fill's strength (Logic): soft notes are faint, hard ones solid.

### Quantize, scale, ghost notes (8.2)
- **Quantize** (**Q**, DRAFT; *Edit ▸ Quantize*, and the panel's right-click menu): moves the starts of the selected notes (all notes if none are selected) to the nearest grid line, by the **quantize amount** (*Quantize amount* in the panel menu: 100%, 75%, 50%, 25%; DRAFT default 100%). Lengths are kept (Live's default). With the grid off, it uses 1/16. Anywhere but the Notes panel, Q quantizes every note in the selected MIDI clips (pattern clips skipped), at the song's grid, with Auto meaning 1/16 there (the arrangement's zoom is too coarse to judge it). One undo step.
- **Input quantize:** *Quantize recorded notes* in the panel menu (DRAFT off): notes recorded from the keys land on the grid (Auto and Off: 1/16; a grid coarser than a beat: one beat, Tracktion's coarsest), at the quantize amount, lengths kept. Saved with the song, like the grid.
- **Scale highlighting:** *Scale* in the panel's right-click menu (*No scale*, or a root C…B and a scale: Major, Minor, Harmonic minor, Dorian, Mixolydian, Major pentatonic, Minor pentatonic, Blues) shades the rows in the scale (`notes.rowScale`) and the root's rows more strongly (`notes.rowRoot`). Notes outside it aren't changed or blocked (scale-locked drawing is *Not covered*). Saved with the song (it's the song's key).
- **Ghost notes:** the notes of every other MIDI clip (not pattern clips: their drum hits would only clutter the rows), on any track, where they play against the shown clip, drawn faintly in their track's colour behind the clip's own (the `arrangement/notes/ghost` style), with *Show other clips' notes* in the panel menu (DRAFT on). For a beat row, the pattern's other rows are its ghosts (8.3). **Double-click a ghost note** opens its clip (or row): its first click draws a note, as any click on empty grid does, and the double-click takes that note back. Ghosts can't be edited.

### Beat rows, Samplers and MIDI files (8.3)
- **A beat row in the Notes panel** shows the row's on-steps as notes, one step long, at pitch 60 + the step's Pitch (so the Sampler's Root key plays the sample as it is), with the step's velocity. Editing writes back into the pattern, so the Beat view and every clip of that pattern follow: adding a note turns that step on with its pitch and velocity; moving changes its step and pitch; deleting turns it off; the velocity lane sets step velocity. Steps are always one 16th long and one per step: lengths can't change and a note moved onto another step replaces it. The ruler shows the pattern's own beats (1.1–1.4). Right-click a row's name in the Beat view ▸ **Edit in piano roll** selects that row and shows it in the Notes panel.
- **Samplers:** a MIDI track whose instrument is a Sampler marks its Root key on the keyboard, so you can see which key plays the sample as recorded.
- **Export MIDI file…:** right-click a MIDI clip (not a pattern clip) ▸ *Export MIDI file…*, or *File ▸ Export MIDI file…* with a MIDI clip selected: a Standard MIDI File, format 1 at 960 PPQ: a first track with the song's tempo and time signature at the clip's start, and a second with the clip's notes from its start, named after the clip. Velocities and lengths are kept to the tick.
- **Import MIDI file…** (*File ▸ Import MIDI file…*, or drop a `.mid` from Explorer on a MIDI track's lane): each file track with notes becomes a MIDI clip at the playhead (or where it was dropped, snapped), the first on the selected MIDI track and the rest on new empty MIDI tracks below it, named after the file and track. Notes keep their positions in beats (so they follow the song's tempo; the file's tempo isn't applied, DRAFT). One undo step. A file that isn't a MIDI file says so in the status strip.

## Technical design
- **`src/engine/Notes.{h,cpp}`**, no UI, tested:
  - `struct Note { NoteId id; double start, length; int pitch, velocity; }`, beats from the source's start.
  - `class NoteSource` (interface): `notes()`, `add (Note)` → id, `change (vector<Note>)` → their ids afterwards (a batch, so moving several step notes can't overwrite each other halfway; a clip's ids don't change, a beat row's are steps), `remove (ids)`, `range()` (its beats, for the dim outside), `songOffset()` (where its beat 0 is in the song, for the ruler, grid and ghosts), `fixedLength()` (0, or a step for beat rows), `pitches()`, `audition (pitch, velocity)`, `name()`, `edit()`, `track()`.
  - `ClipNotes` (a `te::MidiClip`): ids are the `MidiNote` objects; beats are content beats (`getContentBeatAtTime`), so a trimmed clip keeps its notes in place. Auditions are Tracktion's guide notes (`playGuideNote`, released after 100 ms by the track itself).
  - `RowNotes` (a beat track, a pattern, a row's Sampler): ids are step indexes; a change turns all old steps off, then all new ones on (values from `Beat.h`'s step helpers).
  - `quantized (notes, gridBeats, songOffset, amount)` (pure), `quantizeBeats (edit, time)` (the song's grid, Auto and Off as 1/16) and `quantizeClips (edit, clips)`; `scales()` and `inScale (pitch, root, scale)`; `NotesSettings` (`quantizeAmount`, `quantizeInput`, `scaleRoot`, `scale` (saved by name), `ghosts` as our properties on the Edit, not undoable, like the grid).
  - `exportMidiFile (te::MidiClip&, juce::File)` and `importMidiFile (te::AudioTrack&, juce::File, te::TimePosition)` through `juce::MidiFile`: ticks = beats × 960; import reads each track's note-on/off pairs (`MidiMessageSequence::updateMatchedPairs`), converting ticks by the file's PPQ.
  - **Input quantize** (`applyInputQuantize`, from `Transport::toggleRecord`) sets each MIDI input's Tracktion record quantisation (`MidiInputDevice::quantisation`: type from `recordQuantisationType (quantizeBeats)`, the amount, note-offs not quantized) when Record starts, so the recorded sequence comes in quantized (Tracktion's own `applyQuantisationToSequence`); off sets the type to "(none)".
- **`src/ui/NotesView.{h,cpp}`**: the panel's component (header, ruler, keyboard, grid, velocity lane) on a `NoteSource` it rebuilds when the selection changes or the shown thing goes away (`SongWatcher`). Gestures draw a preview and commit once on mouse-up as one undo step. Auditions go to the source (`audition`), so nothing new runs on the audio thread.
- **Grid** is the song's `Grid` (editing.md 7.5) with Auto judged at the panel's own zoom; snapping counts song beats, so a clip starting off the bar still snaps to the song's grid. The grid menu is shared with the arrangement (`gridMenu`).
- **Commands:** *Quantize* (Q), *Import MIDI file…*, *Export MIDI file…*, *Show panel: Notes*; Delete, Select all, Copy, Cut, Paste and Duplicate ask the focused panel first (`dockHost.getFocused() == "notes"`).
- **Theme (every visual a style, CLAUDE.md):** the panel draws in the arrangement's zone, so it looks like the lanes. Roles (DRAFT Graphite values, inherited by every preset) `notes.rowBlack` (#00000038), `notes.rowScale` (accent@0.07), `notes.rowRoot` (accent@0.16), `notes.outside` (#00000059), `notes.key` (#D9DBDF), `notes.keyBlack` (#1A1B1E), `notes.root` (accent); sizes `size.notes.row` (12), `size.notes.keys` (56), `size.notes.velocity` (64). Style elements: `arrangement/notes/note` (the `clip` part: fill strength, radius, outline, glow, track colour or not), `arrangement/notes/keys` (the `header` part behind the keys), `arrangement/notes/velocity` (the `ruler` part: the lane's well); the grid lines, ruler and playhead are the arrangement's own (`arrangement/grid`, `arrangement/ruler`, `arrangement/playhead`), so one edit reaches both. Notes use the track colour when the theme's clips do, else `clip.midiFill`, at 35–100% strength by velocity; the selected are outlined by the `selection` part. Ghost notes (8.2) are their own element, `arrangement/notes/ghost` (the `clip` part; its `fill` is the ghosts' strength, Graphite 0.18 DRAFT, and its radius and outline apply), in the other clip's track colour when the part says so, else `clip.midiFill`.

## Not covered
- Controller lanes (pitch bend, mod wheel, CC) and note expressions / MPE.
- Chord and arpeggiator tools, strum, scale-locked drawing (only highlighting), note slides and portamento.
- Folding to used rows, a split-note tool, editing several clips at once (ghosts are read-only), looped MIDI clips' repeats (a loop shows its source only).
- Quantize of note ends, swing and groove templates, humanize, a catch range.
- Applying a MIDI file's tempo map to the song; exporting several clips, a track or the whole song as one file; MIDI file type 2 beyond its first track.
- Step lengths other than one 16th, and steps beyond 16, for beat rows (Beat II, 19.1).

## Tests
- **Notes (8.1):** on a MIDI clip, add three notes, move two by +1 beat and +2 semitones, resize one, delete one; each is one undo step and undo restores the notes exactly; a trimmed clip's notes keep their content beats; velocity change by delta clamps to 1–127.
- **Quantize (8.2):** notes at 0.1 and 0.9 beats with 1/4 notes quantize to 0 and 1; at 50% to 0.05 and 0.95; lengths unchanged; input quantize maps 1/16 to Tracktion's "1/4 beat" and sets the amount; scales: C major holds C, D, E and not C#; A minor's root is A.
- **Beat rows (8.3):** a row with steps 0 and 4 on (pitch +2 on step 4) shows notes at beats 0 and 1, pitches 60 and 62; adding a note at beat 2 turns step 8 on; moving notes at steps 0 and 4 by one step to 1 and 5 keeps both (no overwrite halfway); deleting turns the step off; a velocity edit is the step's velocity; the schedule plays the edits.
- **MIDI file round trip (8.3):** export a clip with notes at odd ticks, lengths and velocities, check the bytes start `MThd`, format 1, 2 tracks, 960 PPQ; import into a new song: the same notes, velocities and lengths to the tick; a type 0 file imports; a non-MIDI file is refused.
- **Source rule:** `NotesView` uses no hard-coded colours (the existing source-rules test).
- **Audit:** `tools/audit.ps1` shoots the Notes panel in Graphite and two other presets at 150%.

## Steps
- **8.1** Notes panel, `NoteSource` and `ClipNotes`, drawing, select, move, resize, delete, velocity lane, copy/paste/duplicate, arrows, keyboard audition, presets gain the panel.
- **8.2** Quantize (notes and input), scale highlighting, ghost notes.
- **8.3** `RowNotes` and Edit in piano roll, Sampler root key, MIDI file export and import (menu and drop).

## Taste items for the playtest (DRAFT)
1. **The tool:** one smart tool; click draws, right-click deletes (FL), Ctrl-drag boxes. Alternative: Live's select-by-default with a Draw mode on B.
2. **Shortcuts:** Q quantize, arrows nudge/transpose, Ctrl+Shift+wheel zooms pitch.
3. **Keyboard strip's look:** flat keys from `notes.key` / `notes.keyBlack`, C labels.
4. **Where the panel sits:** a tab beside Devices in Arrange, Essentials and Beatmaking.
5. **Note colours:** the track's colour, strength by velocity; the selected outline in the accent.
6. **Defaults:** new notes velocity 100, last-drawn length, quantize amount 100%, ghosts on (at 18% strength), input quantize off.
