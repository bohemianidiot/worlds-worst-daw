# The Session grid (roadmap 18.1, 18.2)

Status: **DRAFT by Claude**, 2026-12-23, for the overnight run. The engine is built and tested; the panel isn't. Taste choices are marked DRAFT.

## Purpose
Jam with clips: a grid where each track is a column and each clip starts when you press it, in time. Then record the jam into the arrangement.

## Pillars served
5 (the other half of the arrangement), 4 (loops and beats are the clips), 9 (a panel like any other: dock it, float it, style it).

## Prior art
Looked up 2026-12-23 (search summaries, not the full pages).
- **Ableton Live:** launch modes (Trigger, Gate, Toggle, Repeat), a launch quantise for the set with a clip's own over it, legato, follow actions, a *Back to Arrangement* button ([manual](https://www.ableton.com/en/manual/launching-clips/)).
- **Bitwig:** launcher and arranger side by side; each track plays one or the other, never both; clips drag between them ([review](https://www.soundonsound.com/reviews/bitwig-studio)).
- **Logic:** Live Loops beside the timeline, in the same way ([comparison](https://www.musicradar.com/news/ableton-live-vs-bitwig-studio)).
- **Borrowed:** quantised launch with a clip's own setting, side by side, one source per track, a way back to the arrangement. **Not yet:** legato, follow actions.

## Behaviour
### The grid (18.1)
- **A Session panel**, and a **Session** workspace with it beside the arrangement (DRAFT layout). Columns are the song's tracks in their order, rows are **scenes**. A new song shows eight empty scenes (DRAFT); nothing is saved until something is put in.
- **A cell** holds one clip: its name, colour and a small picture of its notes or wave, with a launch button. A playing cell shows how far round it is; a waiting one blinks.
- **Press a cell's button:** it starts at the next launch point and the track's other cell stops there. With the song stopped, the song starts. **Press an empty cell's stop square,** or the one at the column's foot, and the track stops at the next launch point.
- **Launch: 1 bar** (DRAFT) in the panel's head: None to 8 bars, saved with the song. A clip can have its own, from its right-click.
- **A scene's button** launches its row. A track with no clip there stops (DRAFT). Scenes can be named, coloured, added, duplicated and deleted.
- **How a cell is launched** (right-click): Trigger, Gate (plays while held) or Toggle. DRAFT default: Trigger.
- **A cell loops** its whole length unless its loop is turned off.
- **Which one you hear:** a track plays its cells or its arrangement, never both. Launching takes the track over; its arrangement lane dims, and a **Back to arrangement** button shows on it and in the transport (all tracks).
- **Filling cells:** double-click an empty one on a MIDI or beat track for a new one-bar clip; drag clips between the arrangement and the grid (it copies, DRAFT), or between cells (it moves; Ctrl copies); drop sounds, MIDI files and clips from other songs. A selected cell opens in the Notes panel and the beat grid like any clip.
- Buses, groups and Main have no cells; a group's button launches its tracks' cells in that scene.

### Recording a jam (18.2)
- **Rec jam** in the panel's head, then play. What you launch is written to the arrangement as clips, where it sounded, over what was there. Turning it off or stopping ends it. One undo step.
- What's written is what was heard: a cell launched at bar 5 and stopped at bar 9 is a clip from 5 to 9, looping. Tracks you never launched aren't touched.
- From a track's first launch to the end of the jam, its lane holds only what it played: a stretch with nothing playing is left empty.
- When it ends, the tracks go back to the arrangement, so pressing Play plays the jam.

## Under the hood
Tracktion has the slots (`ClipSlotList`, `SceneList`), the launch timing (`LaunchHandle`, on the audio thread) and the switch (`ArrangerLauncherSwitchingNode`, `playSlotClips`). Ours: `src/engine/Session.{h,cpp}` (launch, stop, scenes, moving clips in and out, the jam recorder) and `src/ui/SessionPanel.{h,cpp}`.

**The jam recorder** reads each handle's played range on the message thread and notes starts and stops in beats. A launch can begin and end between two looks, so it must use the ranges the handle reports, not the time of the look.

**Tracktion's own ways, worked round in `Session.cpp`:**
- A launch always has a place on the beat count, never "at once": playback reads the place without checking there is one.
- Tracktion gives a track to its cells up to 0.1 s after one starts, and both sound until then. We do it 15 ms before.
- Going back to the arrangement waits for the cells to stop (a block or two), or Tracktion's timer would give the track straight back.
- Whether a track plays its cells is saved, so opening a song clears it, or a track could open silent. Exporting, freezing and bouncing put every track back first: they'd share the cells' launches.

A track's cells aren't among `track.getClips()`, so what lists a timeline doesn't see them. Audio in a cell plays at its own speed until 15's stretching.

**To check with the panel:** a cell across a song loop; split and duplicate on a selected cell; undo while one plays.

## Connections
docking.md (panel, workspace), clips.md and notes.md (editing a cell), beat.md, tracks.md (columns, groups), song-parts.md (drops), actions.md (every button is a named action, so keys and controllers can launch), bounce.md, help.md.

## Not covered
Legato, follow actions, recording straight into a cell, launching from a grid controller's lights, a tempo or time signature per scene.

## Tests
Launch lands on the next bar and the old cell stops there; None starts at once; a scene starts its row and stops the rest; a track plays one source, and goes back; a jam becomes clips at the right beats, including one shorter than a look, in one undo step; save and reopen; undo of adding, moving and deleting cells and scenes.
