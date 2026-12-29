# Time and pitch (roadmap 15.1–15.4)

Status: **DRAFT by Claude**, 2026-12-23, for the overnight run. Built (2026-12-23), not yet heard by a person. Taste choices are marked DRAFT.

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
- **Its tempo:** the BPM the sound was made at. Read from the file's loop information or a BPM in its name ("120bpm"); otherwise typed, or set with half and double. Never guessed silently: a clip whose tempo isn't known is taken as being at the song's when it starts to follow, so nothing changes until the tempo does.
- A clip made longer stops at the next one. What that takes off isn't lost: the next change of tempo starts from the whole again. A loop dropped in takes the room it needs, as any dropped sound does.
- **Transpose** in semitones (−24 to 24) and **Fine** in cents, whether or not it follows the tempo. Its length doesn't change.
- **Sound:** Melodic or Percussive (DRAFT default: Melodic).
- These sit in the clip's right-click and the Audio panel (below), and apply to every selected clip.
- **Stretch by hand** (tools.md, 22.2): dragging a clip's end with the Stretch tool sets its tempo to what makes the same sound fit (`stretchSound`, ClipTime.h).
- **Session cells** (session.md) use the same settings, but always follow the tempo: the grid counts in beats. A sound whose tempo isn't known is taken as being at the song's when it's put in.
- As named actions: Follow tempo, Half and Double its tempo, up and down a semitone or an octave, Percussive sound, Clear warp markers. One submenu, *Time and pitch*, holds them wherever an audio clip has a right-click (`addTimeAndPitch`, `handleTimeAndPitch`, src/ui/AudioView.h).

### Warp markers (15.1)
- **The Audio panel**, a tab beside Notes, shows the audio clip last selected, large. Double-clicking an audio clip opens it. The ruler and grid are the song's, where the clip has them; what the clip doesn't play is dimmed; its hits are ticks under the ruler, found in the background.
- **Properties** beside it (the shared shell, without Adjustments): Tool has Time and Pitch; Settings has the clip's name, colour, Repeat and Gain. Changes go to every selected audio clip.
- Wheel scrolls, Ctrl+wheel zooms at the mouse, a click on the ruler moves the playhead (not for a cell).
- **Tools** along the top (tools.md "Audio"): Pointer, Marker and Split.
- Double-click makes a marker (on a transient if one is near); drag it to move that moment of the sound to a beat, on the grid (Alt for free); double-click one to remove it. The sound between markers stretches.
- Markers turn Follow tempo on, and only count while it's on.
- The sound beside a marker stretches or squeezes at most four times over.

### Synced preview (15.2)
- A **Sync** switch by the browser's preview volume. On (the default, DRAFT), a sound with a known tempo previews at the song's tempo, starting on the next beat while the song plays. Clicking its waveform starts from the beat clicked.
- Dropped on an audio track, a loop with a known tempo comes in with Follow tempo on (DRAFT), unless Settings ▸ Sounds ▸ *Added loops follow the song's tempo* is off: then its tempo is known but it plays as it was made.

### Files that don't match (15.3)
- The first file dropped in a song whose sample rate differs from the interface's, and which the interface has, asks: switch, keep, or *Don't ask again* (Settings ▸ Audio turns it back on). Once a song, and never while it plays. A sound put in a Sampler or on a beat row doesn't ask: the Sampler converts it. Either way the sound plays at the right pitch.

### Live transpose (15.4)
- **Transpose what I play**, in an audio track's right-click, puts a **Pitch** device (stock-devices.md) first on the track, at 0 semitones and a 30 ms window (DRAFT). You hear yourself through it; what's recorded is the dry sound, and the take plays back through the same device, so it sounds as it did while tracking and can be changed or taken off later.
- The device's header says how far behind it runs, half its window: a shorter window is quicker, a longer one smoother.

## Under the hood
- **Signalsmith Stretch 1.1.0** (MIT), a submodule. Pinned there because it's the last version that stands alone; later ones need a second library.
- **How Tracktion uses it:** its stretcher slot is compiled for a library of a given interface. `src/engine/stretch/` holds a header with that interface, written over Signalsmith, on the engine's include path. Tracktion's code isn't changed.
- Playback stretches as it goes, read ahead off the audio thread, so a tempo change is heard at once and no stretched copies are written.
- **Markers** are Tracktion's (`WARPTIME`), read and written by `src/engine/ClipTime`. Tracktion's own reader of them can loop for ever on a large read, so a clip with markers uses its block-at-a-time resampler.
- **Synced preview:** the sound is stretched whole, off the audio thread, before it plays. `BeatClock` (Transport.h) says when the song's next beat is heard, and the preview starts on that sample.
- **Hits** come from `findOnsets` (src/engine/Onsets.h), which slicing (17) can use too.
- **Limits:** a clip's picture spreads a tempo change inside it evenly, though it plays right; take lanes draw takes unstretched.
- An unstretched clip at its own pitch must play bit for bit as it does now.

## Connections
clips.md, session.md, browser.md, song-parts.md (a brought clip keeps its settings), bounce.md, takes.md, editing.md (split, trim and fades on a stretched clip), timeline.md (tempo changes), help.md.

## Not covered
Key detection, formant controls, slicing (17), repitch mode.

## Tests
A tone in a clip that follows a doubled tempo keeps its pitch and halves its length; transpose moves its pitch and not its length; an onset pinned by a marker sounds on its beat; an untouched clip renders the same samples as before; save and reopen; undo; a cell stays in time.
