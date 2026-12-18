# Handoff: the properties portal, a design session (plan mode, no code)

Purpose, in plain words: every window (Notes, Arrangement, Mixer...) gets one responsive side panel, the **properties portal**, that shows that window's settings and the options of whatever is selected or the tool in hand. Today those things are scattered: Groove and Other clips sit in the Notes tool row, pen shapes and step width in an options bar, Align selection in the options bar, display settings in a ... menu or Settings. Stephen can't find things, and the Notes panel keeps growing chrome. This session designs the portal once, so every later window repeats it. Output is a spec (`docs/systems/properties-portal.md`), a prototype of the layout if useful (`prototypes/`), and re-planned roadmap steps. No code in `src/`.

Pillars served (pitch.md): 5, 9 (read the pitch to confirm which numbers match "everything is where you look for it" and "customisable").

Read first, in order: CLAUDE.md, docs/pitch.md, docs/decisions.md (2026-12-17 entries: tools the Adobe way, panels resize, modifier keys, Settings scan), docs/handoffs/m9-playtest-2-feedback.md (items 5, 7, 9–15, 21), docs/roadmap/14-look.md Backlog ("The properties portal", "Colour parenting"), docs/roadmap/09-automate.md step 9.11 (i, k, l), docs/roadmap/10-daily-driver.md Backlog (Settings, per-panel header menus), docs/systems/docking.md, docs/systems/midi-tools.md ("Note operations: one side panel", tool options bar), docs/process/checkpoint.md.

Backlog items for this work: 14-look.md "The properties portal"; 09-automate.md 9.11 (i), (k), (l); 10-daily-driver.md "A menu on every panel's header", "Settings is a layer above everything".

Prior art to study (write into the spec): Illustrator and Photoshop's Properties and Control bars (contextual, per tool and selection); After Effects' Effect Controls; Premiere's Essential Graphics; Cubase's Inspector and MIDI editor Key Editor "Inspector"; Ableton Live's Clip view and Notes/Selection panels; Bitwig's Inspector; Reaper's per-window docks. What is rated best, what makes it work, what our two users (Ableton and Adobe habits) expect.

Spec status: none yet: write it first (CLAUDE.md "New system"), ask Stephen with quick multiple choices where taste is involved, then give the research pitch and wait.

Done means: `docs/systems/properties-portal.md` with all required sections (Purpose, Pillars, Prior art, Behaviour, Connections, Not covered, Tests); a decisions.md entry; the roadmap re-planned (steps for the portal's shell, the Notes panel's move into it, the operations controls 9.11 i, the lane stack second pass 9.11 k, other windows later); docs/systems/README.md shared-systems list updated; committed and pushed. No `src/` changes.

Out of scope: building anything; the Settings redo (10-daily-driver.md); colour inheritance (14-look.md).

From the chat that no other file holds (Stephen, 2026-12-17, condensed from the playtest-2 feedback; items 15 and 21 there are the full text):
- One portal per window, case by case; the same shape everywhere: **(a)** a top zone of that window's general settings and toggles (Notes: the clip's name, show notes from other tracks with an opacity slider, scale and display settings, align selection to grid or notes, snap), **(b)** a very responsive zone for the tool in hand or the selection (Draw: pen shape and step width; Split: modes), **(c)** under that, fold-out sections (Groove, Quantize, Humanize, Velocity, Length, and more).
- It shows and hides quickly. The tool row, the portal and the lane stack should each be draggable, dockable sub-panels with headers, so the tool row can go vertical (even left of the piano keys, or beside the portal). Every subdivision of a panel should be a real, resizable container, not a drawn trick.
- The panel's ... menu keeps container things only (pop out, collapse, maximise, scale); display and notes options live in the portal.
- Operations need many more controls, Cubase-style: Quantize to a chosen value and to the grid, Humanize range as a chosen value, Groove numbers selectable. He feels his earlier requests for these were ignored: check the 9.7 spec and the 2026-12-16 notes.
- Groove selector (label + chosen name in a darker field) is liked; the toolbar's Groove and Other clips buttons go away once the portal exists. The tool row's divider goes with the pen options.
- Modifier keys (decisions.md): Alt free and copy, Shift add and axis lock, Ctrl utility.
- Lane headers: draggable wider, full titles, one add-lane control at the bottom, reorderable, selectable and deletable like arrangement lanes, Velocity optional; design them with the portal.
- Icons will be restyled in the graphics pass; the chevron style may become a setting. Do not design icons here.
- He wants numbered, plain-words questions; research first, then a short pitch, then wait for his reply before the spec is final.

Model: Opus (a design session). Start in plan mode.
