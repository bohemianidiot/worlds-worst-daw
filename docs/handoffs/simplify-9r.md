# Handoff: the M9 simplify and rebuild review, roadmap step 9.R

**Where it stands (2026-12-16):** all of M9's build steps are done and pushed: 9.0a–c (clip model, beats as MIDI, named actions), 9.1–9.2 (automation), 9.3 (timeline), 9.4a–c (the MIDI editor's tools, controller lanes and curves). 9.4 was playtested on 2026-12-16; the clear bugs were fixed (`7e39af5`), and the rest was filed. The last simplify session was 9.S (`e304261`, 2026-12-10), so 9.R covers everything since: `e304261..HEAD`.

**Model:** Opus. A rebuild review weighs designs across seven systems and writes rebuild proposals; that's judgement work, not routine edits.

**Purpose, in plain words:** M9 added a lot quickly, and the playtests patched it in place. Before M10 builds the daily-driver polish on top, this session cuts what's dead or duplicated, makes the features behave alike where they should, and says honestly which parts would be better rebuilt from their spec than patched again. Without it, every later step pays for the clutter and the inconsistencies Stephen keeps tripping over (one rule in the arrangement, another in the Notes panel).

**Pillars served (pitch.md):** 5, 6, 7, 9 (M9's), and the bloat rules in CLAUDE.md.

**Read first, in order:** CLAUDE.md; docs/pitch.md; docs/process/simplify.md (what this session does) and docs/process/triage.md; decisions.md entries from 2026-12-10 ("Checkpoint 2", "Named actions before automation") to the end, above all 2026-12-15 "MIDI tools (9.4)" and 2026-12-16 "Curve lanes: drag bends a segment"; docs/roadmap/09-automate.md (its Backlog is this session's work list); the specs of the systems touched: clips.md, beat.md, actions.md, automation.md, timeline.md, midi-tools.md, notes.md, theme-engine.md (corners); docs/systems/README.md (shared systems); docs/line-count.md.

**Backlog items for this work:** every entry in 09-automate.md's Backlog. Two kinds:
- *"For 9.R"* (ten small items from the 9.4 reviews: the playback copy, the Groove button's direct calls, lane rules differing between the arrangement and the Notes panel, pen shapes mouse-only, moving a range leaving points, curve-lane styles not pickable, menus outliving a closing song, the Step shape's hair point, a pasted clip's groove name, loudness on the Mixer's timer): fix the small ones here if they are deletions or merges; otherwise turn them into a polish step.
- *"From the 9.4 playtest"*: three **redesigns to propose as rebuild steps, not build**: ranges vs note selections; one home for note operations and the groove; tangent handles (**asterisked: an open conversation with Stephen first**, see Open questions; bring research on which is more approachable, arms or the diamond, and the cost, then ask). The smaller playtest items (notes before a clip's start and the clip's edges, resizable lanes, the keys lighting up, Draw note length, pen step width) get placed into a step.
Checked the inbox: empty.

**Prior art to study:** for the three redesign proposals only, a short pass each, written into the proposal (and later the spec's Prior art): how Live, Cubase, Bitwig, FL and Logic separate a time range from a note selection, and stretch a chosen phrase; where they keep note operations (Live's MIDI Transform/Generate panel, Cubase's Logical Editor and Quantize panel, Logic's MIDI Transform); which DAWs bend curves with arms on points versus a handle per segment (Bitwig, Reaper, Logic, Live, FL) and what beginners find easier.

**Spec status:** the specs are approved or DRAFT as built; this session changes no behaviour except deletions, merges and making alike what should be alike (each such change goes into the spec in the same commit).

**Done means:**
- The simplify pass's four parts (simplify.md): the rebuild review per system (clip model, beats as MIDI, named actions, automation, timeline, MIDI tools, the theme engine's corners), the consistency sweep, the checklist check (shared-systems list, `.claude/agents/` instructions), and the docs check (triage of every milestone file).
- Commits of deletions and merges only, each with net lines, `.\build.ps1 -Test` passing after each; the reviewer's quick pass on the whole 9.R diff; CI green on Windows and macOS.
- A `docs/line-count.md` row for the end of M9.
- Rebuild proposals written as roadmap steps (in 09 or the milestone they belong to) and presented to Stephen in the closing message, each with its cost, research and a recommendation; none built.
- The asterisked tangent-handle question put to him, with research.
- No playtest unless a merge changes something he'd see; if so, one short list, each step standing alone (what to open and select first), names as on screen.

**Out of scope:** building any rebuild or redesign; new features from the backlogs of M10 onward; the shortcut-language rethink (10.3, placed at Checkpoint 3); M9's end-of-milestone Mac playtest (that's Stephen's, after 9.R).

**From the chat that no other file holds:** checked: nothing missing from the repo. Two notes: `src/ui/NotesView.cpp` is ~2,000 lines and `ArrangementView.cpp` ~1,850, both candidates for splitting along the features they hold; and Stephen's playtest verdict on 9.4 was that the behaviour works "in clean, simple applications" and his complaints were about where things live and how ranges and operations are reached, which is what the three proposals answer. A work habit: PowerShell 5's `Set-Content -Encoding utf8` writes a BOM; edit files with the Edit tool or Python.
