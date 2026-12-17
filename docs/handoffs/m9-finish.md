# Handoff: finishing M9, roadmap steps 9.5–9.8

**Where it stands (2026-12-16):** M9's build steps and its simplify session (9.R) are done and pushed, and CI is green. 9.R's rebuild review proposed four more steps, and Stephen approved all four for M9, before the Mac playtest: 9.5 polish, 9.6 and 9.7 (rebuilds of two parts of the MIDI tools) and 9.8 (more control from the curve bend). They're written as steps in `docs/roadmap/09-automate.md`, each with its prior art and cost.

**Model:** Opus. 9.6 and 9.7 are design rebuilds (a spec rewrite each, then a rebuild of the code that moves out of `NotesView.cpp`); 9.5 and 9.8 alone would suit Sonnet. Four steps is a lot for one chat: hand off to a fresh session (this same brief, updated with what's done) when the chat passes about 150k tokens, at a step boundary.

**Purpose, in plain words:** the 9.4 playtest found that the MIDI editor's tools work, but where they live confuses: a ruler range and a note selection are two different selections, note operations pop up at the mouse and stack when re-run, and a dozen small things are missing (pen shapes only by mouse, lanes that don't resize, the keys not lighting up). Without this, Stephen keeps tripping over two ways of doing one thing every time he edits notes, and the Mac playtest would test a design that's about to change.

**Pillars served (pitch.md):** 5 (the arrangement, automation, timeline and MIDI editor), 9 (named actions, customisation), and 4 for the groove in 9.7.

**Read first, in order:** CLAUDE.md; docs/pitch.md; decisions.md entries 2026-12-15 "MIDI tools (9.4)", 2026-12-16 "Curve lanes: drag bends a segment", 2026-12-16 "Curves: keep one bend per line now, a vector pen later; 9.5–9.8 finish M9"; the spec docs/systems/midi-tools.md (above all "Ranges", "Operations" and the curve sections), with notes.md, automation.md and actions.md for what it touches; docs/roadmap/09-automate.md (steps 9.5–9.8, the "Rebuild review (9.R)" section and the Backlog); docs/systems/README.md (shared systems: CurveLaneEditor, named actions, Clip playback).

**Backlog items for this work:** 09-automate.md's Backlog "For 9.5" (ten entries: pen shapes as actions with width and press-hold, one lane right-click order and the velocity lane's, a range move carrying points, curve styles pickable, the Draw drag previewing, notes before a clip's start and the clip's edges, resizable lanes, the keys lighting up, Draw note length; the playback copy is "no change"); "For 9.6 and 9.7" (Stephen's playtest notes, in the steps); "For 9.8" (settled, for the record). If 9.6 is built first or together, the range-move item folds into it. Inbox: checked, empty. M10's Backlog has a Right-clicks item for 10.2 that defers to 9.5's order.

**Prior art to study:** in 09-automate.md, step by step (9.R research: Live 12's one selection that is a timespan or notes with Enter to toggle, Logic's Q-Range and Cubase's catch range; Live's Transformations panel, Cubase's Quantize Panel and Logical Editor, Logic's MIDI Transform; Reaper's direct slope drag and one control per line in Live, Logic and Bitwig). 9.6's and 9.7's spec rewrites copy it into midi-tools.md's Prior art and add what's missing: how Live and Bitwig draw a selection's stretch handles, and how a panel previews an operation live without stacking (Live's Transformations, Cubase's Quantize Panel).

**Spec status:** 9.5's items are spec gaps: write each into midi-tools.md (or notes.md, clips.md) in its commit. 9.6 and 9.7 need **midi-tools.md "Ranges" and "Operations" rewritten first** (DRAFT, from the steps' proposals); taste items to show Stephen, not ask: the 1/32 early catch for a ruler range, the panel on the right, its section order. 9.8 is in its step (the bend range is picked by looking and listening; the readout is a style).

**Done means:**
- Each step built, verified, reviewed (the reviewer's quick pass per step) and committed with net lines and its pillar; `.\build.ps1 -Test` passing after each; tests for the new engine behaviour (a selection's span stretching its notes, a ruler range catching early notes, an operation that previews and discards leaving the notes as they were, an apply that doesn't stack).
- `NotesView.cpp` smaller: the range and operations code moves out into their own files (9.R's review), and the separate range state goes (expected net deletion in 9.6).
- Every new visual is a style (the selection box and its handles, the side panel, the bend readout), named in the commit and theme-engine.md.
- The reviewer's full pass (Opus) on the whole 9.5–9.8 diff, then CI green on Windows and macOS.
- One playtest at the end: each step standing alone (what to open and select first), names as on screen, every new feature covered; and for 9.8, ask Stephen what about bending still feels limited, written into 13-modulation.md's "vector pen" entry. Then M9's Mac playtest is his.

**Out of scope:** the vector pen (arms on points, M13's Backlog); operations as live effects with a badge (M11's MIDI effects, 11.6); the arrangement's ranges (12.4 takes 9.6's design later); M10's polish and the shortcut rethink (10.3).

**From the chat that no other file holds:** checked: nothing else missing from the repo. Stephen trusts the write-up in 09-automate.md as the design ("I trust your write-up here"); build from it, show taste calls rather than ask about them. A work habit: PowerShell 5's `Set-Content -Encoding utf8` writes a BOM; edit files with the Edit tool or Python.
