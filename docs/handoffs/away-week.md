# Handoff: the week Stephen is away (written 2026-12-26)

Stephen is away from the PC and the Scarlett for about a week and wants the build to go as far as it can without him. **From 29 December one lead chat runs what's left:** each job below goes to one helper (a subagent) inside that chat, not to a chat of its own, because many chats were confusing. Each does its own section, then stops. They run **one at a time**, in this folder, on branch **`away-week`**. The lead chat only hands out jobs and checks results; if it passes about 150k tokens it saves where things stand and a fresh one carries on (Stephen: don't burn tokens).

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
| 1b | Songs safe on two computers, in and out whole (new; added by session 2) | Opus | **items 1 to 6 done** (2026-12-26); 7, stereo inputs, waits (section 1b says why) |
| 2 | Direction: the roadmap re-planned, windows and workspaces researched (no code) | Opus | done 2026-12-26: [roadmap.md](../roadmap.md) "The finish line", [22](../roadmap/22-first-song.md), [23](../roadmap/23-version-1.md), [tools.md](../systems/tools.md), [workspaces.md](../systems/workspaces.md) |
| 3 | Graphics, designed: research, spec, a page to click through (no app code) | Opus | done 2026-12-26: [graphics.md](../systems/graphics.md), [the page](../../prototypes/graphics-page/index.html) with screenshots beside it |
| 4 | The three big files in parts | Sonnet | done 2026-12-27 (section 4, "How it went") |
| 5 | Graphics, built 1: containers and corners, drawing cost, the theme format | Opus | done 2026-12-26, 5.1 to 5.5: section 5, "How it went" |
| 6 | Graphics, built 2: the settings page, the code side, packs, presets retuned | Opus | **done** 2026-12-29, 6.1 to 6.5, with Stephen's five notes and the transport in a narrow window; packs (6.4) to playtest ("For Stephen") |
| P1 | Playtest fixes: the crash and lost or wrong recordings (section P) | Opus | done 2026-12-29, to playtest: section P, "For Stephen" (Recording) |
| P2 | Playtest fixes: the small ones (section P) | Opus | done 2026-12-29, to playtest: section P, "For Stephen" (Small fixes). The Beat panel's flicker has a likely fix nobody has seen on a Mac |
| 7 | Tools for every window that needs them | Opus | **done** 2026-12-29 (the shared tool row; Range, Split and Erase in the Arrangement; Mute and Join; Draw, and Erase in lanes; Slip and Stretch; the Audio panel's row) |
| 8 | Devices 1: the kit of controls and pictures, and the first devices on it | Opus | done 2026-12-29, to playtest: the kit and EQ, then Compressor, Filter, Delay, Saturator, Tremolo, Synth, Chord ("8 and 9. Devices"; "For Stephen") |
| 9 | Devices 2: every other stock device | Opus | done 2026-12-29, to playtest: every stock device has its look ("8 and 9. Devices"; "For Stephen"). Left: the synths' own windows |
| 10 | One piece of song, and the major windows revisited | Opus | **done** 2026-12-29, items 1 to 7 (section 10, "How it went") |
| 11 | Workspaces and their presets | Sonnet | **done** 2026-12-29, the four steps (section 11, "How it went"). Porcelain at 1,280 by 720 shows 2 whole tracks, not 3 |
| 12 | Close: simplify, full review, guide, one playtest list | Opus | **done** 2026-12-29 (section 12, "How it went") |

**Order (session 2, 2026-12-26; 1b before 4, the conductor, the same day): 1b, 4, 5, 6, 7, 10, 8, 11, 9, 12.** Row numbers stay. **Nothing is left (29 December); next is [the playtest](away-week-playtest.md).** **From 29 December: P1, P2, then 6 and on** (Stephen's playtest of 2026-12-27). Why:
- **1b is new and early** because it's the only filed work that stops a song being lost, and no session had it. It belongs to session 1, which knows the saving code; if that chat is too full, the conductor opens a fresh one.
- **10 before 8 and 9:** devices on the mixer's strips and room in the windows matter to every song; a prettier device doesn't stop one.
- **9 last before the close:** if the week runs out, "every other device" is what can wait. 11 follows 10, because the layouts are measured on the revisited windows.
- **If session 6 runs long,** 6.4 (packs) is the first thing to leave for later, then the live half of 6.3. The Look panel and the retuned themes are what he asked for first.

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

## 1b. Songs safe on two computers, in and out whole
Roadmap 22.1. The health check's numbers are 10-daily-driver.md's. In this order, a commit each:
1. **A save counter** in the song and its autosave (health check 2). An autosave comes back by itself only if it belongs to the song's latest save. If the song is newer, ask which to open, and keep the other as a copy beside it. It replaces "an autosave exists, so it wins" (Song.cpp, the constructor).
2. **Open elsewhere** (1): saving first looks whether the file on disk is the one that was opened (the counter again); if not, it says so and saves as a copy. That covers two computers, which the lock can't see. Two copies of the app on one computer: say it's open, offer a copy.
3. **Before a song from an older version is first saved,** keep the old file beside it, once (Bitwig 6 does).
4. **What's missing, said once:** opening a song whose plugins aren't here lists them and the tracks they're on, and says that freezing a track on the other computer brings its sound along. Nothing blocks.
5. Crashed songs outside the usual folder (3); names Windows can't have (5); an infinite value from a plugin (6); *Ctrl* on the Mac (10).
6. **Export:** dither when writing 16 bits (`ditheringEnabled` in Tracktion's render parameters, never switched on today), and a choice of 44.1, 48 or 96 kHz, which today is always the interface's.
7. **Stereo inputs:** a pair (*1 + 2*) offered beside the single inputs, as `configureInputs` splits every pair today. One take, one stereo file; monitoring and Pitch follow. Untested on the Scarlett until Stephen is back: say so in the playtest list.

**Done:** a test for each, written to fail first, including two copies of a song saved in turn; old songs open; green on both systems; mark the health check's items; recovery.md, portability.md, export.md and the Guide say what changed.

**How it went:**
- **1 and 2 are one commit:** both rest on one mark. It's a new random id with each save, not a count: two computers that each saved once would both count to the same number. An older version of the app that saves the song keeps the old mark, so that one case isn't seen.
- **7 isn't built, and needs a choice.** Tracktion can be told to list the pair beside its two inputs (`describeWaveDevices`), and old songs would keep their inputs. But the same switch (`isDescriptionOfWaveDevicesSupported`) changes how every clip is read (tracktion_AudioFileCache.cpp, `readSamples`): from the code, a mono clip would lose sound, which is every vocal so far. The ways round: ask Tracktion to separate the two; read mono files as left and right ourselves; or *1 + 2* as two mono inputs recorded together and joined into one file when the take ends. The last touches nothing that plays today, so it's the one to try first (DRAFT), with the Scarlett there.
- **Green on both systems** (run 52031294450). The Mac failed once first, on a speed limit (*A busy clip stays quick to drag and draw*: 2,567 ms a move, against 41 to 50 in three other Mac runs, one of them the same commit). One stall on the runner; if it comes back, look at it.
- **Not looked at on screen:** the Export window with its new *Sample rate*, and the messages for two versions and missing plugins. The snapshots don't cover them.
- **Four commits, `337c7a9` to `5a848ac`, don't build on their own;** `867b5f6` does. Skip them when bisecting.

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

**How it went:**
- **Parts:** `NotesView.cpp` 968 lines, with `NotesViewTools`, `Mouse`, `Paint`, `Lanes`, `Edits` and the tool row (since then in `Tools.h`, shared). `ArrangementView.cpp` 549, with `ArrangementViewHeaders` (.h and .cpp), `Paint`, `Mouse`, `Takes`, `Drops`, `Actions`. The screenshot mode is `Snapshot.cpp`; `Main.cpp` is 1,976; `AppSession.h` holds what both use. New screens go in `Snapshot.cpp`.
- **Checked:** whole functions moved; tests pass after each part on Windows (Debug), and on both systems at `9c05c95` (run 52041072180; the two earlier parts' runs were cancelled by the next push). Screenshots differ from the old app's by no more than two runs of the old app differ from each other. No reviewer run: nothing to review in a move.
- **Found, filed** (10-daily-driver.md 14): the screenshot run crashes after the *tracks* screens, before and after the split.

## 5. Graphics, built 1
Build steps 5.1 to 5.5 of [graphics.md](../systems/graphics.md), in that order, a commit each. Read that spec whole, and 14-look.md's health check; open the page's *Corners* view first.
- **5.1 first, because it's ask 4:** the square corners outside round ones are shadows cut off by the holder's rectangle, plus views that fill their own. One `Container` for every panel, card, header and tab strip, and the four corner tests, which must fail on today's code before the fix and pass after.
- **5.2 and 5.3 are the cost:** each panel's content as a picture of its own, then Signal's notes and Terminal's idle. Limits in "Cost"; Lava's idle goes from 109% of a core to 15% at most. Measure as session 1 did, and write the new numbers beside the old in 14-look.md. If a limit can't be met, say so there and step that theme down; don't loosen the limit quietly.
- **5.4 the language:** plain lines (`.look`) in place of JSON. Every old theme opens; the shipped eight are rewritten and look the same but for corners. The old settings page keeps working until session 6.
- **5.5 keeping up,** and the marker that stops a theme from crashing the app twice.
Too much for one chat: hand over after 5.3 if it passes 150k tokens.

**How it went:**
- **The screenshot run's crash** was real and could reach you: delete a stock device whose control had moved, press Play. Fixed (`ab114b5`), with a test that crashed before.
- **5.1:** the rule is functions (`containerInset`, `nest`, `runToEdge`, `wordInset`), not a base class. `tests/ContainerTest.cpp` fails 75 checks with the old clipping put back. Every theme looked at before and after at 100 and 150 %. Porcelain's dark-on-dark selection was its glow filling the whole row. It costs about 8 px of height a panel, so the smallest window shows a little less of the tracks.
- **5.2 and 5.3:** before and after for every theme in 14-look.md, "Health check". Signal's 1,000 notes 145 ms to 10, Terminal playing 14.7 to 4.2, Lava idle 109 % to 26. **Missed:** Lava at idle (limit 15) and, by a hair, Lava and Terminal playing (limit 4).
- **Two choices of mine in the spec:** a panel keeps a picture only where it gains from it (Graphite got slower with one), and glow isn't dropped above 300 notes, as sharing it made that needless.
- **Notes for 5.4 and 5.5:**
  - Start at `src/ui/theme/Theme.h` and `ThemeManager.cpp` for 5.4; the drawing (`Material.cpp`, `RenderCaches.cpp`, `PanelPicture.cpp`) shouldn't need to change.
  - 5.5's *Still* step is `Backdrop::moving()` answering no. Going by the spec's 25 % of a core, Lava would step down on this PC when idle. Look at that first.
  - Measure idle about a minute after opening: a new settings folder scans plugins, which costs 15 % at first. The scan of *Mic Mod.vst3* sticks if the app is stopped during it and leaves a process that can't be ended until a restart; copy a `PluginScanCrashes.txt` naming it into the settings folder first. Eight or so such processes are waiting on this PC. They do nothing.
  - Screenshots only compare if the same groups are asked for in the same order: one group leaves the window as the next finds it.
- **5.4** (a chat of its own): `Register`, `Look` and `LookPaint` in `src/ui/theme/`, the eight themes in `resources/themes/look/`. `tests/LookTest.cpp` compares each with its old JSON, in both modes and every panel, and the JSON read back into the language with both. Graphics.md, "As built", lists what differs from the design.
  - **The app doesn't use it yet.** Its old settings page can only edit JSON, so the switch comes with the Look panel (6.1), and the whole of today's app is unchanged on screen. That makes 6.1 larger than it reads: the spec's step says what it now holds.
  - **Resolving a theme** takes as long as before, about 0.7 s in Debug for twelve panels (not measured in an optimised build). A slider needs less: work out only the panels a line touches.
  - **When the JSON presets go (6.2),** `fromOld` still needs `graphite.json` and the presets, because someone's old theme may rest on one. Keep them as data for that, not as themes.
- **5.5** (session 5c): `KeepingUp` in `src/ui/theme/` decides, from made-up times in its tests; `ThemeManager::keepUp` feeds it and `leaveOut` takes things off the resolved theme. The crash marker is `theme-on-trial.txt` in the settings folder, for 20 s after a theme is picked.
  - **Lava idles at 5 to 7 % of a core** (34 before), still moving. **Missed by a hair, as before 5.5:** Lava and Terminal playing in the Arrangement, 4.4 and 4.1 ms against 4. Numbers in 14-look.md.
  - **Measure frames after any change to how a panel is drawn,** on a quiet PC: the first version made Lava's frames half as slow again while playing (4.4 to 7.2 ms), and every test passed.
  - **Not seen on screen:** the *Effects* row in Settings, the *Fewer effects* button with its menu, and a real slow computer stepping down. The tests use made-up times. The crash marker's *Try Lava again* was seen.
- **Notes for 6.1:**
  - The app still opens JSON; `ThemeManager` changes over to `.look` with 6.1, and themes he has saved himself must still open.
  - `leaveOut` works on a resolved theme, so it carries over. The Look panel's *Movement* and the like show the theme's own values, not what keeping up made of them.
  - The *Effects* setting must stay reachable once the old Appearance page goes.
  - `--check-themes` takes two to three minutes in Debug. That's its length, not a hang.
  - Optimised builds: use a folder of your own (`build/away-release`), never `build/release`. A stuck plugin scan holds the app's file there, and the link then fails with LNK1104; rename the file and link again.
- **The *Properties* header's square corners** are fixed in every theme (session 5c): the strip was a box of its own inside the card, short of its left side. *Adjustments* had the same.

## 6. Graphics, built 2
Build steps 6.1 to 6.5 of [graphics.md](../systems/graphics.md). The page in `prototypes/graphics-page/` is the picture to match, in behaviour and in how little it shows: 2 controls, then 10 (and up to 4 of the theme's own), then 6 for whatever you click with 17 behind a button.
- 6.1 the Look panel, Themes and Adjust; 6.2 Everything, *Pick a part* and search, and the old page and its tabs go; 6.3 Code, live both ways; 6.4 packs; 6.5 themes retuned (Porcelain with colour) and the docs turned round to the new spec.
- Every control is a row of the register. If one needs a special case, the register is missing something.
- The in-app guide's *Look* section is rewritten, and its reference made from the register.

**How it went**
- **6.1** (a chat of its own): the app opens `.look` themes, and *View, Look* (also Settings, Appearance) has *Themes* and *Adjust*. The old Appearance page, its *Style* and *Code* tabs are gone. Your changes are a second sheet over the theme, `changes/<theme>.look`. Graphics.md, "As built", lists what differs.
  - **Themes saved before still open,** also one that rests on another; saving writes a `.look` beside the `.json`, which stays. `ThemeTest`, "saving".
  - **Section 5's 0.7 s a slider step is gone:** every copy of a theme's part went by way of JSON text. A change was about 100 ms in an optimised build and is about 32 (all twelve panels). Threads were tried and were slower. Look at a profile before guessing here.
  - **Seen on screen now:** the *Effects* row, and the *Fewer effects* button (the shortfall was made up for the picture). **Its menu still isn't:** it closed before the picture was taken.
  - *Song* under *Adjustments* in the Notes side column is cut off cleanly by the header's strip in Lava. Nothing to fix.
- **6.2** (the second chat): *Everything* is a third tab: every part by what follows what, a search over plain and code names, *Pick a part* (also *Change one part…* under Adjust, and the action `look.pick`), and right-click's *Style…* opens the same page. graphics.md, "Everything, as built (6.2)".
  - **What 6.1 left untried works:** *Load a font file…* (it no longer keeps a file that isn't a font), *Open beside the song*, and the count-in, metre and click volume behind ». Overdub there was pressed, its effect not confirmed.
  - **A panel with no room to dock floats at its edge** when you ask for it, any panel (docking.md). Before, *Style…* in a small window did nothing you could see.
  - **Row types never seen before** (switches, choices, marks, mixed fills) were looked at in Graphite and Porcelain at 150 %.
  - **The review found a crash** (*Pick a part* over a drawn part's edge), fixed; the picture run now moves over the whole window.
  - **Not tried:** picking with a real mouse, in a popped-out window, or on a Mac.
  - **A recording test fails under load, here too:** *Takes*, "Stopped by the engine, a loop with a count-in" (`TakesTest.cpp`, "still to come"), in two of three runs of the whole suite in 12 parts at once, and passes alone. Its count-in runs in real time while Rec starts, so a busy computer overruns it. Not from this step; not fixed.
- **6.3** (the same chat): *Code* beside the tabs of the Look panel (action `look.code`): your changes and the theme as text, live both ways, with suggestions, problems you can click and plain words on hover. The Guide ends with *Writing a look*, every setting there is, made from the register. graphics.md, "As built (6.3)".
  - **Tried by the picture run,** through the editor's own keys: typing, a suggestion taken with Enter, a control writing its line, a bad line, both tabs, under and beside the controls. **Not tried by hand:** dragging it to the other side, its edge, the hover words, copy and paste, Ctrl/Cmd+Z in it, and all of it on a Mac.

- **6.5** (a chat of its own): the eight themes retuned, all DRAFT: graphics.md, "The shipped themes".
  - **Playing looked about 1 ms slower than on the 26th; it isn't** (session 7: old builds run again beside new ones draw the same). Why it looked so: 14-look.md, "After 6.5".
  - A theme file in the settings folder that says `from "Graphite"` rests on the Graphite inside the app, so a change to Graphite needs a build before a picture shows it.
  - **Not tried:** a Mac's screen, and the retuned Session, Beat, Settings and Browser views (the tests cover their readability, nobody looked).

- **6.4** (29 December): packs, as graphics.md "Packs" now says, checked by `tests/PackTest.cpp`; pictures in group `packs`.
  - **Not tried:** the file choosers and dropping a file on the window by hand, a font from a real pack on screen, and all of it on a Mac.
  - **`fromOld` still reads `graphite.json` and the presets** from inside the app: themes from before `.look` files rest on them. Not part of packs, so left.

**What 6.4 started from**
- **Packs:** graphics.md, "Packs". A theme with its fonts and corner marks in one file, and *Install a theme…* in *Themes*. A pack can't run anything (decisions.md, 26 December).
- **Work in the app, not in files:** run it with `--settings=<temp folder>`, open *Look* and *Code*; *Save as…* writes a `.look` to copy from. `ThemeTest` and `--check-themes` hold readability and drawing cost.
- `fromOld` still needs `graphite.json` and the presets as data (section 5).
- **Pictures:** group `look` (and `settings*`). `press` and `shootPopover` in Snapshot.cpp press and shoot by a button's words. A new settings folder with no sound output chosen can hang on ASIO; write *Windows Audio* and an output into its `Settings.xml` first. The `look` group takes about a minute and a half a theme. No tests at the same time.
- The page itself: Edge headless, `index.html#theme=Lava&depth=3&pick=strip&z=mixer&still=1`, 1280 by 720 at 1.5.

**Stephen's notes on the page and the Lava picture** *(all five built 2026-12-29, to playtest)* (2026-12-27, passed on by the conductor: minor, fine for later). The designs are the conductor's, DRAFT:
1. **The page:** the preview with the side panel beside it, "it all appears good"; the worry is that mockups "tend to be implemented and look a tad different". *Do:* the app's Look panel beside the page at one size, in Graphite, Porcelain and Lava; fix what differs, or list it with the reason. That comparison is one of the pictures to name. **6.1 isn't called finished before this.**
2. **Adjust:** "maybe overly simplified?" *Do:* keep the ten rows; the ones with more behind them unfold in place. *Font:* titles, lists, buttons, numbers. *Corners:* panels, cards, buttons. *Depth:* its parts. Closed, it looks as now. Rows of the register, no special cases.
3. **Fonts:** Stephen is starting to dislike the default ones and wants more choice, open-ended. *Do:* the *Font* list shows every installed font, each name in its own font, with a search and a way to add a file; better defaults, DRAFT. Fonts may be added to the app: decisions.md, 2026-12-27.
4. **Side-panel headers** (*Properties*, *Adjustments*): cramped, no space above or below; cleaner, with smaller text. *Do:* smaller text and real space, from theme values, in every theme and every card header of that kind. A small commit of its own.
5. **Settings, Appearance:** a button that opens the Look panel at the side, as *View, Look* does, so changes show on the song (Stephen, 2026-12-27, after trying it on the Mac). Small; with notes 1 to 4.

## P. Playtest findings (Stephen, 2026-12-27, on the Mac)
Fix these before going on with section 6. Reproduce each first; if it turns out to be how the app is meant to work and he used it another way, say so and file the confusion instead. Each is written up in full where named; mark it *(built, to playtest)* there.

**P1, costliest first** (one commit and test each):
1. *(built 2026-12-29, to playtest)* Command palette crash (below).
2. *(built 2026-12-29, to playtest)* *Punch over existing audio leaves a hole* (10-daily-driver.md).
3. *(built 2026-12-29, to playtest)* *Recording with Loop on, and pickups* (10-daily-driver.md).

**P2, small ones:**
1. *(built 2026-12-29, to playtest)* *The loop should take in what's selected* and *The loop range's ends can't be dragged* (10-daily-driver.md, "Arrangement, for its revisit").
2. *(built 2026-12-29, to playtest)* *Selections and zones stay crisp* (14-look.md).
3. *(built 2026-12-29, to playtest on the Mac: a likely cause, found by reading, not seen)* Flicker in the maximised Beat panel (below).
4. *(built 2026-12-29, to playtest)* *Computer keyboard as MIDI: the piano keys beep* (10-daily-driver.md).
5. *(built 2026-12-29, to playtest)* **Split** on the clip menu, the clearer name for *Loop it*, a click on a clip moving the edit cursor, and Mac laptop shortcuts (10-daily-driver.md, "Arrangement, for its revisit").

Everything else he noted that day (variations, the Audio panel, modulation targets, collapsing devices, the Session view, moving the playhead) is design work: it stays in its milestone.

**Crash in the command palette (Stephen, 2026-12-27; cause found by reading the code).** *(Built 2026-12-29, to playtest: `ActionScope::forward` asks for the Session grid's and the Devices panel's actions in one way, where no check means yes; `--check-start` now asks about every action in the list.)*
- Seen twice on the Mac, scrolling the palette: `libc++abi: terminating due to uncaught exception of type std::__1::bad_function_call`.
- Cause: `src/Main.cpp`, the loop that forwards the Session grid's actions, calls `session->grid.handlerFor (id)->enabled()` directly. `session.addScene` is registered with no check (`SessionView.cpp`), so that call is to an empty function. It happens when its row is drawn and the Session grid doesn't have the keys. Not particular to the Mac or to a theme.
- Fix: ask through `actions.isEnabled (id, &session->grid)`, where no check already means yes.
- Test: every registered action answers `isEnabled` and `isTicked` without throwing, from the app's scope.

**Flicker in the maximised Beat panel (Stephen, 2026-12-27; Mac, from a screenshot; not reproduced, cause unknown).**
- *Porcelain* dark, *Beatmaking* workspace, the Beat panel filling the window: the top quarter (the first two or three rows of steps) flickers, drawn as broken horizontal strips; the toolbar, row names and *Properties* stay whole. Worse while the beat plays. Same build and Mac as the crash above (Low Power Mode on).
- Only with the panel maximised. *Fewer effects* did not stop it: it then showed across about 5/8 of the width or a little more, no longer in the left fifth or so.
- Not checked: another theme, or Windows.
- **Likely cause, fixed 2026-12-29; nobody has seen it on a Mac yet.** In dark *Porcelain* every panel is glass, so each is kept as a picture and only what changed is wiped and drawn again in it (`PanelPicture`). On the Mac JUCE hands that picture to the window uncopied and the system reads it after painting has returned, so it could show rows half wiped. It fits: the step rows change and flickered, the names and toolbar don't change and stayed whole; worse while playing, with a big panel and in Low Power Mode; *Fewer effects* keeps the picture. Now the Mac is handed a copy of the part being drawn (`platform::readsPicturesLater`). The same path run on Windows draws the same picture, apart from the meters.
- **Ruled out:** the Beat panel's own painting (each row repaints whole, once a step, nothing half drawn), and Windows (its pictures are read in order).
- **If it still flickers:** try *Graphite*, which keeps no pictures. If that's steady, look at `RenderCaches`; if not, at `drawsAsynchronously`.
- The first guess was: how the step grid repaints while playing, and JUCE's Mac drawing (`juce_NSViewComponentPeer_mac.mm` sets `drawsAsynchronously`).

## 7. Tools
Roadmap 22.2. Build [tools.md](../systems/tools.md), its six steps in order, a commit each. The research and reasons are there and in midi-tools.md; add to them only what you need.
- **Start** from the tool files session 4 split out of `NotesView`. Step 1 changes nothing on screen: the same screenshots before and after.
- **Clip mute is the one change to what a song holds.** Everything that plays, exports, freezes or draws a clip has to know it: walk the shared-systems list in systems/README.md, and look at how takes and Session cells keep clips silent today before choosing how to store it.
- **Ctrl+Alt for Slip:** check `DragFeel.h` and every place that reads Ctrl or Alt on a clip. If it can't be made clean, leave Slip to its tool and say so.
- **The tools fit the corner** above the track headers at 1,280 points wide, in Porcelain too, and add no height.
- **If short of room,** step 6 (Audio) and Stretch can wait; Range, Split, Mute and Join can't.
**Done:** the spec's tests; the shared-systems line "Tools and options" points at `ToolRow`; a tools table in the Guide.

**How it went**
- **First, the slowdown filed on the 29th: there isn't one.** Old builds run again beside new ones draw the same; 14-look.md, "After 6.5", has the numbers and why it looked so.
- **Step 1:** `src/ui/Tools.h` holds `Tool` (every window's tools, with icon and pointer), `ToolSet` (a window's list, the tool in hand, tap and hold, Esc, the pointer) and `ToolRow` (the buttons). The Notes panel's grip and fold are its own, in `NotesToolStrip.h`. Nothing changed on screen: 23 Notes screens in Graphite and Porcelain, old build against new, differ no more than the old build from itself.

- **Step 2:** the row is in the Arrangement's corner beside the grid button, with room for the two tools still to come. **One action a tool** for every window (`notes.splitTool` is Split everywhere), because a key runs one action only: two actions on C would have taken it from each other. What a tool does in a window is said in that window's list.
- **Step 3:** a muted clip was already silent in playback, export and freeze, audio and MIDI, and in a launched cell: tests say so (`tests/JoinTest.cpp`, `CellLaunchTest.cpp`). Two gaps were ours: a take kept from a muted clip stayed silent when chosen, and overdubbing went into silence. Slicing's muted clip comes back with 0. Join's rules are in tools.md; its core is `src/engine/Join.h`. In a test, don't keep hold of a clip across a freeze: the engine hands the old object back, off its track.

- **Step 3, tried in the running app** (Graphite): Join's progress window, audio and MIDI joined together, one undo for both, and muted Session cells all work. **Cancel froze the app for good,** in Export, Freeze and Bounce too: the window's thread waited for a render that was waiting for it. Fixed in a commit of its own (its message says pillar 4; it's 8), and `--check-themes` now presses Cancel.
- **Step 4:** drawing and wiping in lanes is `CurveLaneEditor`'s, for Notes and the Arrangement; `LaneStack`'s own is gone. The pen is one choice for every window (`ToolOptions`, its rows in `PenRows`). Drawing in an automation lane crashed the app until a screenshot in mid-drag showed it: **a test of a drag should paint before it lets go** (`drawTool` in ViewsTest.cpp does).
- **The clip-halves test that failed once:** Shift was held on the real keyboard. The Split tool read the keyboard instead of the click; it now goes by the click, and tests see no keys held.
- **Step 5:** Slip, Stretch, the variants on the Pointer's held button, and time in a clip's upper half. Ctrl+Alt was free on clips, so the Pointer slips with it. The drag's readout is a tooltip's box, solid on every theme.
- **Recording round a loop could start without its count-in** (found through the flaky Takes test; a fault in the app, not the test): fixed in `Recorder::rollInToLoop`, in a commit of its own.
- **Step 6:** the Audio panel has its row: Pointer, Marker, Split. Marker is W, not B, which is Notes' Pitch line. Its strip is styled with the Notes panel's (*Tool rows*). The Guide lists each window's tools in its own section; it has no tables.
- **The full review of all six steps** found nine things, all fixed: chiefly, Delete and Copy did nothing on a stretch selected in the Audio panel (they now do what they do in the Arrangement), and a cut there had no undo step of its own.

## 8 and 9. Devices
Roadmap 14.1 and 14.2, no longer on hold (his ask 5). Direction already chosen: decisions.md 2026-12-23 "How devices look", `prototypes/device-looks/`, and 14-look.md: "Each control's form fits its job", "Devices rearrange when their panel is tall", Porcelain's colours. Write the spec first (`stock-devices.md` or a page of its own), with what well-loved plugins do for each kind of device. Session 8 builds the kit (pictures you drag, switches, steppers, type pickers, faders with meters, dials) and one device of each kind; session 9 does every other one. All controls stay reachable, automatable, mappable and modulated; songs open unchanged; pictures cost nothing when nothing moves and never touch the audio thread.

**How it went**
- **The spec and the kit** (29 December): [device-kit.md](../systems/device-kit.md) has the prior art, the forms, the layouts and a look for all 24 devices. The kit is `DeviceControls` (forms, pictures, buttons), `Knob` (one control under every form), `DeviceFace` (handles) and `DeviceLayout` (`planCard`, and a device's own card). `EqLayout` in DeviceLayout.cpp is the pattern to copy.
- **Every device already gets the forms** (switches, two-ways, pictures, steppers) and the tall layout, in the old columns, until it has a look of its own.
- **One device of each kind** (29 December, second half): dynamics (Compressor), filter (Filter), time (Delay), colour (Saturator, the one with a main dial), movement (Tremolo), synth (Synth), MIDI effect (Chord). Every card now goes through one layout, `BlockLayout`; a device's look is a short table (`arrange` in DeviceLayout.cpp) and, where the plan says so, handles on its picture in DeviceFace.cpp. The Sampler's *Whole sample* reads at full size: long words take two cells.
- **First half of section 9 built** (29 December): Limiter, Gate, Reverb, Chorus, Phaser, Crusher, Pitch, Utility. Pitch's large stepper is wider, its number no bigger.
- **The MIDI effects built** (29 December): Arpeggiator, Scale, Randomiser, Note echo. `KeyboardFace` is the Chord's keyboard, shared with Scale.
- **The rest built** (29 December): Vocoder, Sampler, Wavetable, Keys. The Sampler's picture has its fade in as a handle. Every stock device now has a look.
- **Left for later:** the Synth's and the Wavetable's own windows (planned in device-kit.md, filed in 14-look.md). For a new device: a table, its picture from device-kit.md, and `levelOut.write` in the device if it gets a fader with a meter (every stock effect and instrument has it).
- **Not tried with a real mouse:** the handles, folding and the keyboard are tested with made-up mouse events and looked at in the three themes (`--screens=device-kinds*`).
- **Not built, specified:** condensed and minimised cards, A/B, a stock device's own window. **Not touched:** "+ Macro" and "+ Chain" over a low rack's values (14-look.md).
- **Not tried by hand:** handles, steppers and switches are tested in code and looked at (`--screens=device-kit`), not worked with a mouse in the running app.

## 10. One piece of song, and the major windows
Roadmap 22.3 and 22.4: [22-first-song.md](../roadmap/22-first-song.md) has the faults, the designs, the order in each window and the products studied. Too much for one chat: **work down this list, commit each, and hand over with a fresh chat when full** (tell the conductor).
1. **`SongPiece`** (22.3). Write its spec into editing.md first. *Done:* every old copy path is gone, and a copied automated chorus renders as the first did.
2. **The room rule** (22.4). One rule in `InnerDock` and `PropertiesBeside`, on session 5's `Container`; the Arrangement's empty rows; the Notes panel's folding. Then measure at 1,280 by 720 points against the numbers in workspaces.md "Tests".
3. **Mixer inserts,** and parts you can size and fold; its Properties panel (properties-portal.md). An insert moves through `moveDevices` or `SongPiece`, keeps racks whole, and shows what's frozen, missing or switched off.
4. **Beat:** drop any clip on a row; fills; **empty panels get a button** (Notes, Audio, Beat, Devices).
5. **Audio:** tempo from the loop's length, tap, *Reverse*. The guess is only offered: test it on loops of 1, 2, 4 and 8 bars from 70 to 180 BPM, and on a one-shot, which must get none. Reverse goes through `ClipTime.h` (warp markers, slices, the drawing).
6. **Browser:** favourites, *This song*, arrow keys play.
7. **Transport:** icons, one metre control, tap tempo.
Specs changed in the same commits: mixer.md, browser.md, beat.md, time-and-pitch.md, each with the prior art from 22.4's table and what you add. Session, Settings, Routing and the Guide panel are left alone, and why is in the table.
**Done:** for each window, screenshots before and after at 150% in the three themes; tests for what moves sound or data; the Guide.

**How it went**
- **Item 1, all but devices** (29 December): `src/engine/SongPiece.h` is what the clipboard, Duplicate, copied sections and moved clips go through; tracks, from this song or another, go through `addTracks` there. New: automation goes along, *Duplicate track* (with and without clips), *Insert time*, *Delete time*. The rules are in editing.md, "One piece of song". Places are kept in beats now, so a paste at another tempo keeps its bars.
- **Devices** (29 December): copy, cut, paste and duplicate in the Devices panel, to another track or song too: `SongPiece::copy (track, devices, rack)` and `pasteDevices`. For item 3's drag between strips: `devicesFit` says whether a track takes them.
- **Not looked at on screen:** the new commands were built and tested in code only; nothing new is drawn, but nobody has pressed them in the running app.
- **Item 2, the room rule** (29 December): `NotesLayout::withRoom` is the rule, with `PropertiesBeside` and the Notes panel on it (properties-portal.md, "Room"); empty ruler rows fold (timeline.md); Main's lanes scroll in a small arrangement (automation.md).
  - **Measured** at 1,280 by 720 points (150%) in today's *Arrange*, against workspaces.md "Tests". Whole tracks with the editor open, empty rows folded and Main's lanes closed, worked out from the pictures: Graphite 3, Porcelain and Lava 2 (their rounded panels take the rest). Notes: 11 pitches in all three, one row short of an octave. **Still short:** mixer faders about 50 points of 120 (item 3's foldable parts), and *Beatmaking* has room for about 3 rows of 8, by its panel's height (its layout, session 11). The tests that hold these numbers come with session 11's layouts.
- **Item 3, Mixer inserts** (29 December): mixer.md, "Inserts and parts". Devices on every strip (click, light, +, drag, Alt-drag, racks whole, frozen, missing and off shown), parts sized and folded for all strips at once, the mixer's Properties. `placeDevices` in `SongPiece.h` is how a dragged device lands, in the Devices panel too, which gained Alt-drag to copy. The zoom bar is gone: drag a strip's edge.
  - **Measured** in today's *Mixing* at 1,280 by 720 points (150%), from the pictures: a fader's travel is 101 points in Graphite (30 before, counted the same way: the 50 above was the fader with its cap), about 53 in Porcelain and Lava. **Still short of 120** there, with one insert row showing: the Arrangement above can't get any smaller. Session 11's *Mixing*, with the Arrangement behind the Mixer, gives it the height; a mixer of 372 points has 120.
  - **Not tried by hand:** the drags are tested in code, not with a mouse in the running app.
- **Item 4, Beat** (29 December): beat.md, "Clips on rows, fills, and a panel with nothing in it". Audio clips go on a row with their part, level and pitch; a MIDI clip goes as the sound it makes, written as a bounce is. The same on a Sampler. Fills, and `EmptyState`, the button an empty Notes, Audio or Beat panel shows. Sixteen steps fit *Arrange*'s Beat panel at 1,280 by 720 points in all three themes: the names give way.
  - **Checked in the running app** (`--screens=beat-drop,empty`): both kinds of clip dropped, a fill, each empty panel. **Not tried by hand:** the drag itself, with a mouse from the Arrangement or a cell. The Beat and Devices panels wait for the button to come up before they follow the selection, or the row would be gone.
  - **CI for item 3 (run 52610288302) failed:** GitHub's compiler refused a line in MixerPortal.cpp that ours allows, fixed in a commit of its own; its Mac job never got a machine.
- **Item 5, Audio** (29 December): time-and-pitch.md, "Finding its tempo" and "Reverse". The offer is a button under *Its tempo* ("4 bars at 92"), from the length and the hits (`src/engine/LoopTempo.h`); both readings when half and double fit. Tested on written loops of 1, 2, 4 and 8 bars, every 5.5 BPM from 70 to 180, and on one-shots, a held note, loose hits and an untrimmed loop, which get none. *Tap* is beside *Half* and *Double*; `TapTempo` is there for item 7. *Reverse* writes the sound backwards as a file of its own and mirrors loop and markers through `ClipTime.h`, so slices and pictures needed nothing (a clip's picture now follows its file).
  - **Checked in the running app** (`--screens=audio-offer`): offered, taken, reversed, one tap. **Not tried by hand:** tapping along to a playing loop, and real loops from a pack; the test loops are made of clean hits. The longest reversed so far is a few seconds; the window waits while the file is written.
  - **Next: item 6,** Browser.
  - **CI for item 5 (run 52620253696):** Windows passed; GitHub never gave the Mac job a machine, so the Mac hasn't run it. Items 6 and 7 go up with it.
- **Item 6, Browser** (29 December): browser.md, "Keeping and seeing sounds". *This song* and *Favourites* head the places, a star keeps a sound, preset, MIDI file or song, Down in the search box steps into the results. Arrows already played in the tree. The tree now keeps 60% of the panel and the places scroll above it: at 1,280 by 720 points in Porcelain and Lava it had no height at all before. **Short there:** two places show at once, and *+ Add folder* is a scroll away (it's in the panel's menu too); the places can't be dragged taller.
  - **Checked in the running app** (`--screens=browser*`): the three places, arrows, a star, search. **Not tried by hand:** clicking a star with a mouse.
- **Item 7, Transport** (29 December): audio-engine.md, "Transport and metronome". Icons (and *Capture* is now there), *Tap* beside the tempo, one metre list, the count-in beside the metronome. In *Arrange* at 1,280 by 720 points Punch, Overdub, Capture, the metre and the click's volume wait behind *»*.
  - **Checked in the running app** (`--screens=transport*`). **Not tried by hand:** tapping along to a song.

## 11. Workspaces
Roadmap 22.5. Build [workspaces.md](../systems/workspaces.md), its four steps in order, a commit each. All of it is decided there: which ship, what's in each on a small and a large screen, how they're picked and kept, and where every panel lives.
- The layouts are data in `shippedPresets()` (src/ui/Workspace.cpp); a preset now holds two.
- **Run after session 10,** and measure with its room rule in place. If a number in "Tests" can't be met, try the layout first (is something open that shouldn't be?), then write down by how much and why. Don't shrink text.
- Open tabs aren't touched: test with an old `workspaces.json` of all six tabs.
- If the Look panel of session 6 exists, it goes in the table's last row; any other panel added this week needs a row too.
- **Look:** all six at 1,920×1080 at 150%, and at 2,560×1440, in Graphite, Porcelain and Lava.
**Done:** the spec's tests; docking.md's old list deleted and pointing there; the Guide's part on workspaces.

**How it went** (29 December)
- All four steps of workspaces.md are built. **Measured** at 1,280 by 720 points, from the laid-out panels (tests/WorkspaceFitTest.cpp): Graphite 3 whole tracks, a whole octave of Notes, 16 steps by 8 rows, faders 240 points; Porcelain the same but **2 tracks (64 points short of a third)** and faders 160.
- **Looked at:** all six in Graphite at 1,920x1080 and 2,560x1440 at 150%, some in Porcelain and Lava. **Not tried by hand:** the + list's drawings, the pin's click, a tooltip, a pick bringing a tab forward, Shift+Tab, a mixer strip releasing the pin (the logic is tested in code).
- **CI for the devices commit (run 52637837379):** Windows passed; GitHub never gave the Mac job a machine, so the Mac hasn't run it.

## 12. Close
A simplify session ([process/simplify.md](../process/simplify.md)), the reviewer's full pass on the week's diff, the in-app guide, triage, and one new playtest list that replaces `overnight-playtest.md`: recording and saving still first, short, each step standing alone, for Windows and the Mac. Say plainly what no one has heard or touched yet.

**How it went** (29 December)
- **The full review** and its fixes: `677ab63` (songs and editing), `3abd820` (themes and workspaces). What it found and didn't fix is in the Backlogs of 22 and 14.
- **The playtest list:** [away-week-playtest.md](away-week-playtest.md). It holds the eleven calls that need Stephen; "For Stephen" below keeps them all. The brief for the session that fixes what it finds: [after-away-week.md](after-away-week.md).
- **Simplify:** one merge, the four copies of the "type a name" window into `askForName`. No rebuild is proposed. Kept for later, as they're bigger than a tidy: the ruler's rename field and `InlineName` (10-daily-driver.md 12), dB and kHz written in three places (13), theme files read again for each action (14-look.md). `Portal.cpp` and `Theme.cpp` have passed 2,400 lines; put them in parts, as the Notes panel was, the next time either is worked on.

## For Stephen
Questions and DRAFT taste calls, newest last. Nobody waits for these.
- **The Mac's crash report for Lava** (and the AirPods one): the newest `WorldsWorstDAW` files in `~/Library/Logs/DiagnosticReports`. *The AirPods one came; Lava's hasn't.*
- **AirPods, on your Mac:** with this branch, pick them as output, then as input, and take them out of the case and put them back with Settings open. It shouldn't close, and an input that can't be used should say so and leave you on what worked. Nobody has tried it with a real pair.
- **Recording (29 December).** The two faults you found are built; both need the Scarlett:
  1. **Rec with Loop on that "played from 0":** was the count-in (the list in the transport) on? It's the only way I found to get that.
  2. **A pickup** (what you play in the count-in) is now kept and heard. Loud enough to count is -36 dBFS: does a breath or a chair set it off?
  3. **Punch from past the range** goes back one second (two beats at 120) before it. A bar instead?
  4. **To try:** a quiet and a loud pickup before a loop; punch over a vocal while the song plays, from before, inside and after the marked stretch, with Loop on too.
- **Small fixes (29 December).**
  1. **Loop on with something selected** moves the loop there, replacing a range you set by hand. With the Beat panel showing, Loop is already on for its clip, so press it twice, or Ctrl/Cmd+L once. Right, or only with Ctrl/Cmd+L?
  2. **A click on a clip moves the edit cursor,** so copy then paste straight away puts the copy where you clicked, over the clip. Should paste go after what you copied?
  3. **Split still cuts at the playhead.** Now that a click puts the cursor in a clip, should it cut there?
  4. **To try on the Mac:** the Beat panel maximised in dark *Porcelain*, playing: does it still flicker? It's a likely fix that nobody has seen work.
  5. **To try on the Mac:** the computer keyboard on, with the Notes panel in front: play D and E. No beep, and the tool stays.
- **Mute and Join (tools.md step 3, 29 December).**
  1. **How faint a muted clip is:** 35% of its strength, name and all (*Muted clip* in the Look panel's Everything). Enough to tell at a glance?
  2. **Playing into a muted clip brings it back,** so you hear what you record. Or a new clip over it?
  3. **Join takes what lies between** the clips you picked, and with a stretch of time selected makes a clip exactly that long, as Live does.
  4. **Joined audio stops following the song's tempo** until you give it one, as a bounce does. Should it follow by itself?
  5. **To try:** join a vocal's pieces across a fade and a gap, and listen at the seams.
- **Draw (tools.md step 4, 29 December).** D, or the pencil over the track names.
  1. **A click makes one bar** and leaves you in the Arrangement; a double-click with the Pointer opens the new clip. Should a click with Draw open it too?
  2. **Dragging over a later clip replaces what it covers;** the clip before is never cut. Or stop at the later one too?
  3. **One pen for every window:** Square chosen in Notes is Square in the Arrangement. Or each its own?
  4. **To try:** Square on a volume lane, turning the wheel while you draw.
- **Beat (item 4, 29 December).**
  1. **A clip dropped on a row plays on** where it was. Or mute it there, as slicing does?
  2. **A MIDI clip on a row becomes the sound it makes,** cut off exactly at the clip's end. Let it ring out instead?
  3. **A fill replaces the row's other steps,** as FL's does. Or only add?
  4. **To try:** drag a chopped word of a vocal onto a row, then a synth clip onto the next.
- **The look (session 3).** Open `prototypes/graphics-page/index.html`. Everything on it is a draft; these are the calls worth your eye:
  1. **The ten controls on *Adjust*.** Is one missing that you'd reach for, or one you never would?
  2. **Rounder or squarer?** Panels are 16 px in Porcelain (20 today), 18 in Lava (22 today), square in Graphite. Everything inside follows from that one number.
  3. **Porcelain's colour:** a blue accent and coloured tracks, drafted from your decision of 23 December.
  4. **Lava's own sliders,** *Heat* and *Neon*; Porcelain's is *Softness*. Fun, or clutter?
  5. **The app draws less when a computer can't keep up,** and says so in the status bar. Right by default, or only when you ask?
  6. **Pictures as a theme's background:** left out for now (themes are vector only). Want them?
  7. **Names:** the *Look* panel, `.look` files, `.lookpack` packs.
- **The plan (session 2).** [roadmap.md](../roadmap.md) "The finish line" in two minutes; all DRAFT. The calls that are yours:
  1. **A gate:** after this week, nothing new until you've recorded, saved and reopened real songs, here and on the Mac. Agreed?
  2. **Code add-ons (M20) and sharing (M21) wait until after version 1.** Agreed?
  3. **Does your friend count again?** Version 1 has an app they could install. The pitch has said "out of planning" since 14 December; it isn't changed.
  4. **VCAs:** the pitch's sixth pillar names them, and they've been "proposed: wait" since 23 December. Drop them from the pitch, or build them?
  5. **Essentials leaves the tabs** and *Recording* arrives. At your screen's size Essentials showed less than one track.
  6. **Selecting time in the upper half of a clip,** as Pro Tools does: built as a setting, off. On?
  7. **A copied clip brings its automation along** by default. Right?
- **Songs on two computers (session 1b).** All wording and names are DRAFT. The calls that are yours:
  1. **Copies beside the song:** *Name (copy …)*, *(unsaved …)*, *(saved …)*, *(before update …)*, each with its date. Clear, or clutter?
  2. **When the same song is open twice,** you go on in a copy the moment something would be written, with a notice. Or would you rather be asked as it opens?
  3. **Try it:** save a song on the PC, open it on the Mac, save on both, and see that nothing is lost. The tests stand in for this; no two real computers have done it.
  4. **Export** takes the interface's sample rate unless you pick another. Right?
  5. **Stereo inputs aren't built:** section 1b says what's in the way, and it needs the Scarlett there.
- **Corners (session 5).** Pictures before and after are with the conductor's messages. DRAFT, yours to call:
  1. **Tabs:** the one you're on sits in a box, the others are plain words; the grey strip behind them is gone. Clear enough which one is on?
  2. **Porcelain's** panels are 16 px round (20 before) and its buttons 8 (10 before); **Lava's** panels 18 (22 before).
- **Keeping up (session 5c).** Wording and limits are DRAFT. The calls that are yours:
  1. **When it steps down:** three seconds of frames over 10 ms, a quarter of a core with nothing playing, or the sound dropping out. Too eager, or too patient?
  2. **What it says:** *Fewer effects* at the bottom of the window, with the reason and *Full anyway, until I close the app* behind it. Clear?
  3. **Animations off in Windows or macOS** always stops moving backgrounds, even on *Always full*, and says nothing. Right?
- **The Look panel (session 6).** *View, Look*. DRAFT, yours to call:
  1. **The line under each theme** ("Glass over slow coloured light.") and the six accents offered: your words and colours?
  2. **It opens on the right, 370 px wide,** beside the song so you see each change. On a small window it squeezes the transport. Or floating?
  3. **How far Lava's and Porcelain's own sliders go:** *Heat* to 130 %, *Neon* to 200, *Softness* to 150.
  4. **Dark, light or system is kept for each theme.** Or one choice for all of them?
- **Fonts and the rest of 6.1 (29 December).** DRAFT, yours to call. Pictures are with the conductor's message.
  1. **The new fonts:** Graphite IBM Plex Sans, Porcelain Varela Round, Lava and Signal Space Grotesk, Orbit Chakra Petch, Console 70 Barlow, Terminal IBM Plex Mono; Calm keeps Atkinson. Any you dislike? Every other font you have is in the list to try.
  2. **What *Corners*, *Depth* and *Font* open:** click the name. Enough, or still too simple?
  3. **A narrow transport** keeps its buttons whole and puts the rest behind »: first the click's volume, count-in, Overdub, the metre. Right order?
  4. **To try:** *Load a font file…* with a file of yours.
- **Everything and Pick a part (29 December).** *View, Look, Everything*. DRAFT, yours to call:
  1. **Pick a part,** then click anything; or right-click it and choose *Style…*. Does it land on the part you meant? Try a clip, a meter, a tab, the ruler.
  2. **What a part follows** is a row of buttons (*Strips*, then *Cards*): change it there and everything that follows changes. Clear, or confusing?
  3. **Six settings, then *finer settings*.** Right ones first?
  4. **In a small window** a panel you ask for floats when there's no room beside the song. Right?
- **Code (29 December).** *Look*, the *Code* button. DRAFT, yours to call:
  1. **Try it:** move a slider and watch its line light up; then change the number in the line and watch the slider.
  2. **Under the controls** in a narrow panel, beside them in a wide one. Or always beside, with the panel growing when it opens?
  3. **Its colours** (names teal, numbers green, texts and colours orange) and how long a line stays lit (a second and a half).
  4. **A theme of your own** is written as you type, with no Save. Or only when you say so?
- **The eight themes, retuned (29 December).** *View, Look, Themes*. DRAFT, yours to call; before and after pictures are with the conductor's message.
  1. **Porcelain** has a blue accent and five coloured tracks. Dark, it's now dark clay, no longer glass over lights. Right blue? Do you miss the glass?
  2. **Clips wear their track's colour in Graphite** too; they used to be coloured by type, audio or notes. Better?
  3. **Lava is magenta** all over with orange only in Devices, and **Signal is one lime**, instead of a colour for each panel. Too plain?
  4. **Console 70's tracks** are orange, teal, mustard, brown and olive; **Terminal** writes dark green on its grey case.
- **The Audio panel's tools (tools.md step 6, 29 December).** DRAFT:
  1. **To try:** double-click an audio clip; take the Marker tool and click a hit, then drag it. Drag over the sound with the Pointer, then press Delete.
  2. **Marker is W** (for warp). Right letter?
- **Slip and Stretch (tools.md step 5, 29 December).** DRAFT:
  1. **To try:** hold the Pointer's button and pick Slip, then drag inside a clip; pick Stretch and drag near a clip's end. Ctrl+Alt-drag slips with the Pointer.
  2. **The letters:** Y is Slip and S is Stretch. Right?
  3. **Stretch covers a clip it's drawn over,** as trimming does. Or should it stop there?
- **Tools in the Arrangement (29 December).** Top left, beside the grid button. DRAFT, yours to call:
  1. **To try:** press C and click a clip, with Shift for every track; hold E and drag across clips, then let go; press A and drag over clips.
  2. **The letters:** V Pointer, A Range, C Split, E Erase, the same in Notes. A key you change in Settings changes for both.
  3. **Range's icon** (a bar between two brackets) and the others: clear at that size?
  4. ***Split tool cuts every track*** is off; Shift does it for one cut. Right?
- **One piece of song (29 December).** DRAFT:
  1. **To try:** draw a volume line under a chorus, select the chorus as a stretch of time, press Ctrl+D and listen to both. Then drag a clip and see its line go along.
  2. **Delete leaves the automation** in a stretch; only Cut takes it. Right?
  3. **Insert time and Delete time act on every track,** and have no keys yet. Which keys?
  4. **A copied track** is called *Vox copy*. Or *Vox 2*?
  5. **To try:** click a device, Ctrl/Cmd+C, select another track, Ctrl/Cmd+V.
  6. **A copy on the same track shares its LFO or macro** with the first. Or should it get one of its own?
  7. **In a small panel** Properties, lanes and the tool row fold so the notes keep 60% of it, and in the smallest the tools are only a grip. Tools before lanes, or never?
  8. **Main's lanes** scroll with the tracks when the arrangement is small, just over Main, named *Main Volume*. Or hidden till there's room?
- **Mixer inserts (29 December).** DRAFT:
  1. **To try:** drag a device from one strip to another, then with Alt held as you let go. Click one, and click its light.
  2. **In a small window** Sends shrink first, then Inserts to two rows, then Pan folds to a slider, then Sends fold; Inserts keep one row. Right order?
  3. **A click on an insert opens Devices** and a plugin's window. Too much for one click?
  4. **A moved device keeps its automation; a copied one has none,** as with paste. Right for a copy to another strip?
  5. **The zoom bar under the strips is gone.** Drag any strip's right edge, or Properties ▸ Settings. Miss it?
  6. **Mixing opens with the mixer's Properties showing,** and gives the mixer three quarters of the height.
- **Audio: tempo and Reverse (29 December).** DRAFT:
  1. **To try:** drop a few loops whose names don't say their tempo, and see whether Properties offers the right one, and whether anything that isn't a loop gets an offer.
  2. **Taking the offer also turns Follow tempo on.** Tapping or typing a tempo doesn't. Right?
  3. **The offer is only in the Audio panel** (Properties and the right-click). Should a dropped loop say it where it lands?
  4. **A tap within 3% of a tempo that gives whole bars** becomes that one; any other becomes a whole number.
  5. **Reverse leaves the fades where they are,** at the clip's start and end. Or should they turn round with the sound?
- **Browser and transport (29 December), DRAFT:** one star, no tags or colours; *This song* is what's in the song's `assets/` folder, used or not; the transport's icon shapes and their order; Tap rounds to one decimal and follows from the fourth tap.
- **How devices look (session 8, 29 December), DRAFT.** Add an EQ and open the Devices panel, low and then tall. Every device's planned look is a table in `docs/systems/device-kit.md`: strike what's wrong before it's built.
  1. **The EQ, low:** one band's numbers at a time, for the dot you pressed. Tall, all six. Or always all six, and a smaller picture?
  2. **Output** is new on the EQ (-18 to +18 dB, at 0 in your old songs), a fader with a meter at its right end.
  3. **Switches are pills and two-way choices show both words** (*12 | 24*) on every device; whole steps have - and +, without their unit ("+12").
  4. **To try:** turn the wheel over a dot. Right speed?
  5. **Seven more devices have their looks:** Compressor, Filter, Delay, Saturator, Tremolo, Synth, Chord. Does each put first what you reach for? The rest keep the plain columns for now.
  6. **The Compressor's picture** is now the sound over the last four seconds, with what it takes away bright. The old curve is faint over it. Clearer, or too much at once?
  7. **Click keys on the Chord's picture** to build a chord. A click changes the picked chord to *Your own*.
  8. **The Synth** reads left to right as the sound goes: oscillators, volume, filter, LFO. It's still wide when the panel is low. Fold what you don't use, or should some start folded?
  9. **Eight more** (DRAFT): Limiter, Gate, Reverb, Chorus, Phaser, Crusher, Pitch, Utility. The Limiter's fader is *Boost*; the Gate has a second, fainter line for Range; the Reverb's tail has one dot (sideways for how long, up for how big).
  10. **Utility has no Mono switch:** Width at 0% is mono. Its Width dial fills from 0, not from the middle. Want a switch?
  11. **Pitch's semitones** is a wide - / + field, not a bigger number. Bigger type for it?
  12. **The MIDI effects** (DRAFT): the Arpeggiator draws its pattern as if you held three keys; should it show the keys you really hold? A click on Scale's keyboard sets its home note. Drag Note echo's picture up for pitch, sideways for fade.
  13. **The Sampler's fade in** is drawn on the sound, and the wave grows along it. Release isn't there, as it depends on when you let go. Miss it?
  14. **Keys' five pictures** (grand, electric, organ, clav, mallets): can you tell them apart? Nothing names them until you point at the row and read the one in use.
  15. **The Wavetable** is still wide when the panel is low, as the Synth is.
- **Workspaces (29 December).** DRAFT calls, say if any is wrong:
  - *Sounds* has a place at the left of Arrange, Beatmaking and Session, but still shows itself only for sample work (your rule of 2 December). Should those three show it always?
  - On a small screen Arrange starts with the Notes panel's velocity lane folded and its tools down the side; the Beat view's pads get smaller before fewer than 8 rows show; a narrow mixer shows Main alone.
  - In Porcelain at your screen's size Arrange shows 2 whole tracks, not 3. A shorter transport in that theme would give the third.
  - Editors follow what you pick is on; Show editor is Shift+Tab.
  - *Playtest:* a day on each workspace: which tab is never used?
- **Theme packs (6.4, 29 December).** *Look, Themes*: *Install a theme...*, and *Share...* on a theme of yours. All wording is DRAFT.
  1. **The ending `.lookpack`** for the file: a better name?
  2. **A theme from a pack is read-only:** your changes lie over it, and *Save as...* makes one of yours. So a newer version can't overwrite your work. Right, or should *Save* write into it?
  3. **A single `.look` file from someone** installs the same way, as a pack of one.
  4. **What a theme of yours is made from goes along when you share it,** as a theme of its own that the other person also sees in their list.
  5. ***Open the folder*** left the Look panel to make room; it's in the command palette as *Open the themes folder*. Miss it?
  6. **To try:** share a theme with a font you loaded, send it to the Mac, drop it on the window there, try it, cancel, then install.
