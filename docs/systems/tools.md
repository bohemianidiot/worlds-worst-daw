# Tools in every window that needs them

Status: **DRAFT, built** (2026-12-29; roadmap 22.2; spec from away week session 2). Buildable; keys, icons and which tools ship are taste.

## Purpose
The Notes panel has a set of tools; no other window has any. In the Arrangement everything is a gesture of the pointer, a key or a right-click, and three common edits have no gesture at all: marking a stretch of time *inside* a clip, sliding what a clip plays without moving it, and stretching a clip by its edge. Stephen asked for tools wherever they're needed, the Arrangement first (2026-12-24).

## Pillars served
5 (the arrangement is where a song is shaped), 6 (edit like Pro Tools), 7 (stretching by hand), 9 (every tool a named action with a key you can change).

## Prior art
The survey for note editors, and what users say about tools, is in [midi-tools.md](midi-tools.md) "Prior art". Added for arrangements:
- **Pro Tools (Stephen's):** the Smart Tool makes one pointer into several by where on the clip you are: selecting, grabbing, trimming, fading. *(From memory and Sound On Sound's articles; Avid's page couldn't be read.)*
- **Studio One / Fender Studio Pro:** a row of eight: Arrow, Range, Split, Eraser, Paint, Mute, Bend, Listen; the first six on keys 1 to 6. The Arrow already moves, sizes and fades. A *Link* button joins Arrow and Range: the upper half of a clip selects time, the lower half moves it. Holding Ctrl borrows another tool; Ctrl+Alt-drag slips a clip's content.
- **Live:** no tools in its arrangement. A clip's title bar moves it, its waveform selects time. Ctrl+E splits, Ctrl+J joins into a new clip with gain and warping written in.
- **Logic:** a left-click tool and a Ctrl-click tool, each from a menu; the usual second one is the Marquee, a time range.
- **Premiere (the feel Stephen named):** single letters; the pointer trims, so other tools are reached for and dropped.

**Borrowed:** the smart pointer that stays the default; one row, one letter each, tap to switch and hold to borrow (ours, from Bitwig); time in the upper half of a clip; Ctrl+Alt to slip; Live's join. **Not borrowed:** Zoom and Hand (the wheel does both), Listen (dropped from Notes on 2026-12-17), a Glue tool (joining is one key on what's selected; two clicks is slower), a Fade or Trim tool (the pointer does them).

Sources: [Fender Studio Pro: Arrange View mouse tools](https://fenderstudiopromanual.fender.com/en/Content/Editing_Topics/Arrange_View_Mouse_Tools.htm), [Studio One: more efficient editing](https://support.presonus.com/hc/en-us/articles/360003819512-Studio-One-More-Efficient-Editing), [Live 12 manual: Arrangement View](https://www.ableton.com/en/manual/arrangement-view/), [SOS: Pro Tools' Smart Tool](https://www.soundonsound.com/techniques/pro-tools-editing-smart-tool), [SOS: Logic's Marquee](https://www.soundonsound.com/techniques/marque-distinction).

## Behaviour
### One tool row for every window
`ToolRow` (src/ui/Tools.h, with `ToolSet`: a window's list of tools, the one in hand, its keys and its pointer), taken out of `NotesView`: the same buttons, pointers, tap and hold, Esc to the Pointer, the variants' triangle, and options in Properties under **Tool**. A window hands it a list of tools. Each window remembers its own current tool, for the session only. Where a window has a tool Notes has too, it keeps the **same letter**.

### The Arrangement
The row sits in the corner above the track headers, on the bar-number line, with the grid button beside it: it takes no height. The grid button is as wide as its name; the tools share the rest, narrower than in Notes.

| Tool | Key | What it does |
|---|---|---|
| **Pointer** | V | All it does today. Held: *Slip* and *Stretch* |
| · *Slip* | Y | *(built)* Drag inside a clip: its content moves, its edges stay. Also Ctrl+Alt-drag with the Pointer, off the grid as Alt always is. The selected clips go together (the mics of one drum kit), as far as all of them can: a sound stops where its file starts or ends, unless the clip repeats, and notes before they'd all be out of the clip. The readout says how far, and *earlier* or *later* |
| · *Stretch* | S | *(built)* Drag a clip: the end nearer the press moves, and the clip gets longer by playing slower, at the same pitch. Audio through `ClipTime` (its tempo; it then follows the song's), from 20 to 400 BPM as anywhere; a MIDI clip's notes, pitch lines and controllers spread out, a loop with them. The readout shows the length and, for a sound, the speed it plays at |
| **Range** | A | *(built)* Drag anywhere, over clips too: a stretch of time on the tracks crossed (`Selection::getRange`, as from empty space today). Double-click a clip: exactly its length |
| **Draw** | D | *(built)* On a MIDI or beat track: drag out an empty clip, over whatever comes after it as any clip does, never into the clip before; a click makes one a bar long, or as long as the space there (DRAFT). On an automation lane: the Notes panel's pen and its shapes. On an audio or frozen track, or a clip: the pointer is a barred circle, and a press on the track says why |
| **Split** | C | *(built)* As in Notes: a line shows the cut, a click cuts, Alt off the grid, Shift every track. A selected clip's halves are both selected |
| **Mute** | T | *(built)* Click or drag across clips: silent, still there, drawn faint. Again to bring back; one drag does one of the two, whichever its first clip needed. `notes.mute` (key 0, as in Notes) does it to the selected clips, or to a selected stretch of time, cutting clips at its ends |
| **Erase** | E | *(built)* Click or drag across clips to delete them; on a lane, wipes the points it crosses |

- **Join** *(built)* (`notes.glue`, Ctrl+J, as Glue in Notes; the core is `src/engine/Join.h`): a track's selected clips, and whatever lies between them, become one clip. With a stretch of time selected: what's inside it, exactly that long, even part of one clip (Live's way). One undo step.
  - **MIDI** plays the same notes: repeats, the groove, adjustments and what sources move are written in; chance stays a chance; controller lanes keep their points. A muted clip's notes come along muted. A clip's other variations don't.
  - **Audio** becomes a new file in the song's assets, with gain, fades, warping and the gaps written in, before the track's devices, at the highest rate among the files. A muted clip among them is silence in it; a track whose clips are all muted isn't joined, and with a sound file missing nothing is. The new clip doesn't follow the song's tempo until you give it one. It plays 2 samples (0.04 ms) late, which the engine's reader adds every time a file is rendered, as in freeze and bounce.
- **Time in a clip's upper half** *(built)* (a setting, *Pointer selects time in the upper half of a clip*, **off**; DRAFT, Stephen's call): the Pro Tools and Studio One way, on tracks with half a row's height or more between the name and the middle. The name strip along the top still moves the clip, a click there still picks it, and fades, edges and the gain line come first.
- **Tool options in Properties:** Pointer: *time in the upper half*. Split: *every track*. Draw on a lane: the pen shapes and step width. Stretch: *Melodic* or *Percussive*, the selected clips' own (the Audio panel's *Sound*).
- **Variants** *(built)*: holding the Pointer's button opens Pointer, Slip and Stretch, each with its icon; the button shows the one in hand, and V or Esc brings the Pointer back. Any tool can have them (`ToolSet::Item::variants`: actions, so a tool or a command).
- **What slipping and stretching leave alone.** Nothing can be written before a MIDI clip's first beat, so slipping past it moves the notes on instead. Adjustments run again on slipped and stretched notes, so quantized ones stay on the grid; where a stretched note was written spreads too. A beat clip's other variations keep their own time. A sound's fades keep their length in seconds. Stretch takes one clip, as trimming does, and like a trim it covers what it's drawn over; dragged back to where it was, the clip is untouched. It waits while anything records.

**Drawing in lanes** *(built)* is one path, in `CurveLaneEditor`, for Notes' lanes and the Arrangement's. Pen steps are counted in beats, so a lane kept in seconds converts them and they follow a tempo change. An automation lane can't hold a value until the next point, so a step there is two points a hair apart. The pen and its step are one choice for every window (`ToolOptions`, DRAFT). While it draws, the lane shows a preview; the window is still asked about the real lane.

### Audio
| Tool | Key | What it does |
|---|---|---|
| **Pointer** | V | *(built)* Moves warp markers; drag on the sound selects that stretch of the song on its track, as the Range tool does, so Delete, Copy and Loop work on it. A click lets it go. Not for a Session cell, which has no place in the song |
| **Marker** | W | *(built)* A click puts a warp marker, on a hit if one's near, and a drag on from there moves it in the same step; click one to remove it. Double-click with the Pointer still does both. W for warp (DRAFT): B, planned first, is the Notes panel's Pitch line, and a letter is one tool in every window |
| **Split** | C | *(built)* Cuts the clip there, in the song, on the grid (Alt for free); the panel stays on the first half. The pointer is a barred circle where it can't: a cell, a frozen track, outside what the clip plays. Held: *Slice at hits*, *at markers*, *every beat, 1/8 or 1/16* (today's actions) |

The row is along the top of the panel, with the clip's name at its right.

### Notes
Unchanged but for coming from the shared row.

### Windows without tools, and why
- **Beat:** a click or drag already paints steps, and Steps, Velocity, Pitch and Chance already say what a drag does.
- **Session:** a cell does one thing: launch.
- **Mixer, Devices, Browser, Routing:** you turn or drag the thing itself; a mode would be one more thing to get wrong.

## Connections
- **One action a tool** *(built)*: `notes.splitTool` is Split in every window, run where you are, so one key is one tool by construction, and a remapped key moves everywhere. A window's list (`ToolSet::Item`) says what the tool does there. The ids of the five Notes had first stay (saved shortcuts name them); new ones are `tool.range` and so on. Mute and Join share Notes' keys (0, Ctrl+J), so they are `notes.mute` and `notes.glue`, named for clips in the Arrangement.
- **Named actions:** each tool, `notes.mute`, `notes.glue`; in the palette, Settings ▸ Keys, and a right-click for the last two.
- **Held keys:** Shift adds or locks, Alt is off the grid. Ctrl+Alt *(built)* is Slip, only on a clip and only together: Ctrl alone still adds to the selection, Alt alone is still off the grid.
- **Undo:** one step per press and drag, across clips too. **Recording:** a take isn't a clip until it ends, so no tool can touch it.
- **Clip mute** *(built)* is song data, Tracktion's own on the clip (`toggleMuted`, Editing.h), so playback, export and freeze keep it silent and copies carry it. Session cells have it too. A take kept from a muted clip isn't muted, so choosing it plays it; overdubbing into a muted clip brings it back.
- **Styles:** a drag's readout is a tooltip's box (`ThemeLookAndFeel::drawReadout`), solid over any clip. A muted clip is the `clip` part's `muted` strength (*Muted clip*; DRAFT 35%). The split line is the *Time range* style, as in Notes. **Frozen tracks:** Split and Erase leave their clips alone and say so (`isFrozen`). **Guide:** a tools table for each window.
- **Properties:** Tool shows the current tool's options above the selection's rows.

## Not covered
Clip gain drawn as a line (22.8); a Bend tool for pitch in audio; number keys for tools; the shortcut language as a whole (23.2).

## Tests
- Slip keeps a clip's edges and moves its sound; stops at the file's end; undoes in one step.
- Stretch to double length plays a sound at half its speed, and a tone in it keeps its pitch; a MIDI clip's notes land at twice their distance.
- A muted clip is silent in playback, export and freeze, and survives saving.
- Joined audio renders the same as the clips did, within rounding; joined MIDI plays the same notes.
- Each tool's key switches and, held, comes back; the same letter means the same tool in every window (walk the tool lists).
- Draw makes empty clips on MIDI tracks only; its steps in an automation lane land on beats across a tempo change; Erase wipes them; each is one undo step, and the view paints during every drag.
- *Playtest:* editing a real vocal with Range, Split and Slip; whether the upper-half setting should be on.

## Steps
1. *(built 2026-12-29)* `ToolRow` shared; Notes on it, nothing changed on screen.
2. *(built 2026-12-29)* Arrangement: Pointer, Range, Split, Erase.
3. *(built 2026-12-29)* Clip mute and its tool; Join.
4. *(built 2026-12-29)* Draw, with the pens on automation lanes; Erase on lanes.
5. *(built 2026-12-29)* Slip and Stretch, the variants on a held button, and time in a clip's upper half.
6. *(built 2026-12-29)* Audio.
