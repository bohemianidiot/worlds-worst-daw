# The timeline: markers, song sections, tempo and time-signature changes, the loop (roadmap 9.3)

Status: **Draft by Claude**, 2026-12-15, written and built in one session from its handoff brief. **Playtested by Stephen 2026-12-15** (follow-ups in [M10](../roadmap/10-daily-driver.md)). The big behaviour choices were checked with Stephen before building (2026-12-15, below); the rest are DRAFT defaults, and the taste items are listed at the end.

## Purpose
A song has a shape (intro, verse, chorus, bridge), and until now the arrangement didn't know it. Stephen couldn't name a spot and jump back to it, couldn't see where the chorus starts, couldn't move or copy a whole section, and the song had one tempo and one time signature from start to end, so a slow intro, a tempo push into the last chorus or a bar of 3/4 couldn't be made. And Loop on/off wasn't remembered when a song reopened.

This step adds four things to the ruler: **markers** (numbered, named points you jump to), **sections** (named stretches of bars you see, select, loop, move and copy with what's in them), **tempo and time-signature changes** at a beat or bar that the ruler, grid, click, playback and export follow, and a **loop that's saved like the rest of the song**. They're also the frame later work stands on: a section is a range, so loop, punch (12.1) and export use it; tempo changes are the ground warping (15.1) stands on.

## Pillars served
- **5, the arrangement is the canvas** (the pitch's Timeline row: tempo/time-sig changes, markers and loop are Core).
- **6, Pro Tools-grade:** numbered markers you recall by number, as Pro Tools' memory locations; a tempo and metre you can change along the song, as its tempo and meter rulers.
- **7, time as a first-class control:** content stays on its bars when the tempo changes, which warping later builds on.
- **9, customisable:** marker and section names and colours are yours; which ruler rows show is yours.

## Decisions checked with Stephen (2026-12-15)
1. **Audio clips stay on their bar** when the tempo changes (their start moves with the bar; the audio plays at its own speed, since warping is 15.1). MIDI, markers, sections, automation and the loop stay on their bars too. *(Live, Logic, Cubase's musical mode and Tracktion's default; Pro Tools keeps audio at its time by default. The brief had said audio keeps its time; Stephen picked bars.)*
2. **Markers and sections are two things on two rows** (Pro Tools / Live markers for jumping; Studio One / Cubase / Logic arranger sections for shaping), not Reaper's one kind with an optional end.
3. **Dragging a section reorders the song** (Studio One): the section and everything in it moves, the song closes the gap behind it and makes room where it lands. Copying inserts too.
4. **Tempo changes are steps** (instant, at a beat). Ramps come with Time and pitch (M15); the engine already supports them, so nothing is thrown away.
5. **Time signatures with a quarter-note bottom only (x/4) in this step** (3/4, 5/4, 6/4, 7/4, a bar of 2/4). The engine counts a beat as the signature's bottom note (in 7/8 a beat is an eighth), while the grid, the Notes panel, quantize and the Beat view all count quarter notes; in x/8 bars a 4/4 drum loop would play twice as fast. Eighth-note metres come later with groupings (7/8 as 2+2+3, with accents), since they're the same problem (filed in [M15 Time and pitch](../roadmap/15-time-and-pitch.md)).

## Prior art
Research 2026-12-15 (searches listed under Sources; behaviour only, CLAUDE.md "Legal").

**What every leader has at its core:** a named point you can jump to and a tempo or metre that changes at a bar. Everything else (sections, ramps, render matrices) is built on those two. The most common complaints across all of them: content drifting off the bars after a tempo change; bar numbers that read wrong after a metre change; and no quick way to rearrange a whole song part.

- **Pro Tools (Stephen's DAW).** *Memory locations* (markers) are numbered 1–999; Enter on the numeric keypad adds one at the playhead; typing the number then `.` on the keypad recalls it, which is the feature Pro Tools users praise most. A location is either *Bar|Beat* (stays on its bar when the tempo changes; drawn as a chevron) or *Absolute* (stays at its sample; a diamond). Separate rulers for markers, tempo and meter, each showable or hideable. Audio tracks are sample-based by default (stay at their time), MIDI tick-based. A memory location can also store a selection and view settings, which makes the window powerful and cluttered. Complaints: typing a number that's taken overwrites a location without undo; keypad-only recall on laptops.
- **Ableton Live (his partner's).** *Locators* in the scrub area above the arrangement, added with Set (during playback too), jumped to by clicking or with the previous/next locator buttons; a locator can be the song's start. *Time-signature markers* sit in the same strip and move like locators; tempo changes are automation on the Main track (ramps for free, but hidden in a lane). Changing the tempo doesn't affect unwarped audio's playback: it stays put in seconds, so it slides against the beat ruler. Live has no sections; users rearrange with time selections and Insert/Delete/Duplicate Time (Ctrl+I, Ctrl+D), and ask in the forums for a way to move several locators with the song.
- **FL Studio (his partner's).** *Time markers* in the Playlist name a point and can set the song loop; tempo changes are an automation clip made from the tempo display (the manual advises against drawing them by hand); the time signature is a project setting, with markers able to change it. Older threads complain audio clips stretch on screen when the tempo changes.
- **Cubase:** the **Arranger track** is the leader for *repeating* parts: named events (A, B, Chorus) placed into an arranger *chain* that plays them in any order, then *flattened* into a real arrangement. Markers are separate and for navigation (the forum's own summary). Praised for trying arrangements without destroying anything; criticised as indirect (two steps: chain, then flatten).
- **Studio One (now Fender Studio Pro):** the **Arranger track** is the leader for *moving* parts: sections sit on the track and drag as blocks across every track; dropping one between others reorders the song (the rest moves to make room), Alt/Option-drag copies, and *Scratch Pads* hold alternative versions. The most praised of all rearranging tools in the threads we read; one complaint that it splits notes at the edges.
- **Logic Pro:** the **Arrangement track** (a global track) holds arrangement markers, eight bars long by default and named Intro / Verse / Chorus / Bridge / Outro from a list; drag one to move its section, Option-drag to copy, resize by its right edge. The *Marker track* is separate. The *Tempo track* holds the tempo map (steps and curves). Arrangement markers keep their time when the tempo changes; regions follow the bars unless locked.
- **Reaper:** **markers** (points) and **regions** (ranges) are separate kinds sharing one Region/Marker Manager (names, colours, numbers); number keys 1–9 jump to markers 1–9 by default; the **Region Render Matrix** renders each region as its own file, per track. Tempo and time-signature markers sit in the timeline, and the tempo envelope draws ramps.
- **Bitwig:** *cue markers* in the arranger's timeline, jumpable and launchable; time-signature changes are recent and limited; tempo by automation.

**Borrowed:** Pro Tools' numbered markers and recall by number (with Reaper's number keys 1–9, since neither of our users has a keypad habit to keep), and its separate rows for markers, tempo and meter; Studio One's section dragging (reorder by moving, copy with a modifier); Logic's eight-bar default section and its list of section names; Reaper's markers-and-regions split and rendering one region (export a section, below); everything staying on its bar when the tempo changes (Live's grid, Logic's regions, Studio One's arranger).
**Not borrowed:** Cubase's arranger chains (two steps where one drag works; maybe with Scratch-Pad-style alternatives later); Pro Tools' memory locations that store selections and views (clutter for a home studio), and its Absolute markers (everything follows bars, decision 1); Live's tempo-as-automation (tempo changes are tags you can see in the ruler, not a hidden lane; ramps later); FL's tempo automation clips.
**What the user can change (pillar 9):** marker and section names and colours; which ruler rows show; the defaults below (section length, section names, keys) are named constants or actions a setting and the shortcut editor (10.3) can take over.

## Behaviour

### The ruler's rows
- The ruler over the arrangement grows from one row to four (DRAFT order, top to bottom): **Sections**, **Markers**, **Tempo**, then the bar numbers (where the loop band and the playhead clicks already live). Each new row is `size.rulerRow` tall (DRAFT 18 px). The corner above the track headers names each row in faint text, beside the grid button.
- **Which rows show** is yours: right-click the corner or any of the three rows ▸ *Show sections*, *Show markers*, *Show tempo* (actions, below). Hidden rows take no space. Saved with the song, like the grid (not undo steps).
- **An empty row is folded into the bar numbers** (22.4, DRAFT): a row shows once it has something, and folds again when the last goes; Tempo's has something from the first change after bar 1, whose own values are in the transport. **Right-click the bar numbers** to add the first: *Add section here*, *Add marker here*, *Add tempo change here*, *Add time-signature change here*, the three *Show …* toggles, and *Grid ▸*. Turning a toggle on keeps that row open though it's empty; off hides it whatever it has.
- **Pointers and "here":** flags and tags show the pointing hand. The rows' *Add … here* items name the key of the action that does the same at the playhead (M for a marker).
- The bar numbers follow time-signature changes (bar 10 starts where the bars before it say), and so do the grid lines and snapping (below).

### Markers
- **Add marker** (**M**, DRAFT): a marker at the playhead: snapped to the grid when stopped, exactly where you tap while playing or recording (playtest, 2026-12-15). It takes the **lowest free number** from 1 and no name; its flag shows the number, then the name if it has one. Adding one where another already sits does nothing.
- **Jump:** keys **1–9** jump to markers 1–9 (DRAFT, Reaper's default), **`,`** to the previous marker and **`.`** to the next (DRAFT). Clicking a marker's flag jumps to it too. While playing, playback carries on from the marker, and in *Return to where Play began* mode Stop returns there (as Go to start does). Ignored while recording. While recording nothing that moves time is offered (tempo and signature edits, a section move or copy; the transport's tempo and signature fields grey out); markers, names, colours and new sections are fine.
- **Edit:** drag a flag to move it (snaps to the grid; Alt for free). Double-click a flag to rename it (Enter or clicking away keeps the name, Esc cancels). Right-click a flag: *Rename*, *Colour ▸* (the track palette; default the accent, `roles.accent`), *Delete marker*. Clicking a flag selects it (outlined); **Delete** removes the selected marker.
- Markers stay on their bar when the tempo changes (decision 1).

### Sections
- **Add section** (no key, DRAFT; *right-click the Sections row ▸ Add section here*, or the action): a section from the start of the bar at the playhead (or the click), **8 bars long** (DRAFT, Logic), shortened to stop at the next section. Sections never overlap. **Drag on empty space in the Sections row** draws one over the bars you drag across instead.
- **New sections** (Settings ▸ Arrangement): their length (1 to 32 bars, default 8), and *Number new sections and name them at once* (off): then Add section and a dragged one are called *Section N* with the name field open, instead of taking the list's next name. While you drag one out, the preview stops where the section will, at the next one.
- **Names:** a new section takes the next name from the list *Intro, Verse, Chorus, Verse, Chorus, Bridge, Chorus, Outro* by how many sections the song has (DRAFT, taste item 2); double-click its **name** to rename it (a double-click anywhere else on it loops it, below); right-click ▸ *Rename* offers the same list plus your own text.
- **Colours:** sections with the same name share a colour, picked from the track palette by the name (DRAFT), so every chorus looks alike; right-click ▸ *Colour ▸* overrides one section.
- **Select:** click a section; it's outlined, and clips and points are deselected (one kind of thing is selected at a time, as clips and points already are). A click elsewhere deselects. **Ctrl- or Shift-click selects several** (as on clips; Cubase's arranger track and Studio One do the same), and again takes one out. A plain click on one of them selects it alone. Delete, Duplicate, a drag, *Rename ▸* a listed name and *Colour ▸* act on all of them; Loop this section loops from the first one's start to the last one's end.
- **Resize:** drag either edge (snaps to bars). Only the label changes, never the clips under it; an edge stops at its neighbour.
- **Loop the section:** double-click a section (not on its name), or right-click ▸ *Loop this section* (an action: the selected section, else the one at the playhead): the loop range becomes the section's, and Loop turns on.
- **Move (reorder, decision 3):** drag a section's body. A line shows where it goes in: a bar boundary (DRAFT: any bar; a section edge within `size.edgeGrab` pulls the line to it, and a bar inside another section goes to that section's nearer edge, so sections never overlap). Moving later, the section ends at the line; moving earlier, it starts there. On release, the section and **everything in it** move there: clips on every track (split at the section's edges, so a clip hanging over an edge is cut, as Studio One does), automation points on every lane including Main (the curve's value at each edge is kept with a point, so the shape inside travels whole; a curved segment cut at an edge keeps its bend on each side, close to but not exactly its old shape), markers, and the section itself. The rest of the song closes the gap and makes room, so nothing is overwritten and the song keeps its length.
- **Several at once:** they're lifted out and put back together where dropped, in the song's order, and the rest of the song keeps its order around them. One undo step.
- **Moving only the label** (*Moving a section moves its music*, on by default; `section.movesMusic`, the Sections row's right-click, the section's Properties and Settings ▸ Arrangement): off, a drag, copy or Duplicate moves the block(s) alone, each keeping its distance from the first and cut at the next section that stays; if any has no place, nothing happens.
- **Previous / next section:** **Shift+,** and **Shift+.** (DRAFT, beside the markers' keys) move the playhead to the section before or after it, as Live's locator buttons do.
- **Properties:** a selected marker shows Name, Colour and Start; sections show Name, Colour, Start and Length (one), *mixed* values when they differ, and the music switch. Typing a Start moves it as a drag would; a Length changes only the label.
- **While dragging,** a move shows the grabbing hand and the line where it goes in; a copy drag shows the copying pointer and the copies' outlines too.
- **Copy:** **Alt-drag** a section, or **Duplicate** (Ctrl+D) with a section selected: the section and its contents are copied in where dropped (Duplicate: right after it), and everything after moves later by its length. The copy is selected.
- **Delete** with a section selected removes the section's label only, never the music under it (DRAFT; deleting a stretch of song with its contents waits for range selection, 9.4 / 12).
- **Tempo and time-signature changes stay where they are** when a section moves (DRAFT, Not covered): a section is the music, the tempo map is the song's frame.
- Every add, move, copy, resize, rename, recolour and delete is **one undo step**.

### Down the tracks
- **Marker guide lines** (on; *Show marker guide lines*, Arrangement's Properties or Settings ▸ Arrangement): a faint line down the lanes at every marker, in its colour (element `arrangement/markerLine`).
- **Section shading** (off; Properties or Settings ▸ Arrangement): a wash behind the lanes, in each section's colour or every other section (*Alternating bands*, in the text colour). Element `arrangement/sectionShade`; how strong is its fill alpha.
- **The playhead** runs through the ruler's rows too, not only the bar numbers and lanes.
- **The corner** over the track headers is one header column, with the rows' names and the grid button.

### Tempo and time-signature changes
- **The Tempo row** shows a tag at every change: the tempo (`120`, `♩` before it on the first) and the time signature (`4/4`). Bar 1 always has both: the song's starting tempo and signature, the same values as the transport's fields. A tempo and a signature change at the same beat read as **one tag on one line** (`140  3/4`, one tick), so neither looks later; each half is still edited, dragged and deleted on its own (Stephen's playtest, 2026-12-15).
- **Add:** right-click the Tempo row ▸ *Add tempo change here* (at the beat under the mouse, snapped to whole beats) or *Add time-signature change here* (at the bar under the mouse); or the actions *Add tempo change* / *Add time-signature change* at the playhead. A new tempo change starts at the tempo already playing there and opens its editor; a new signature change offers the signature list at once.
- **Select:** a click on a tag outlines it (element `arrangement/tempo`), dropping other selections, and Properties shows its tempo or beats in a bar; **Delete** removes it (not the first) and **F2** (or *Edit…*) edits it.
- **Edit:** double-click a tempo tag for a small field (type a BPM, 20–300 with two decimals, the engine's range; Enter sets it, Esc or clicking away cancels); double-click a signature tag for the list *1/4 … 16/4* (new ones are x/4, decision 5; an old song's x/8 change lists n/8 and keeps its bottom number, as the transport's field does). Right-click a tag: *Edit…*, *Delete*. The first tempo and signature can't be deleted or moved.
- **Move:** drag a tempo tag (whole beats) or a signature tag (bars). Clips, automation, markers, sections and the loop after it stay on their bars (decision 1).
- **What follows a change:** the bar numbers, the grid and snapping, the click (accent on each bar's first beat), the playhead's bars.beats readout, playback of every clip, and export. **Audio clips without warping** keep their speed: after a tempo change their starts move with their bars, and their ends land wherever their length says (decision 1).
- **A time-signature change keeps everything at its beat; the bar lines move** (as in Pro Tools, Logic and Live). Making bar 9 a bar of 3/4 (and bar 10 4/4 again) moves every later bar line a beat earlier against the music, so what sat on bar 10 beat 1 now reads bar 10 beat 2. Move a section to line things up again. Taste item 4.
- **The transport's BPM and signature fields** show the tempo and signature **at the playhead**, updating as it moves. Typing a value changes the change in effect at the playhead (the first one before bar 2). With no changes in the song, this is the song's tempo, as before.
- **Ramps:** none in this step (decision 4).

### The loop
- **Saved like the rest of the song:** turning Loop on or off, or changing its range, marks the song changed (`*` in the title), so it's saved, autosaved and comes back when the song reopens. *Bug fix:* before, changing only the loop left the song "unchanged", so closing without another edit lost it. It's still **not an undo step** (a playback setting, like the playhead), and the Beat view's borrowed loop still never reaches the file (arrangement.md).
- **Checked against the leaders:** Play inside the loop repeats it; Play from before it runs into it and repeats; Play from after its end plays on to the end of the song without jumping back (Pro Tools, Live, Logic). Shift-drag in the ruler sets the loop; dragging its ends moves them; *Loop this section* (above) and *Loop playback* set it from a section or clips.
- **Loop playback** (9.18, Ctrl+L, DRAFT): the loop goes round what's selected (the time, the clips, or in the Notes panel its selection, else the clip) and turns on; again, with the loop there already, turns it off. A toggle, ticked in menus and lit in the Notes panel's Quick actions, with the transport's loop icon. L turns the loop on round what's selected, or where it is with nothing selected, and off again (2026-12-29). Called *Loop it* until 2026-12-29, which sat too close to *Repeat clips*. Live, Logic and Pro Tools all give this one key; a clip repeating its content is a different thing, now named *Repeat* (clips.md).
- **In the Notes panel's ruler** the song's loop is a thin line along the top, brighter while on; the clip's repeat is the brace in the lower half.
- The loop stays on its bars when the tempo changes (decision 1; Tracktion's own remap), including the song's loop while the Beat view borrows the transport's (kept aside in beats).

### Export a section
- The Export window's range list gets **each section by name** after *Whole song* and *Loop* (`Section: Chorus (bars 17–24)`; duplicate names numbered), rendered exactly like *Loop* (no tail). Reaper's region render, minus its matrix.

### Grid and snapping across changes
- Snapping counts from the **start of the bar** at the position, not from the song's beat 0: after a bar of 3/4, *Bar* snaps to the new bar lines and *1/2* to beats 1 and 3 of each bar. Grid lines in the lanes are drawn the same way. Finer values (quarters and below) were already right, since every beat is a quarter (decision 5). **Auto in a bar that doesn't halve** (3/4, 5/4, 7/4, triplet and dotted feels too) goes from a line a beat to bar lines: a 2-beat line would sit off centre. Snapping follows the same steps.

### Customising (pillar 9)
Names and colours of markers and sections; which rows show; marker keys (actions, remappable in 10.3); the section default length and name list (named constants, DRAFT).

## Connections
| Shared system | What this step's pieces answer |
|---|---|
| Named actions | Every command is an action (list below); marker jumps and next/previous are app-wide; Delete, Duplicate and Rename act on a selected marker or section in the Arrangement's focus, ahead of points and clips; right-click items in the rows run the same actions. Picking a colour or a signature from a list is a value (actions.md rule), so a menu item. |
| Styles | No new colour roles: a marker's flag defaults to the accent (`roles.accent`, so the Accent control reaches it), tempo and signature tags are text in the text roles with a tick in the ruler's tick colour, the section blocks in the track palette (`trackColour`) like track colour bars, a selected marker or section outlined by `paintSelection` (the part's Selection style, as clips are), text in the text roles; new size token `size.rulerRow` (section edges use the existing `size.edgeGrab`). The rows paint as part of the `arrangement/ruler` part; flags and section blocks are the elements `arrangement/marker` and `arrangement/section` (the `clip` part), so Shadows, Glow, corners and Accent reach them; named in theme-engine.md. |
| Undo | Markers and sections are Tracktion clips on its marker and arranger tracks, edited through the Edit's undo manager; tempo and signature edits are the tempo sequence's, also undoable; a section move or copy is one transaction. The loop and which rows show are not undo steps (like the grid). |
| Saving | Markers, sections and the tempo map are in the song file (Tracktion's own MARKERTRACK, ARRANGERTRACK and TEMPOSEQUENCE); which rows show is our property on the Edit; older songs open with none and all rows shown. The loop's on/off and range round-trip (bug fixed). Nothing machine-specific. |
| Focus and selection | A marker or a section can be selected (sections several at a time), exclusive with clips, points and picked tracks; held in `Selection`, dropped when it goes away. Delete / Duplicate reach it; Copy / Paste / Select all don't apply (disabled for it). |
| Parameters | Tempo is not a parameter in this step (it's a map of steps, like Pro Tools' tempo ruler); tempo automation and ramps come with 15.x. Nothing else here is a value to turn. |
| Routing and solo | Nothing added makes sound; the click follows tempo and signature; export follows the tempo map and can render a section. |
| Automation | Points stay on their bars when the tempo changes (Tracktion's remap; automation.md updated: they're stored in seconds but remapped on every tempo edit). A section move carries its points. |
| Mac | No OS code; Ctrl is Cmd for drags and the shortcuts, as everywhere. |

### Actions (ids; DRAFT keys)
- **Markers:** `marker.add` Add marker (M), `marker.goTo1` … `marker.goTo9` Go to marker N (1–9), `marker.previous` Previous marker (`,`), `marker.next` Next marker (`.`)
- **Sections:** `section.add` Add section, `section.loop` Loop this section (the selected sections, else the one at the playhead), `section.previous` / `section.next` (Shift+, / Shift+.), `section.movesMusic` (a switch)
- **Timeline:** `timeline.rename` Rename marker or section (the selected one)
- **Tempo:** `tempo.addChange` Add tempo change, `tempo.addSignatureChange` Add time-signature change (both at the playhead)
- **View:** `view.rulerSections` Show sections, `view.rulerMarkers` Show markers, `view.rulerTempo` Show tempo (toggles)
- Existing: `edit.delete` and `edit.duplicate` act on a selected marker or section first.

## Technical design
- **`src/engine/Timeline.{h,cpp}`** (no UI, tested): on top of Tracktion's marker track (`MarkerClip`s with their number), arranger track (`ArrangerClip`s) and `TempoSequence`:
  - markers: `addMarker (edit, time)`, `markers (edit)` sorted, `markerNumbered (edit, n)`, `nextMarker` / `previousMarker (edit, time)`;
  - sections: `addSection (edit, time)` (bar, 8 bars, trimmed), `addSection (edit, range)`, `sections (edit)` sorted, `sectionAt`, `resizeSection`, `nextSectionName`, `sectionColourIndex (section)` (its own colour, else one by its name), `sectionDropAt`, `loopSections`, `nextSection` / `previousSection`;
  - moving song parts: `moveSections (edit, sections, to, copy, withMusic)` (`moveSection` is one of them): works in beats (each clip's start, end and content start move by beats, as Tracktion's tempo remapper keeps them, so a move between tempos keeps bars and notes; unwarped audio keeps its seconds), splits clips on every clip track at the section's edges and at the drop point, pins automation values at the same edges, then maps every clip start, automation point, marker and section through one piecewise function of beats (the reorder), or, for a copy, inserts space at the drop point and copies the section's clips and points into it;
  - tempo: `addTempoChange (edit, time)` (at the nearest whole beat, at the tempo playing there), `setTempoAt (edit, time, bpm)`, `moveTempoChange`, `removeTempoChange`, the same for signatures (numerator, /4); each edit that changes beats↔time runs through Tracktion's `EditTimecodeRemapperSnapshot` so content stays on its bars (setBpm and removeTempo already do; moves and every signature edit are wrapped, since a song from before 9.3 can hold x/8, where a beat is an eighth); a signature edit keeps the change's own bottom number; undo and redo apply the map at once too;
  - `applyTempoMap (edit)`: runs the tempo and signature lists' queued rebuilds now, on the message thread, so playback and tests read the new map at once (see Tests, the flaky click test).
- **Grid** (`src/engine/Grid.cpp`): `snapToGrid` and the lanes' grid lines count steps from the start of the bar at the time.
- **Selection** gains a timeline item (`te::Clip` on the marker or arranger track), exclusive with clips and points; sections can be several.
- **The ruler rows** are their own component, `TimelineRuler` (src/ui), across the top of `ArrangementView`, sharing its zoom and scroll through a small view of its time axis; the corner over the track headers names the rows. One inline text field serves the tempo and the names; the signature is a list. Adding a change and setting its value is one undo step, and cancelling the field or list takes the added change away. Clicking a marker's flag asks Main to jump (`onJump`), so it goes through the transport as the keys do.
- **Loop saved:** `toggleLoop` and `setLoop` (`Transport.cpp`) mark the Edit changed; so do the ruler's loop drags (they call `setLoop`). Borrowing doesn't.
- **Transport fields:** read and write the tempo and signature at the playhead (`Timeline`).
- **Real-time:** no code of ours on the audio thread; the click and playback are Tracktion's graph reading its tempo map.

## Not covered
- **Eighth-note metres and groupings** (7/8, 6/8; 7/4 as 3+4 with accents): need a beat to mean the same thing in the engine and in our editors (decision 5). Filed in [M15 Time and pitch](../roadmap/15-time-and-pitch.md)'s Backlog.
- **Signature changes finer than a bar** (on a beat, a subdivision or free) and tempo changes finer than a beat: wanted later (playtest, 2026-12-15), feasibility unchecked.
- **Tempo ramps** and tempo automation (decision 4); **warping** audio to tempo (15.1).
- Deleting or inserting a stretch of the song with its contents, and selecting a section's contents as a range: range selection (9.4 in the Notes panel, 12 in the arrangement). Tempo and signature changes moving with a section.
- Arranger chains (Cubase) and alternative arrangements (Studio One's Scratch Pads).
- A marker list window (Pro Tools' Memory Locations); markers that store a selection or view.
- Snapping clips to markers and section edges (the grid only, for now).

## Tests
Automated (`tests/TimelineTest.cpp`, plus additions to `TransportTest`, `SongTest`, `GridTest`, `ExportTest`):
- **Round trip:** markers (numbers, names, colours), sections (names, colours, ranges), tempo and signature changes, which rows show, and the loop's on/off and range save and reopen the same.
- **Click timing across changes:** 120 → 90 BPM at bar 3: clicks every 24 000 samples, then every 32 000 from bar 3's start, accents on each bar's first beat; 4/4 → 3/4 at bar 2: an accent every 4 then every 3 beats. The playhead's bars.beats matches.
- **Content follows bars:** a MIDI clip, an audio clip (start), a marker, a section, an automation point and the loop at bar 5 are still at bar 5 after the tempo changes, after a tempo change is added before them, moved and removed.
- **Markers:** add takes the lowest free number; goTo N, next, previous; jump while playing keeps playing.
- **Sections:** add (bar, 8 bars, trimmed at the next), names from the list; move a section earlier and later (clips split at edges, every clip, point and marker where it should be, song length unchanged); copy and duplicate insert; one undo restores each.
- **Grid:** Bar and 1/2 snap to bar lines after a 3/4 bar.
- **Several sections:** A and C moved to the end go together in one undo step with their clips, automation and takes (a take across an edge keeps all of itself); a Session cell is untouched; copies insert; labels only leaves the music, and nothing moves without room.
- **Loop:** toggling marks the song changed; a borrowed loop doesn't.
- **Export:** a section renders exactly its length.
- **The flaky click test:** Tracktion's `updateTempoData` cancels the tempo list's queued rebuild but not the signature list's, and a queued rebuild runs from whichever thread next reads the map, including the audio workers mid-render, while the click reads it. `applyTempoMap` runs both queued rebuilds on the message thread before anything plays (through `toBeats`, which runs them; `updateTempoData` alone doesn't); every tempo edit, undo and redo, and the test use it. Likely cause, never reproduced locally: CI on Windows confirms it over the next runs.

Playtest (Stephen, on the Scarlett): mark the sections of a song, jump between markers by number, change the tempo into the last chorus and a bar to 3/4, loop a section, drag the bridge before the last chorus and copy a chorus, close and reopen, listen to the click and an export of a section.

## Taste items (DRAFT, react in the playtest)
1. **Keys:** M adds a marker, 1–9 jump, `,` and `.` previous and next; sections and tempo changes have no keys.
2. **Section names and length:** Intro, Verse, Chorus, Verse, Chorus, Bridge, Chorus, Outro in order; 8 bars; same name, same colour.
3. **The ruler's look and order:** Sections, Markers, Tempo over the bar numbers, 18 px rows, row names in the corner.
4. **A time-signature change keeps the music at its beat** (bars relabel), as the leaders do, rather than moving later music to keep its bar.
5. **Section drag:** Alt-drag copies (Ctrl does too); Delete removes the label only; tempo changes stay put when a section moves.

## Sources
- [Avid: Creating and managing markers](https://www.avid.com/pro-tools/user-guide/create-markers); [Pro Tools First help: recalling memory locations](https://apps.avid.com/proToolsFirstHelp/version12.0/enu/Pro%20Tools%20First%20Help/Arr2.MemoryLocations.32.07.html); [Sound On Sound: Pro Tools markers and memory locations](https://www.soundonsound.com/techniques/pro-tools-markers-memory-locations)
- [Ableton Live 12 manual: Arrangement View](https://www.ableton.com/en/live-manual/12/arrangement-view); [Sound On Sound: Live arrangements](https://www.soundonsound.com/techniques/live-arrangements); [Ableton forum: moving song parts](https://forum.ableton.com/viewtopic.php?p=1836609)
- [FL Studio manual: Playlist](https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/playlist.htm); [FL Studio manual: automation clips](https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/playlist_automationclip.htm); [Image-Line forum: tempo automation and audio clips](https://forum.image-line.com/viewtopic.php?p=1226496)
- [MusicRadar: Cubase's Arranger Track](https://musicradar.com/how-to/how-cubases-arranger-track-can-help-you-to-build-songs); [Steinberg forum: arranger vs marker track](https://forums.steinberg.net/t/arranger-tracks-vs-marker-track/612407); [Steinberg forum: does Cubase have an arranger like Studio One](https://forums.steinberg.net/t/does-cubase-have-an-arranger-track-and-features-like-studioone/101342)
- [Fender Studio Pro manual: Arranger Track](https://fenderstudiopromanual.fender.com/en/Content/Arranging_Topics/ArrangerTrack.htm); [MusicRadar: Studio One's Arranger Track](https://www.musicradar.com/how-to/how-to-use-studio-ones-arranger-track-to-speed-up-your-workflow)
- [Logic Pro: edit arrangement markers](https://support.apple.com/guide/logicpro/lgcpf7c0a3d7/mac); [Logic Pro: add arrangement markers](https://support.apple.com/ro-md/guide/logicpro/add-arrangement-markers-lgcpf7c0c09c/10.8/mac/13.5)
- [Envato Tuts+: Reaper markers and regions](https://music.tutsplus.com/how-to-use-reaper-markers-and-regions--cms-107731t); [Reaper Quick Start](https://www.reaper.fm:443/guides/REAPER%20Quick%20Start.pdf); [Sound On Sound: power arranging in Reaper](https://www.soundonsound.com/techniques/power-arranging-reaper)
- Tracktion Engine source (pinned commit): `TempoSequence`, `EditTimecodeRemapperSnapshot`, `MarkerManager`, `ArrangerTrack`, `ClickNode`, `tempo::Sequence` (why x/8 waits: a beat is the signature's bottom note there).
