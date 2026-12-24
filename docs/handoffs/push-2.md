# Handoff: the second build push (written 2026-12-23)

Stephen hasn't playtested yet and wants the build to carry on first (decisions.md 2026-12-23 "Building goes on before the playtest"). One **conductor** chat starts each session below in turn and gives it a one-line prompt. Each session does its own section, then stops. They run **one at a time**, in this folder, on branch `overnight-build`, because most touch the same files.

Background and leftovers: [after-overnight.md](after-overnight.md). What the overnight run built: [overnight-build.md](overnight-build.md).

## Status
| # | Session | Model | State |
|---|---|---|---|
| A | Tests side by side, missing tests, guide and docs owed | Sonnet | built 2026-12-23 |
| B | The "may be wrong" list | Opus | built 2026-12-23 |
| C | Settings as data | Opus | built 2026-12-23 |
| D | Properties for Arrangement, Beat and Session | Opus | built 2026-12-23 |
| E | Racks, sources and takes you can select; a jam that survives a crash | Opus | built 2026-12-23 |
| F | Modulation on Main and across tracks; chains side by side in a rack | Opus | built 2026-12-23, without key and loudness splits (chains hold effects only: racks.md says why) |
| H | The timeline's leftovers: sections, tempo tags, grid in odd metres | Sonnet | built 2026-12-23; left: the list of section names with their colours, and the Groove buttons as actions (10-daily-driver.md says why) |
| I | Jam, deeper: legato, follow actions, recording into a cell | Opus | built 2026-12-24; left: a button for each cell on a grid controller (needs an action per cell), and a recorded sound's first time round comes in about 25 ms late (session.md "Recording into a cell") |
| J | Note amounts and lanes as modulation targets | Opus | steps 1 to 3 of 6 built 2026-12-24: *Map to…* on knobs, faders and sends, and the engine for note amounts. Left: steps 4 to 6, below (nothing in the app connects a note amount yet) |
| K | Device looks: drafts for Stephen to react to (no app code) | Opus | built 2026-12-23: [prototypes/device-looks/](../../prototypes/device-looks/index.html) |
| L | Devices, redesigned (14.1), from the direction Stephen chose | Opus | **on hold until his playtest is done** (Stephen, 2026-12-23): not part of this push's run |
| G | Simplify, consistency sweep, docs check, playtest list (always last) | Opus | not started |

**Waits for Stephen, so not in this push:** the playtest; L, the device redesign, after it; Auto grid; CLAP; sampled piano and strings; M20; M21; merging to `main`.

## Questions for Stephen
Each with the session that asks and what was done meanwhile.
- None open. (K's were answered by Stephen the same day: decisions.md 2026-12-23 "How devices look".)

## Rules for every session
- Follow CLAUDE.md "Session start", with one change for this push: post the short pitch and **carry on without waiting**. Make taste calls yourself, mark them DRAFT, and list them in your last message. **Stephen is away (2026-12-23), so never stop to wait for him.** What would need his yes (a new dependency, a clash with the pitch or `decisions.md`, anything that could lose work or can't be undone) isn't done: leave that piece out, write the question under *Questions for Stephen* below, and carry on with the rest. This changes nothing about what needs his permission.
- Read this page's rules and your own section, not the others.
- One roadmap step per commit, pushed to `overnight-build`: tests where possible, guide text, the reviewer once per batch, net lines. Never merge to `main`.
- Look at screens with a temporary settings folder (`--settings`), and only close the app you started, by its process id. Stephen may have his own copy open.
- **Open the app before you finish** (temporary settings folder) and see that it starts: on 2026-12-23 it crashed at launch while every test passed.
- **Screenshots for Stephen show how he'd really see it:** the whole window with panels at their usual docked sizes, plus a close-up where it helps. One panel maximised is for your own checks.
- **Save time, not checks.** Run every test and check you normally would, as often. `.\build.ps1 -Test` builds and runs the test app's parts at the same time (build.md); start independent slow commands together in one go. A script you write to check or measure something should finish in about a minute unless a reliable answer needs longer. Never run two builds in the same build folder at once, and don't start more parts than the machine can carry: timing-sensitive tests must stay reliable.
- Look inside anything you didn't make before deleting it; if it holds something Stephen didn't mention, leave it and write the question down. `build/` has loose scripts from the overnight run: leave them.
- **CI takes about 23 minutes, and a new push cancels the run before it.** At your start, look at the last session's run on `overnight-build`: while it's going, commit but don't push, and when it ends fix anything it found first. At your end, push your last commit and finish without waiting: name the commit and say its CI is still running. The next session takes it from there, so no time is lost. The last session (G) waits for its own.
- Stop at about 150k tokens: commit what works, write what's left in your section, say so.
- **Finish by** setting your row's State above (built, or what's left), removing what you finished from after-overnight.md, adding what Stephen should try to [overnight-playtest.md](overnight-playtest.md), and committing. Your last message: what was built, calls made (DRAFT), what isn't verified, CI's result, net lines.

## A. Tests side by side, missing tests, guide and docs owed
**Purpose:** every later session runs the tests many times, so make that quick first; then close the gaps the overnight run left. **Pillars:** 8. **Files:** `tests/`, `build.ps1`, `build.sh`, `CMakePresets.json`, `resources/help/`, `docs/`.
1. `.\build.ps1 -Test` and `./build.sh --test` run the test app's parts at the same time through CTest (`--part=n/m` is in `tests/TestMain.cpp`), each with its own temporary folder, still ending in one PASS/FAIL line, and CI does the same. Prove that the parts together run exactly the tests that one whole run does. If a timing-sensitive test gets flaky, run fewer parts or keep that test apart; don't loosen it. build.md says how.
2. *Missing tests* in after-overnight.md: a test for each, or a line saying why not. A real bug it turns up: fix it if small, else file it under B.
3. *Guide lines owed* and *Docs owed* in after-overnight.md.
**Backlog:** "Rendering tests fail now and then on CI" (10-daily-driver.md): note anything you learn. **Prior art:** none needed. **Spec:** build.md, help.md. **Done:** both lists empty, CI green on both. **Out of scope:** new features.

## B. The "may be wrong" list
**Purpose:** ten suspected faults were never confirmed, some of which could lose a take or a sound. Settle each before Stephen meets it. **Pillars:** 8, 6.
Take *May be wrong, not confirmed* in after-overnight.md one by one, those that could lose work first (undo and hosted devices, a jam turned off mid-take, presets losing modulation). For each: write a test that shows the fault, name its root cause, fix it; or show that it's fine and say how. Then read the code for *Check with real hardware* (a Scarlett unplugged mid-take, Capture on beat and frozen tracks) and test what can be tested without the interface; what's left stays on the playtest list.
**Read:** recovery.md, takes.md, modulation.md, racks.md, session.md, the parts each item needs. **Prior art:** in the specs. **Spec:** DRAFT; fix the doc if it's stale. **Done:** every item fixed with a test, shown to be fine, or left with the reason. **Out of scope:** new features. Call out audio-thread changes in the commit.

## C. Settings as data
**Purpose:** settings landed wherever each step put them, and well over a hundred candidates wait with no home. Declare each once (name, group, words to search, default, where it's saved) so the page, its search and *Reset* come from that, and adding one is a line. **Pillars:** 9, 1.
**Read:** `src/ui/SettingsPage.*`, app preferences in `src/engine/AudioEngine.h`, theme-adoption.md, actions.md. **Backlog:** in 10-daily-driver.md, "A Settings plan" and every "Settings candidates"; "App preferences are typed getters"; "Shortcut list in Settings".
**Prior art to study:** how Ableton, Bitwig, Reaper, Blender and Adobe's apps organise, search and reset preferences; VS Code's settings (declared as data, searchable, changed ones marked).
**Spec:** none: write `docs/systems/settings.md` first. **Steps:** (1) spec; (2) the declarations, with every existing setting moved over and its saved value kept; (3) page and search built from them; (4) triage the candidates: build those that change daily use, drop or park the rest with a line on why. More settings isn't the goal: a good default beats a switch.
**Done:** old settings files open with their values kept (tested), no setting is read or declared in two places, the shared-systems list says how a new feature adds one. **Out of scope:** Settings ▸ Appearance's own style editor; Auto grid.

## D. Properties for the Arrangement, Beat and Session panels
**Purpose:** Notes and Audio have the side panel for what you're doing; the other main panels scatter the same things over menus. **Pillars:** 1, 5, 4.
**Read:** properties-portal.md (all; "Other windows" has first drafts), arrangement.md, beat.md, session.md, `src/ui/Portal`, `src/ui/PortalRows`, `src/ui/NotesPortal.cpp`, and how the Audio panel uses them; settings.md from C. **Backlog:** the portal items in 14-look.md and 10-daily-driver.md; "Every panel and side panel resizes by its edges".
**Prior art:** in properties-portal.md; add Live's clip view, Bitwig's inspector and Cubase's info line for clips and tracks, only where it lacks them.
**Steps:** first, a check that the app itself starts, at the end of `-Test`, `--test` and in CI (after-overnight.md says why; every session after you leans on it). Then a *Properties* section in each window's spec, then Arrangement, Beat and Session, a commit each. Several things selected show mixed values and change together. Options that move into the panel leave their old menu (properties-portal.md "Panel menu").
4. **The Notes panel in the shipped workspaces** (Stephen, 2026-12-23: it isn't in them). Some list it as a tab behind Devices (`src/ui/Workspace.cpp`, docking.md "Shipped presets"), so find out why he doesn't see it: tabs saved before it was added, or hidden behind another tab. Then make it easy to find in every shipped workspace where notes are written, Session included, and give tabs opened earlier a way to get it without losing his layout changes.

**Done:** each panel looked at in Graphite, Lava and Porcelain at 150%, in full size; every change is one undo step. **Out of scope:** Mixer and Devices (Devices waits for 14.0); new adjustments beyond the drafts.

## E. Racks, sources and takes you can select; a jam that survives a crash
**Purpose:** rack, modulation-source and take commands work only by right-click, so they have no shortcut and aren't in the palette; and a jam lost to a crash breaks pillar 8. **Pillars:** 9, 8, 2.
**Read:** racks.md, modulation.md, takes.md, session.md, recovery.md, actions.md, `src/ui/Selection.*`. **Backlog:** "Rack commands are mouse-only" (13-modulation.md); *Not named actions yet* (after-overnight.md); "knobs that take focus and typed values, and moving a device along the chain" and "A rename key" (10-daily-driver.md). From B: a jam turned off mid-take waits in memory until the take ends, so the journal should cover that wait too.
**Prior art:** how Live and Bitwig select racks, chains and modulators, and what Delete and Rename act on.
**Steps:** (1) selection and the actions; (2) the jam's events journalled as takes are (`src/engine/TakeJournal`), brought back after a crash, tested by killing it mid-jam.
**Done:** every command in those backlog items is a named action in the right focus, selection looks and behaves as elsewhere, the jam test passes. **Out of scope:** legato, follow actions, recording into cells.

## F. Modulation on Main and across tracks; chains side by side in a rack
**Purpose:** pillar 2 says any source can drive any parameter. Today a source reaches only its own track, Main has none, and a rack is one chain. **Pillars:** 2, 3.
**Read:** modulation.md and racks.md (with *Not covered*), decisions.md 2026-12-23 checkpoint entries ("A modulation source belongs to its track", "A rack is a label round devices in a row"), mixer.md, bounce.md, song-parts.md. **Backlog:** 13-modulation.md.
**Prior art to study:** Bitwig's modulators and their reach, Live's Shaper and LFO mapping across tracks, Live's rack chains with key and velocity zones.
This changes two logged decisions: write the design in the specs, log it in `decisions.md`, and check the engine can do it (Tracktion's own modifier and rack types) before building. If a clean design isn't possible without patching Tracktion, leave that step out and write down why, rather than work round it.
**Steps:** (1) sources on Main; (2) a source reaching another track, and what freeze, bounce, stems, deleting or moving a track do to it; (3) chains side by side, each with level, pan, mute and solo, latency lined up; key and loudness splits if they come cheaply.
**Done:** export matches playback, older songs open unchanged, delays between chains are compensated, all tested. **Out of scope:** note amounts and lanes as targets; device looks.

## H. The timeline's leftovers
**Purpose:** sections, markers and tempo tags work, but lag behind clips and automation points in small ways he meets in every song. **Pillars:** 5, 1.
**Backlog:** in 10-daily-driver.md, "Timeline follow-ups from 9.3" and "Polish from M9's full review", every item still open; leave the ones that are only taste. "A learn mode shows it's on" (14-look.md).
**Read:** timeline.md, arrangement.md, actions.md, settings.md. **Prior art:** in timeline.md; look up Cubase's arranger track and Live's locators for moving and jumping to several sections.
**Done:** each item built with a test where possible, or left with a reason; moving several sections is one undo step and carries automation, takes and cells as `moveSection` does. **Out of scope:** Auto grid, new note tools, the shortcut rethink.

## I. Jam, deeper
**Purpose:** the Session grid launches and records a jam; these make it something to play. **Pillars:** 5, 4.
**Read:** session.md (*Not covered*), takes.md, beat.md, recovery.md (the jam's journal from E). **Backlog:** 18-jam.md, "Later".
**Prior art to study:** Live's legato and follow actions (and what changed in 11 and 12), Bitwig's next action, how each records into a slot.
**Steps:** (1) legato; (2) recording MIDI and audio into a cell, through `Recorder`, with its length set beforehand or on stopping; (3) follow actions: next, previous, random, again, stop, after a length, with a chance. Launching from a grid controller only if it comes free with MIDI buttons.
**Done:** launches land on the beat and export matches what was heard (tested), a crash keeps a cell's recording, the options sit in Session's Properties (D). **Out of scope:** a tempo or metre per scene.

## J. Note amounts and lanes as modulation targets
**Purpose:** the last of pillar 2: any value the app has can be driven, and you can see by what. **Pillars:** 2, 9.
**Read:** modulation.md (after F), properties-portal.md ("Adjustments as layers"), note-lines.md, midi-tools.md, `src/engine/NoteLayers`, `playbackSequence`. **Backlog:** 13-modulation.md "Every amount can be driven", "Per-note settings".
**Prior art to study:** Bitwig's note effects and operators, Live 12's MIDI transformations, Vital's modulation amounts.
Notes are worked out before they play, so settle first when a driven amount is read (at each note's start is the likely answer), and what's drawn, exported and saved then. If F was left out, do what works within a track.
**Done:** a source drives velocity, humanize and the groove's amount; the panel shows it; playback and export agree; no allocation or locks on the audio thread. **Out of scope:** new sources.

**Where it stands (2026-12-24).** The design is settled and written: modulation.md "Map to…" and "Note amounts", properties-portal.md "Written and playing" and "Driven amounts". Read those, not the chat. The code: `SourceReading` (a source's level at a moment), `NoteDrives` (`NoteDrive`, `noteAmounts`, `DriveReader`, `drivenNotes (clip, reader)`, `drivenGroove`, `DrivenCopy`), `NoteLayer::drives`, `MapSpot`. Tests: `NoteDrivesTest`. Left, a commit each:
- **4. The panel.** A row gets a `MapSpot` (its second constructor is for this), a *Modulate* submenu like `showParameterMenu`'s, and the line and dot under its number (new style `arrangement/notes/portal/modulation`, *Modulated amount*; listed in theme-engine.md). The lines per source can be ordinary number rows added after the row, with an x as a `Mark`; put the drives into `NoteAdjustments::listing` so the rows are made again when one comes or goes. Connecting on a resting adjustment places it; `isNeutral` is false with a drive; `reset` and the groove's reset drop its drives (`setGrooveDrives (clip, {})`). `changeLayerOf` starts from the clip's layer, so drives survive a tweak. A Follower is greyed with its reason. The source's card lists `notesDrivenBy` (*Verse 1 · Velocity: Add*). Also `parameterRow` rows: a MapSpot each.
- **5. Written and playing** in the grid and the velocity lane (new style `arrangement/notes/written`), the setting *Written notes*. Then pass the pass that shows to `makePermanent`, `makeAllPermanent` and `commitGroove` (they take one; the panel still gives none), and in `cropToClip` read the notes again after `makeAllPermanent`.
- **6. Cells, jams, the watcher.** `keepsOwnTime` is there and cells already use it. Left: the *Sources follow* setting, clips a jam writes (`insertOnTimeline` in Session.cpp) set to *This clip*, a cell that starts part-way (legato) and one launched by Then checked against the jam's file, and the watcher that prepares playback again when a control behind a drive changes. Until it's there, turning a macro is heard only after the next start or edit.
- Then the guide, the playtest steps, the reviewer on the whole of J, 13-modulation.md and after-overnight.md. Which groove, switches, lists and controller lanes as targets stay out (modulation.md "Not covered").

## K. Device looks: drafts to react to
**Purpose:** 14.0 is Stephen's choice, and it goes faster with something to point at. **Pillars:** 1, 3, 9.
**Read:** 14-look.md (14.0, 14.1 and "Devices and panels"), devices.md "Faces", theme-engine.md, `prototypes/device-panel/`. **Prior art to study:** Live's devices, Bitwig's, Vital, FabFilter's and Arturia's plugins: what each shows first, and what it hides.
Make one page in `prototypes/device-looks/` with two or three clearly different directions, each drawn for the EQ, Compressor, Delay, Synth and a rack, in Graphite and one other theme, with modulation shown. Plain words on what each is good and bad at, a recommendation, and the few questions he needs to answer. All DRAFT.
**Done:** the page opens by double-clicking, checked on screen; 14-look.md points to it. **Out of scope:** anything in `src/`.

## L. Devices, redesigned (14.1)
**On hold: don't start until Stephen says his playtest is done.** What he finds goes into the spec first.
**Purpose:** Stephen wants devices to be pictures you work with, not a flood of dials and labels; he chose the direction on 2026-12-23. **Pillars:** 1, 3, 9.
**Read:** 14-look.md (14.0 and its *Chosen*, 14.1, "Devices and panels", "14.0, left to work out", "Porcelain takes on colour"), decisions.md "How devices look", `prototypes/device-looks/`, devices.md "Faces", theme-engine.md, racks.md and modulation.md after F, `src/ui/DevicePanel`, `src/ui/DeviceFace`.
**Prior art to study:** Vital's own layout first (K couldn't reach its manual), then what the page's research table lists.
**Steps:** (1) the spec: each control's form fits its job, what belongs together sits together, the main control largest, the order follows the sound; (2) the Synth docked, then popped out with every control, as the pattern; (3) the other devices, in batches, each rearranging when the panel is tall: the picture keeps its proportions and the knobs go under it (14-look.md "Devices rearrange when their panel is tall"); (4) Porcelain's colour, starting with modulation. The prototype is never imported by `src/`: rebuild it cleanly.
**Done:** every control reachable, automatable, mappable and modulated as before; songs open unchanged; every device looked at in Graphite, Porcelain and Lava at 150%, docked and at full height; every new visual in the Style tab. All looks DRAFT. **Out of scope:** new sounds or parameters; hosted plugins' own windows.

## G. Simplify, consistency sweep, docs check, playtest list
**Purpose:** the overdue tidy-up, so Stephen playtests something coherent. **Pillars:** 8, 1.
Follow [../process/simplify.md](../process/simplify.md) over M10 to M19 and this push: finish *Simplify* and *Never looked at on screen* in after-overnight.md, and tighten the two weak tests session A left (the devices' *More* controls, and `laneColour`). Run the reviewer's full pass (Opus) on this push's whole diff, `90f1442..HEAD`, and fix what it finds. Then make overnight-playtest.md one short list, most important first, and triage every milestone file.
**Prior art:** none needed. **Spec:** all. **Done:** nothing left in after-overnight.md but what needs Stephen, his ears or hardware; CI green on both. **Out of scope:** rebuilds (propose them), new features.

From the chat that no other file holds: checked, nothing else missing from the repo.
