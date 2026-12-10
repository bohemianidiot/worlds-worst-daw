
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
1. **New system:** start in plan mode. Read the pitch, then interview the user with questions instead of guessing. Write `docs/systems/<name>.md`. The user marks it up until a stranger could build from it.
2. **One session per system:** plan in one session, build in a fresh one. The build session implements all of that system's roadmap steps from the spec alone (not the planning chat) and handles their playtest feedback and fixes. Start another fresh session for the next system, or when a chat gets long enough to be summarized.
3. **Handoff prompt:** when a session ends with work for a new session (a spec is approved, or a system is finished), Claude gives the user a ready-to-paste prompt in a code block. Use this template, filled in:
   ```
   Build <system> from docs/systems/<name>.md, roadmap steps <x.y–x.z>.
   Read CLAUDE.md, docs/pitch.md and the spec first. Spec status: <approved / notes>.
   Work through the steps without stopping: for each, build, verify everything you can yourself, run the reviewer, commit and push. Give me one short playtest at the end covering only what needs my eyes and ears; stop earlier only if something fails or needs my call.
   Context the spec doesn't hold: <anything from the planning chat that matters, or "none">.
   ```
4. **One roadmap step per commit.** Build, self-verify, review, commit after each step that works. The user playtests batches of steps (usually a whole system), not each one.
5. **Review:** run the `reviewer` subagent on the diff + spec before the user accepts a step.
6. **Every few steps:** a simplify-only session (deletions, merges and clarifications only, checked against specs). Log total line count in `docs/line-count.md`.
7. **Design checkpoint, every second milestone** (marked in `roadmap.md`, or when the user asks): its own fresh session, no code. Start by running the `director` subagent in the background (advisory; it never blocks). Decide and draft rather than quiz the user: show unclear ideas as a prototype to playtest. Inputs: the director's report, the specs built since the last checkpoint, `docs/ux-backlog.md`, the user's playtest notes. For each feature, ask: what settings it needs; how it could be more intuitive; how it plays with existing features; what other DAWs do best (a handful of web searches at most) and what should be customisable; how it could look better; whether it fits the flow of the whole program; what we'd lay out or organise differently if starting from scratch. Outputs, in one commit: backlog entries (tagged as in Feedback handling, with size), DRAFT spec edits for what the user accepts, roadmap edits (small fixes become a polish step at the start of the next milestone, big ones become steps), `decisions.md` entries for direction changes, and the handoff prompt for the next build session.
8. **Prototypes** live in `prototypes/` and never get imported by `src/`. A proven prototype updates its spec, then gets rebuilt cleanly in `src/`.
9. **Specs that drift:** if the code is right and the doc is stale, fix the doc in the same commit.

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
