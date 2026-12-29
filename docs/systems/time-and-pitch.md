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


For 22.4 (looked up 2026-12-29, search summaries; Bitwig and FL 2025 from 22-first-song.md's table):
- **Tempo from the length:** Live takes a short sample for a well-cut loop of 1, 2, 4, 8 or 16 bars. FL's *Detect tempo* suggests one and has you pick the range, because half and double are the usual mistake ([guide](https://slimegreenbeats.com/blogs/music/how-to-detect-the-tempo-of-a-sample-in-fl-studio-20)). Every guide's cure for a wrong guess: count the bars, or tap.
- **Reverse:** Live writes a new, reversed file into the song's folder and mirrors the warp markers and the loop with it, so a marker stays on its moment of the sound ([manual](https://www.ableton.com/en/manual/clip-view/)). FL 2025 has it per clip.
- **Ours differs:** Live applies its guess; ours is a button that says what it would do, both readings when half and double both fit, and nothing without hits that keep time.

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

### Finding its tempo (22.4)
While nobody has said a clip's tempo (not its file, not you), a line under *Its tempo* offers what its length says, as buttons: **4 bars at 92**.
- **From the length:** what the clip plays (its loop, or its trimmed part) taken as 1, 2, 4, 8 or 16 bars of the song's metre, where that gives 70 to 180 BPM. Half and double can both fit (4 bars at 80, 8 at 160): both are offered, the one nearer the song's tempo first.
- **Only for a loop:** at least three hits after the start, and three in four of all of them on that tempo's sixteenths, straight or in triplets (DRAFT). A one-shot, a held chord or loose playing gets no offer.
- **Never by itself.** A click sets the tempo and turns Follow tempo on (DRAFT), one undo step. Until then nothing about the clip changes. The Audio panel's right-click has the offers too.
- A clip that began to follow with no known tempo, or was put in a cell, plays as at the song's; it still counts as not said, so the offer stays. Warp markers take it away.
- **Tap** (beside Half and Double; an action, so a key or a pad can do it): tap along as it plays. From the fourth tap its tempo is set, better with each one; two seconds without a tap starts again. If the tapped tempo is within 3% of one that makes the clip whole bars, it's that one exactly; otherwise it's a whole number (DRAFT). What's counted is the sound's own time, so it's right while the clip is already being stretched. Like typing, it leaves Follow tempo as it is.
- **Limits:** a loop with silence left at its end, as many MP3s have, reads slightly slow or gets no offer: trim it, or tap.

### Reverse (22.4)
- **Reverse**, a switch on each audio clip: the stretch it plays now is played backwards. Its place, length, tempo, pitch, level, fades and name stay; a loop keeps looping, so a clip that ends part of the way round starts there.
- **Warp markers** stay on their moments of the sound, mirrored with it, also while Follow tempo is off. Slices, hits, joins and exports take the sound as it's heard.
- Works on every selected clip, as one undo step; if some are reversed already, the rest join them. In the Audio panel, in *Time and pitch*, and as an action.
- Off again is the same sound, sample for sample.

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
- **Reversed** is a file of its own, `<name> reversed.wav` in the song's `assets`, written before the clip changes (an hour of stereo takes a few seconds, and the window waits). So everything that reads a clip's file needs no special case. Tracktion has a switch for it; it isn't used, because it makes the file in the background and a clip is silent until then, in an export too. The clip remembers which file is the other way round (`wwdOtherWay`) and goes back to it; brought to another song, where that file isn't, it's written again.
- **The offer and the taps** are `src/engine/LoopTempo.h`, plain sums on a length and the hits the panel has found. `TapTempo` is for anything else that's tapped (the transport's tempo).
- **Limits:** a clip's picture spreads a tempo change inside it evenly, though it plays right; take lanes draw takes unstretched.
- An unstretched clip at its own pitch must play bit for bit as it does now.

## Connections
clips.md, session.md, browser.md, song-parts.md (a brought clip keeps its settings), bounce.md, takes.md, editing.md (split, trim and fades on a stretched clip), timeline.md (tempo changes), help.md.

## Not covered
Key detection, formant controls, slicing (17), repitch mode.

## Tests
A tone in a clip that follows a doubled tempo keeps its pitch and halves its length; transpose moves its pitch and not its length; an onset pinned by a marker sounds on its beat; an untouched clip renders the same samples as before; save and reopen; undo; a cell stays in time.

Tempo from the length: loops of 1, 2, 4 and 8 bars from 70 to 180 BPM are offered theirs, first when the song is near it; a one-shot, a held note and loose hits get none; nothing changes until it's taken. Taps give the tempo at any play speed. Reverse: the render is the old one backwards, for a trimmed clip, a loop that ends part of the way round, a followed tempo and a marker; twice is the file it was; undo, and in another song.
