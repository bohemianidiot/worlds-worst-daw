# Clips: one model for audio, MIDI and beat clips (roadmap 9.0a)

Status: **DRAFT by Claude**, 2026-12-11, planned and built in one overnight session (decisions.md 2026-12-11 "Rebuild reviews; 9.0a/9.0b planned and built in one overnight session"). Defaults marked DRAFT; the taste items Stephen decides are listed at the end.

## Purpose
A clip today is whatever Tracktion made it. Pattern clips repeat when stretched and MIDI clips don't, nobody can tell which a clip will do, and an empty MIDI clip can only be made by recording one. Stephen (Pro Tools: regions he trims and loops) and his friend (Ableton and FL: clips that loop, patterns that repeat) both need to make a clip where they want it, stretch it, and know whether stretching gives more room or more repeats. Automation (9.1) is drawn relative to clips, so the clip has to be one clear thing first. Without this, every editing feature pays for two clip-length models.

## Pillars served
- **5 (arrangement):** clips you can make, extend and loop, the same way for every kind.
- **4 (FL-style beats):** a beat clip is an ordinary clip whose loop repeats its steps (9.0b).
- **9 (customizable):** loop on or off is per clip; the new-clip length and loop defaults are named DRAFT values, not baked into gestures.

## Prior art
Behaviour only (CLAUDE.md "Legal"). Searches run 2026-12-11; sources at the end.

**What every leader has at its core:** a clip is a *window* onto *content*. The window sits on the timeline (start, length); the content is the material (notes, or an audio file) with its own beat 0; an offset says where in the content the window starts. A **loop** is a second range inside the content that repeats to fill the window. Every DAW below has these four numbers; they differ in what the user sees and which gesture changes which.

- **Ableton Live** (friend's DAW, rated best for clips). Each clip has **start/end markers** and a **loop brace** in the Clip View, and a **Loop switch**. Loop off: the clip plays from start to end marker; extending it shows more content. Loop on: the start marker moves with the brace and the end marker stops mattering; extending the clip in the arrangement repeats the brace. Ctrl+L toggles loop, Ctrl+D on the brace doubles it (and its notes). New MIDI clips loop by default. Praised: one model for audio and MIDI, the brace visible right above the notes. Complaints (Ableton forum): the start marker and loop brace are separate and easy to confuse; the "secondary loop length arrows" are fiddly; no way to set loops for several clips at once.
- **Cubase** (Stephen rates it highly). **Parts** are containers on the timeline; the Key Editor shows a part's events with the part's bounds; a part's events can extend past its end and are simply not played (the window model, never looping by itself). Repeating is done with **Repeat** (copies) or **shared copies** (linked parts: edit one, all follow). Praised: the Drum Editor and drum maps (Sound On Sound calls the Drum Editor a gem), precise part handling. Complaints: shared copies surprise people (a forum thread on drum maps spreading across tracks after copying parts), no loop-in-place.
- **FL Studio** (friend). A **pattern** is content; **pattern clips** in the Playlist point at it, so editing a pattern changes every clip of it. Stretching a pattern clip repeats it (patterns always loop). Complaints (KVR, Image-Line forum): forgetting to *Make unique* before editing and changing every copy, unique patterns cluttering the list.
- **Logic Pro.** Regions loop with a **Loop** checkbox (or by dragging the top-right corner); Step Sequencer **pattern regions** have a pattern length in steps and repeat to fill the region, and chance is rolled again on each repeat (Apple's Step Sequencer guide), so longer regions vary more.
- **Bitwig.** Clips have a start, a loop region and a play length shown in the Detail Editor; loop on by default for launcher clips, off for arrangement clips.
- **Pro Tools** (Stephen). MIDI and audio **regions** are windows; trimming the end shows more content; **Loop Trim** (a separate tool) turns a region into loops, each repeat an alias region you can see.

**What makes it work at all:** a visible difference between "the clip shows more" and "the clip repeats" (Live draws the brace; Pro Tools and Logic draw repeat lines on the clip); the window's content kept when trimmed (never deleted by a trim); a fast way to make an empty clip where you are; undo for all of it.

**Our users' DAWs:** Pro Tools for Stephen (window regions, loop as an explicit act); Ableton and FL for his friend (loop on by default for MIDI; patterns always repeat).

**Borrowed:** Live's window + loop model and Loop switch, its brace drawn over the Notes panel's ruler, and its default (MIDI clips on beat tracks loop; see taste item 2); Logic's and Pro Tools' repeat lines on a looped clip in the arrangement; Logic's chance rolled per repeat (beat.md). **Not borrowed:** FL's and Cubase's linked clips (shared patterns, shared copies): their most common complaint is editing every copy by mistake; copies are independent here, and linked copies wait for a request (taste item 4). Live's separate start marker inside a loop: the clip's offset is set by trimming its left edge, as everywhere else in the app.

**What the user can change (pillar 9):** Loop per clip; the loop's range (the brace); the clip's window (trim either edge); and the DRAFT defaults below (new-clip length, loop on new beat clips) are named constants a setting can take over later.

Sources: [Ableton manual: Clip View](https://ableton.com/en/manual/clip-view), [Ableton manual: Live keyboard shortcuts](https://www.ableton.com/en/manual/live-keyboard-shortcuts), [Ableton manual: Editing MIDI notes and velocities](https://www.ableton.com/en/live-manual/12/editing-midi-notes-and-velocities/), [Ableton forum: secondary loop length arrows](https://forum.ableton.com/viewtopic.php?p=1745127), [Ableton forum: fixing the start marker to the loop brace](https://forum.ableton.com/viewtopic.php?p=1209821), [Sound On Sound: Cubase MIDI Drum Editor](https://www.soundonsound.com/techniques/cubase-midi-drum-editor), [Steinberg forum: drum map for all moved tracks](https://forums.steinberg.net/t/bug-drum-map-for-all-moved-tracks/663030), [Image-Line: Channel Rack](https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/channelrack.htm), [KVR: cloning patterns in FL 20.1](https://www.kvraudio.com/forum/viewtopic.php?p=7304577), [Apple: Step Sequencer in Logic Pro](https://support.apple.com/HT211026).

## Behaviour

### The model (every clip: audio, MIDI, beat)
- **Extent:** where the clip sits on the timeline (start, length). Moving and trimming change it, as today.
- **Content:** the material, with its own beat 0: a MIDI or beat clip's notes, an audio clip's file. Notes before or after the extent are kept (dimmed in the Notes panel), never deleted by a trim.
- **Offset:** where in the content the clip starts. Trimming the left edge changes it, keeping the content where it was on the timeline (as today).
- **Loop (on or off)** and its **range** inside the content (the brace).
  - **Loop off:** dragging the right edge shows more content: more room for notes in a MIDI or beat clip, more of the file in an audio clip (up to the file's end).
  - **Loop on:** the loop range repeats from the clip's start to its end; dragging the right edge adds repeats (or part of one). An audio clip's right edge then has no limit.
- **Turning Loop on** makes the loop range what the clip shows now (offset to offset + length), so nothing moves or changes sound. **Turning Loop off** keeps the extent; the clip then shows its content from where the loop started, unrepeated (notes past the old loop end that were hidden become audible).

### Making clips (MIDI and beat lanes; audio lanes don't)
- **Double-click empty space** in a MIDI or beat track's lane: a new empty clip there, one bar long (DRAFT), starting at the bar the click is in (snapped to the grid's bar, not the grid: Live's habit, taste item 1). It's selected, and the Notes panel (MIDI) or the Beat view (beat) opens on it.
- **Double-click and keep dragging** right: the new clip stretches from its bar to the grid line nearest the mouse (as a double-click-drag draws a longer note in the Notes panel; a plain drag on empty space is still the selection box, editing.md, and Ctrl+drag adds to it). DRAFT gesture, taste item 1.
- **Right-click empty lane space ▸ New clip** (above the grid menu): one bar at the clicked bar, as double-click.
- New clips are named after their track (`Bass 1`, `Bass 2`, the lowest free number, DRAFT). **MIDI-track clips start with Loop off** (a phrase: Stephen's Pro Tools habit); **beat-track clips start with Loop on**, the loop one bar (16 steps) long, so a clip drawn 4 bars long repeats one bar four times (FL's patterns). Taste item 2.
- One undo step each; a new clip overwrites what it covers on its lane, as a moved clip does.

### Seeing and changing Loop
- **Arrangement:** a looped clip draws a thin line where each repeat starts (in the clip's line colour, the `arrangement/clip` style's lines) and its content repeated (MIDI notes a little fainter after the first repeat; audio waveforms repeat as they play). Right-click a clip ▸ **Loop clips** (a tick: all of them loop) toggles it for every selected clip, as Ctrl+L does (9.0c: one action); the old *Loop this clip* (the song's loop over the clip) is now *Loop playback over the selection*, which spans every selected clip. **Ctrl+L** (*Edit ▸ Loop clips*) toggles it on the selected clips: all on, unless all already loop (DRAFT shortcut; Live's).
- **Notes panel:** the ruler shows the clip's **loop brace** when Loop is on: the ruler's loop band (the `ruler.loop` colour the arrangement's loop uses) in the ruler's lower half, over the loop range; the upper half still moves the playhead. Drag its middle to move the loop, its ends to change start or length (snapped to the grid, at least one grid step; one undo step per drag). Outside the loop the grid is dimmed, and after the loop out to the clip's end it draws the **repeats** of the loop's notes in the ghost notes' strength (`arrangement/notes/ghost`'s fill), not editable, so you see what plays. With Loop off there's no brace, and the grid outside the clip's extent is dimmed (as 8.1). The panel's right-click menu has **Loop** too. Ghost notes of other clips now show what those clips play, their loops' repeats included. Taste item 3 ("how the Notes panel shows more content vs loop").
- **Beat view:** shows the loop range's steps when Loop is on, else the clip's whole length in steps (beat.md).

### What the Notes panel and Beat view edit
- The clip being edited is **the session's own state** (the *edit target*), not read from the selection: set by **double-clicking a clip**, by **making a clip** (above), by **Edit in piano roll** (a Beat view row), or by **Edit ▸ Edit clip** (Enter, DRAFT) on the selected clip. Selecting a clip by a single click no longer changes what the panel shows (Live's clip view follows the selection; Stephen asked for a stable target, 2026-12-10). It isn't saved with the song. Deleting the clip clears it.
- A MIDI clip shows in the Notes panel; a beat clip shows in both the Beat view and the Notes panel (as named lanes, beat.md). Double-clicking a beat clip opens the Beat view; Edit in piano roll brings the Notes panel forward on it.

### Unchanged
Moving, trimming, splitting, duplicating, copying, overwrite, fades and crossfades work as today (editing.md); a looped clip splits into two looped clips that play what the one played.

## Technical design
- **`src/engine/Clips.{h,cpp}`** (no UI, tested): on top of Tracktion's own clip fields (`ClipPosition` start/length/offset; `loopStartBeats`/`loopLengthBeats` for MIDI, `loopStart`/`loopLength` for audio without auto-tempo): `loops (clip)`, `setLooping (clip, bool)` (on: loop = the shown window, offset 0; off: offset = the loop's start plus the offset inside it, the extent kept; Tracktion's own `disableLooping` shortens the clip to one loop, so it isn't used), `setLoopRange (clip, beats)` for the brace, `newClipRange (edit, time)` (the bar at `time`, one bar long), `addClip (track, range)` (empty, named, Loop per kind, overwrites what it covers), `canHaveNewClips (track)` (MIDI and beat tracks).
- **Edit target:** `ClipTarget` (src/ui), one per session beside `Selection`: a `te::Clip::Ptr`, a ChangeBroadcaster, cleared when the clip leaves the song (SongWatcher). The Notes panel and Beat view listen to it.
- **Looped drawing:** the Notes panel builds its notes from the content and draws repeats from the loop range; the arrangement draws repeat lines at `loopStart + k × loopLength` from the clip's offset.
- **A clip's colour** (9.12c): its track's (or the theme's clip colour), or one of its own from the theme's track colours (`paletteColour` on the clip, undoable), set in the Notes panel's Properties. Audio clips take one too, with no control for it yet (the Arrangement's portal).
- **Theme (every visual a style):** no new elements: repeat lines are the clip's own lines (`arrangement/clip`), the brace is the ruler's loop band (`ruler.loop`, part of `arrangement/ruler`), repeats are drawn as ghost notes (`arrangement/notes/ghost`), so a theme-wide edit reaches them. The "a little fainter" of MIDI repeats in the arrangement (60%) is a constant, listed under Style drift in `docs/roadmap/14-look.md`.

## Not covered
Linked clips (FL patterns, Cubase shared copies; taste item 4), Live's separate start marker inside a loop, warping audio clips to tempo (roadmap 15.1), clip colours (roadmap 12.3), consolidating or "making unique" a loop into real repeats, the Notes panel editing several clips at once, Ctrl+D doubling a loop with its notes, a loop setting for several clips at once beyond the right-click and Ctrl+L.

## Tests
- **Model** (`tests/ClipsTest.cpp`): a MIDI clip 1 bar long with Loop on, extended to 4 bars, plays its notes 4 times (the playback sequence has 4× the note-ons at the right times); with Loop off, extended to 4 bars, plays them once. Turning Loop on keeps every note where it plays; turning it off keeps the extent and the content start. An audio clip with Loop on extends past its file's end.
- **New clips:** a double-click at bar 3 beat 2 makes a one-bar clip from bar 3 on a MIDI lane (Loop off) and on a beat lane (Loop on, 16-step loop); a drawn clip snaps both ends; audio lanes refuse; one undo step removes it.
- **Round trip:** a song with looped and unlooped MIDI, beat and audio clips (loop ranges, offsets) saves and opens with every value the same.
- **Edit target:** clears when its clip is deleted; selecting another clip doesn't change it.

## Steps
- **9.0a** Clip model (`Clips`), new clips by double-click, double-click-drag and right-click, Loop on the clip menu and Ctrl+L, repeat lines, the edit target, the Notes panel's loop brace and repeats, tests.

## Taste items for the playtest (DRAFT)
1. **Making a clip:** double-click empty lane space (Live's habit, Stephen's) for one bar; double-click and keep dragging to draw a longer one (a plain drag stays the selection box); right-click ▸ New clip. Is one bar right, and is double-click-drag the drawing gesture you want?
2. **Loop defaults:** MIDI-track clips start with Loop off (a phrase you extend), beat-track clips with Loop on and a one-bar loop (a pattern that repeats). Live loops every new MIDI clip; Pro Tools never does.
3. **How the Notes panel shows loop vs more content:** a brace on the ruler over the loop, and faint repeats of the notes after it; without Loop, the grid outside the clip is dimmed.
4. **No linked clips:** copies of a clip are independent (Live, Pro Tools), unlike FL's patterns, where editing one edits all. Want linked copies as an option later?
5. **The edit target:** a single click selects a clip but doesn't change the Notes panel; double-click (or Enter) does.
