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

## Open questions
- None waiting on Stephen.
