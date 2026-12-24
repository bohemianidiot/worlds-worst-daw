# Pitch lines on notes (roadmap 13.3)

Status: **DRAFT by Claude**, built 2026-12-23 in the overnight run. Taste choices are marked DRAFT.

## Purpose
A note gets a pitch line of its own, with points, drawn on the note in the Notes panel. One note glides, scoops or wobbles while the others hold still. The channel's pitch bend lane bends every note at once; this doesn't.

## Pillars served
5 (a MIDI editor with real tools), 2 (stock instruments and MPE plugins follow the same line), 9. Strains none.

## Prior art
From Stephen's note (2026-12-17) and general knowledge, not looked up tonight; check before leaning on a detail.
- **Ableton Live 11 and later:** per-note expression editing in the piano roll, each note with a pitch line edited like automation. The model for this.
- **Bitwig:** note expressions for pitch, timbre, pressure, gain and pan, in lanes and on the note.
- **Cubase:** note expressions in an editor opened over a note.
- **Borrowed:** Live's line drawn on the note, at the height of the pitch it plays. **Not borrowed:** a separate expression mode with several lanes.

## Behaviour
- **The Pitch line tool** (B, DRAFT) edits lines; every other tool shows them, thin, on their notes. A semitone is a row, so a line reaches the row of the pitch it plays.
- **On a note:** press and drag draws a point where you pressed; the first one also pins the note's start to its own pitch. **On a line:** the lanes' gestures (automation.md): drag a point, drag the line to bend it, double-click adds or deletes a point, Ctrl-click selects more, right-click for shape and Reset. On empty grid a drag boxes the points of the line last pressed, or, with none, boxes notes.
- Points land on whole semitones and on the grid; Alt frees both. The readout says how far and which note: *+4 st (E4)*. 48 semitones each way.
- Delete, Cut, Copy, Paste, Duplicate and Select all work on the line's points while some are selected (Select all: while a line was last pressed). Esc lets go of them.
- **Glide into the next note** bends the end of each selected note (or all) to the pitch of the one after it, over *Glide length* (a grid step, DRAFT; at most half the note). With a chord next, each goes to the nearest. **Clear pitch lines** takes them off. Both are in the right-click, and in Quick actions with this tool.
- The tool's options in Properties: *Whole semitones*, *Glide length*.
- **Editing notes keeps their lines:** moving and transposing carry them; Split, chop and Crop start the second piece at the value it had; Glue joins them; Stretch stretches them. Resizing leaves the line where it is from the note's start: points past the end wait there, unseen and unheard. A line cut by a split starts its second piece straight, if the cut fell in a bent stretch.
- **What follows a line:** Synth, Keys and the Sampler (beat rows too), as they are. A plugin gets one only after *Send pitch lines (MPE)* in its card's right-click, because one that doesn't know MPE would bend every note. Then all its notes go out on channels 2 to 16 with a 48-semitone range. A plugin without it plays its notes straight.
- More than 15 bent notes at once share channels, the one free the longest first; two bent at once on one channel pull at each other.
- A note cut by its clip's edge or a loop's start plays the part of its line that's left, where it is.
- MIDI export writes notes with lines on channels of their own with their bends. A drum track's stay on channel 10, without.
- Everything is one undo step per gesture.

## Under the hood
Points are Tracktion's PITCHBEND events on the note, in beats and semitones, with our bend. `withLines` (src/engine/NoteLines.cpp) rewrites a clip's playback: bend range, bend, then the note, all on its channel; a moving bend goes out every 1/64 beat, a still one every 1/32 and the range every 1/8, so starting in the middle of a note finds it within about 16 ms at 120 BPM. Tracktion's own MPE output isn't used: it loses the bend when playing starts mid-note, and drops the clip's controllers. Our instruments keep a bend per channel (`ChannelBends`) and ease each voice toward it (`VoiceBend`, 3 ms). Channel 1's wheel still bends everything.

## Connections
notes.md and midi-tools.md (the panel, tools, edits), automation.md (the curve editor), stock-devices.md (instruments), clips.md (playback), modulation.md (a source can't drive a line yet).

## Not covered
- **Attack, release, decay, pressure and timbre per note.** Only our own instruments could follow the first three, and each needs a decision about what it does. Release velocity has its lane.
- **A modulation source driving a line.** An adjustment's amount can be, read once at each note's start (modulation.md "Note amounts", designed 2026-12-23, not built yet); a line moves during the note, so it would need the source read all along it. A driven Transpose moves the note and its line together.
- **Recording MPE** from a controller into lines: it records as channel bends today.
- Mirror and Reverse leave lines as they are. With *Fold to scale*, rows aren't a semitone each, so a line's height is only a guide; the readout is right.

## Tests
`tests/NoteLinesTest.cpp`: kept, undone and saved; points; split, chop, glue, crop, stretch; glide; channels and order of what plays, with release velocity; Synth and Keys measured in tune at the top and half way; another channel's wheel ignored; several points moved, and pasted, up to the note's end; a note cut by a clip's edges and a loop's start; looped repeats and a line changed while looping; more notes than channels.
