# M15 — Time and pitch

**Status:** built (overnight run, 2026-12-23), to playtest · **Needs:** 9.3's tempo map, [M14](14-look.md) (warp markers drawn in the finished look) · **Feeds:** [17 Beat II](17-beat-2.md) (slicing), [18 Jam](18-jam.md) (clips that follow the tempo).

**Goal, in plain words:** audio follows the song: a loop dragged in plays at the song's tempo and key, clip tempo and transpose are set apart, and you can transpose your input live while tracking. Uses Signalsmith Stretch, already pinned.

**Pillars:** 7, 4, 5.

## Steps
- [x] 15.1 Warp markers; clip tempo and transpose, independently (was 18.1). To playtest: how it sounds, by ear.
- [x] 15.2 Tempo-synced preview in the browser (was 18.2).
- [x] 15.3 **Files that don't match the song:** on drop or import, read the file's sample rate and offer to switch the song to it ("Don't ask again"); BPM and key detection if reliable enough (not built: a stated tempo is read, nothing is guessed).
- [x] 15.4 Live input transpose while tracking, latency shown, dry take kept (was 18.3). `[F]` for latency.

## Backlog
- **Eighth-note metres and groupings** (7/8, 6/8, 5/8; 7/4 as 3+4 or 4+3, with accents), probably in a pop-up of their own (9.0 playtest, 2026-12-11; 9.3 left them out, 2026-12-15, timeline.md decision 5). Tracktion counts a beat as the signature's bottom note, while our grid, Notes panel, quantize and Beat view count quarter notes, so a 4/4 loop in a 7/8 bar would play twice as fast. Needs one meaning of a beat everywhere (an engine patch or a translation layer: research first, likely Fable). Also the grid menu's ratios in a nested submenu. *Spec gap, L.*
- **On drop or import, read the file's sample rate and offer to switch the song** to it, with "Don't ask again"; BPM and key detection maybe later (unreliable) (a friend's look). *Spec gap, M.* → 15.3.
- **Finer placing of tempo and signature changes** (later): today a signature change moves a whole bar at a time and a tempo change a whole beat. Wanted: a signature change on a beat or subdivision, or free, and tempo changes finer than a beat. Whether the engine can start a signature mid-bar is unchecked; check that first. *Spec gap, M.*

- **A stretched sound can miss a block when the computer is busy** (push 2, session G, 2026-12-24; on 29 December its assertion hung one test run here, in *A muted cell is silent*, and the same tests passed twice after): Tracktion's read-ahead stretcher (`ReadAheadTimeStretcher::popData`) can find its input just taken by its own background thread, and gives less than was asked. Seen once, as a failed `assert` that stopped a Debug test run (*Rec during a jam*, TakesTest); a Release build would play a very short gap instead. Tracktion's code: look for a newer version that fixes it before patching. *Bug, S.*
- **The Audio panel, revisited as a whole** (Stephen, 2026-12-27): it needs fleshing out. Above all something like Notes' adjustments and layers, for audio; Ableton's sample editor is the sort of thing he means. It has no tools yet, and clip gain sits under Properties' *Settings* tab, not *Tool*, which reads as missing. When it's done, walk through each window's Properties with him. *Change of mind, L.*
- **Drag an audio clip longer than its audio** (Stephen, 2026-12-27): when a sound is shorter than he wants, its end should still drag further. Past the end is silent by default; he also wants to be able to stretch the sound instead, and a switch to repeat it, perhaps with modes as a sampler has (forward, mirrored). Today only *Repeat clips* fills past the end. *Spec gap (clips.md), M.*

## Open questions
- None waiting on Stephen.
