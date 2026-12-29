# Arrangement and recording (roadmap 1.5, 2.1–2.3)

Status: **Draft by Claude**, 2026-11-22, built straight away at Stephen's request ("just build the damn thing"). Taste choices are marked DRAFT. React to them in the playtest.

The main window gets a timeline with audio tracks you can record onto, clips you can move, trim and delete, and songs you can save and open. Tracktion Engine does the audio work: tracks, clips, recording, playback and the song file. Our code is the UI and the glue.

## What Stephen will notice

### Arrangement (1.5)
- **Layout:** the transport strip on top, the status strip at the bottom, and the arrangement filling the middle. Track headers sit on the left, and the timeline with its ruler is on the right.
- **Ruler:** bar numbers, under the timeline's Sections, Markers and Tempo rows (timeline.md). Click or drag in the bar numbers to move the playhead.
- **Meters** (12.5): each header has the track's level at its right edge (style *Track header meter*); it shows what the mixer strip's does.
- **Playhead:** a 1 px line across the ruler and every track, moving at screen rate while playing. While playing, the view pages to follow the playhead when it runs off the right edge (*Follow the playhead*, on by default: Properties ▸ Settings, or Settings ▸ Playback).
- **Tracks:** a new song starts with **2 audio tracks** (DRAFT). **+ Track** under the headers adds one. Right-click a header for *Rename* and *Delete*. Double-click the name to rename it.
- **Header controls** (DRAFT order): name, **R** (arm, red when armed), **M** (mute), **S** (solo), **I** (input monitoring, teal when on), and an input picker (*No input*, then each mono input; stereo inputs come later).
- **Scroll and zoom:** the wheel scrolls tracks up and down, Shift+wheel scrolls in time, and Ctrl+wheel zooms time around the mouse.

### Recording (2.1)
- **Record button** in the transport, red while recording. Shortcut **R** (DRAFT).
- **New tracks** get the next free mono input (In 1, In 2, …). Arm one or more tracks and press Record: recording starts at the playhead. Stop, and a clip appears on each armed track, with its waveform.
- **Monitoring** (I) plays the input through the track, so you hear yourself through the track's effects later. With I off, you hear the interface's direct monitoring only.
- Recording latency is compensated by the engine (round-trip latency from 1.1), so takes land in time with the click.
- **Recordings** are WAV files in the song's `assets/` folder.

### Save and open (2.2)
- **A song is a folder:** `<Name>/<Name>.wwdsong` (human-readable XML: tracks, clips, tempo, time signature, metronome) plus `<Name>/assets/` (recordings). Copy the folder and you've copied the song.
- **File menu** (DRAFT shortcuts):
  - **New** (Ctrl+N);
  - **Open…** (Ctrl+O, pick a `.wwdsong` file);
  - **Save** (Ctrl+S; asks a name the first time);
  - **Save As…** (Ctrl+Shift+S, pick a new folder name; it copies `assets/` along).
- **Every launch starts a new song**, called Untitled, unless Settings ▸ Opening and saving ▸ *When the app opens* says the last one. Use File → Open for older songs. *(Changed 2026-11-22: it used to reopen the last song.)*
- **A new song has no name until you save it** (10.1). It lives in the app's own folder (`Untitled songs`, beside the settings), so nothing appears among your songs; recording, autosave and crash recovery work there as anywhere. **The first Save asks for a name and a place**, and so does *Save* in the unsaved-changes question. Closed without saving, it goes; if it holds any audio its folder goes to the Recycle Bin (Trash on a Mac) at the next launch (until then clips copied from it still paste), and stays where it is if the bin won't take it, so a take is never lost to one click. What an untitled song exports goes to `exports` among your songs. *Prior art: Logic and Live keep an unsaved project in a temporary place and move its recordings on the first save; Live asks to "collect" files, which ours never needs to.*
- **Save As carries on in the new song**: its sounds are copied along, and the open song simply lives there now, undo steps, selection and playback as they were. The old song stays as it was last saved.
- **The window title** shows the song name, with `*` while there are unsaved changes.
- **Unsaved changes:** New, Open or quitting with unsaved changes asks *Save / Don't save / Cancel*. It's the only blocking popup in the app.
- **Song settings** (BPM, time signature, metronome, click volume) now save with the song.

### Clip editing (2.3)
- **Select and delete:** click a clip to select it (teal outline). Click empty space to deselect and place the edit cursor (editing.md, 12.4). **Delete** removes the selected clip.
- **Move:** drag a clip's body. It snaps to beats, and holding Alt turns snapping off (DRAFT). Dragging up or down moves it to another track.
- **Trim:** drag either edge of a clip (the cursor changes within 6 px of the edge). Trimming the start keeps the audio in place.
- **Undo:** **Ctrl+Z** undoes and **Ctrl+Shift+Z** / **Ctrl+Y** redoes any edit (Tracktion's undo manager).

### Loop (Stephen's request, 2026-12-02)
- **One loop per song**: a range on the timeline plus on/off, saved with the song (Tracktion's transport loop). Play inside it repeats it; Play before it runs into it and then repeats.
- **Loop button** in the transport, after Rec, lit when on. Shortcut **L** (DRAFT). Turning it on with time, clips or notes selected sets the range to them (Stephen, 2026-12-27; before, it only used the range it had). With nothing selected it uses the range it has; with no range yet it sets one: 4 bars from the bar the playhead is in (DRAFT).
- **In the ruler** the range shows as a band (`roles.ruler.loop` when on, `roles.ruler.loopOff` when off, DRAFT colours). **Shift-drag** in the ruler sets a new range and turns Loop on; **drag either end** of the band to move that end (the cursor changes near it). Both snap to beats; Alt turns snapping off. A plain click or drag in the ruler still moves the playhead. The ruler's tooltip says all this.
- **Right-click any clip → Loop this clip**: the range becomes the clip's, and Loop turns on.
- **Not undoable** (DRAFT): the loop is a playback setting, like the playhead. But changing it marks the song changed, so it's saved and comes back when the song reopens (9.3, timeline.md "The loop"; before, changing only the loop was lost on close).
- **Recording** goes round the loop, a take per pass (takes.md, 2026-12-23; it used to turn Loop off). Loop can't be turned on or off while recording.
- **The Beat view borrows it**: while the Beat view shows, the loop covers the beat clip being edited and starts on; leaving the Beat view puts the song's range and on/off back as they were (see beat.md). Saving while the Beat view shows saves the song's own loop. **A loop you set while it shows is the song's from then on** (2026-12-29: its ends dragged, Shift-drag, Loop playback): it stays, plays and is saved, and the Beat view leaves it alone until it's closed and opened again, or has shown a Session cell. The lent loop is on, so L first turns it off, then on round the selection; *Loop playback* does it in one. Before, the next redraw put the beat clip's range back over it, which is what "the ends can't be dragged" and "Loop doesn't take the selection" were.

### Fixes from the first playtest (2026-11-22)
- **Several tracks can share an input** (to layer takes). Arming several tracks records them all at once.
- **One armed track at a time (roadmap 8.0, Stephen's playtest 2026-12-09; DRAFT keys):** clicking a track's **R** arms that track and disarms the others, so moving to the next track to record is one click; clicking R on the only armed track disarms it. **Shift-click** on R, or right-click the header ▸ **Arm**, adds the track to the armed set or takes it out, leaving the others: that's how a multitrack take is set up. Beat tracks aren't touched (they stay armed so the keys play them). Arm clicks do nothing while recording, so a stray click can't stop other tracks mid-take. Choosing an input still arms a MIDI track without disarming others (the picker is setup, not a recording choice).
  - *Prior art (searched 2026-12-10):* Ableton Live arms exclusively by default; Ctrl/Cmd-click arms more, and exclusive arm is a preference. Cubase arms one at a time unless Shift is held, by user reports. Pro Tools' arm buttons are latching (several stay armed) by default for audio tracks, with a preference to make them non-latching. Cakewalk and Ardour users ask for an exclusive option. **Borrowed:** Live's default and its modifier. **Not borrowed:** Live's Shift-click range arming and a preference to turn exclusive arming off (wait for 11.2's shortcuts or a playtest asking for it). Sources: [Ableton forum: one track always armed, others exclusive](https://forum.ableton.com/viewtopic.php?p=1769839), [Steinberg forum: record only one track at a time](https://forums.steinberg.net/t/default-to-record-only-1-track-at-a-time/658186), [Sound On Sound: Pro Tools record arm](https://www.soundonsound.com/techniques/pro-tools-ableton-link-record-arm), [Cakewalk forum: exclusive track arming](https://discuss.cakewalk.com/topic/6927-exclusive-track-arming).
  - *Design:* `armedAfterClick` (Song.cpp) is the rule as a pure function on the tracks' armed flags (unit-tested); `clickArm (track, adding)` applies it to the song's non-beat tracks.
- **A new take overwrites what it covers** on its track, like Pro Tools and Ableton. The clips underneath are cut, split or removed (`overwriteUnder`). Dropping a moved or trimmed clip onto others does the same, in the same undo step.
- **Count-in**, beside the metronome in the transport (audio-engine.md "Transport and metronome"): *No count-in* (default, DRAFT), *1 bar*, *2 bars*. It's the app's, the same for every song (this page used to say the song's). What you play in it is kept: takes.md "A pickup".
- **Later:** customizable grid (snap value, triplets, off).

### MIDI (2.4)
- **+ Track** opens a menu: *Audio track* or *MIDI track (synth)*.
- A **MIDI track** gets Tracktion's built-in 4OSC synth (DRAFT, until plugin hosting in milestone 3), the first MIDI input (the KeyLab), and is armed, so the keys play it straight away.
- **MIDI inputs** are all enabled automatically, and they're listed in each track's input picker as `MIDI: <device>`. An armed MIDI track plays from its input (Tracktion's automatic monitoring). **I** keeps it playing while disarmed.
- **Recording** works as for audio: Record makes a MIDI clip on each armed MIDI track, and new notes overwrite what's under them. Clips show their notes as bars, lowest to highest note.
- Not yet: a piano roll (Later: Editing), choosing the synth's sound, and velocity display.
- **Known bug (playtest 2026-11-22):** MIDI from the KeyLab arrives and records (notes appear in the clip), but the 4OSC synth is silent in the app, both live and on playback. A test that renders a note through a new MIDI track does produce sound, so the cause is something the test doesn't cover. Suspects: the synth's state after the song is saved and reopened, the track's output routing, or monitoring/arming state. Check this first in milestone 3, before hosting Vital replaces the placeholder.
  - **Investigated 2026-11-22:** every engine path makes sound at the Scarlett output (ASIO, real KeyLab input, a copy of the real Settings.xml, live, record, take playback, save and reopen). The cause is above the engine or in the environment. See devices.md.

### Track types (2026-11-22 playtest)
- A **MIDI track** (one with an instrument) lists only MIDI inputs; an **audio track** lists only audio inputs.
- Choosing a MIDI input arms the track, so the keys play it at once.
- Each header has a **type stripe** down its left edge (`roles.track.audio` / `roles.track.midi`, `size.typeStripe`, DRAFT colours), and MIDI clips use `roles.clip.midiFill`.
- A keyboard can show up as two inputs: the KeyLab has a second port ("MIDIIN2") for its DAW controls. Use the first one for playing.

## Track kinds and session state (roadmap 7.1–7.2, DRAFT, Checkpoint 1)

### What Stephen will notice
- **+ Track ▸ MIDI track ▸** now starts with **Empty**, then Sampler and your instrument plugins. An empty MIDI track records and plays MIDI clips and lists only MIDI inputs; it's armed on the keys like any MIDI track, and its device panel starts with a **Choose an instrument** slot. Click the slot for the instrument list, or drop a sound on it to get a Sampler with that sound.
- **Swap an instrument at any time:** on a MIDI track, *+ Device ▸ Instruments ▸* replaces the instrument (the menu says `Replace <name>`). Clips, effects after it, the fader and sends stay. MIDI-learn mappings on the old instrument go with it. Removing the instrument (✕) leaves an empty MIDI track; it no longer turns into an audio track.
- Instruments can't go on audio tracks or buses any more (the submenu is greyed there); audio tracks stay audio.
- **Selection is one thing for the whole window:** the selected track and clips are the same in the arrangement, mixer, Beat view and device panel, and will be in pop-out windows (7.6).
- **The Beat view's loop never reaches the song file:** while it shows, playback loops the beat clip being edited; the song's own loop range and on/off are what get saved, whatever view is showing and however the song is saved.

### Technical design
- **Track kind** (`src/engine/Song.{h,cpp}`): `enum class TrackKind { audio, midi, beat, bus }`, stored on the track as our property `kind` (`"audio"`, `"midi"`, `"beat"`, `"bus"`). `kindOf (track)` reads it; every `add…Track` sets it. `isBus` and `isBeatTrack` read the kind (`isMidiTrack` is gone); `playsMidi` (MIDI or beat) picks the inputs and the header stripe. Songs from before 7.1 are given kinds on open (`ensureTrackKinds`): `bus="1"` → bus, `beat="1"` → beat, an instrument on it → MIDI, otherwise audio; the old `bus` / `beat` properties are removed then.
- **Instrument slot:** `setInstrument (track, plugin)` removes the track's instruments and inserts the new one first, in one undo step.
- **Session state** (`src/ui/Selection.{h,cpp}`): the open song's `Selection` (selected track, selected clips) is a `ChangeBroadcaster` owned by `Session`. Views read it and write to it, and listen to it; none of them owns it, and they no longer call each other to pass selection on. Selected tracks and clips that go away (deleted, undone) drop out by themselves. The Beat view's selected row and current pattern stay in the song: the row is what the keys play, so it's part of how the song plays, not view state.
- **Borrowed loop:** `Song::borrowLoop (range)` sets the transport's loop to `range` (turning it on) and keeps the song's own loop aside (in beats, so a tempo change meanwhile leaves it on its bars); `Song::returnLoop()` puts it back. `Song::save` and `saveCopyAs` always write the song's own loop, so no caller has to remember. The Beat view borrows while it shows. If the transport's loop is no longer the range that was lent, in seconds or in beats, someone set it: the one kept aside is dropped, and nothing borrows until `returnLoop()`.

### Tests
- An old song with `bus="1"`, `beat="1"`, an instrument track and a plain track opens as bus, beat, MIDI and audio, and round-trips with `kind`.
- An empty MIDI track lists MIDI inputs; removing a MIDI track's instrument keeps it MIDI; `setInstrument` replaces and one undo restores the old one.
- Saving while a loop is borrowed writes the song's own loop and keeps the borrowed one playing.

## Properties (push 2, session D; DRAFT)
The panel's side panel, as every window's (properties-portal.md "Other windows"). It serves pillar 5: a clip's place, length, level and fades can be typed, where they could only be dragged.

**Tool**, by what was selected last:
- **Clips** (*its name*, or *3 clips selected*): *Name*; *Colour* (the track's, or its own); *Start* and *Length* in bars.beats.ticks (Start moves the clip, its content with it; Length moves its end; a clip that lands on others replaces what it covers, as a drag does; for several, *Start* is the earliest one's, and the rest keep their distance from it); *Repeat*. Audio clips add *Gain*, *Transpose*, *Fade in* and *Fade out* (a **note value or ms**; 0 is none), each with its *Shape* while there is a fade.
- **A stretch of time** (*Time selection*): *Start* and *Length*, typed or dragged. Not an undo step, as in Notes.
- **Tracks** (*its name*, or *2 tracks selected*), when no clip or stretch is: *Name*, *Colour*, *Input*, *Output*, *Monitor*. A bus has no Input or Monitor; Main has none of these but its name, which can't change. Input can't change during a take.
- **Quick actions**, as they apply: *Edit*, *Split* (at the playhead), *Duplicate*, *Quantize* (MIDI clips), *Loop playback*, *Delete*.

**Settings:**
- **Song:** *Grid* (with *Division* or *Feel*) and *Snap*, the Notes panel's own rows; *Tempo* and *Metre* **at the playhead** (they change the tempo mark in force there, as double-clicking it does, and say which bar it began at when it isn't the first; an undo step each); *Show* sections, markers and tempo over the bar numbers; *Keep Main in view*.
- **View:** *Follow the playhead* (on: the view pages along while playing; a setting of yours, new); *Track height* (every track's, saved with the song; 0, *Automatic*, is the theme's own; mixed when they differ).

**Moved:** the grid menu leaves the ... menu. It stays on the grid button and on a right-click of the bar numbers or an empty lane, where it acts on the grid under the mouse.

**Code:** `src/ui/ArrangementPortal.cpp`.

**A selected marker or section** shows its own block (timeline.md "Sections"): Name, Colour, Start, and for one section Length and *Moving a section moves its music*. **Not here:** a take lane, an automation point's value (its lane shows it).

**Tests:** each row on one clip and on several that differ (typed, relative, dragged), undone in one step; a clip moved by its Start replaces what it lands on; gain and fades leave MIDI clips alone; a track's rows on several tracks; a bus; tempo at the playhead with two tempo marks.

## Theme tokens added
All sizes and colours are theme tokens (decisions.md, "Values are settings by default"):

| Token | Graphite (DRAFT) | Use |
| --- | --- | --- |
| `roles.playhead` | `#E4E6EA` | playhead line |
| `roles.clip.fill` | `#2B4A4D` | clip body |
| `roles.clip.wave` | `#8FD3D8` | clip waveform |
| `roles.clip.name` | `#E4E6EA` | clip name |
| `roles.track.lane` | `#16171A` | track lane background |
| `roles.grid` | `#1F2024` | bar lines in lanes |
| `roles.ruler.loop` | `mix(accent, #000000, 0.51)` (DRAFT) | loop band in the ruler, Loop on |
| `roles.ruler.loopOff` | `n9` (DRAFT) | loop band in the ruler, Loop off |
| `size.track` | 72 | track height |
| `size.trackHeader` | 220 | header column width |
| `size.ruler` | 24 | ruler height |
| `size.rulerStep` | 56 | minimum px between ruler bar labels |
| `size.toggle` | 22 | R/M/S/I button width |
| `size.edgeGrab` | 6 | clip-edge trim zone |
| `size.pixelsPerSecond` | 60 | default zoom |

## Technical design
- **`Song`** (`src/engine/Song.{h,cpp}`) owns the `te::Edit` and its file, and does new / open / save / save-as.
  - The Edit is created with `editFileRetriever` returning the song file, so relative paths resolve against the folder.
  - Each wave input's filename mask is `%projectdir%/assets/%track%`, so recordings land in `assets/`.
  - On open, the wave inputs are enabled, as mono inputs, and the playback context is allocated. Tracks keep their saved input assignments (Tracktion stores them in the Edit).
  - The last song's path is an app preference (`lastSong`).
- **`AudioEngine`** keeps the Engine and device handling. It no longer owns the Edit. `Application` owns a `Song`.
- **UI:** `ArrangementView` (headers, ruler, lanes, playhead) reads the Edit directly. It listens to the Edit's `ValueTree` for changes and repaints. `MainComponent` rebuilds its song-dependent children (TransportBar, Transport, ArrangementView) when a different song opens.
- **Clip edits** go through Tracktion calls with the Edit's undo manager, so undo comes free:
  - move: `Clip::setStart (..., keepLength)` and `moveTo`;
  - trim: `setStart` / `setEnd` with `preserveSync`, so the audio stays in place;
  - delete: `removeFromParent`.
- **Trim limits** (`trimmedStart` / `trimmedEnd`) are free functions in `Song.cpp`, and they're tested; snapping goes through the grid (editing.md, 7.5).
- **A song file that can't be read** is never overwritten: a new Untitled song opens instead, with a notice.
- **New, Open, Save As or quit while recording** stops first and keeps the take, so the unsaved prompt covers it.
- **Real-time:** no code of ours on the audio thread. Recording, monitoring and playback are the engine's graph.

## Tests
- **Song round trip:** create a song in a temp folder with 2 tracks, a clip (a generated WAV in `assets/`), 97 BPM and 3/4. Save, reopen, and check the tracks, clip position and length, the clip's file, tempo and time signature.
- **Save As copies assets:** after Save As to a new folder, the clip's file is inside the new `assets/`.
- **Clip edit helpers:** snapping a time to the nearest beat at 120 BPM, and the trim math keeping audio in place.

## Steps
- **1.5** Arrangement view: tracks, ruler, playhead, scroll and zoom, add, rename and delete tracks.
- **2.1** Record: arm, input, monitoring, Record button, recordings in `assets/`.
- **2.2** Song folder: New, Open, Save, Save As, reopen last, unsaved prompt, round-trip tests.
- **2.3** Clips: select, move with snapping, trim, delete, undo and redo.

## Out of scope
Count-in, punch and loop recording, comping, fades, MIDI tracks (2.4), per-track colours, autosave, and dragging files in.
