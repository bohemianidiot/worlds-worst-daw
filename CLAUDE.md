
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

**How much to test:** run the tests once for each step, before its commit; don't re-run a pass unless the code changed since. Run the full suite once more at the end of the session if anything changed after the last full run. Timings and old-against-new comparisons only for work on speed or drawing, or when Stephen asks.

"Playtest" = build, open the app, and check the step's spec by ear and eye on a real interface (Scarlett 2i2).

## Workflow
1. **New system:** start in plan mode. Read the pitch, then draft the spec yourself (with its Prior art section). Before the spec is final, check your assumptions with Stephen (see "Ask when unsure" below). Write `docs/systems/<name>.md`. The user marks it up until a stranger could build from it.
2. **One session per system:** plan in one session, build in a fresh one. The build session implements all of that system's roadmap steps from the spec alone (not the planning chat) and handles their playtest feedback and fixes. Start another fresh session for the next system, or when a chat gets long enough to be summarized.
3. **Handoff (strict):** a fresh session knows only what is written down. When a session ends with work for a new one, follow [docs/process/handoff.md](docs/process/handoff.md): chat to repo, triage, the brief from its template, an audit, then the one-line prompt.
4. **One roadmap step per commit.** Build, self-verify, review, commit after each step that works. The user playtests batches of steps (usually a whole system), not each one.
5. **Review:** run the `reviewer` subagent on each step's diff + spec (its quick pass: spec match, rules, State, Edges, Options: what in the step should be a setting, added to the Settings candidates in `docs/roadmap/10-daily-driver.md`), and once per system on the whole system's diff before the playtest (its full pass: adds Look, Reach and Connect, which are about consistency across the feature). A step that builds something every later feature must use (as named actions did) adds it to the shared-systems list in `docs/systems/README.md` in the same commit.
6. **Every few steps:** a simplify-only session with a rebuild review, a consistency sweep, a checklist check and a docs check: [docs/process/simplify.md](docs/process/simplify.md).
7. **Design checkpoint, every second milestone** (marked in the roadmap's table, or when the user asks): its own fresh session, no code, which also re-plans the roadmap: [docs/process/checkpoint.md](docs/process/checkpoint.md).
8. **Prototypes** live in `prototypes/` and never get imported by `src/`. A proven prototype updates its spec, then gets rebuilt cleanly in `src/`.
9. **Specs that drift:** if the code is right and the doc is stale, fix the doc in the same commit. **The in-app guide** (`resources/help/guide.md`, [docs/systems/help.md](docs/systems/help.md)) is such a doc: a step that changes what a user sees or does updates it in that step's commit.
10. **Requests mid-session** for another part of the project are filed in that milestone's file, not built and not left in chat: [docs/process/intake.md](docs/process/intake.md). **Triage** ([docs/process/triage.md](docs/process/triage.md)) runs at every handoff to keep the roadmap current.

## Where things live
[docs/README.md](docs/README.md) maps every doc and when to open it. In short: direction in `pitch.md`; the plan in `roadmap.md` (a table) and one file per milestone in `docs/roadmap/` (its steps, plus the Backlog of requests slotted into it); unplaced notes in `docs/inbox.md`; decisions in `decisions.md`; behaviour in `docs/systems/<name>.md`. Keep this file to rules and pointers: detail goes on its page.

## Session start
Every session that builds or specs a system, whatever its prompt says, begins with this before any code:
1. Read, in order: this file, `docs/pitch.md`, the brief in `docs/handoffs/` (if there is one), the cited `decisions.md` entries, and the spec. Then read the milestone's file in `docs/roadmap/` (its Backlog holds Stephen's notes for these steps) and skim `docs/inbox.md`; fold what fits into the work or say why it waits.
2. Say in about five lines: what you are building and why, which pillars it serves, the prior art you will check, what done means, the backlog items you're taking on, and anything in the brief that conflicts with the pitch or `decisions.md`. Stephen can catch drift here in ten seconds.
3. If there is no spec, or it has no Prior art section, write or complete it first (see "Staying on vision").
4. **Research pitch, then wait** (Stephen, 2026-12-17; 2026-12-27): after the research and before building, give him a short elevator pitch: what you found, how you'll apply it to this build, and which of his notes for this work (the Backlog, the brief) you're already planning to include and which not. Wait for his reply: it's where he adds ideas and says how it should connect to the rest. Then build. **If he asked you to work on your own** for this work, post the pitch and carry on.
After the pitch, work through the steps without stopping: build, verify everything you can, run the reviewer, commit and push. One short playtest at the end covering only what needs Stephen's eyes and ears; stop earlier only if something fails, needs his call, or contradicts the pitch or decisions.

## Staying on vision
The mantra: **study the best DAWs, borrow behaviour never code, and build the best version for our two users.** Every new session must be able to apply this without having been in the chat that set it.
- **Pitch rules.** `pitch.md` (pillars and who it's for) beats a spec, and a spec beats a session's habit. If a plan contradicts a pillar or a `decisions.md` entry, stop and say so; don't quietly pick one.
- **Every spec has the sections listed in `docs/systems/README.md`:** Purpose, Pillars served, Prior art, Behaviour, Connections, Not covered, Tests. A spec without Prior art isn't ready to build from: the build session does the research first and adds it.
- **Research fits the subject:** as many searches as the subject needs, written into the spec so the next session doesn't redo them. Customisation hooks (pillar 9) are part of the question: what should the user be able to change?
- **Claude drafts specs itself** (no interview) with DRAFT defaults. A DRAFT spec is buildable except for its listed taste items.
- **Ask when unsure** (Stephen, 2026-12-14; 2026-12-27): when something is ambiguous or a design or execution choice needs his call, ask, by default as a quick multiple choice (AskUserQuestion) he can add a note to, or a plain question. Especially after research and before heavy building. No questions for their own sake, and no set number. Keep working on whatever doesn't depend on the answer. Questions are about behaviour, feel and what he'll see, hear or wait for, never jargon. **Only when he asks you to work on your own** (he's away or going AFK): don't ask or wait; decide as DRAFT, note the question for him and carry on.
- **Vision check per step:** the reviewer also checks the diff against the pillars and `decisions.md`, and the commit message names the pillar served.
- **Drift triggers a stop:** if a step needs a design the pitch doesn't cover, or an earlier decision looks wrong, log it in `decisions.md` as a proposal and ask. The design checkpoints (workflow 7) are where direction changes; triage proposes smaller moves at each handoff.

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
- **Every new visual is a style, not a one-off.** Anything drawn (fill, stroke, outline, line, shadow, glow, highlight, label, button, overlay) gets its look from the theme, not from constants in the component. Use the closest existing part in the Look panel's table of settings (`src/ui/theme/Register.cpp`; [graphics.md](docs/systems/graphics.md), "The register"); add a row there when none fits, which puts it in the Look panel, *Pick a part*, *Code* and the Guide's reference. It must follow the wide controls in *Adjust* (Accent, Corners, Depth and the rest), so a theme-wide edit reaches it. Name each new style in the commit message and in graphics.md. Until the visual revisit, list anything that can't meet this yet under "Style drift" in `docs/roadmap/14-look.md`.
- **Panels resize** (Stephen, 2026-12-17): the docking rule holds inside panels too. Any panel, side panel, sub-panel, lane or track can be resized by dragging its edge (the pointer changes over it), and, where it makes sense, folded. A container that only holds a button or two needn't.
- **Tools work like Adobe's** (Stephen, 2026-12-17): a tool (anything that changes what a click does) has an icon and its own pointer. Holding it opens its variants, each with an icon; a right-click never opens variants, and a hold never shows style or other menus. A tool's options (shapes, widths, modes) sit in the window's Properties panel, in Now's tool block, for the current tool, not in a menu (properties-portal.md); the tool row holds only tools.
- **One Style item per right-click:** the most specific thing under the mouse, with the choice of a wider group inside it.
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
Stephen doesn't use Fable (2026-12-15). The reviewer's quick pass runs on Sonnet (its default); run the full pass with `model: opus`. Hand off to a fresh session when a chat passes about 150k tokens of context, not only at a system's end: past that, each turn costs more than a fresh start. Each handoff brief names the model for the next session (Sonnet for routine steps, Opus for design and hard engine work).
