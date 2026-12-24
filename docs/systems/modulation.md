# Modulation (roadmap 13.1, 13.4)

Status: **DRAFT by Claude**, built 2026-12-23 in the overnight run, *Note amounts* 2026-12-24. Taste choices are marked DRAFT.

## Purpose
Things that move knobs for you: a wave that goes round, a pattern, chance, how loud the track is, which key is played, or one knob (yours, or a MIDI controller's) that turns several others. Any of them drags onto any knob of the track, ours or a plugin's.

## Pillars served
2 (one device ecosystem: the same source moves a stock knob, a plugin's knob or the fader), 9 (every source and amount is the user's). Strains 2: note amounts and lanes can't be driven yet, and Follower and Keys stay on their track.

## Prior art
From general knowledge of these programs, not looked up tonight; check before leaning on a detail.
- **Bitwig:** modulators sit on a device; click one, then drag a knob to set its amount; the knob shows a coloured ring.
- **Vital, Serum:** drag a source onto a knob; a ring shows the amount and direction, with a live marker.
- **Ableton Live:** LFO and Shaper are devices with a Map button; racks have macros.
- **Tracktion Waveform:** modifiers and macros on a track, plugin or rack: the engine we stand on.
- **Reach, looked up 2026-12-23:** Bitwig's track modulators reach that track's devices and mixer, its project modulators live on the master track and reach any track ([user guide](https://www.bitwig.com/userguide/latest/the_unified_modulation_system/)). Live's mapping reaches anything from anywhere. We take Bitwig's: where a source lives says how far it reaches.
- **Borrowed:** Vital's drag and ring, Bitwig's coloured sources listed beside the devices, Live's macros. From Live's Map mode too, later: *Map to…*. **Not borrowed:** sources hidden inside a device.

## Behaviour
- **Sources belong to a track** and show as chips down the left of the Devices panel, each with its name, colour and live level. They stay there while the cards scroll, so any knob can be reached. **+ Modulation** under them adds: *Macro*, *LFO*, *Steps*, *Random*, *Follower* (how loud the track is), *Keys* (which key, or how hard). Buses, audio tracks and Main have them too.
- **Main's sources reach the whole song** (2026-12-23, DRAFT): with any track selected they show under its own, below the line *Whole song*, and drag onto its knobs the same way; *Modulate* lists them too, with *New for the whole song*. One LFO on Main can move a filter on one track and a pan on another, in step.
- **To make a track's source reach another track,** right-click it, *Reach the whole song* (`modulation.wholeSong`): it goes to Main with its settings, its automation, all it moves and what moves it. The same command, ticked, brings one back to the selected track, if that's the only track it moves. Main has no Follower for other tracks and no Keys: a Follower there hears the whole mix and moves only Main's own controls, and there are no notes on Main, so *Restart* there is *Never* or *With song*.
- **Connect by click** with *Map to…* (below), +25% at first (DRAFT). Or drag a chip onto a knob, or right-click any knob, fader or send: **Modulate** lists the track's sources (ticked ones are moving it; pick one to add or stop) and *New*.
- **The knob** stays where it's set and so does its number. A ring outside it, in the source's colour, runs from there to as far as the source takes it (either side for a source that goes both ways), with a dot where it is now. **Alt-drag** the knob to change how far. With several sources on a knob, the ring and Alt-drag are for the one whose card is open, else the first.
- **Click a chip** for its card, first among the devices: a picture (an LFO's wave with a dot at its place; Steps' bars, drawn by dragging across; for the others, the level over the last four seconds), its controls, and everything it moves with an amount from -100% to +100% and an x. Click again to close it.
- **Pick a source** (2026-12-23): a press on its chip or its card outlines the chip in the accent colour. F2 renames it, Delete removes it, and so does a right-click. *Next source* and *Previous source* pick the next one and show its card.
- **Knobs by keyboard and by number:** double-click the value under any knob to type one, as the knob says it: "50" on one showing 40% is 50%, "1.2k" on one in Hz is 1200, and a number alone is in the unit showing. *Go to its knobs* gives the keys to the picked device's, rack's or source's first knob, which gets the selection outline: Left, Right and Tab move between knobs, Up and Down turn one (Ctrl finely; held down it's one undo step), a digit or Enter types a value, or opens a list or flips a switch, and Esc gives the keys back. A click on a knob doesn't take the keys, so your shortcuts go on working (DRAFT).
- **Timing:** *Speed* is a length in the song's time or *Free*; *Rate* multiplies it, or is Hz when free. *Restart*: *Never*, *With song* (the same every time the song plays; still while it's stopped; the default) or *Each note*, which makes an LFO or Steps a shape per note.
- **A source's own controls are knobs too:** automate them, map a controller to them, or move them with another source. A source can't move itself, even through others.
- **A MIDI controller as a source (13.4):** right-click a macro's knob, *Learn MIDI*, turn the controller. That controller now moves everything the macro does.
- Every change is one undo step. Removing a source lets go of all it moved.

## Map to…: connecting by click (push 2 J, built 2026-12-24)
Stephen, 2026-12-23: dragging a source onto things "sounds messy"; he'd rather work as MIDI mapping does: right-click, *map*, and the next click connects. So this is the main way, the same for a knob, a fader, a send and a note amount.
- **From the source:** right-click its chip or card ▸ ***Map to…*** (name DRAFT; `modulation.map`, for the picked source, no key by default). Everything it can move lights up with learn mode's tint (`devices/learning`), in the Devices panel, the Mixer and the Notes panel's Properties alike. **The next click on a lit thing connects it**, at +25%, and doesn't turn it. The status bar says *LFO 1: click what it should move. Esc cancels*.
- **It waits while you get there:** picking a track, scrolling, opening a panel or unfolding an adjustment work as usual, and new things light up as they show. Esc, the command again or *Map to…* on another source ends it. **Shift-click** connects and stays on for the next one (DRAFT, the app's "Shift adds").
- **From the target:** right-click a knob or an amount ▸ *Modulate* ▸ the source. Same result, no mode.
- **In a plugin's own window,** moving a control connects it, as *Automate a control* does, and pins it to the card so its ring shows.
- **By keyboard:** with *Map to…* on, the keys that go between knobs or rows work as usual and Enter connects.
- **How far:** the knob's right-click ▸ *Modulate* ▸ *How far LFO 1 moves it…* asks for a number, -100% to 100%. The source's card has it for everything it moves, dragged, or typed after a double-click. The card doesn't open by itself: it would push the knobs along while you're still clicking them. A note amount has it in its row (below). Alt-drag on a knob stays as the quick way.
- **Dragging a chip onto a knob** stays as a second way; note amounts don't get it.
- **Built on `ControlLearn`** (one wait per song, found with `ControlLearn::of`): `startMapping` waits, and a `MapSpot` lies over each control, lit while the source can move it, and takes the click before the control does. A new kind of control gets a `MapSpot`. Esc goes to `cancelMapping` from any panel; one that uses Esc itself asks it first. One undo step per connection; the mode itself is a view's state.
- **Prior art:** Live's *Map* on its LFO and on rack macros (press Map, click the target), Bitwig's modulator arrow (click it, then set each knob), our own MIDI learn. From general knowledge.

## Note amounts (push 2 J: designed 2026-12-23, built 2026-12-24)
A source can also move a **note amount**: a number in one of the Notes panel's adjustments (Velocity's Add, Humanize's Timing) or in the clip's groove. An LFO makes hats swell over four bars; a macro on a pad loosens the groove; Random gives each note its own transpose.

**Prior art** (Bitwig's and Live's manuals, looked up 2026-12-23):
- **Bitwig:** [note effects](https://www.bitwig.com/userguide/latest/note_fx/) (Humanize, velocity) change notes as they pass and leave the clip alone; [operators](https://www.bitwig.com/userguide/latest/operators/) keep the written note and vary on each pass, from a seed the clip keeps; [Expand and Consolidate](https://www.bitwig.com/userguide/latest/operator_functions) write out what was played.
- **Live 12:** [transformations](https://www.ableton.com/en/live-manual/12/midi-tools/), Velocity Shaper's drawn curve included, replace the notes; [Commit](https://www.ableton.com/en/manual/using-grooves/) writes a groove into them.
- **Vital** (general knowledge): the amount sits on the knob it moves, with its reach and where it is now.
- **Borrowed:** the written note stays and each pass differs (Bitwig), an amount shown on the control (Vital), a command that writes the result down (both). **Not borrowed:** a separate live note device: it couldn't play a note early, and you couldn't see what it does.

**The idea (Stephen, 2026-12-23): a core note, altered by the effects on it.** The note you wrote stays. Adjustments are effects on it, in order, and a source is a hand turning one of their amounts. So there is nothing new to learn: a driven amount looks, edits, resets, switches off and becomes permanent exactly as its adjustment does.

**The rule: a driven amount is read once for each note, at the note's start in the song.** Notes are prepared before they play, so the source is worked out for that moment from its settings, not listened to. The same sum serves playback, the picture and export, so they agree, and the same song plays the same every time.

### What the user sees
- **Connect it** with *Map to…* or the row's right-click ▸ *Modulate* (above). On a resting adjustment this puts it on the notes, as a first tweak does.
- **The row keeps its number**, with a thin line in the source's colour from the setting to as far as the source takes it (under the number; under the track for a slider, whose places it shares), and a dot for its value at the playhead (none for Keys, which go by the note). With several sources the line is the first one's and the dot what they all give. **Under the row, a line per source:** its name, how far (*+25%*, dragged or typed like any number) and an x. It's the row's option, indented as options are.
  In a pair of numbers that share a line (*From*, *To*) the sources' rows come after both and say whose they are.
- **The source's card** lists it with the rest it moves, named by clip: *Verse 1 · Velocity: Add*, with its amount and x.
- **What can be driven:** Velocity's Add, Uniformity, Set all to, ramp From and To, Accent By, Softest, Loudest; Humanize's Timing, Velocity, Length; Quantize's Starts, Ends, Swing; Length's Legato, Gap, Scale, Ends; Transpose's Steps and Octaves (whole steps); Groove's Amount, Velocity, Random. Not switches, lists or grids, nor which groove.
- **In the grid the solid note is where and how it plays, a faint mark is where it was written** (Stephen, 2026-12-23): one look for adjustments, the groove and sources. How it's drawn and edited, and which pass a repeating clip shows: properties-portal.md "Written and playing".
- **The arrangement's and Session's clip pictures** show the driven notes, pass by pass (the groove's timing is left out there, as today).
- **Chords:** notes that start together (within a 1/128) read the source once, at the first one.

### What each source gives a note
| Source | At the note's start |
|---|---|
| Macro, and a controller turning it | Its lane's value there, if it has one, else where it's set. Turning it is heard from the next notes on, within about a tenth of a second (DRAFT), and isn't an edit of the clip |
| LFO, Steps | *With song*: exactly what a knob gets. *Never*: as *With song*, because a wave that never restarts has no place in the song. *Each note*: the value it starts from, so the same for all; the menu says so |
| Random, and an LFO's Random and Drift waves | A roll kept for that source and that step of the song: the same on every play and in the file. A knob on the same source gets rolls of its own, new each play (Tracktion's) |
| Keys | The note's own key, or its own velocity as it reaches the adjustment |
| Follower | Can't: it hears sound, which comes after the notes. Greyed in the list and never lit, with that reason |

A source's own controls count at that moment too: their lanes, and the sources that move them (a Follower among those counts as nothing).

### Reach
A clip can be driven by its track's own sources and Main's, like a knob. A clip moved or copied to another track goes on being driven by the source it had, though that lives elsewhere: nothing here depends on the order tracks play in. (DRAFT)

### Repeats, cells and jams
- **In the arrangement** every pass of a repeating clip is read at its own place in the song.
- **A cell** doesn't know when it will be launched, and Tracktion plays one prepared pass over and over. So it reads **its own time**: beat 1 of its loop is the source's beat 1, every pass alike, and a source's controls count as they're set, without their lanes.
- **Settings ▸ Clip ▸ *Sources follow*: *The song* / *This clip*** (DRAFT) gives any clip a cell's way. The row shows on a clip whose amounts are driven. A jam's driven clips are written with *This clip*, so they play as they were heard. Cells always follow their own; the row is greyed there.

### Edits, undo, saving, export
- **Undo:** adding, removing or changing how far is one step each. Turning the source is the source's own step; the notes in the clip never change by themselves, so nothing is added to undo or marks the song as changed.
- **Reset** and **Remove** on an adjustment let its sources go; the eye switches them off with it. A **preset** leaves them out, as a device's does.
- **Make permanent** leaves the notes as they're shown, as always, and lets the source go: in a repeating clip every pass is then the one you see, and the item's tip says so. *Commit groove* and *Crop to clip* do the same with the first pass, or the one showing in the Notes panel.
- **A hand edit** changes the note under its adjustments, as always; the source works on top.
- **Removing a source** lets go of its note amounts in the same step. *Reach the whole song* and back takes them along; a source can come back from Main only to the track whose clips and controls are all it moves. All of this reaches the clips that are kept but don't play too: takes, what's under a freeze, a clip's other variations. The source's card lists only what can play now.
- **Deleting a track** also lets go of what its sources moved in clips elsewhere. **Copying a track:** the copy's clips follow the copy's sources. **A track from another song** brings the Main sources that drive its notes. **A clip alone from another song** lets go of its sources and keeps its settings (DRAFT). Which source is meant is told by an id of the source's own (`lastingIdOf`, saved with it), never by its number in the song, which can come round again: a clip copied before the song was closed and opened again keeps its sources, one whose source has gone lets go of it, and a new source never moves it by accident.
- **Export, stems, freeze, bounce, MIDI files:** as heard, from the same sum. On a frozen track the notes are in the frozen sound.
- **Older songs** have none and take the same path as today. An older build opens a newer song with the amounts at their settings.

### How it's built
- **`src/engine/SourceReading`:** `levelAt (ModSource, NoteMoment)` and `valueAt (parameter, NoteMoment)`, on the message thread, with nothing kept between calls that could change an answer. A moment is a song time, whether lanes count, and the note's key and velocity. Tested against Tracktion's own modifiers at many times, so an engine update that changes a wave fails a test. Random's walk (each roll starts from the last, by *Jump*) is worked out once per pass over a clip, not per note.
- **A drive** is `{ source, amount name, how far }`: a child of the adjustment's `LAYER`, or for the groove of a `WWDGROOVEDRIVES` child of the clip. Its property is called `source`, which both our own and Tracktion's renumbering of copies already follow.
- **Travels move to the engine:** `noteAmount (kind, name)` gives each drivable amount's lowest, highest and whether it's whole, per unit; the tabs read theirs from it. A user's own slider range doesn't change what +25% means. Results stay within the travel, or the setting if that was typed past it.
- **One function, `drivenNotes (clip, pass)`:** runs the adjustments again over the notes' originals (`wwdWas`), each note with its own amounts, and gives the difference from what the clip holds. `playbackSequence`, `playedNotes`, the Notes panel and *Make permanent* all use it. The clip itself holds the undriven result, so `updateNotes` and older builds need nothing. The Notes panel draws and hit-tests the driven notes and writes an edit back as the change it makes, so a shown place is never saved as a written one.
- **Amounts per note** go into `NoteAdjust`'s functions as one set of options per note, so Humanize's chords and rolls stay right. A roll doesn't depend on the amount, so a driven Timing swells the same looseness and doesn't reroll it.
- **Order:** chance (rolled at the written start, so a driven start never rerolls it), adjustments, groove (its amount read at the start they gave), pitch lines, controllers.
- **Hearing a change:** while a song has any drive, a watcher (`DriveWatcher`, asked by `SongWatcher`) looks ten times a second at the controls behind them (settings, lanes, amounts, tempo) and prepares playback again, and has the notes drawn again, only if one differs. What a playing lane or another source does to a control isn't a change; while anything records it waits for the end, so a take is never disturbed. A control with a lane counts by its lane, unless a clip in its own time reads it as it's set. Nothing is new on the audio thread: it plays a finished sequence, as now.

### Steps
1. *Map to…* and *How far* on knobs, faders and sends. 2. `SourceReading`, drives on layers and groove, `drivenNotes`, playback and MIDI files. 3. A source's life: remove, reach, track and song copies, permanent and commit. 4. The panel's rows, *Map to…* and *Modulate* on them, the source's card. 5. *Written and playing* in the grid and velocity lane, for adjustments and the groove first, then sources; clip pictures. 6. Cells, jams, *Sources follow*; the watcher. The guide with each; decisions.md gets his three points of 2026-12-23 (connecting by click; a core note altered by effects; solid where it plays, faint where it's written) and the rule above.

### Tests
*Map to…*: only what can be driven is lit; the click connects once and leaves the value alone; Esc and a second source; Shift; across a change of track; a hosted plugin's control; it doesn't disturb *Automate a control* or MIDI learn. A driven note dragged by 1/8 and 10 of velocity: the core moves by that, on the first pass and the third, and dragging nowhere changes nothing. Every wave, Steps and speeds, tempo and metre changes, against Tracktion; Random the same twice and after a save; LFO on Add, Humanize and Groove amount: `playbackSequence`, `playedNotes`, the MIDI file and a rendered sound agree, on three passes that differ; a macro's lane read at each note; chords read once; order with another adjustment after; undo, reset, eye, preset, permanent; source removed, moved to Main and back, track copied, deleted and brought from another song; clip on another track; a cell and the jam written from it; an older song's playback unchanged to the event; 1,000 notes over 32 passes prepared in under 100 ms (DRAFT).

## What happens to a track that Main's sources move
- **Export, stems, freeze, bounce:** the movement is in the file, the same as heard: Main's sources run in a render of one track too, without Main's devices.
- **Frozen:** they still move its fader, pan and sends. **Bounced:** a level or pan they move is written into the file (bounce.md).
- **Deleted:** the track's knobs go with it, the source stays on Main. **Moved or grouped:** nothing changes. **Copied:** the copy is moved by the same source.
- **Dragged in from another song:** the sources that move it come too, onto this song's Main. **Saved as a preset:** they're saved as the track's own, so it works in any song.

## Connections
- **Automation:** macros and sources' controls have lanes; a lane sets the knob, modulation adds to it. **Presets:** a device's preset leaves modulation out; a chain or a rack keeps the sources (racks.md). **Undo and saving:** Tracktion saves what a control plays, so `keepBase` puts the hand's setting there; a new way to set a control goes through `setValue` or `ParameterGesture`, which call it. **Writing automation:** a pass writes what the hand set (`AutomationPasses`). **Export, freeze, bounce:** heard, as it runs in the engine. **Saving:** Tracktion's own MODIFIERS and MACROPARAMETERS on the track. **Guide:** Devices. **Actions:** `modulation.next`, `modulation.previous`, `modulation.remove`, `device.knobs`.
- **Styles:** `devices/source` (*Modulation source*, a chip), `devices/modulation` (*Modulation ring*, the `knobArc` part: shown or not, its width). A source's colour is from the track palette. A card uses `devices/card` and `devices/screen`.
- **Finding Main's controls:** Tracktion's own searches (a mapped controller's, what a source moves) pass over the controls of Main's sources, so a silent plugin on Main lists them (`listSongSources`); whoever adds or drops one there calls it.
- **Main, in the engine:** Tracktion's master track has modifiers but no macros. Its shared macros aren't safe when several tracks read one at once (a plain flag guards them, and could stick), so a macro on Main is an LFO that stands still (depth 0; its offset is the knob), marked `wwdMacro`. LFO, Steps and Random are worked out once at the start of each block, before any track, and Main's own place is after every track, so all tracks read one value. `RenderRoutes` (Export.cpp) brings Main's sources into a render that leaves Main out. Ask `source.kind()`, never whether `macro` is set.
- **Design:** `src/engine/Modulation` over Tracktion's modifiers and macros; `src/ui/ModulationRail`; the ring and the drop are in `Knob`, so every knob has them. Anything that shows a control's setting reads `baseNormalised` / `baseText`, not the parameter's current value, which includes modulation.

## Not covered
- An attack-decay-release envelope per note, and each voice moving separately: the engine's sources are one per track. The Synth has its own envelopes. A drawn curve as a source.
- A Follower or Keys on one track moving another (Tracktion works tracks out side by side, so its value would arrive a block early or late at random; a Compressor's or Gate's sidechain does the usual job). A source for one group only.
- A source on Main moves a device that comes after a delaying one (a Limiter) up to one audio block late, the same in playback and export.
- Which groove, switches and lists as targets: a groove that jumps in the middle of a bar reorders notes. A controller lane as a target: the source can drive the knob that lane moves. A note amount read again while the note sounds.
- Dropping a chip on a fader or send in the Mixer (use the right-click).

## Tests
- `SongSourcesTest`: what Main's sources reach, a macro there and its controller, sending one to Main and back, deleting, presets, a track from another song, stems and frozen files.
- `ModulationTest`: every kind, its names and words, amounts and the base value, no loops, macro lanes, a controller on a macro after reading the song again, an LFO heard in a render and after a save.
