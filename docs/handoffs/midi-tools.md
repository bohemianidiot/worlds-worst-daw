# Handoff: the MIDI editor's everyday tools, roadmap steps 9.4a–9.4c (build session)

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

**Out of scope:** note expressions and MPE (13.3); modulation driving pitch bend (13.1); strum, arpeggiate, chop and other phrase transforms (M11 MIDI effects, M20 rules); the arrangement's range and tool bar (12.4); controller lanes on beat clips (17); two-handle Bézier points (Stephen chose one handle per segment).

**From the chat that no other file holds:** checked: nothing missing from the repo. Two engine facts found while planning, both in the spec: Tracktion's `MidiNote` has no release velocity (ours is a `release` property on `NOTE`, as `pitch` and `chance` are), and Tracktion's `AutomationCurve` curve value −0.5…0.5 is a one-control-point Bézier (beyond ±0.5 it flattens the ends), so the bend handle is that control point and controller ramps should use the same maths.
