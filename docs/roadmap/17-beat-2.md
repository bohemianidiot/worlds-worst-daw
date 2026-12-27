# M17 — Beat II

**Status:** built 2026-12-23 (overnight), waiting for its playtest · **Needs:** [M13](13-modulation.md) (racks hold rows), [M15](15-time-and-pitch.md) (slicing) · **Feeds:** [18 Jam](18-jam.md).

**Goal, in plain words:** FL-style beat-making grows up: patterns of any length and metre, variations, choke groups, each row with its own mixer channel and effects, slicing a loop into rows, and a Beat view whose layout is designed rather than inherited.

**Pillars:** 4, 5.

## Steps
- [x] 17.1 *(built 2026-12-23, to playtest; shaping grooves is still in the Backlog)* Pattern lengths beyond 16 steps; pattern variations (was 19.1). After 9.0a/9.0b a beat clip is as long as its content; check what's left. FL-style: each pattern its own length, metre and step size (7/8, 5/4, triplet 16ths), working with the song's time-signature changes.
- [x] 17.2 *(built 2026-12-23, to playtest)* Choke groups *(built 2026-12-23, to playtest)*; per-row mixer channels and effects (on 13.2's racks) (was 19.2).
- [x] 17.3 Slicing a loop into rows (was 19.3). *Built 2026-12-23, to playtest.*
- [x] 17.4 *(built 2026-12-23 as a switch, to playtest)* **The Beat view's layout:** where + Row goes, seeing a row's note, which way rows run.

## Backlog
- **+ Row at the top of the Beat view isn't intuitive**; seeing a row's note visually (as well as the Note… menu) would help (9.0 playtest). *Spec gap, S.* → 17.4.
- **Row order is bookmarked, not settled:** lowest note at the bottom (decisions.md 2026-12-10) makes old songs' rows flip and a pasted beat read upside down from how he built it. Revisit with + Row. *Taste, S–M.* → 17.4.

- *(Built 2026-12-23, to playtest; an amount driven by other sources waits)* **Grooves you can shape** (Stephen, 2026-12-17): Groove gives presets (Swing 8ths, Swing 16ths, From this clip) and an amount; he wants finer control: set the swing ratio, edit a groove's per-step timing and velocity, save his own, while the presets stay one click and set everything for you. Its amount (and which groove) can be driven by other sources (13-modulation.md "Every amount can be driven"). *Spec gap, M.* → 17.1 or its own step.
- **Variations in the arrangement and Session grid** (Stephen, 2026-12-27): get a variation out of the Beat view by dragging or sending it there; see and change which one a clip plays from the arrangement; give parts of one long clip different variations (perhaps extend, split, then set each), or choose by loop pass. Today it works by splitting the clip, selecting a piece and changing it in the Beat view: "works, just clunky". *Spec gap, M.*

## Open questions
- Row order (above).
