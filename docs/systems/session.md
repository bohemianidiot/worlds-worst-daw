# The Session grid (roadmap 18.1, 18.2)

Status: **DRAFT by Claude**, 2026-12-23, for the overnight run. Built the same night; not yet tried by hand or by ear. Taste choices are marked DRAFT.

## Purpose
Jam with clips: a grid where each track is a column and each clip starts when you press it, in time. Then record the jam into the arrangement.

## Pillars served
5 (the other half of the arrangement), 4 (loops and beats are the clips), 9 (a panel like any other: dock it, float it, style it).

## Prior art
Looked up 2026-12-23 (search summaries, not the full pages).
- **Ableton Live:** launch modes (Trigger, Gate, Toggle, Repeat), a launch quantise for the set with a clip's own over it, legato, follow actions, a *Back to Arrangement* button ([manual](https://www.ableton.com/en/manual/launching-clips/)).
- **Bitwig:** launcher and arranger side by side; each track plays one or the other, never both; clips drag between them ([review](https://www.soundonsound.com/reviews/bitwig-studio)).
- **Logic:** Live Loops beside the timeline, in the same way ([comparison](https://www.musicradar.com/news/ableton-live-vs-bitwig-studio)).
- **Borrowed:** quantised launch with a clip's own setting, side by side, one source per track, a way back to the arrangement.
- **Looked up 2026-12-23 for legato, follow actions and recording:** Live's legato takes over the play position of the track's last clip; its follow actions fire at the clip's end times a multiplier (linked) or after a time (unlinked), choosing between two actions by chance, within the clips next to each other ([manual](https://www.ableton.com/en/manual/launching-clips/)). Bitwig has *Next Action* after a length, and legato from the clip or from the project; a blank slot on an armed track has a record button ([launching](https://www.bitwig.com/userguide/latest/triggering_launcher_clips_0), [recording](https://www.bitwig.com/userguide/latest/recording_launcher_clips)). **Borrowed:** legato from the clip, the group of neighbours, an action after a length with a chance, the record button in empty cells. **Left:** Live's second action, and scenes' own follow actions.

## Behaviour
### The grid (18.1)
- **A Session panel**, and a **Session** workspace with it beside the arrangement (DRAFT layout). Columns are the song's tracks in their order, rows are **scenes**. A new song shows eight empty scenes (DRAFT); nothing is saved until something is put in.
- **A cell** holds one clip: its name, colour and a small picture of its notes or wave, with a launch button. A playing cell shows how far round it is; a waiting one blinks.
- **Press a cell's button:** it starts at the next launch point and the track's other cell stops there. With the song stopped, the song starts. **Press an empty cell's stop square,** or the one at the column's foot, and the track stops at the next launch point.
- **Launch: 1 bar** (DRAFT) in the panel's head: None to 8 bars, saved with the song. A clip can have its own, in Properties or by an action for each wait (`session.launchAt...`).
- **A scene's button** launches its row. A track with no clip there stops (DRAFT). Scenes can be named, coloured, added, duplicated and deleted.
- **How a cell is launched** (Properties): Trigger, Gate (plays while held) or Toggle. DRAFT default: Trigger.
- **Legato** (off by default): launched, the cell goes on from where the track's playing cell had got to in its own round, so versions of a part swap mid-bar without losing the place. Where that's past the end of a shorter cell it's counted round it; past the end of one that doesn't loop, or with nothing playing, it starts at its top. The launch wait still holds.
- **Then** (*Play on* by default): what happens once a cell has played for a while. *Next* and *Previous* go round its group, which is the cells next to each other on its track (an empty one ends it, as in Live); *Random* is another of the group; *Again* starts it over; *Stop* stops the track. **After**: so many times through (once, DRAFT), or 1 to 16 bars, counted from where it began. **Chance %**: when it doesn't happen the cell plays on, and may the next time. It lands exactly there, whatever the launch wait, and what you press meanwhile comes first. A cell that has one says so in its tooltip.
- **A cell loops** its whole length unless its loop is turned off.
- **Which one you hear:** a track plays its cells or its arrangement, never both. Launching takes the track over; its arrangement lane dims, and a **Back to arrangement** button shows on it and in the transport (all tracks).
- **Filling cells:** double-click an empty one on a MIDI or beat track for a new one-bar clip; drag clips between the arrangement and the grid (it copies, DRAFT), or between cells (it moves; Alt copies); drop sounds, MIDI files and clips from other songs. A selected cell opens in the Notes panel and the beat grid like any clip.
- **Keys in the panel:** the arrows move between cells, Enter edits, Ctrl+D copies to the next empty cell below, and Cut, Copy and Paste work with the arrangement's.
- **Sizes:** drag the right edge of a track's name for the columns' width, or a scene's bottom edge for the rows' height. Kept on this computer.
- **A frozen track's cells don't play:** its devices are off.
- **Recording into the arrangement** on a track that plays its cells gives it back to the arrangement first, and its cells don't launch until the recording stops.
- **Copied cells** keep their scenes' spacing in the grid; pasted in the arrangement, the scenes follow each other.
- Buses, groups and Main have no cells; a group's button launches its tracks' cells in that scene, and so does *Launch cell* with that place picked.

### Recording into a cell (push 2, session I; DRAFT)
- **On an armed track an empty cell's button is a red dot.** Press it and what you play is recorded there from the next launch point: the cell says *In 2* (beats still to come), then *Bar 3*, or *Bar 3 of 4* with a line along the bottom. **Press it again** and it ends at the next launch point and plays round, for a looper's way of working. Pressed again before it begins, it's called off. It's the action `session.recordCell` too, so a key or a MIDI button does it.
- **With the song stopped** it starts from the playhead's bar and records from the launch point after, a bar on at the soonest, so there's a count-in.
- **Record length** (Properties ▸ Recording, and Settings ▸ Playback; yours, not the song's): *Until you end it* (DRAFT default), or 1, 2, 4, 8 or 16 bars, after which it ends and plays by itself.
- **Something else pressed on the track ends it there without playing it:** another cell, a scene, Stop track, Stop all. Stop, *Back to arrangement*, Rec, and a jump of the playhead end it at once, and it keeps its whole bars (all of it, if there isn't one).
- **Notes:** one played up to 0.15 s early counts, at the start; one held over the end stops there. Input quantize applies. They're in the cell just before it comes round, so its first beat sounds. Nothing played, and the cell stays empty.
- **Sound:** played round from the bar line, but its first time round comes in a moment late (about 25 ms at a 256 buffer): the file has to be whole before it can play. After that it's on time. Leave monitoring on to cover it.
- What the track was playing stops where the take begins. The song's loop can go round meanwhile, and several tracks can record at once. The loop, undo, arming, tempo and deleting a scene wait until it has ended. If something was put in the cell meanwhile it stays, and the take goes in the next empty cell below.
- **A jam keeps the performance:** what you played live is written too, from where the take began. **A crash keeps it** (recovery.md): it comes back in its cell, looping its whole bars.

### Recording a jam (18.2)
- **Rec jam** in the panel's head, then play. What you launch is written to the arrangement as clips, where it sounded, over what was there. Turning it off or stopping ends it (exporting, freezing and bouncing stop the song, so they end it too). One undo step; turned off while a take is being recorded, it's written once the take has ended (DRAFT), so the take stays a step of its own. A jam is kept on disk as it goes, that wait included, and comes back after a crash (recovery.md). The song's loop is off meanwhile (DRAFT), for the views that borrow it too; saving writes the song's own. A range set, or the loop turned on, during a jam stays once it ends.
- What's written is what was heard: a cell launched at bar 5 and stopped at bar 9 is a clip from 5 to 9, looping. Tracks you never launched aren't touched.
- From a track's first launch to the end of the jam, or until the track goes back to the arrangement (its button, or recording on it), its lane holds only what its cells played: a stretch with nothing playing is left empty. After that its arrangement was heard, so it stays, takes recorded meanwhile too.
- Jumping the playhead during a jam writes each part where the song was; the last time through a place wins.
- When it ends, the tracks go back to the arrangement, so pressing Play plays the jam.

### Properties (push 2, session D; DRAFT)
The panel's side panel, as every window's (properties-portal.md "Other windows"). It serves pillars 5 and 4: how a clip launches can be seen and changed for several at once, and later options (legato, follow actions) have a home.

**Tool**, by what was clicked last:
- **Cells** (*its name*, or *3 clips selected*): the clip's rows from the Arrangement, without *Start* (a cell has no place on the timeline); *Length* (MIDI) is how long it goes before it comes round. Then **Launch**: *Press* (**Trigger** / **Gate** / **Toggle**) *Starts at* (**As the grid's**, or None to 8 bars), *Legato*, *Then*, *After* and *Chance %*.
- **A scene** (*its name*, or *Scene 3*): *Name*, *Colour*.
- **A track's name:** the track's rows from the Arrangement.
- **Sizes:** *Column width* and *Row height* are the theme's until you set them; 0 (*Automatic*) goes back.
- **Delete and Duplicate** act on what was picked last: the scene, the cells or the track (editing.md).
- **Quick actions**, as they apply: *Launch*, *Edit*, *Duplicate*, *Delete*; *Add scene*, *Stop all*.

**Settings:**
- **Song:** *Launch* (the head's own, None to 8 bars).
- **Recording:** *Record length*.
- **View:** *Column width* and *Row height*, as dragging the edges sets them.

**Moved:** the ... menu's items: *Add scene* and *Stop all* are quick actions; *Rec jam* and *Back to arrangement* are buttons in the panel's head already. A cell's right-click loses *Launch mode* and *Launch at*, which are the clip's settings; what acts on it stays.

**Tests:** the launch settings on several cells, mixed and undone in one step; a cell's length; a scene's name and colour; the sizes agreeing with a drag.

## Under the hood
Tracktion has the slots (`ClipSlotList`, `SceneList`), the launch timing (`LaunchHandle`, on the audio thread) and the switch (`ArrangerLauncherSwitchingNode`, `playSlotClips`). Ours: `src/engine/Session.{h,cpp}` (launch, stop, scenes, moving clips in and out, the jam recorder) and `src/ui/SessionView.{h,cpp}`. Clips dragged between it and the arrangement go through `src/ui/ClipDrag.h`: the panel dragging asks the one under the mouse where they'd land. Files, pastes and clips from other songs are put on the timeline past its end and moved into cells (`moveIntoCells`), so they follow the timeline's own rules.

**The jam recorder** reads each handle's played range on the message thread and notes starts and stops in the beat count that never goes back, and where the song was. A launch can begin and end between two looks, so it must use the ranges the handle reports, not the time of the look.

**Then** (`src/engine/FollowActions.{h,cpp}`, `CellFollower`, one per song): half a second before one is due it takes the chance and queues the launch at its exact place, so it lands to the sample and adds nothing to the audio thread. A message thread held up longer than that misses it until the next time round. Tracktion has follow actions of its own, decided on the audio thread: not used, since a clip started there can lose its first block, goes silent when the song jumps back, and knows no chance, legato or press.

**Recording into a cell** (`src/engine/CellRecorder.{h,cpp}`, part of `Recorder`): Tracktion's inputs record to the cell's slot from an exact time; a sound is made our own cell when its file is whole, and notes are read as they come, as adding to a clip does. Launches, stops and *Back to arrangement* in `Session.cpp` tell it what ends a take. `isAnythingRecording` is the question to ask before anything a take must not live through; `getTransport().isRecording()` is only the timeline's. All of it runs on the message thread.

**Tracktion's own ways, worked round in `Session.cpp`:**
- A launch always has a place on the beat count, never "at once": playback reads the place without checking there is one.
- Its launch waits shorter than a bar are wrong: a fraction of a bar is taken for one of a beat, so 1/4 landed on sixteenths. Ours counts note values from each bar's start (`nextLaunch`).
- Tracktion gives a track to its cells up to 0.1 s after one starts, and both sound until then. We do it 15 ms before.
- Going back to the arrangement waits for the cells to stop (a block or two), or Tracktion's timer would give the track straight back.
- A looping cell launched at a beat is silent wherever the song is before that beat: round a song loop, or back where Play began. So its handle is told it began whole rounds earlier, which sounds the same (`playFrom`). A cell with its loop off does fall silent there.
- It writes an empty entry for follow actions into a cell when playback first picks it up. Late (a slow computer, a big song), that was an undo step of its own, and the first Undo seemed to do nothing. We write it as the cell is made (`writeFollowEntry`).
- Whether a track plays its cells is saved, so opening a song clears it, or a track could open silent. Exporting, freezing and bouncing put every track back first: they'd share the cells' launches.

A track's cells aren't among `track.getClips()`, so what lists a timeline doesn't see them. Audio in a cell always follows the tempo (time-and-pitch.md).

**An editor's playhead** (Notes, Beat) follows the cell while it plays, and isn't there otherwise (`playheadIn`). Dragging it does nothing for a cell.

**To check by hand:** undo while one plays; dragging between the two panels.

## Connections
docking.md (panel, workspace), clips.md and notes.md (editing a cell), beat.md, tracks.md (columns, groups), song-parts.md (drops), actions.md (every button is a named action, so keys and controllers can launch), bounce.md, help.md.

## Not covered
Launching from a grid controller's pads and its lights (a MIDI button can run *Launch scene 1* and on, *Launch cell* and *Record into cell*, but there's no action for each cell), Live's second follow action and follow actions for scenes, recording over or onto a cell that has something in it, a first time round without the short gap for sound, cells of several tracks dragged out onto a track each (they line up on the one they're dropped on), a tempo or time signature per scene.

## Tests
Launch lands on the next bar and the old cell stops there; None starts at once; a scene starts its row and stops the rest; a track plays one source, and goes back; a jam becomes clips at the right beats, including one shorter than a look, in one undo step; one that ends at Back to arrangement; a cell heard round a loop, a jump and Stop then Play; save and reopen; undo of adding, moving and deleting cells and scenes; a new cell is one undo step however late playback picks it up. `CellLaunchTest`: legato by ear (a sound whose level says where in it playback is), a 1/4 launch on the beat, and the jam's export the same as what was heard; so for *Next* round a group; the other actions, the chance, and a press that comes first. `CellRecordTest`: a bar of sound recorded from the bar line, as exactly as a take on the timeline, then heard round in time, and the jam's export the same; ended by hand, called off, ended by another cell, by Stop and by a jump; over the song's loop; notes early, held and none; Stop in the last moments; something put in the cell meanwhile; both kinds back after a crash.
