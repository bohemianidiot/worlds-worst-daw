# Playtest 3 (9.11 e, f, g, h, j)

Built 2026-12-17. Not checked by eye by me (only built and unit-tested), so every "you should see" below is untested on screen. For each: open a project, double-click a MIDI clip that has several notes (some not starting on a grid line) so the Notes panel shows it.

1. **Align selection (e).** Click the Pointer tool (the arrow, first in the bar at the top of the Notes panel). *You should see* to the right of the divider a label "Align selection to" and a drop-down showing "The grid". Drag a box round three notes that start between grid lines: *the box snaps out to grid lines*. Change the drop-down to "The notes' own edges": *the box now hugs the notes*; press Ctrl+D: the copy follows the notes' length. Right-click an empty bit of the grid: *there is a ticked item "Align selection to the notes' edges"*; click it: the drop-down goes back to "The grid". Open Settings ▸ Preferences: *there is no "Selection box" line any more* (Stop and Tallest lane remain).
2. **Split's hover line (f).** Choose the Split tool (the box with a line through it, or press C). Move the mouse over a note: *a thin line shows where a click would cut, running over that note's row, snapped to the grid*; it moves as the mouse moves, you needn't be on the grid line. Move onto empty grid: *no line*. Click: the note is cut in two there (one undo step: Ctrl+Z puts it back).
3. **Split, Alt (f).** Hold Alt over a note: *the line follows the mouse freely, not the grid*. Alt+click: the note is cut exactly there.
4. **Split, Shift (f).** Hold Shift over the grid at a time where several notes are sounding: *the line becomes tall, across the whole grid*. Shift+click: *every note under that time is cut, not just the one under the mouse*. Selecting two notes first and clicking one of them (no Shift) cuts both.
5. **Listen tool gone (g).** The tool bar has four tools (Pointer, Draw, Split, Erase). Press Y: nothing happens. Open the command palette and type "Listen": *no result*.
6. **Groove picker (h).** In the operations panel (Operations button, top right of the Notes panel) click the Groove section header so it opens: *under the header there is a muted word "Groove" with the chosen name in a darker field with a chevron*; it no longer looks like a section header. Click it: the groove list opens as before.
7. **Fold chevron (h).** Every section header in the operations panel has a chevron at its right: *folded ones point left, the open one points down.* **This is my reading of "toward the side the section opens". If you meant something else, tell me which way you want it.**
8. **Tool options bar spacing (j).** With the Draw tool chosen (pencil): *a gap after the last tool, then a thin divider, then the same gap, then the six pen shapes.* Compare the space left and right of the divider: equal.
9. **Step width label and visibility (j).** With Draw: pick Free or Line: *no Step width box*. Pick Sine, Triangle, Square or Random: *a "Step width" label and the drop-down appear after the shapes*. Switch to the Pointer: the options change to "Align selection to"; to Split or Erase: *no divider, no options*.

## To confirm
- Item 7's direction (above).
- Whether Split's line should show only over notes (as built) or always.
- Not built or touched, as agreed: the properties panel, lanes second pass (k), operations controls (i), the crash (c, dog-eared).
