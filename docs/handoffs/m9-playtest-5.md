# Playtest 5: the redesigned Properties panel (9.16)

**Played 2026-12-22.** Items 1-3, 5, 6 and 9 are settled, with the changes below; 4 and 8 needed explaining. His notes, and where each went:

Built the same day: a swipe scrolls one way (Notes panel and arrangement); Adjustments takes at least a third of the panel; adjustments arrive open; the reset arrow is heavier with a solid head; Align selection to shows a grid and two notes; each icon's tooltip says what that icon does; "Outside the scale" reworded; *Quantize while recording*, *Follow the playhead: Off / Jump / Scroll*, *Show the velocity lane*; quick action *Humanize...* opens the adjustment; *Same pitch* gone from Quick actions; *Modal scales* is a list of its own.

Still to build: 9.17 (adjustments as layers, Humanize's + and - buttons, Random only in Humanize) and 9.18 (the loop, dragging bar positions, the rest of Quick actions). Items 4 and 8 are answered: the numbers work as meant, and *Go to Properties* gets no default key.

Built 2026-12-22, checked by tests and by screenshots (Graphite, 150%); nothing below has been tried by hand. It replaces playtest 4's look at the panel's layout; playtest 4's list of what each control does still stands. Open a MIDI clip with several notes and press **P** if Properties isn't showing.

1. **Is it short enough?** Select a few notes. *The tool's options, the notes' values and Quick actions fit above Adjustments, and Quantize's title shows at the bottom without scrolling.* Try it maximised and docked. Drag the edge above *Adjustments*: does it start at the right height?
2. **The two tabs.** Click *Settings*, scroll, go back to *Tool* and to *Settings*. *Each remembers its place, and Adjustments stays put.* Are Tool, Settings and Clip / Song / View the right names?
3. **Adjustments on demand.** *+ Add adjustment* ▸ Humanize. *It arrives folded.* Open it and drag Timing: *Apply and Discard appear in the Adjustments header.* Remove it from its •••.
4. **Numbers.** Select notes of different velocities and drag Velocity up, then with Ctrl: *all move together, Ctrl is finer, and one Ctrl+Z undoes a drag.* Is the drag speed right? Click it and type 90. Then drag *Start*: *the notes move together, and a time selection goes with them.*
5. **Icons.** Do the pictures for Align selection to, Draw's pens, Transpose's *Outside the scale* and Reverse's *What* read without hovering? Does the reset arrow look right now?
6. **More.** Open Quantize, then *More*. Are the right things hidden there?
7. **Quick actions.** Are these the ones you'd reach for? Press *Humanize*: is it loose enough, or too much?
8. **By keyboard.** In the Notes panel's ... menu choose *Go to Properties*, then use the arrows, Enter and Esc. Does it deserve a key by default?
9. **Scales.** Settings ▸ Scale ▸ the *Modal* part: Phrygian dominant, Lydian. *The rows shade to match, and the song remembers it.*
