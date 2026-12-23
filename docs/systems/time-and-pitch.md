# Time and pitch (roadmap 15.1–15.4)

Status: **DRAFT by Claude**, 2026-12-23, for the overnight run. Not built yet. Taste choices are marked DRAFT.

## Purpose
Audio follows the song. A loop plays at the song's tempo, tempo and pitch are set apart, a timing slip can be pulled onto the beat, and an input can be transposed while you record it.

## Pillars served
7 (time and pitch), 4 (loops as building blocks), 5 (Session cells that stay together).

## Prior art
Looked up 2026-12-23 (search summaries, not the full pages).
- **Ableton Live:** a clip is warped or not; warp markers pin points of the sound to the beat; transients are found on import and are where markers usually go; modes by material (Beats, Tones, Texture, Repitch). Automatic markers can land on the wrong transient, so guides say to check them ([manual](https://www.ableton.com/en/live-manual/12/audio-clips-tempo-and-warping), [Berklee](https://library.berklee.edu/node/339993)).
- **Bitwig:** each sound has an original tempo you can correct; stretch modes come in families, one of them unstretched ([guide](https://www.bitwig.com/userguide/latest/inspecting_audio_clips)).
- **Borrowed:** the sound's own tempo as a number you can correct, markers pinning sound to beat, a mode by material, off by default for recordings.

## Behaviour
### A clip's tempo and pitch (15.1)
- **Follow tempo**, a switch on each audio clip. Off (recordings, and any sound with no known tempo): it plays at its own speed, as today. On: it keeps to the song's tempo, tempo changes included, at its own pitch.
- **Its tempo:** the BPM the sound was made at. Read from the file's loop information or a BPM in its name ("120bpm"); otherwise typed, or set with half and double. Never guessed silently.
- **Transpose** in semitones (−24 to 24) and **Fine** in cents, whether or not it follows the tempo. Its length doesn't change.
- **Sound:** Melodic or Percussive (DRAFT default: Melodic).
- These sit in the clip's right-click and the Audio panel (below), and apply to every selected clip.
- **Session cells** (session.md) use the same settings; a cell that follows the tempo loops in time.

### Warp markers (15.1)
- An **Audio** editor, where the piano roll sits, shows the selected audio clip large, with its transients as faint ticks.
- Double-click makes a marker (on a transient if one is near); drag it to move that moment of the sound to a beat, on the grid (Alt for free); double-click one to remove it. The sound between markers stretches.
- Markers turn Follow tempo on.

### Synced preview (15.2)
- A **Sync** switch by the browser's preview volume. On, a sound with a known tempo previews at the song's tempo, starting on the next beat while the song plays.
- Dropped on an audio track, a loop with a known tempo comes in with Follow tempo on (DRAFT).

### Files that don't match (15.3)
- The first dropped file whose sample rate differs from the interface's offers to switch, with *Don't ask again*. Either way it plays at the right pitch.

### Live transpose (15.4)
- **Transpose input** on an audio track: −12 to 12 semitones, heard while monitoring. The added delay is shown beside it. What's recorded is the dry sound; the take gets the same transpose as a clip setting, so it can be changed or removed.

## Under the hood
- **Signalsmith Stretch 1.1.0** (MIT), a submodule. Pinned there because it's the last version that stands alone; later ones need a second library.
- **How Tracktion uses it:** its stretcher slot is compiled for a library of a given interface. `src/engine/stretch/` holds a header with that interface, written over Signalsmith, on the engine's include path. Tracktion's code isn't changed.
- Playback stretches as it goes, read ahead off the audio thread, so a tempo change is heard at once and no stretched copies are written.
- An unstretched clip at its own pitch must play bit for bit as it does now.

## Connections
clips.md, session.md, browser.md, song-parts.md (a brought clip keeps its settings), bounce.md, takes.md, editing.md (split, trim and fades on a stretched clip), timeline.md (tempo changes), help.md.

## Not covered
Key detection, formant controls, slicing (17), repitch mode, stretching by dragging a clip's edge.

## Tests
A tone in a clip that follows a doubled tempo keeps its pitch and halves its length; transpose moves its pitch and not its length; an onset pinned by a marker sounds on its beat; an untouched clip renders the same samples as before; save and reopen; undo; a cell stays in time.
