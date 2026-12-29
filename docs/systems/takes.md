# Takes, punch and overdub (roadmap 12.1, 12.2)

Status: **DRAFT by Claude**, built 2026-12-23 in the overnight run. Taste choices are marked DRAFT.

## Purpose
You rarely sing or play a part right the first time. Without takes you record over the last try and lose it, or stop, rewind and re-arm between tries. Here the song goes round, every try is kept, and you pick the best bits.

## Pillars served
6 (loop takes and comping), 8 (nothing you played is lost), 10. Strains none.

## Prior art
From general knowledge of these programs, not looked up tonight; check before leaning on a detail.
- **Pro Tools:** loop record makes a take per pass; playlists hold them under the track; select a part of a playlist and send it to the main one. QuickPunch drops in and out while playing.
- **Ableton Live 11+:** take lanes under a track, silent; a selection in a lane is copied up to the track as an ordinary clip. MIDI and audio alike. Overdub adds notes to the playing clip; Capture MIDI makes a clip of what was just played.
- **Logic:** Quick Swipe: drag across a take to use that part, with crossfades made for you.
- **FL Studio:** notes recorded round a pattern are added to it.
- **Borrowed:** Live's model (lanes hold clips, the track holds copies), Logic's swipe and automatic crossfades, FL's adding for beat tracks, Pro Tools' punch range. **Not borrowed:** a separate comp object that must be flattened (Tracktion's own comps are one, and need its project files): here the result is always plain clips you can move and trim.

## Behaviour
- **Recording round the loop:** with Loop on, Rec starts at the loop's start and goes round until you stop. Each pass is a take. The last pass that got (nearly) all the way round plays (DRAFT); a scrap under half a second or a tenth of the loop is left out. The take lanes open. (Changed: Rec used to turn Loop off.)
- **A pickup** (2026-12-29, Stephen's note of the 27th): what you play in the count-in is recorded too, round a loop or not. The clip starts where you came in (notes: on that beat; sound: at the first thing louder than -36 dBFS, DRAFT) and plays before the last whole pass, up to whatever is on the track before it, which it never replaces. Nothing played there: the take starts at the loop, or the playhead, as before, and the quiet count-in is under the audio clip's left edge. A note or sound up to 0.15 s early isn't a pickup. Not with Punch, nor for notes added live (Overdub, beat tracks). A loop under 2 s has no count-in. Stop in the count-in records nothing. (If a device goes mid-take, Tracktion cuts the notes itself, and a pickup in notes round a loop is lost.)
- **Recording over a clip** keeps the old one: it becomes a take, the new one another, and the new one plays. Nothing there before: just a clip, no lanes.
- **Take lanes** sit under their track. The header's **T** (there once a track has takes) or *Show takes* shows and hides them. A lane's parts that play are bright, the rest faint.
  - **Drag across a take** to play that part (snaps to the grid, Alt for free); **double-click**, or **Use**, for all of it. Audio pieces from different takes get a 10 ms crossfade (DRAFT); a piece beside one from the same take joins it.
  - **Click a take** or its header to select it: it gets the selection outline, and clips, points and a stretch of time let go. Delete deletes it and F2 renames it (or double-click the name). Right-click or **x**: delete the take, or all of them; what plays stays. A take whose lane is hidden is never selected.
- **Punch** (transport button): Rec records only inside the loop range, from wherever you start; audio under it is silent inside the range only. With no range yet it takes the bar at the playhead. Punch wins over Loop for that recording. Only what was recorded replaces what was there: pressed while the song plays inside the range, the take starts where you pressed it (2026-12-29; it used to leave a hole). Pressed past the range, or with less than half a second of it left, Rec goes back to a second before it (DRAFT), playing or not. Playing with Loop on, playing begins again from the same place and runs straight through the range.
- **Overdub** (transport button): recorded notes go straight into the clip under the playhead as each key is let go, and play from the next time round; hitting the same note in the same place replaces it. No clip there: one is made, growing a bar at a time. Controllers and pitch bend are added too, so you can record just the mod wheel over a part. Input quantize applies. Audio tracks are unaffected. **Beat tracks always overdub** (DRAFT): their clip is a pattern being built.
- **Capture what I just played** (`transport.capture`): the last stretch played on an armed MIDI track, though Rec wasn't on, as a clip. On a beat track the notes go into the pattern, as recording there does: where they were heard, or from the playhead on if the song is stopped (DRAFT). A frozen track can't be armed, so it gets nothing.
- While a take is recorded, Undo, Redo and *Delete track* wait, and its track's input can't be changed: any of them could take the recording's track away and the recording with it. A MIDI device plugged in or out meanwhile is noticed once you stop.
- One recording is one undo step. Punch, Overdub and the takes are saved with the song.

## Connections
- **Actions:** `transport.punch`, `transport.recordAdds`, `transport.capture`, `track.showTakes`, `take.next` and `take.previous` (2026-12-23: the selected track plays all of the take after, or before, the one that plays most now, round the end; for hearing them one after another from the keys; with the lanes showing, the take it goes to is selected), `take.use`, `take.delete`, `take.deleteAll`. **Styles:** element `arrangement/take` ("Take"), a clip part; headers use `arrangement/header`. **Undo, saving:** lanes are part of the track's state (`WWDTAKES`); older songs have none. **Timeline:** takes stay on their bars when the tempo changes, and are cut, moved and copied with a section, as the clips on the track are (2026-12-23: `keptClips` in Timeline.cpp, one list with a frozen track's clips). **Solo, routing, export:** lanes never play, so nothing to do. **Recovery:** a take cut off by a crash comes back as one long clip, only where it was meant to go: a punch inside its range, and not over what lies under a count-in.
- **Design:** `src/engine/Takes` (lanes, using parts, cutting a recording into passes) and `src/engine/Recorder` (starting, stopping, punch, adding). Round a loop Tracktion records one long file; the passes are offsets into it, so no copies are written. Tracktion records from the end of a count-in, so `Recorder::recordCountIn` swaps its recordings, as the count-in begins, for ones that start at once. Before Rec round a loop with a count-in, `rollInToLoop` puts the playhead ahead of the loop and waits for it to hold: Tracktion's own way could be undone by a block of sound arriving at the wrong moment, and the take then began with no count-in (2026-12-29).

## Not covered
- Punching MIDI: the notes already there are heard through the punch.
- Capturing audio you didn't record. Loop and punch at once. Auditioning a take without using it.

## Tests
- `TakesTest`: lanes, swiping, joining and crossfades, saving, cutting MIDI passes, adding notes; and the app's own Rec and Stop with audio coming in: over a clip, round a loop, a loop under 2 s, punch (over audio: from before, inside and past the range, playing or not, Loop on or off, comparing what plays with what was recorded), pickups in a count-in; `RecoveryTest`: a punch cut off by a crash.
- **Playtest:** a real loop recording on the Scarlett; overdubbing from the KeyLab (live MIDI is not covered by a test); capture; whether a join is ever audible.
