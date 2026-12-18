# Playtest 4: the Properties panel (9.12 to 9.15)

Built 2026-12-17, checked by tests and by screenshots only (Graphite, 150%, maximised); nothing below has been tried by hand. Each item stands alone. Start from a song with a MIDI clip of several notes (double-click it so the Notes panel shows it) unless an item says a beat clip. Press **P** to show or hide Properties.

## Now: what's selected (9.15)
1. **Typed value for several notes.** Select six notes with different velocities. *The Velocity field reads "mixed".* Click it, type 90, Enter: *every selected note is 90*. Ctrl+Z: *they all go back in one step*.
2. **Relative values.** With those notes selected, type +5 in Velocity: *each goes up by 5* (not all set to 5). Type -10: *each goes down by 10*. Same for Release.
3. **Pitch by name.** Select one note, click Pitch, type F#3: *the note moves to F#3 and you hear it*. Type +12: *up an octave*. Select a chord and type +2: *the whole chord moves up two semitones*.
4. **Start and Length.** Select two notes on different beats. Start reads *mixed*. Type +1/16 in Start: *both move later by a sixteenth*. Type 1/8 in Length: *both are an eighth long*. Type -1/16: *each is a sixteenth shorter*. A start typed before the clip's start stops at 0.
5. **Muted.** Switch Muted on: *the selected notes go hollow and silent*; off: they play again.
6. **Select buttons.** Select one note, press *Same pitch*: *every note on that pitch is selected*. Press *Invert*: *the others are selected instead*.
7. **Nothing selected.** Click empty grid: *the heading reads "Nothing selected (whole clip)" and the note fields go away*.
8. **Beat clip.** Right-click a row name in the Beat view, *Edit in piano roll*, select some notes: *Row (a list of the row names) and Chance (a percentage) show instead of Pitch*. Type 50% in Chance: *those notes sound about half the time* (listen over a few loops). Choose another Row: *the notes move to it*. *Beat clip ▸ Row height* makes the rows taller and shorter.

## Now: the time selection and recording (9.15)
9. **Typed span.** Drag across bar 2 in the ruler. *A "Time selection, bar 2" block shows Start, End and Length.* Type 3.1 in End: *the selection grows to bar 3 and picks up the notes in it*.
10. **Stretch to.** With a time selection of two bars, type 150% in *Stretch to*: *the notes (and any lane points in it) spread out to three bars in one step*. Set *Stretch around* to Its end and repeat: *the end stays put*. Ctrl+Z puts it back.
11. **Its buttons.** *Duplicate* copies it after itself; *Loop it* loops playback over it (the loop button lights); *Delete* removes its notes.
12. **Recording.** Arm a track, press Record: *a "Recording" block appears at the top of Now with Quantize recorded notes, its grid and strength*. Stop: *it goes away*.
13. **Preview buttons.** Open the Humanize tab and move a slider: *an "Adjustment preview" block with Apply and Discard shows at the top of Now*. Apply keeps it; Discard puts the notes back.

## Notes settings (9.12)
14. **Follow the playhead.** Set *Follow the playhead* to Page, then Smooth, and play: *the view turns a page or glides with the playhead*. Scroll or zoom by hand: *it stops following until the next Play*.
15. **Scale options.** Pick a scale, switch on *Fold to the scale* and drag a note: *only scale rows show*. Switch on *Draw in the scale* and draw a note on a black key: *it lands on the nearest scale note*.
16. **Quantize recorded notes.** Turn it on with its own grid and 100% strength and record a loose take: *the notes land on the grid*.
17. **Clip colour, typed start and end.** Give the clip its own colour: *it shows in the arrangement*. Type a new Clip start and Clip end in bars.beats.ticks: *the clip moves and resizes*.
18. **Tracks I pick.** *Other clips' notes* on, *From* ▸ Tracks I pick, choose two tracks: *only their clips show faintly*.
19. **The tool options.** Draw: pen shape, *New note length* Fixed 1/8, *New note velocity* Random between 60 and 90, and draw notes: *they follow it*. Split: *Cut into Equal pieces* of a 1/16 and click a long note.

## The adjustment tabs (9.13)
20. **Humanize you can hear.** Humanize with *Spread* Natural, a *Lean* toward late, and timing in ms: drag and listen. Switch the unit to a note value: *the amount stays the same length*.
21. **Groove.** Pick *Base* 1/16, *Take* Timing only, a *Random* in ms. Q on clips in the arrangement and in the panel with the Quantize tab's swing, catch range and *Groove on top* off.
22. **Velocity and Length.** A ramp from 40 to 100 with a curve; an accent every beat; Length with a gap, a shortest and a longest value.
23. **Transpose, Reverse, Mirror.** Transpose by scale steps and *Outside the scale*; Reverse *Each bar*; Mirror around a note. Type values and switch units; save a preset, load it; *options stay set after Apply and after a restart*.

## The panel's movable parts (9.14)
24. **Moving the parts.** Drag the tool row by its grip to the left of the keys, then the right beside Properties: *outlined places show; Esc or dropping elsewhere leaves it*. Move the lanes over the notes and Properties to the left. Restart: *each workspace tab keeps its own arrangement*. *Reset the inner layout* (the panel's ... menu) puts everything back.
25. **Folding and sizing.** Double-click the tool row's grip, click the arrows on Properties and the lanes: *each folds*. Drag Properties' edge, the lanes' top edge and the header column's right edge.
26. **Lanes.** Drag a lane header up and down to reorder; hide Velocity and look for the dot in *+ Add lane*'s list on a lane that holds data. Select the pitch bend lane: *Now shows its options*. Switch *Reset at the clip's end* off and play across the clip's end: *the bend carries on*. Type a Value for selected points.
27. **Everywhere.** Repeat 24 to 26 with the panel maximised, docked short, floating, and on a beat clip; an old song should open with its lanes under Velocity.

## To confirm
- Dragging a number to move all selected notes is not built (typing is); say if you want it.
- Beat clips only have *Row height* in Now; *Row names width* and *Show empty rows* wait for the Beat view to have them.
- Console 70's open panel tab is hard to read (filed in 14-look.md).
