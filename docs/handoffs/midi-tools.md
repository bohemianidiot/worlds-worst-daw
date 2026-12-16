# Handoff: the MIDI editor's everyday tools, roadmap steps 9.4b–9.4c (build session; 9.4a is done)

**Where it stands (2026-12-15):** 9.4a is built, reviewed (quick pass, fixes in) and pushed as `b372853`. Not playtested yet: the one playtest after 9.4c covers 9.4a too. This session continues with **9.4b, then 9.4c**.

**Model:** Opus. 9.4a and 9.4b are routine UI and pure note functions; 9.4c touches the playback sequence (ramps built on the message thread) and shares the lane painter between the arrangement and the Notes panel, which is the hard part. If the chat passes ~150k tokens before 9.4c, hand off again with a brief for 9.4c alone.

**Purpose, in plain words:** the Notes panel can place, move, resize, delete and quantize notes, and that's all. Stephen and his partner can't cut a note, paint a hat run, select bars 5–8 to repeat or stretch them, shape swing, loosen a stiff part, make a line legato, or draw a pitch-bend swoop or a mod-wheel rise, so they'd finish parts in another DAW. 9.4 adds those tools.

**Pillars served (pitch.md):** 5, 6, 7, 9 (and 4 through the groove).

**Read first, in order:** CLAUDE.md; docs/pitch.md; decisions.md 2026-12-15 "MIDI tools (9.4)", 2026-12-10 "Piano roll after its playtest" and "Named actions before automation", 2026-12-13 "Automation (9.1–9.2)"; **the spec `docs/systems/midi-tools.md`**; then notes.md (the panel this changes), automation.md (the lane gestures the controller lanes reuse), beat.md (swing, which becomes Groove), actions.md, editing.md, docs/systems/README.md (shared systems); docs/roadmap/09-automate.md.

**Backlog items for this work:** every "For 9.4" entry in 09-automate.md is taken into the spec; remove each from the Backlog when its step is built.

**Prior art to study:** done, in the spec's Prior art section (with sources). Don't redo it.

**Spec status:** DRAFT, design calls checked with Stephen (all four of his picks are in decisions.md 2026-12-15). He has read it and accepted the taste items as drafted for the build (still reacted to at the playtest); keys are provisional until the shortcut rethink filed for 10.3.

**Done means:**
- 9.4a, 9.4b and 9.4c built in that order, one commit each (reviewer quick pass on each, the full pass with `model: opus` once before the playtest), each naming its pillar and net lines.
- The spec's Tests pass through `.\build.ps1 -Test`, including the groove migration test on the old-song fixture (old swing plays the same note-on times) and the release-velocity and controller-ramp playback-sequence tests. CI green on Windows and macOS.
- `tools/audit.ps1` shots of the Notes panel (tool row, a range, two controller lanes) in Graphite and two other presets at 150%, checked.
- The shared curve-lane painter and gestures (`CurveLane`) go on the shared-systems list in docs/systems/README.md in 9.4c's commit, since modulation (13) reuses them. New styles (`arrangement/notes/tools`, `arrangement/notes/range`, the `handle` part of `arrangement/automation`) are named in theme-engine.md and the commit messages.
- One playtest after 9.4c, from the spec's Playtest line, written as numbered "try this / you should see" steps, with the taste items listed for his reaction.

**What 9.4a left for 9.4b and 9.4c to build on (read the code, not just this):**
- `src/engine/Notes.{h,cpp}`: `NoteEdit` + `apply (NoteSource&, NoteEdit)` (remove, then change, then add, as one caller-begun undo step) is how every pure note edit lands; 9.4b's operations (legato, fixed length, humanize…) should return `std::vector<Note>` or `NoteEdit` the same way. `NoteRange` (start, end, low, high, allRows; `holds` = a note starting inside, in its rows) with `notesIn`, `cutRange`, `copyRange`, `duplicateRange`, `stretchRange`; 9.4c's "ranges carry points" extends these to controller points.
- `src/ui/NotesView`: `Tool` enum, `ToolRow` (a child component across the top; 9.4b's **Groove** button goes at its right end), `chooseTool`/`keyStateChanged` for hold-to-borrow via `Actions::keysOf`, `range`/`setRange`/`rangeZone`/`rangeEdgeAt`, `Drag` modes `paint, split, erase, listen, range, rangeStart, rangeEnd, velocityErase`. `applyEdit` begins one undo step. Named constants `clickSlop`, `newVelocity` (DRAFT 100), `holdMs`.
- **Action ids must be two parts** (`category.name`; ActionsTest checks): the tools are `notes.pointerTool`…`notes.listenTool`; 9.4b's `notes.humanize` etc. already fit.
- **A new theme size token must also go into `tests/data/graphite-v1.json`** (ThemeTest "format 1 still loads" compares it with Graphite), as `size.notes.lane` will in 9.4c.
- The audit (`tools/audit.ps1`, Main.cpp `snapshot`) now shoots `notes-range` (a range over bar 2) with the Notes panel **maximised**, so it's judged at a real working size (Stephen: a panel squeezed into the docked layout looks crowded and cropped, so don't judge a UI from it); 9.4c adds two controller lanes to that shot. **Run the audit once, after 9.4c**, not after each step: it shoots every screen of every theme (minutes per theme), and only the Notes shots matter here. Graphite at 150% was checked; Lava and Graphite light shots exist but weren't looked at.
- The reviewer's open, non-blocking notes: the icon stroke width is `t.line * 1.5` in code; a playtest check that plain-letter tool keys never fire while typing in a text field.
- Work habit learned the hard way: never rewrite a file with a script that opens it for writing before reading it (`open(p,'w').write(open(p).read())` empties it). Use the Edit tool or read first.

**Out of scope:** note expressions and MPE (13.3); modulation driving pitch bend (13.1); strum, arpeggiate, chop and other phrase transforms (M11 MIDI effects, M20 rules); the arrangement's range and tool bar (12.4); controller lanes on beat clips (17); two-handle Bézier points (Stephen chose one handle per segment).

**From the chat that no other file holds:** checked: nothing missing from the repo. Two engine facts found while planning, both in the spec: Tracktion's `MidiNote` has no release velocity (ours is a `release` property on `NOTE`, as `pitch` and `chance` are), and Tracktion's `AutomationCurve` curve value −0.5…0.5 is a one-control-point Bézier (beyond ±0.5 it flattens the ends), so the bend handle is that control point and controller ramps should use the same maths.
