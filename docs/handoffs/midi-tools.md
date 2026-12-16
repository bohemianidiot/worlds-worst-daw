# Handoff: the MIDI editor's everyday tools, roadmap step 9.4 (planning session, no code)

**Model:** Opus. Mostly research and design. This session writes the spec and stops; a fresh session builds from it (CLAUDE.md workflow 2).

**Purpose, in plain words:** the Notes panel can place and drag notes, and not much more. Without real tools (trim, split, a pen for curves, swing and humanize, selecting a stretch of time, controller lanes), Stephen and their partner would finish a part in another DAW.

**Pillars served (pitch.md):** 5, 6, 7, 9.

**Read first, in order:** CLAUDE.md; docs/pitch.md; decisions.md 2026-12-10 "Named actions before automation" and "Beats are MIDI", 2026-12-13 "Automation (9.1–9.2)" (controller lanes are in 9.4), 2026-12-14 "Roadmap re-planned"; docs/systems/notes.md (the current editor, including what it borrowed and didn't), clips.md, automation.md (the lane design controller lanes reuse), beat.md (beats are MIDI), actions.md, docs/systems/README.md (required spec sections, shared systems); docs/roadmap/09-automate.md.

**Spec status:** none yet. Write it first: extend notes.md or add its own page, whichever keeps one home for each behaviour.

**Backlog items for this work:** every entry under "For 9.4" in 09-automate.md: the leaders' tools one by one; a tool bar; a pen with bezier handles; range selection; Alt + wheel row height; Shift locks timing; customisable swing; release velocity; pitch automation open to any source.

**Prior art to study:** what each leader's note editor is praised and criticised for: Cubase (Key Editor, Logical Editor), Ableton Live (clip view, MIDI Transformations), FL Studio (piano roll tools), Logic, Bitwig (operators), Pro Tools (MIDI Editor, Event Operations). Tool modes against one smart tool. Selector against Grabber (range selection). Swing and groove templates. Controller-lane editing. Premiere's tool bar, which Stephen named as the feel they want. Stephen's DAW is Pro Tools; the partner uses Ableton and FL.

**Questions that shape the design** (check with Stephen after research, before the spec is final):
- A tool bar of modes changes the current "one smart tool" decision in notes.md. What does the smart tool still do with a tool bar there?
- 9.4 is large. Should it split into two or three build steps, and which tools come first?
- How range selection behaves here, given the arrangement takes the same design later (M12).

**Done means (for this session):** a spec with Purpose, Pillars served, Prior art, Behaviour, Connections, Not covered and Tests; DRAFT taste items listed; its build steps written into 09-automate.md; Stephen has marked it up; committed and pushed; a build handoff brief written.

**Out of scope:** note expressions and pitch modulation (13.3); transforms saved as rules (M20); eighth-note metres and groupings (M15); the timeline follow-ups and grid-zoom note (M10's Backlog). No code in this session.

**From the chat that no other file holds:** checked: nothing missing from the repo.
