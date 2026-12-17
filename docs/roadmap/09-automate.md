# M9 — Automate

**Status:** in progress (9.S–9.3 in [done.md](done.md); 9.4a–c and 9.R built; 9.5–9.8 proposed) · **Needs:** the clip model, beats as MIDI, named actions (built) · **Feeds:** [10 Daily driver](10-daily-driver.md), [12 Tracking](12-tracking.md) (ranges for punch and comping), [13 Modulation](13-modulation.md) (the lane design) · **Checkpoint 3** follows [M10](10-daily-driver.md).

**Goal, in plain words:** a song can change over time and has a shape. Automation (built), markers, sections, tempo and metre changes, and a MIDI editor with real tools, so a song can be finished without workarounds.

**Pillars:** 5, 6, 7, 9.

## Steps
The MIDI editor's everyday tools (spec: [midi-tools.md](../systems/midi-tools.md), planned 2026-12-15; one build session, one playtest after 9.4c). Moved out (2026-12-14): note expressions and pitch modulation to [13.3](13-modulation.md), transforms saved as rules to [20](20-extend.md).
- [x] 9.4a **Tools and ranges:** a tool row in the Notes panel (Pointer, Draw with paint, Split, Erase, Range, Listen; tap a key to switch, hold to borrow); Glue; range selection (ruler drag or the Range tool) with stretch, Delete, Copy, Paste, Duplicate; Alt+wheel row height; Shift locks an axis (notes, and clips in the arrangement).
- [x] 9.4b **Note operations and groove:** operation popups; Humanize, Velocity, Legato, Fixed length, Remove overlaps, Quantize ends, Mute; release velocity and the velocity lane's chooser; Groove per clip (Swing 8ths/16ths, the song's grooves, extract, commit) replacing swing, with migration.
- [x] 9.4c **Controller lanes and curves:** pitch bend, mod wheel and CC lanes under the notes on 9.1's lane design (shared painter and gestures), Draw shapes, pitch bend's range, snap to centre and reset at the clip's end, recorded data thinned; a bend handle and segment shapes (Straight, Bend, S-curve, Step) on automation and controller lanes; ranges carry points.
- [x] 9.R Simplify and rebuild review, done 2026-12-16 ([process/simplify.md](../process/simplify.md)): four merges (a Step shape stores a real step on controller lanes, Paste and Draw share one replace; the Groove button runs the named actions and a groove name the song lacks reads as None; loudness measured on the song's tick, not the Mixer's; one lane rule for Select all, Paste and Ctrl-fine in both panels). Rebuild review and proposals below.

**Proposed by 9.R, waiting on Stephen** (none built; order and placement are his call, recommendation: all three before the Mac playtest, 9.8 only after the conversation):
- [ ] 9.5 **Polish: the MIDI editor's leftovers** (Backlog "For 9.5"): pen shapes as actions with their width, a lane's right-click order and the velocity lane's, a range's move carrying points, curve styles pickable, the Draw drag previewing without editing, the keys lighting up, Draw note length, resizable lanes, a clip's edges in the Notes panel. *M overall, Sonnet.*
- [ ] 9.6 **Ranges and note selections, one selection** (rebuild of 9.4a's Range; *L, Opus*). Prior art: Live 12's editor has one selection that is either a timespan (drag the background) or notes, and Enter toggles between the span and the notes that begin in it; Transformations act on the selected notes, else the time selection. Logic's Q-Range and Cubase's catch range let notes played a little early count as on the beat. Proposal: **a note selection carries a time span** (from its first note's start to its last note's end, out to the grid), drawn as a box with **stretch handles**, so any chosen phrase stretches proportionally and Duplicate repeats that span; a ruler drag **selects the notes playing in the span**, with notes starting up to a 1/32 early (DRAFT) counted as the bar's, not the next bar's; the span is part of the selection's undo, so Ctrl+Z brings back its size. The separate range state, its own Delete/Copy/Paste paths and the Range tool's row-picking merge into the note selection (expected net deletion). Controller points in the span still go with it.
- [ ] 9.7 **One home for note operations and the groove** (rebuild of 9.4b's popups; *L, Opus*). Prior art: Live 12 keeps Transformations and the groove in the clip view's panels, previewing live; Cubase has a Quantize Panel and the Logical Editor (filter + action, presets runnable from a menu); Logic's MIDI Transform window has presets and an Apply. Proposal: **a side panel in the Notes panel** (a tool-row toggle, DRAFT right-hand side) with Groove, Quantize, Humanize, Velocity and Length sections; each previews live on the selection (else the clip), with **Apply** and **Discard** buttons; amounts always start from the notes as they were when the section opened, so nothing stacks by accident; wider ranges (velocity over 0–127, timing up to a 1/8). The popups and their key-at-the-mouse path go (keys open the panel at that section). **Not proposed now:** operations as live effects with a badge (Premiere/Illustrator): that is a second non-destructive system beside the groove and M11's MIDI effects; recommend M11's MIDI effects (11.6) carry it, as devices on the track, so there's one.
- [ ] 9.8\* **Curve handles: arms on points or the diamond?** Open conversation first (see Backlog). Not decided.

End of M9: the Mac playtest (decisions.md 2026-12-10).

## Rebuild review (9.R, 2026-12-16)
Each system built or patched in M9, `e304261..` (69 commits, src 30.9k → 39.5k lines):
- **Clip model (9.0a), beats as MIDI (9.0b), named actions (9.0c):** keep. One model each; their later fixes were missed connections (the arm rule, swing reaching playback), not patches on patches.
- **Automation (9.1–9.2):** keep. One exception stands on purpose (AutomationPasses' 250 ms return); the lane gestures moved into the shared `CurveLaneEditor` in 9.4c.
- **Timeline (9.3):** keep. Three review-fix rounds were about bars across tempo changes, now tested (TimelineTest).
- **MIDI tools (9.4):** rebuild two parts, 9.6 (ranges) and 9.7 (operations): the playtest's complaints were about where things live, and `NotesView.cpp` (2,027 lines) holds tools, ranges, operations and the velocity lane in one file; each rebuild moves its part out into its own file.
- **Theme corners:** rebuild, already planned as 14.4 (corners as layout, not clipping); nothing to add.
- **Big files:** `ArrangementView.cpp` (1,852) and `Main.cpp` (1,509) are dense, not duplicated; split along features when a step next touches them heavily, not as a step of its own.

## Backlog

For 9.5 (from 9.R; the rest of 9.R's list was merged and is gone):
- **Pen shapes are mouse-only** (the Draw button's right-click): make each shape an action (Tool submenu, palette, a key), the menu with the Style items every right-click has; set one step's width while drawing (Alt-drag or the wheel); a press-and-hold on the Draw button opens its menu, and a small corner mark shows on any tool button that has one (Adobe's habit). *Spec gap, S.*
- **A lane's right-click in one order everywhere:** point or segment items, then Paste and Clear lane, then that lane's own (Bend range, Hide lane), then the panel's (Grid); the velocity lane gets one (its chooser and Reset). *Spec gap, S.*
- **Moving or nudging a range over every row leaves its controller points behind** (Delete, Copy, Paste, Duplicate and stretch carry them). Folds into 9.6 if that's built. *Spec gap, S.*
- **Curve-lane styles can't be picked by right-click:** a controller lane's curve picks the velocity well's style, and nothing picks `arrangement/automation/handle`; the Style menu needs to know a point or handle is under the mouse. *Spec gap, S.*
- **A Draw drag edits the lane on every move** (undo its last pass, lay it again), so an automation pass written meanwhile could join it; preview the drawing and write it once on release (the ruler's tempo drags do the same: one design for both). Menus already close with the song (`closeSession`). *Spec gap, S.*
- **Every MIDI clip's playback copies its notes**: kept as one path (9.R): a second, copy-free path would be a special case; revisit only if a profile shows it. *No change.*
- **Notes before a clip's start, and the clip's edges in the Notes panel:** recorded notes played a little early, before the clip's start, still sound (Live plays only notes that start inside); decide the rule. Drag the clip's start and end in the Notes panel's ruler (today only a loop's brace drags there), and a *Crop to clip* that deletes the notes outside it. *Spec gap, M.* clips.md.
- **Lanes in the Notes panel resize and collapse** like the arrangement's. *Spec gap, M.*
- **The piano keys light the pitch** of the note being drawn, clicked or dragged. *Spec gap, S.*
- **Draw tool note length:** change a new note's length as it's placed (the wheel, or a drag). *Spec gap, S.*

For 9.6 and 9.7: Stephen's playtest notes (2026-12-16) are in the steps above; the step's spec rewrites midi-tools.md "Ranges" and "Operations".

For 9.8 (open conversations, talk first):
- \* **Tangent handles on curve points (talk first, don't build):** instead of the diamond in each segment: a line out of each side of a point (one at the ends), as in a vector drawing app. His sketch (2026-12-16): each point a square; from it an arm ending in a round knob; dragging the knobs shapes the curve between two points (one arm per side, so a point in the middle has two). In the sketch the arms lie flat, so a curve leaves and enters its points level and eases between them. 2026-12-15 chose one bend per segment because two handles need our own curve model (Tracktion's curve has one bend per segment) and dense points for playback; say the cost and ask before building. Drag-to-bend and double-click-adds were swapped in already (decisions.md 2026-12-16). *Change of mind, L.*
- \* **Bézier arms or the diamond?** (Stephen, 2026-12-16): before any work on tangent handles, an open conversation on which is the more approachable tool for bending curves: arms on each point (his sketch, the Backlog item above), the diamond in each segment (built), or something else. 9.R brings research (who uses which, what beginners find easier) and the cost, then asks. Not decided until he says so.
