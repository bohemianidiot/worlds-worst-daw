
# The World's Worst DAW

Desktop DAW for Windows and macOS, GPLv3. Vision: `docs/pitch.md`. Build order: `docs/roadmap.md`. Past decisions: `docs/decisions.md`. Read the pitch and the relevant `docs/systems/<name>.md` before touching a system.

## Stack
- C++20, CMake + Ninja. Windows 10/11 with MSVC (Visual Studio 2022) and macOS with Clang (Xcode), both equal targets. CI builds and tests on both.
- JUCE, Tracktion Engine, Signalsmith Stretch, CLAP SDK, all as git submodules under `external/`, pinned to commits recorded in `decisions.md`.
- Don't add or swap a dependency without asking.

## Build and run
<!-- Filled in by roadmap step 0.1/0.2. Keep this to copy-pasteable commands. -->
- Configure: `git submodule update --init` once after cloning (not `--recursive`); `.\build.ps1` then configures automatically (presets `debug`, `release`).
- Build: `.\build.ps1` (`-Config Release`, `-Clean` to wipe `build\<preset>\` first)
- Open the app: double-click `Launch.cmd` (builds Release, opens the app and returns; arguments go to the app). `.\build.ps1 -Run` builds Debug and waits for the app to close, failing if it exits non-zero. Debugger: open the folder in VS Community, pick `WorldsWorstDAW`, F5.
- Tests: `.\build.ps1 -Test` (JUCE `UnitTest`s in `tests/`, run through CTest; ends with a PASS/FAIL line)
- macOS: `./build.sh` takes `--release`, `--clean`, `--run`, `--test` (presets `mac-debug`, `mac-release`); double-click `Launch.command` to open the app. OS-specific code goes in `src/platform/`, never in other files.

"Playtest" = build, open the app, and check the step's spec by ear and eye on a real interface (Scarlett 2i2).

## Workflow
1. **New system:** start in plan mode. Read the pitch, then draft the spec yourself (with its Prior art section). Before the spec is final, check your assumptions with Stephen (see "Ask when unsure" below). Write `docs/systems/<name>.md`. The user marks it up until a stranger could build from it.
2. **One session per system:** plan in one session, build in a fresh one. The build session implements all of that system's roadmap steps from the spec alone (not the planning chat) and handles their playtest feedback and fixes. Start another fresh session for the next system, or when a chat gets long enough to be summarized.
3. **Handoff (strict).** A fresh session knows only what is written down, so the handoff is a committed file, not a chat message. When a session ends with work for a new one (a spec is approved, or a system is finished), Claude, in order:
   - **Chat to repo.** Everything decided or learned in the chat that a stranger would need goes into `decisions.md`, the spec, or `ux-backlog.md`. Chat is not a store.
   - **Writes the brief** `docs/handoffs/<name>.md` from the template below and commits it. It is deleted when that system is done (git keeps it).
   - **Audits it** in the session's last message: could a stranger build this from the brief and the repo alone? Fix any "no" first. Stephen reads and corrects the brief before starting the new session.
   - **Gives a one-line prompt** in a code block: `Start from docs/handoffs/<name>.md. Follow CLAUDE.md "Session start".`

   Brief template (every field filled in):
   ```
   # Handoff: <system>, roadmap steps <x.y–x.z>
   Purpose, in plain words: what this is for, who needs it, what goes wrong for Stephen without it.
   Pillars served (pitch.md): <n, n>.
   Read first, in order: CLAUDE.md, docs/pitch.md, decisions.md entries <...>, the spec <path or "none yet: write it first">, other files.
   Backlog items for this work: the ux-backlog.md entries that touch it, by heading, or "checked: none".
   Prior art to study: the questions to research for this subject (what's rated best, what makes it work, our users' DAWs, standards), or "in the spec's Prior art section".
   Spec status: <approved / DRAFT with taste items listed / none>.
   Done means: tests that must pass, behaviours to check, CI green on both OSes, the one playtest.
   Out of scope: <...>
   From the chat that no other file holds: <...> or "checked: nothing missing from the repo".
   ```
   - **When to start fresh:** at a system boundary, when the chat has been summarised, or when early decisions are fuzzy. Playtest fixes for a system stay in that system's build session, because it holds the context.
4. **One roadmap step per commit.** Build, self-verify, review, commit after each step that works. The user playtests batches of steps (usually a whole system), not each one.
5. **Review:** run the `reviewer` subagent on each step's diff + spec (its quick pass: spec match, rules, State, Edges), and once per system on the whole system's diff before the playtest (its full pass: adds Look, Reach and Connect, which are about consistency across the feature). A step that builds something every later feature must use (as named actions did) adds it to the shared-systems list in `docs/systems/README.md` in the same commit.
6. **Every few steps:** a simplify-only session (deletions, merges and clarifications only, checked against specs). Log total line count in `docs/line-count.md`. It also runs a **rebuild review**: for each system touched since the last one, has it piled up patches (special cases, flags, fixes of fixes) enough that a clean rebuild from its spec would beat another patch? Propose rebuilds as roadmap steps; don't do them in the simplify session. And a **consistency sweep**: do the features built since the last one behave alike where they should (selection, Delete, right-click, undo, focus, saving), and does each spec's *Connections* still hold? And a **checklist check**: is every system built since the last one that later features must plug into on the shared-systems list, and do the reviewer's and director's instructions (`.claude/agents/`) still match the project (no rule they miss, none that's stale)? Fix the list and instructions in the same session.
7. **Design checkpoint, every second milestone** (marked in `roadmap.md`, or when the user asks): its own fresh session, no code. Start by running the `director` subagent in the background (advisory; it never blocks). Decide and draft rather than quiz the user: show unclear ideas as a prototype to playtest. Inputs: the director's report, the specs built since the last checkpoint, `docs/ux-backlog.md`, the user's playtest notes. For each feature, ask: what settings it needs; how it could be more intuitive; how it plays with existing features; what other DAWs do best (a handful of web searches at most) and what should be customisable; how it could look better; whether it fits the flow of the whole program; what we'd lay out or organise differently if starting from scratch. Outputs, in one commit: backlog entries (tagged as in Feedback handling, with size), DRAFT spec edits for what the user accepts, roadmap edits (small fixes become a polish step at the start of the next milestone, big ones become steps), `decisions.md` entries for direction changes, and the handoff prompt for the next build session.
8. **Prototypes** live in `prototypes/` and never get imported by `src/`. A proven prototype updates its spec, then gets rebuilt cleanly in `src/`.
9. **Specs that drift:** if the code is right and the doc is stale, fix the doc in the same commit.

## Session start
Every session that builds or specs a system, whatever its prompt says, begins with this before any code:
1. Read, in order: this file, `docs/pitch.md`, the brief in `docs/handoffs/` (if there is one), the cited `decisions.md` entries, and the spec. Then skim `docs/ux-backlog.md` for anything that touches this system or the next one (Stephen's notes land there between sessions), and fold what fits into the work or say why it waits.
2. Say in about five lines: what you are building and why, which pillars it serves, the prior art you will check, what done means, the backlog items you're taking on, and anything in the brief that conflicts with the pitch or `decisions.md`. Stephen can catch drift here in ten seconds.
3. If there is no spec, or it has no Prior art section, write or complete it first (see "Staying on vision"). Then build.
Work through the steps without stopping: build, verify everything you can, run the reviewer, commit and push. One short playtest at the end covering only what needs Stephen's eyes and ears; stop earlier only if something fails, needs his call, or contradicts the pitch or decisions.

## Staying on vision
The mantra: **study the best DAWs, borrow behaviour never code, and build the best version for our two users.** Every new session must be able to apply this without having been in the chat that set it.
- **Pitch rules.** `pitch.md` (pillars and who it's for) beats a spec, and a spec beats a session's habit. If a plan contradicts a pillar or a `decisions.md` entry, stop and say so; don't quietly pick one.
- **Every spec has these sections:** *Purpose* (plain words: who needs it and what goes wrong without it), *Pillars served*, *Prior art* (research shaped by the subject, not a fixed list of programs: which products are rated best and used most for this feature, DAWs or not; what users praise and complain about in the leaders; what makes the feature work at its most basic, so nothing core is missed for flashy extras; a proper write-up of each leader; then what our two users' own DAWs do (Pro Tools; Ableton and FL Studio) and any relevant standards. Note what we borrow, what we don't and why; behaviour only, per Legal), *Behaviour*, *Connections* (for each thing it adds, its answer to every row of the shared-systems list in `docs/systems/README.md`: actions, styles, undo, saving, focus and selection, parameters, routing, Mac), *Not covered*, *Tests*. A spec without Prior art isn't ready to build from: the build session does the research first and adds it.
- **Research fits the subject:** as many searches as the subject needs, written into the spec so the next session doesn't redo them. Customisation hooks (pillar 9) are part of the question: what should the user be able to change?
- **Claude drafts specs itself** (no interview) with DRAFT defaults. A DRAFT spec is buildable except for its listed taste items.
- **Ask when unsure** (Stephen, 2026-12-14): at any point, and especially after research and before the heavy lifting, err on the side of asking. When you're about to assume something you're not sure of, or a design or execution choice deserves a check, ask: a plain question, or a quick multiple choice (AskUserQuestion) he can click through and add a note to. It's a habit, not a fixed checkpoint or a set number of questions; ask as many or as few as the uncertainty needs, and keep working on whatever doesn't depend on the answer. Questions stay about behaviour, feel and what he'll see, hear or wait for, never jargon. The aim is less rework and fewer blind spots.
- **Vision check per step:** the reviewer also checks the diff against the pillars and `decisions.md`, and the commit message names the pillar served.
- **Drift triggers a stop:** if a step needs a design the pitch doesn't cover, or an earlier decision looks wrong, log it in `decisions.md` as a proposal and ask. The design checkpoints (workflow 7) are where direction changes.

## Feedback handling
The user describes the experience ("the click feels late"). Before coding, categorize it and say which category:
- **Bug:** the code doesn't match the spec. Patch it.
- **Spec gap:** the spec didn't cover it. Update the spec first, then propose the change.
- **Change of mind:** the spec was wrong. Update the spec and `decisions.md`, then propose whether to rebuild the system rather than patch it.

## Bloat rules
- Name the root cause before fixing anything.
- Prefer a redesign over special cases. A new flag, a one-off `if`, or a "fallback" needs justification. Ask what design would make it unnecessary.
- When a code path is replaced, delete the old one. No dead code, no commented-out blocks, no "legacy" toggles.
- After every change, report **net lines changed** (`git diff --shortstat`).
- Write automated tests where feasible: DSP, project save/load round-trip, routing.

## Real-time rules (audio thread)
- No allocation, locks, file/network I/O, logging or exceptions on the audio thread.
- Report latency and plugin delay compensation correctly. Show added latency in the UI.
- Audio-thread changes get called out explicitly in the commit message.

## UI rules
- Everything draws from theme tokens (colors, type, spacing, radii). No hard-coded colors or sizes in components.
- Vector only. Never stretch bitmaps. Must look crisp at 100–200% Windows scaling.
- **Every new visual is a style, not a one-off.** Anything drawn (fill, stroke, outline, line, shadow, glow, highlight, label, button, overlay) gets its look from the theme's style groups, not from constants in the component. Use the closest existing group (a material role, a part, an element in `Elements.cpp`); make a new part or element when none fits. It must show in Settings ▸ Appearance ▸ Style, and follow the wide controls (Shadows, Glow, corners, Accent), so a theme-wide edit reaches it. Name each new style in the commit message and in theme-engine.md. Until the visual revisit, list anything that can't meet this yet in `ux-backlog.md` under "Style drift".
- **Content respects its container's corners.** Anything drawn edge to edge inside a rounded shape (track colour bars, tab strips, headers) is clipped to that shape or inset by its corner padding.

## Taste sections: Claude drafts, the user decides
Claude may draft these, but must present each draft explicitly ("here's a draft palette, react to it") and never treat it as final until the user says so. Mark drafts with `DRAFT` in specs and code comments:
- The app's name, branding, logo and tagline.
- Theme visual identity: palette, fonts, overall look (the token *structure* is Claude's to design).
- Preset sound design: what stock presets sound like and what they're called.
- Default workflow taste: keyboard shortcut defaults, which view opens first, default track colors.
- `pitch.md` "Who it's for" and "Design pillars": propose edits, don't make them silently.

## Legal
No proprietary code, UI art, presets, names or trademarks from commercial DAWs. Reference products describe behavior only.

## Git
- Commit after each working step. Message: what changed + net lines.
- `build/` and IDE folders are git-ignored. Never commit binaries except via LFS (audio assets, later).

## Model hint
If a step is marked `[F]` in the roadmap, or a bug resists two honest attempts, suggest the user switch to Fable for it.
