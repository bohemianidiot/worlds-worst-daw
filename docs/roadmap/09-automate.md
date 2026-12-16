# M9 — Automate

**Status:** in progress (9.S–9.3 built: [done.md](done.md)) · **Needs:** the clip model, beats as MIDI, named actions (built) · **Feeds:** [10 Daily driver](10-daily-driver.md), [12 Tracking](12-tracking.md) (ranges for punch and comping), [13 Modulation](13-modulation.md) (the lane design) · **Checkpoint 3** follows [M10](10-daily-driver.md).

**Goal, in plain words:** a song can change over time and has a shape. Automation (built), markers, sections, tempo and metre changes, and a MIDI editor with real tools, so a song can be finished without workarounds.

**Pillars:** 5, 6, 7, 9.

## Steps
The MIDI editor's everyday tools (spec: [midi-tools.md](../systems/midi-tools.md), planned 2026-12-15; one build session, one playtest after 9.4c). Moved out (2026-12-14): note expressions and pitch modulation to [13.3](13-modulation.md), transforms saved as rules to [20](20-extend.md).
- [x] 9.4a **Tools and ranges:** a tool row in the Notes panel (Pointer, Draw with paint, Split, Erase, Range, Listen; tap a key to switch, hold to borrow); Glue; range selection (ruler drag or the Range tool) with stretch, Delete, Copy, Paste, Duplicate; Alt+wheel row height; Shift locks an axis (notes, and clips in the arrangement).
- [x] 9.4b **Note operations and groove:** operation popups; Humanize, Velocity, Legato, Fixed length, Remove overlaps, Quantize ends, Mute; release velocity and the velocity lane's chooser; Groove per clip (Swing 8ths/16ths, the song's grooves, extract, commit) replacing swing, with migration.
- [x] 9.4c **Controller lanes and curves:** pitch bend, mod wheel and CC lanes under the notes on 9.1's lane design (shared painter and gestures), Draw shapes, pitch bend's range, snap to centre and reset at the clip's end, recorded data thinned; a bend handle and segment shapes (Straight, Bend, S-curve, Step) on automation and controller lanes; ranges carry points.
- [ ] 9.R Simplify and rebuild review ([process/simplify.md](../process/simplify.md)): for each system built or patched in M9 and the theme engine's corners, does a clean rebuild beat another patch? Propose rebuilds as steps. Then deletions, merges, the line count, and a triage of every milestone file.

End of M9: the Mac playtest (decisions.md 2026-12-10).

## Backlog

For 9.R:
- **Every MIDI clip's playback copies its notes** since 9.4b (groove, release velocity), even a plain clip; a cheap check could skip the copy when nothing applies (message thread, not the audio thread; reviewer 2026-12-15). *Spec gap, S.*
- **The Groove button's *Groove from this clip* and *Commit groove* call the engine directly**, not the named actions, so a rebound key or the palette's name doesn't show on the button's menu (reviewer 2026-12-15). *Spec gap, S.*
- **Lane rules differ between the arrangement and the Notes panel** (full review of 9.4, 2026-12-15): Select all and Paste act on "the lane last clicked" in the arrangement but need selected points in the Notes panel; Ctrl-fine is 0.25x on velocity stalks and 0.1x on curves; arrangement lanes' right-click ends with the Grid menu, controller lanes' with Bend range and Hide lane; the velocity lane has no right-click. Pick one rule each and write it into automation.md and midi-tools.md. *Spec gap, S.*
- **Pen shapes are mouse-only** (the Draw button's right-click; not in the panel's Tool submenu, the palette or a key) and that menu skips the Style items every other right-click has. *Spec gap, S.*
- **Moving or nudging a range over every row leaves its controller points behind** (Delete, Copy, Paste, Duplicate and stretch carry them). *Spec gap, S.*
- **Curve-lane styles can't be picked by right-click:** a controller lane's curve picks the velocity well's style, and nothing picks `arrangement/automation/handle`. *Spec gap, S.*
- **Menus and drags on lanes outlive a closing song**: curve-lane menu items capture the panel and clip without a SafePointer check; a Draw drag that undoes its own pass each move could split or undo an automation pass written while playing. Unlikely; guard them. *Spec gap, S.*
- **The Step shape adds a hair point on controller lanes**, which can store a real step; `drawPoints` repeats `pastePoints`' remove-then-add. *Spec gap, S.*
- **A clip pasted into another song keeps a song groove's name** that song doesn't have: it plays straight while the button shows the name. *Spec gap, S.*
- **Integrated loudness is advanced by the Mixer view's timer**, so engine state depends on a view (Checkpoint 1). *Spec gap, S.*

From the 9.4 playtest (Stephen, 2026-12-16). The first three are redesigns of built steps: 9.R proposes each as a rebuild step, with research, before any code.
- **Ranges and note selections, rethought:** a ruler range takes only the notes that *start* inside it, so played notes a hair early miss their bar and the next bar's early notes get grabbed; there's no way to stretch just a chosen phrase (select five notes among others and double their length proportionally); after Ctrl+Z the range stays at its stretched size. Look at Live (selected notes carry a time span ending at the last note, stretch markers on a note selection, Duplicate repeating that span with whole notes) and decide what the ruler range is for, if anything, beside the note selection. *Change of mind, L.* midi-tools.md "Ranges".
- **One home for note operations and the groove:** Humanize, Velocity, Legato and the rest open as a popup at the mouse (by key or right-click) and bake in on Enter, with no visible Apply; reopening starts from the baked result, so amounts stack. Wanted: the operations and the Groove in one place in the Notes panel (the tool row or a right-hand panel that toggles open), with Apply and Discard buttons; wider amount ranges (velocity spread over the full 0–127, timing beyond a 1/16). Weigh a bigger idea: operations as live, editable effects on a group of notes (an fx badge, as in Premiere or Illustrator's Appearance), shown when those notes are selected, mixed when the selection differs. *Change of mind, L.* midi-tools.md "Operations".
- **Tangent handles on curve points** instead of the diamond in each segment: a line out of each side of a point (one at the ends), as in a vector drawing app. His sketch (2026-12-16): each point a square; from it an arm ending in a round knob; dragging the knobs shapes the curve between two points (one arm per side, so a point in the middle has two). In the sketch the arms lie flat, so a curve leaves and enters its points level and eases between them. 2026-12-15 chose one bend per segment because two handles need our own curve model (Tracktion's curve has one bend per segment) and dense points for playback; say the cost and ask before building. Drag-to-bend and double-click-adds were swapped in already (decisions.md 2026-12-16). *Change of mind, L.*
- **Notes before a clip's start, and the clip's edges in the Notes panel:** recorded notes played a little early, before the clip's start, still sound (Live plays only notes that start inside); decide the rule. Drag the clip's start and end in the Notes panel's ruler (today only a loop's brace drags there), and a *Crop to clip* that deletes the notes outside it. *Spec gap, M.* clips.md.
- **Lanes in the Notes panel resize and collapse** like the arrangement's: drag a lane's edge (velocity, controller lanes) taller or shorter, and fold one away. *Spec gap, M.*
- **The piano keys light the pitch** of the note being drawn, clicked or dragged. *Spec gap, S.*
- **Draw tool note length:** change a new note's length as it's placed (the wheel, or a drag), rather than always the last length used. *Spec gap, S.*
- **Pen shapes' width:** set how wide one Triangle, Square or Sine step is while drawing (Alt-drag or the wheel), not only from the grid. Fold into the pen-shapes item above, with a press-and-hold on the Draw button opening its menu and a small corner mark on any tool button that has one (Adobe's habit). *Spec gap, S.*
- None waiting on Stephen.
