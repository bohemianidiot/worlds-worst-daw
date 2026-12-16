# M9 — Automate

**Status:** in progress (9.S–9.3 built: [done.md](done.md)) · **Needs:** the clip model, beats as MIDI, named actions (built) · **Feeds:** [10 Daily driver](10-daily-driver.md), [12 Tracking](12-tracking.md) (ranges for punch and comping), [13 Modulation](13-modulation.md) (the lane design) · **Checkpoint 3** follows [M10](10-daily-driver.md).

**Goal, in plain words:** a song can change over time and has a shape. Automation (built), markers, sections, tempo and metre changes, and a MIDI editor with real tools, so a song can be finished without workarounds.

**Pillars:** 5, 6, 7, 9.

## Steps
- [ ] 9.4 **The MIDI editor's everyday tools**, researched in depth and specced first (its own planning session): a tool bar of edit modes (select, draw, trim, split, a pen with bezier handles shared with automation lanes, as Premiere's timeline tools); quantize with swing, groove templates and humanize; length and legato tools; release velocity; range selection beside note selection; Alt + wheel row height; Shift-drag locks timing; controller lanes (pitch bend, mod wheel, CC) on 9.1's lane design. Every tool is a named action. Moved out (2026-12-14): note expressions and pitch modulation to [13.3](13-modulation.md), transforms saved as rules to [20](20-extend.md).
- [ ] 9.R Simplify and rebuild review ([process/simplify.md](../process/simplify.md)): for each system built or patched in M9 and the theme engine's corners, does a clean rebuild beat another patch? Propose rebuilds as steps. Then deletions, merges, the line count, and a triage of every milestone file.

End of M9: the Mac playtest (decisions.md 2026-12-10).

## Backlog

For 9.4:
- **The MIDI editor's tools, leader by leader** (8.x playtest, 2026-12-10): Cubase's Key Editor and Logical Editor, Live's clip view and MIDI Transformations, FL's piano roll tools, Logic, Bitwig's operators, Pro Tools' Event Operations; not just the core 8.x built. *Spec gap, L.*
- **A tool bar in the Notes panel** like Premiere's timeline tools (select, draw, trim ends, loop, fade, smart crop, split). Changes the "one smart tool" draft; the arrangement may want the same. *Change of mind, M.*
- **A pen tool with bezier handles** for curves, one pen for lanes and notes; Alt-drag to bend stays (automation playtest #2). *Spec gap, M.*
- **Range selection, as well as note selection** (2026-12-14): select a stretch of time (and rows) as a visible zone, like Live's time selection. With notes selected, dragging the last note's end moves every selected end (today); with a range, dragging its edge scales the whole phrase in proportion. Duplicate repeats the range. Research Live, Cubase, Logic, Bitwig, FL and Pro Tools (Selector vs Grabber). The arrangement takes the same design in [12](12-tracking.md). *Spec gap, L.*
- **Alt + wheel makes rows taller** (Notes panel; arrangement lanes too if it fits). Alt while dragging stays off-grid. *Spec gap, S.*
- **Shift while dragging a note locks its timing** (pitch only); in the arrangement, Shift keeps a clip's time while moving it between tracks. Check which axis each DAW locks. *Spec gap, S.*
- **Swing should be customisable**: amount, what it shifts (8ths or 16ths), groove templates (9.0 playtest). *Spec gap, M.*
- **Release velocity** per note (per-note settings, 8.x playtest); the rest of per-note settings is [13](13-modulation.md). *Spec gap, S.*
- **Pitch automation for MIDI, open to any source** (2026-12-14): the drawn half (controller and pitch-bend lanes) is here; the spec checks [13.3](13-modulation.md) so any source (LFO, pedal, knob, mouse) can later drive the same target. *Spec gap, L.*

For 9.R:
- **Integrated loudness is advanced by the Mixer view's timer**, so engine state depends on a view (Checkpoint 1). *Spec gap, S.*

## Open questions
- None waiting on Stephen.
