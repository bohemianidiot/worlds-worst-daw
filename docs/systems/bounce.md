# Freeze and bounce in place (roadmap 12.6)

Status: **DRAFT by Claude**, built 2026-12-23 in the overnight run. Taste choices are marked DRAFT.

## Purpose
Big instruments and long effect chains use up the computer. Freeze plays a file instead until you want to change something. Bounce commits a track, or a stretch of it, to audio you can cut and drag.

## Pillars served
6 (tracking and mixing like Pro Tools), 8 (nothing is lost: everything a frozen track had comes back). Strains none.

## Prior art
From general knowledge of these programs, not looked up tonight; check before leaning on a detail.
- **Ableton Live:** Freeze Track greys the devices and plays a file, sends and fader still live; Flatten makes it permanent.
- **Logic:** Bounce in Place writes to a new track and mutes or deletes the source; Freeze has "source only" and "with plug-ins".
- **Pro Tools:** Track Freeze and Track Commit, up to a chosen insert, with or without sends.
- **Borrowed:** Live's line (before the fader and sends, so you can still mix), Logic's new track with the source muted. **Not borrowed:** choosing an insert to freeze up to; tail and source options (settings candidates).

## Behaviour
- **Freeze** (header right-click, `track.freeze`; ticked while frozen): each selected track's clips are replaced by one, *<Track> (frozen)*, and its devices switch off. Fader, pan, sends and their automation still work. Freeze again brings the clips and devices back exactly. Until then nothing new goes on the track: it can't be armed, and clips, sounds, takes and rack chains don't land on it.
- **Bounce to a new track** (`track.bounce`): the same file on a new audio track under the source, with its colour, level, pan, sends, output, group and solo. The source is muted, not deleted. Automation of its level and pan comes along on the new track (DRAFT). A level or pan that a macro, LFO or the like moves is written into the file instead, as what moves it stays behind, and the new track's starts at 0 dB and centre; its pre-fader sends then carry the movement too. With a stretch of time selected in the arrangement, only that stretch is written, and it's cleared from the source instead.
- Both write from the first clip to the last plus what the track's devices need to ring out (as an export, export.md) (a stretch: exactly its length), 32-bit, to the song's `assets/`. A progress window with Cancel covers the app meanwhile. A cancelled one leaves nothing.
- Each is one undo step. Buses and groups can't be bounced: export their stem.
- Tracks inside a group or keyed by a sidechain sound as they do in the song.

## Connections
- **Actions:** `track.freeze`, `track.bounce`. **Saving:** what a frozen track had is in its state (`WWDFROZEN`). **Export:** shares `RenderBatch`, `Exporter` and `RenderRoutes` (export.md). **Selection:** acts on all selected tracks. **Styles:** none new.
- **Design:** `src/engine/Bounce`. Tracktion's own freeze isn't used: it refuses a track that goes to another track, so nothing in a group could freeze. `TrackRender` switches off the strip's own plugins while the render's graph is built and until it's done; `updateAudibility` waits while a song renders.

## Not covered
- Automated and modulated sends keep their set amount on a bounced track. Freezing up to a chosen device. Freezing a bus.
- While a track is frozen: a tempo change or a moved section moves its kept clips too, but the frozen file plays at the old speed until you freeze again; trims and gain on the frozen clip are dropped on unfreezing.
- A Follower on a frozen or bounced track hears it before the fader, where it otherwise hears it after: with the fader away from 0 dB it moves by a different amount in the file. A Keys source stops moving a frozen track's fader, pan and sends, as there are no notes left to follow.
- A device switched on by hand on a frozen track works on the frozen file; unfreezing sets it as it was before.

## Tests
- `BounceTest`: what's in the file and what isn't, the new track's place, level, sends and output, a stretch of time, a moving fader, solo, nothing landing on a frozen track, freezing, unfreezing, undo and redo.
