# M9 — Automate

**Status:** in progress (9.S–9.3 built: [done.md](done.md)) · **Needs:** the clip model, beats as MIDI, named actions (built) · **Feeds:** [10 Daily driver](10-daily-driver.md), [12 Tracking](12-tracking.md) (ranges for punch and comping), [13 Modulation](13-modulation.md) (the lane design) · **Checkpoint 3** follows [M10](10-daily-driver.md).

**Goal, in plain words:** a song can change over time and has a shape. Automation (built), markers, sections, tempo and metre changes, and a MIDI editor with real tools, so a song can be finished without workarounds.

**Pillars:** 5, 6, 7, 9.

## Steps
The MIDI editor's everyday tools (spec: [midi-tools.md](../systems/midi-tools.md), planned 2026-12-15; one build session, one playtest after 9.4c). Moved out (2026-12-14): note expressions and pitch modulation to [13.3](13-modulation.md), transforms saved as rules to [20](20-extend.md).
- [ ] 9.4a **Tools and ranges:** a tool row in the Notes panel (Pointer, Draw with paint, Split, Erase, Range, Listen; tap a key to switch, hold to borrow); Glue; range selection (ruler drag or the Range tool) with stretch, Delete, Copy, Paste, Duplicate; Alt+wheel row height; Shift locks an axis (notes, and clips in the arrangement).
- [ ] 9.4b **Note operations and groove:** operation popups; Humanize, Velocity, Legato, Fixed length, Remove overlaps, Quantize ends, Mute; release velocity and the velocity lane's chooser; Groove per clip (Swing 8ths/16ths, the song's grooves, extract, commit) replacing swing, with migration.
- [ ] 9.4c **Controller lanes and curves:** pitch bend, mod wheel and CC lanes under the notes on 9.1's lane design (shared painter and gestures), Draw shapes, pitch bend's range, snap to centre and reset at the clip's end, recorded data thinned; a bend handle and segment shapes (Straight, Bend, S-curve, Step) on automation and controller lanes; ranges carry points.
- [ ] 9.R Simplify and rebuild review ([process/simplify.md](../process/simplify.md)): for each system built or patched in M9 and the theme engine's corners, does a clean rebuild beat another patch? Propose rebuilds as steps. Then deletions, merges, the line count, and a triage of every milestone file.

End of M9: the Mac playtest (decisions.md 2026-12-10).

## Backlog

For 9.4: every item below is taken into [midi-tools.md](../systems/midi-tools.md) (2026-12-15) and leaves when its step is built.
- **The MIDI editor's tools, leader by leader** (8.x playtest): researched in the spec's Prior art; built across 9.4a–c, the rest in its Not covered. *Spec gap, L.*
- **A tool bar in the Notes panel** like Premiere's: 9.4a (smart Pointer plus tools, Stephen's pick). *Change of mind, M.*
- **A pen tool with bezier handles**, one pen for lanes and notes: 9.4c, as one bend handle per segment plus shapes (Stephen's pick). *Spec gap, M.*
- **Range selection, as well as note selection**: 9.4a (ruler drag and the Range tool; the arrangement in 12.4). *Spec gap, L.*
- **Alt + wheel makes rows taller**: 9.4a (Notes panel; arrangement lanes have no height yet). *Spec gap, S.*
- **Shift while dragging locks timing**: 9.4a, as an axis lock for notes and clips. *Spec gap, S.*
- **Swing should be customisable**: 9.4b's Groove. *Spec gap, M.*
- **Release velocity** per note: 9.4b. *Spec gap, S.*
- **Pitch automation for MIDI, open to any source**: 9.4c draws it; 13.1/13.3 add sources onto the track's pitch bend. *Spec gap, L.*

For 9.R:
- **Integrated loudness is advanced by the Mixer view's timer**, so engine state depends on a view (Checkpoint 1). *Spec gap, S.*

## Open questions
- None waiting on Stephen.
