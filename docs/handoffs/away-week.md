# Handoff: the week Stephen is away (written 2026-12-26)

Stephen is away from the PC and the Scarlett for about a week and wants the build to go as far as it can without him. One **conductor** chat starts the sessions below in turn. Each does its own section, then stops. They run **one at a time**, in this folder, on branch **`away-week`**.

## What he asked for (2026-12-26, his message in short)
1. **Go over the code with agents:** make it run better, find faults, make the design more cohesive.
2. **Redo the graphics settings.** The style system from before most of the app existed is "clunky", "overbearing, very spread out and kind of confusing". Keep the intent: customise the look as far as you like, and make your own themes and packs. Three people to design for:
   - **the developer**, who builds an intricate theme in "code", like a script or a plugin (Android: granular, technical);
   - **the casual user**, who tweaks parameters in a settings page that is intuitive and clean (Apple: elegant);
   - **the one who doesn't care much**, who picks a preset and changes a setting or two.
   Clicking a part of the window to style it stays, but simpler. Study products with very customisable interfaces: how they stay clean, allow fine control, and run on one universal "code" underneath.
3. **Lava crashed the app.** He assumes the effects are too heavy. Lean on the universal container system.
4. **Rounded corners** (his "nitpicky detail", so check every case of it): text and headers misaligned, corners too round, and hard square corners of the container showing outside the round ones in a colour that doesn't match, Porcelain most of all.
5. **Carry on with unfinished steps without the playtest:** revisit the major windows; add tools; flesh out the stock devices so each has an intentional interface with pictures and the right control for the job, not "a plethora of knobs".
6. **Rethink workspaces and their presets:** cluttered, and they leave out things added since.
7. **Reassess the roadmap** to get this over the finish line, in a logical order, adding or changing things from research.
8. **How to work:** on our own; save often so nothing is lost; ask when it matters but don't wait for the answer unless it's an emergency; split the work into sessions so no chat grows huge.

He expects to have more to say on the look once he can playtest: build so that it's easy to change, and mark taste as DRAFT.

## Status
| # | Session | Model | State |
|---|---|---|---|
| 1 | Stability: the Lava crash, the red Mac tests, a health check of the whole code | Opus | done 2026-12-26 (what it found, below) |
| 2 | Direction: the roadmap re-planned, windows and workspaces researched (no code) | Opus | not started |
| 3 | Graphics, designed: research, spec, a page to click through (no app code) | Opus | done 2026-12-26: [graphics.md](../systems/graphics.md), [the page](../../prototypes/graphics-page/index.html) with screenshots beside it |
| 4 | The three big files in parts | Sonnet | not started |
| 5 | Graphics, built 1: containers and corners, drawing cost, the theme format | Opus | not started |
| 6 | Graphics, built 2: the settings page, the code side, packs, presets retuned | Opus | not started |
| 7 | Tools for every window that needs them | Opus | not started |
| 8 | Devices 1: the kit of controls and pictures, and the first devices on it | Opus | not started |
| 9 | Devices 2: every other stock device | Opus | not started |
| 10 | The major windows revisited | Opus | not started |
| 11 | Workspaces and their presets | Sonnet | not started |
| 12 | Close: simplify, full review, guide, one playtest list | Opus | not started |

Session 2 may reorder, split or add rows after itself; it says why here.

## Rules for every session
- **Start** with CLAUDE.md "Session start", this page's asks and your own section. Post the research pitch and **carry on without waiting**.
- **Limits:** the plan's usage is tight. Read only what your section needs, don't re-read big files, keep subagents to the reviewer unless your section names others. Commit and push each working step, so a session cut off mid-way loses little. Stop near 150k tokens of context: write what's left in your row and section.
- **Never lose anything:** no force-push, no rewriting history, no `git clean`, no deleting files git doesn't track. Work only on `away-week`. **Don't push to `overnight-build` or `main`:** his Mac updates itself from `overnight-build`, which stays the last version he knows.
- **His app is open on this PC** (a Release build from 18 December, with an unsaved song). Leave it running. It locks `build/release`: never build or clean there. For an optimised build, configure a folder of your own, `build/away-release`. For checks on screen use the Debug build with `--settings=<temp folder>`, and stop only the process you started.
- **Songs keep opening.** Any change to what a song, theme or workspace file holds reads the old one, with a test.
- **Decide taste as DRAFT** and list it under "For Stephen". Put a real blocker there too and work round it.
- **Not without him:** a new or changed dependency (CLAP too), sampled sounds (licences), changing `pitch.md` (propose), the name and branding, M20's language and M21, merging to `main`.
- **Look before you say done:** screenshots at 150%, full size, in Graphite, Porcelain and Lava, for anything drawn.
- **Finish** with: tests green here, pushed, automatic tests looked at on both systems, your row updated, what you found but didn't fix filed in its milestone, and a last message of ten lines at most.

## 1. Stability
**The Lava crash.** *Narrowed by Stephen, 2026-12-26: the theme system is being redone in sessions 3, 5 and 6, so no deep dive.* A theme-switching test that also runs on the Mac in CI, written against the public way of choosing a theme so it outlives the rebuild; a crash in it is fixed if the cause is quick to find, else filed for session 5. One measurement of what each preset costs to draw, for session 3.
**The audio-device crash** (added the same day, from his Mac's crash report): the app never crashes when a device comes, goes or changes rate, and if input and output can't be opened together it says so in plain words and stays on the device that worked.
**The Mac tests.** Run 51668733187 failed on the Mac; `cb6d150` was meant to fix it, but its Mac job was cancelled, so nothing proves it. Find out why it was cancelled and get a green run.
**A health check.** Up to four read-only subagents, one area each: the audio thread and engine; drawing and memory; the UI's shared systems (is one thing done two ways?); saving, undo and file safety. Check each finding in the code yourself before believing it. Fix what's small and certain, most serious first; file the rest, ranked, in `docs/roadmap/` where it belongs. Measure drawing and CPU before and after in an optimised build, Lava included, and give the numbers.
**Done:** theme-switching test in CI, and what it showed written down; the audio-device crash fixed; both systems green; ranked findings filed.

**What it found:**
- **Lava crash not reproduced, cause unknown.** On this PC every theme was switched to every other, in both modes, with a song playing and windows floating, without a crash. CI now goes round every theme twice on both systems (`--check-themes`, build.md). It may have been the audio-device crash below, which can strike whenever a Bluetooth device changes with Settings open; nothing shows that it was.
- **The audio-device crash** is fixed by what the report and JUCE's code say, not by reproducing it (audio-engine.md "Devices on the Mac"). No Bluetooth device has been tried.
- **The Mac tests:** `cb6d150`'s Mac job was dropped because GitHub had no Mac to give it. The next run (52012768968) was green on both, so its fix holds.
- **Fixed from the health check:** a device after an automated one played up to 8 ms early; old echoes and stuck notes after a mute; a looped sample that never ended; exports cutting long samples or left short by a full disk; a new song lost to a full disk; a crash when undoing during a box selection.
- **Filed, ranked:** 10-daily-driver.md and 14-look.md, "Health check". First in each: the same song open twice can lose work; Signal takes 145 ms to draw 1,000 notes. The presets' drawing cost, session 3's baseline, is in 14-look.md.
- **For the next sessions:** a push cancels the CI run that's going on this branch, and a run takes about 35 minutes. Let the one you need finish before pushing again.

## 2. Direction
No code. Run it as a design checkpoint ([process/checkpoint.md](../process/checkpoint.md)) with the `director` agent once. Answer: what stands between today's app and "Stephen and his friend reach for it instead of Pro Tools, Live or FL"? Study what current DAWs do that we haven't considered, and what small DAWs get praised or dropped for. Then:
- re-plan `roadmap.md` to a finish line, in a logical order, with what's cut or parked and why; each new idea gets a home;
- say which windows need a revisit and what for, each with the products studied (this is session 10's brief);
- design the workspaces: which ship, what each is for, what's in it, how they're picked and saved (session 11's brief), counting every panel there is now;
- say which windows earn tools (session 7's brief starts from 10-daily-driver.md, "Tools for every window that needs them").
**Done:** roadmap, milestone files and `decisions.md` updated, all DRAFT; sections 7, 10 and 11 below written out.

## 3. Graphics, designed
No app code. Read `docs/theme-diagnosis.md`, the theme specs, `src/ui/AppearancePage.cpp`, and 14-look.md's Backlog. Research how very customisable products present looks (for example: Vivaldi, VS Code, Obsidian, Blender, Ableton's themes, Bitwig, Reaper, Android's Material You, iOS, KDE), and why people like or hate each. Then write one spec, `docs/systems/graphics.md`, that replaces `theme.md`, `theme-engine.md` and `theme-adoption.md` as the place to look (say what is kept from each):
- **one language underneath:** everything the page does is a line of theme code, and everything in code shows on the page or in the inspector. Plain text, documented, live as you type, with names, reuse and rules (such as a colour worked out from another), and errors that say what's wrong. Grow the format we have; a real scripting language belongs to M20;
- **three depths:** pick a theme; a short page of the few controls that matter; everything, found by search or by clicking the part. Count the controls at each depth, today and proposed;
- **packs:** what's in one, installing, sharing, one that is broken or from someone else;
- **containers:** one rule for corners, padding, headers, clipping and what is behind a corner, that every panel, card, header and tab strip follows, so ask 4 can't come back;
- **cost:** what each effect may cost, and what the app does when a computer can't keep up (it steps effects down, and says so);
- what is thrown away.
Draw it as a page to click through in `prototypes/graphics-page/`.
**Done:** the spec could be built by a stranger; `decisions.md` entries; sections 5 and 6 below corrected to match; screenshots of the page for Stephen.

## 4. The three big files in parts
The rebuilds proposed in `roadmap.md`: `NotesView.cpp`, `ArrangementView.cpp`, and the screenshot mode out of `Main.cpp`. He hadn't accepted them by name; "improve the cohesive design" is read as a yes. Code moves, behaviour doesn't: one commit for each part, tests green after each, screenshots the same before and after. Report net lines.

## 5. Graphics, built 1
Build steps 5.1 to 5.5 of [graphics.md](../systems/graphics.md), in that order, a commit each. Read that spec whole, and 14-look.md's health check; open the page's *Corners* view first.
- **5.1 first, because it's ask 4:** the square corners outside round ones are shadows cut off by the holder's rectangle, plus views that fill their own. One `Container` for every panel, card, header and tab strip, and the four corner tests, which must fail on today's code before the fix and pass after.
- **5.2 and 5.3 are the cost:** each panel's content as a picture of its own, then Signal's notes and Terminal's idle. Limits in "Cost"; Lava's idle goes from 109% of a core to 15% at most. Measure as session 1 did, and write the new numbers beside the old in 14-look.md. If a limit can't be met, say so there and step that theme down; don't loosen the limit quietly.
- **5.4 the language:** plain lines (`.look`) in place of JSON. Every old theme opens; the shipped eight are rewritten and look the same but for corners. The old settings page keeps working until session 6.
- **5.5 keeping up,** and the marker that stops a theme from crashing the app twice.
Too much for one chat: hand over after 5.3 if it passes 150k tokens.

## 6. Graphics, built 2
Build steps 6.1 to 6.5 of [graphics.md](../systems/graphics.md). The page in `prototypes/graphics-page/` is the picture to match, in behaviour and in how little it shows: 2 controls, then 10 (and up to 4 of the theme's own), then 6 for whatever you click with 17 behind a button.
- 6.1 the Look panel, Themes and Adjust; 6.2 Everything, *Pick a part* and search, and the old page and its tabs go; 6.3 Code, live both ways; 6.4 packs; 6.5 themes retuned (Porcelain with colour) and the docs turned round to the new spec.
- Every control is a row of the register. If one needs a special case, the register is missing something.
- The in-app guide's *Look* section is rewritten, and its reference made from the register.

## 7. Tools
Session 2 writes this.

## 8 and 9. Devices
Roadmap 14.1 and 14.2, no longer on hold (his ask 5). Direction already chosen: decisions.md 2026-12-23 "How devices look", `prototypes/device-looks/`, and 14-look.md: "Each control's form fits its job", "Devices rearrange when their panel is tall", Porcelain's colours. Write the spec first (`stock-devices.md` or a page of its own), with what well-loved plugins do for each kind of device. Session 8 builds the kit (pictures you drag, switches, steppers, type pickers, faders with meters, dials) and one device of each kind; session 9 does every other one. All controls stay reachable, automatable, mappable and modulated; songs open unchanged; pictures cost nothing when nothing moves and never touch the audio thread.

## 10. The major windows
Session 2 writes this.

## 11. Workspaces
Session 2 writes this.

## 12. Close
A simplify session ([process/simplify.md](../process/simplify.md)), the reviewer's full pass on the week's diff, the in-app guide, triage, and one new playtest list that replaces `overnight-playtest.md`: recording and saving still first, short, each step standing alone, for Windows and the Mac. Say plainly what no one has heard or touched yet.

## For Stephen
Questions and DRAFT taste calls, newest last. Nobody waits for these.
- **The Mac's crash report for Lava** (and the AirPods one): the newest `WorldsWorstDAW` files in `~/Library/Logs/DiagnosticReports`. *The AirPods one came; Lava's hasn't.*
- **AirPods, on your Mac:** with this branch, pick them as output, then as input, and take them out of the case and put them back with Settings open. It shouldn't close, and an input that can't be used should say so and leave you on what worked. Nobody has tried it with a real pair.
- **The look (session 3).** Open `prototypes/graphics-page/index.html`. Everything on it is a draft; these are the calls worth your eye:
  1. **The ten controls on *Adjust*.** Is one missing that you'd reach for, or one you never would?
  2. **Rounder or squarer?** Panels are 16 px in Porcelain (20 today), 18 in Lava (22 today), square in Graphite. Everything inside follows from that one number.
  3. **Porcelain's colour:** a blue accent and coloured tracks, drafted from your decision of 23 December.
  4. **Lava's own sliders,** *Heat* and *Neon*; Porcelain's is *Softness*. Fun, or clutter?
  5. **The app draws less when a computer can't keep up,** and says so in the status bar. Right by default, or only when you ask?
  6. **Pictures as a theme's background:** left out for now (themes are vector only). Want them?
  7. **Names:** the *Look* panel, `.look` files, `.lookpack` packs.
