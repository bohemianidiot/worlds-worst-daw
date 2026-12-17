# M9 finish playtest, part 1 (9.9 items built so far; written 2026-12-17)

Build: `Launch.cmd` (Release). Each item stands alone: open a MIDI clip that has some notes (double-click it in the arrangement) so the Notes panel shows it. The two things still untested from before (Crop to clip, Play notes started before the clip) are the last two items.

1. **Click moves the playhead.** Click empty grid, away from any note. *You should see:* the playhead jumps there (snapped to the grid). Drag across empty grid instead: a selection box, and the playhead stays.
2. **Grab the playhead.** Press near the playhead's line (a few pixels either side, in the ruler or over empty grid) and drag. *You should see:* a left-right pointer, the playhead following, snapping to the grid; hold Alt for no snapping. Drag it close to the clip's start and to bar 1: it should jump onto them. Drag from the ruler's upper half right at the clip's start edge (when the playhead isn't there): that still trims the clip, as before. *Tell me whether you can now get to bar 1 without aiming.*
3. **Other clips' notes.** With a second MIDI clip on another track overlapping this one's time: *you should see* no faint notes at first. Click **Other clips** in the tool row (left of Operations): faint notes appear, fainter than before; click again and they go.
4. **Operations panel.** Close the Notes panel and open it again on a clip: *you should see* the Operations panel already open on the right.
5. **Draw is D.** Press D with the grid focused: the Draw tool lights. Press V for the Pointer. P does nothing for Draw now (Shift+P still cycles pen shapes).
6. **Drawn note, lit key.** With Draw, drag out a note: *you should see* its piano key lit in the accent colour (not brown), and no wheel effect on the note's length.
7. **Uniformity.** Select three notes with different velocities. In Operations ▸ Velocity drag **Uniformity** up: *you should see* the stalks move toward each other, all equal at 100%; at 0% nothing changes; negative spreads them apart. Press Apply.
8. **Leaving a preview.** Drag Velocity's Add, then click empty grid: *you should see* the notes go back as they were (discarded). Drag Add again and press Ctrl+Z: same. Drag it and press Enter (or Apply): kept, and Ctrl+Z then undoes it. Press Play and Stop during a preview: the preview stays so you can listen.
9. **A bend to a hard corner.** On a mod-wheel lane (or an automation lane) with two points at different heights, drag the line's diamond all the way: *you should see* the readout reach `Bend 100%` and the line hold, then jump (a corner).
10. **Crop to clip keeps a note running into the start** (the one still untested). Right-click empty grid ▸ *Notes* ▸ *Crop to clip*, with a clip trimmed so a note starts before its left edge: *you should see* that note kept and cut to start at the clip's start; notes wholly outside go.
11. **Play notes started before the clip** (from the same right-click menu): works as you found; nothing changed here, so only say if it's different.

Not built yet (don't test): the selection box as a fill, the box snapping option, a velocity stalk's click selecting its note, the operations panel's folding sections and resizing, everything in 9.10 (the tool options bar, tool pointers, lane dividers, one Style item, a Notes menu button).
