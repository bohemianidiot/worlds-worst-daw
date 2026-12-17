# M9 finish playtest, part 2 (9.9 e, g, h, k and all of 9.10; written 2026-12-17)

Build: `Launch.cmd` (Release). Each item stands alone: open a MIDI clip with some notes (double-click it in the arrangement) so the Notes panel shows it.

**Notes panel: selection and operations (9.9)**
1. **A click on a velocity stalk selects its note.** Click one stalk in the lane under the notes: *you should see* its note selected in the grid and the stalk in the selection colour. Ctrl-click another stalk: both selected. Ctrl-click a selected one: it drops out.
2. **The selection box as a fill.** Box-drag over several notes: *you should see* a soft fill with a line down each side (like the ruler's time selection), with the two tabs on top, not an outline.
3. **Box to the notes' own edges.** Settings ▸ General ▸ Selection box ▸ *To the notes' own edges*, then select several notes that don't start on a grid line: *you should see* the box hug the notes. Press Ctrl+D: the copy follows the notes' length. Put the setting back to *Out to the grid* and the box snaps to grid lines again.
4. **Fold the operations sections.** In the Operations panel click the open section's header: *you should see* it fold, with a chevron pointing right, and Apply and Discard disappear; all sections can be closed. Click one: it opens (chevron down). The Groove picker now shows a chevron at its right, like a drop-down.
5. **Resize the operations panel.** Move the mouse to the panel's left edge: *you should see* a left-right pointer; drag: the panel gets wider or narrower.

**Tools and options bar (9.10 a–c, f)**
6. **Tool options bar.** Click the Draw tool (or press D): *you should see*, after the tools, a divider, six small icons (Free, Line, Sine, Triangle, Square, Random; the current one lit) and a *Step width* drop-down. Click an icon: it's the pen. Click another tool: the options go. Draw no longer has a corner mark or a menu on right-click or hold.
7. **Pen step by wheel.** With Draw and the Sine or Square pen, drag in the velocity lane and turn the wheel: the step halves or doubles (the readout beside the mouse). Hold Alt and turn the wheel: it changes in small amounts (the drop-down then shows e.g. *0.84 grid steps*).
8. **Tool pointers.** With Draw, Erase, Split or Listen chosen, move over the grid: *you should see* a pencil, an eraser, a blade or a speaker as the pointer, in the theme's text colour. The Pointer tool keeps the normal arrow. *Tell me whether you can tell them apart and where each one's point is.*

**Lanes (9.10 d)**
9. **Sizing.** Over a lane's name (under the keys), Alt+wheel: that lane gets taller or shorter; the plain wheel scrolls the controller lanes. Shift+Alt+wheel: all lanes get the same height.
10. **Dividers.** Hover the line between two lanes (and the velocity lane's top edge): up-down pointer; drag to size the lane above it (the velocity lane grows upward from its top edge).
11. **Fold.** Each lane's header has an arrow left of its name: click to fold it to one row (for the velocity lane the + sits beside its name), click again to open.
12. **Equal heights; the slider is gone.** Right-click a lane ▸ *Equal heights*: every lane takes that lane's height. There's no slider at the lanes' right any more.
13. **Tallest lane.** Settings ▸ General ▸ *Tallest lane*: pick 8 times; Alt+wheel a lane far taller than before.

**One Style item and the panel menu (9.10 e, g)**
14. **One Style item.** Right-click a note, then a button, then empty arrangement space: *you should see* one Style item in each menu (named for what's under the mouse). Choose it: the Style tab opens at that thing, and its tier buttons along the top let you pick the panel or Everything instead.
15. **A menu on the panel header.** On the Notes panel's header press the ⋯ menu: *you should see* the same list as the grid's right-click (Tool, Notes with *Crop to clip* and *Play notes started before the clip*, Grid, Quantize, Scale…) above the usual Float, Maximise, Close. The Arrangement's ⋯ shows *Grid* above them. The other panels don't have one yet.

**Open question for you (9.9 a2):** a slider in the Operations panel is *seen* but not *heard* until Apply (the notes aren't changed until then; what you heard earlier was an applied change or the groove, which is live). Do you want it heard while you drag (the notes then really change and Discard/Ctrl+Z puts them back)? I filed it in 10-daily-driver.md's Backlog.
