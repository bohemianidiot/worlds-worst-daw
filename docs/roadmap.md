# Roadmap

Baby steps. Each **step** is one system or slice, small enough to build, open and test in one sitting, then commit. Each **milestone** ends with something you can make music with, and has its own file: its goal, what it needs and feeds, its steps, the backlog slotted into it and its open questions. This page is the map; the files are the detail. The list is a plan, not a contract: [triage](process/triage.md) and [checkpoints](process/checkpoint.md) reorder it, and big changes are logged in `decisions.md`.

`[F]` marks a step that needs the strongest model (Opus): a high-stakes architecture call or tricky real-time code. Stephen doesn't use Fable.

## Ordering logic
1. **Build what everything else depends on first**, so nothing gets built twice: engine plumbing, then the device framework, then shared layers before their users (named actions before shortcuts and add-ons; modulation before the device look and the deep devices).
2. **Finish what a song needs before adding new kinds of sound** (export, notes, automation, the timeline).
3. **Breadth before depth** (decisions.md 2026-12-14): every kind of thing we plan (each device category, each system) gets a plain working version early, so new features are built and tested against all of them; the excellent version comes later in its own milestone.
4. **Fix what loses work, or annoys every session, before adding structure.** From 2026-12-26 this comes first: the app has every kind of feature it planned, and half of it unused.
5. **A design checkpoint after every second milestone** ([process/checkpoint.md](process/checkpoint.md)), which also re-plans this page.
6. **Use before more** (DRAFT, 2026-12-26): no new system after the away week until the playtest gate (22.6) is done.

## Milestones
| # | Milestone | Status | In one line |
|---|---|---|---|
| 0–8 | [Built](roadmap/done.md) | done | Build, sound, recording, plugins, mixer, beats, browser, finishing a song, notes; plus the theme engine, docking and the floor (old 11.x) |
| 9 | [Automate](roadmap/09-automate.md) | built, to playtest | Automation, the timeline and the MIDI editor's tools (built, simplified in 9.R); adjustments as layers (9.17) built 2026-12-22; 9.18 (one loop) built 2026-12-23; next: the Mac playtest |
| 10 | [Daily driver](roadmap/10-daily-driver.md) | built 2026-12-23, to playtest | Polish sweep, shortcut editor, plugin check, update check |
| | **Checkpoint 3** | held 2026-12-23, together | Reviews 9–10; extra agenda: tools worth borrowing from Premiere, Illustrator, Blender; where the shortcut-language rethink goes (10-daily-driver.md, For 10.3) |
| 11 | [Every piece in play](roadmap/11-every-piece.md) | built 2026-12-23, to playtest | Presets; a simple synth, keys, drum kits, effects in every category, MIDI effects |
| 12 | [Track like Pro Tools](roadmap/12-tracking.md) | built 2026-12-23, to playtest | Punch, takes, comping, organising tracks, monitoring, freeze |
| | **Checkpoint 4** | held 2026-12-23, together | Reviews 11–12 |
| 13 | [Modulation and racks](roadmap/13-modulation.md) | built 2026-12-23, to playtest | LFOs, envelopes, macros, racks, note expressions |
| 14 | [The look](roadmap/14-look.md) | graphics (14.4) and devices (14.1, 14.2) built 2026-12-29, to playtest; left: icons, the two synths' own windows | Device panels and kit, icons, headers, the Graphics revisit |
| | **Checkpoint 5** | held 2026-12-23, together | Reviews 13–14 |
| 15 | [Time and pitch](roadmap/15-time-and-pitch.md) | built 2026-12-23, to playtest | Warping, clip tempo and transpose, live input transpose |
| 16 | [Effects, deep](roadmap/16-effects.md) | built 2026-12-23, to playtest; CLAP waits for Stephen | Our delay, reverb, saturator, chorus, vocoder; CLAP |
| | **Checkpoint 6** | held 2026-12-23, together | Reviews 15–16 |
| 17 | [Beat II](roadmap/17-beat-2.md) | built 2026-12-23, to playtest | Any pattern length and metre, choke, per-row effects, slicing |
| 18 | [Jam](roadmap/18-jam.md) | built 2026-12-23, to playtest | Clip-launch grid, recording a jam |
| | **Checkpoint 7** | held 2026-12-23, together | Reviews 17–18 |
| 19 | [Instruments, deep](roadmap/19-instruments.md) | 19.1-19.3 built 2026-12-23, to playtest; 19.4 waits for samples | The deep synth, piano and strings, fleshed-out presets |
| 22 | [First song](roadmap/22-first-song.md) | 22.2 to 22.5 built 2026-12-29; **next: the playtest gate (22.6)** | Songs safe on two computers, tools, copying that takes everything, the windows, workspaces; then the playtest gate |
| 23 | [Version 1](roadmap/23-version-1.md) | planned: **the finish line** | What the first song showed, the first ten minutes, an app you can install |
| | **Checkpoint 8** | after 23 | What's next, from what two people used |
| 20 | [Extend with code](roadmap/20-extend.md) | parked until after version 1 | Device format and add-ons, one language |
| 21 | [Collaborate](roadmap/21-collaborate.md) | parked until after version 1 | Sharing a song, freeze cache, change notes |
| — | [Parking lot](roadmap/parking-lot.md) | | Unscheduled until needed |

## The finish line (checkpoint of 2026-12-26, DRAFT: Stephen's to reorder)
**What stands between today's app and "they reach for it instead of Pro Tools, Live or FL"?** Not missing kinds of feature. Three things, in this order:
1. **Nobody has used it.** Everything from M10 to M19 waits for its playtest, recording on the Scarlett first.
2. **Everyday basics are missing**, the kind you only notice mid-song: a song edited on two computers can lose work, automation stays behind when you copy, no *Duplicate track*, no devices on the mixer's strips, windows too cramped for a laptop-sized screen.
3. **It can't be installed.** The friend has no way to open it.

| When | What | Whose |
|---|---|---|
| **Done 2026-12-29** | [The away week](handoffs/away-week.md): graphics, tools, devices, and most of [22](roadmap/22-first-song.md); on the branch `away-week` | Claude |
| **Now** | The playtest gate, 22.6, with [its list](handoffs/away-week-playtest.md): recording and saving, the Mac, then the rest | Stephen, with a session to fix what he finds |
| **Then** | His first whole song; 22.7 to 22.9 as he misses them | Stephen |
| **Finish line** | [23 Version 1](roadmap/23-version-1.md) | both |

**Parked or cut, and why:**
- **M20 and M21** until after version 1. A scripting language fixes the song's shape before anyone has used it; sharing waits for someone to share with. One part of 21 moves up: a song that is safe on two computers (22.1).
- **14.5** (binding looks to live signals, visualisers as elements), more decals, a pixel font: parked. Fun, but no song needs them.
- **The Session grid's parked settings and *Later* list, "which groove" as a target, the vector pen:** wait until those parts have been played.
- **CLAP (16.5), sampled piano (19.4), VCAs:** wait for Stephen, and block nothing.
- **Not planned:** an AI assistant, a loop generator, tuned-for-you mastering. FL and Waveform now ship assistants; none of our pillars asks for one.

**Where the new ideas went:** [22](roadmap/22-first-song.md) and [23](roadmap/23-version-1.md) "After version 1"; device A/B in [14](roadmap/14-look.md); the rest in the [parking lot](roadmap/parking-lot.md).

**Rebuilds proposed by the simplify session (2026-12-24), given to the away week's session 4:**
- **The Notes panel's code in parts.** *Built 2026-12-27 (away week, session 4):* `NotesView.cpp` and `NotesViewTools`, `Mouse`, `Paint`, `Lanes`, `Edits`; the tool row in `NotesToolStrip.h`.
- **The arrangement's the same.** *Built 2026-12-27:* `ArrangementView.cpp` and `ArrangementViewHeaders`, `Paint`, `Mouse`, `Takes`, `Drops`, `Actions`.
- **The screenshot mode out of `Main.cpp`.** *Built 2026-12-27:* `src/Snapshot.cpp`, with what both share in `src/AppSession.h`.
- Not proposed: the engine. Its parts are small, and what this session fixed there were single faults, not piled-up patches.

New notes with no home yet: [inbox.md](inbox.md).

## Renumbering (2026-12-14)
Milestones 10–21 were re-planned (decisions.md 2026-12-14 "Roadmap re-planned"). Steps already built keep their numbers in [done.md](roadmap/done.md). Old numbers of open steps, for reading older decisions and specs:

| Old | New | | Old | New |
|---|---|---|---|---|
| 10.0 | 10.1 | | 14.1–14.5 | 16.1–16.5 |
| 10.1, 10.2 | 14.1, 14.2 | | 15.1, 15.3 | 13.1, 13.4 |
| 10.3 | 11.1 | | 15.2 + 10.5 | 13.2 |
| 10.4 | 11.4 | | 16.1–16.3 | 19.1–19.3 |
| 11.2 | 10.3 | | 17.1–17.3 | 20.1–20.3 |
| 11.9 | parking lot | | 18.1–18.3 | 15.1, 15.2, 15.4 |
| 12.1–12.3 | 20.4–20.6 | | 19.1–19.3 | 17.1–17.3 |
| 13.1–13.4 | 12.1, 12.2, 12.3, 12.6 | | 19.4 | 11.4 |
| Graphics revisit | 14.4 | | 20.1, 20.2 | 18.1, 18.2 |
| 9.4's expressions, rules | 13.3, 20.7 | | 21.x | 21.x |
