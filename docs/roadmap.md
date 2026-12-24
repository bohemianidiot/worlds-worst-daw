# Roadmap

Baby steps. Each **step** is one system or slice, small enough to build, open and test in one sitting, then commit. Each **milestone** ends with something you can make music with, and has its own file: its goal, what it needs and feeds, its steps, the backlog slotted into it and its open questions. This page is the map; the files are the detail. The list is a plan, not a contract: [triage](process/triage.md) and [checkpoints](process/checkpoint.md) reorder it, and big changes are logged in `decisions.md`.

`[F]` marks a step that needs the strongest model (Opus): a high-stakes architecture call or tricky real-time code. Stephen doesn't use Fable.

## Ordering logic
1. **Build what everything else depends on first**, so nothing gets built twice: engine plumbing, then the device framework, then shared layers before their users (named actions before shortcuts and add-ons; modulation before the device look and the deep devices).
2. **Finish what a song needs before adding new kinds of sound** (export, notes, automation, the timeline).
3. **Breadth before depth** (decisions.md 2026-12-14): every kind of thing we plan (each device category, each system) gets a plain working version early, so new features are built and tested against all of them; the excellent version comes later in its own milestone.
4. **Fix what loses work, or annoys every session, before adding structure.**
5. **A design checkpoint after every second milestone** ([process/checkpoint.md](process/checkpoint.md)), which also re-plans this page.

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
| 14 | [The look](roadmap/14-look.md) | **in progress**: 14.2 and parts of 14.3, 14.4, 14.6 built 2026-12-23; 14.0 is a talk with Stephen | Device panels and kit, icons, headers, the Graphics revisit |
| | **Checkpoint 5** | held 2026-12-23, together | Reviews 13–14 |
| 15 | [Time and pitch](roadmap/15-time-and-pitch.md) | built 2026-12-23, to playtest | Warping, clip tempo and transpose, live input transpose |
| 16 | [Effects, deep](roadmap/16-effects.md) | built 2026-12-23, to playtest; CLAP waits for Stephen | Our delay, reverb, saturator, chorus, vocoder; CLAP |
| | **Checkpoint 6** | held 2026-12-23, together | Reviews 15–16 |
| 17 | [Beat II](roadmap/17-beat-2.md) | built 2026-12-23, to playtest | Any pattern length and metre, choke, per-row effects, slicing |
| 18 | [Jam](roadmap/18-jam.md) | built 2026-12-23, to playtest | Clip-launch grid, recording a jam |
| | **Checkpoint 7** | held 2026-12-23, together | Reviews 17–18 |
| 19 | [Instruments, deep](roadmap/19-instruments.md) | 19.1-19.3 built 2026-12-23, to playtest; 19.4 waits for samples | The deep synth, piano and strings, fleshed-out presets |
| 20 | [Extend with code](roadmap/20-extend.md) | planned | Device format and add-ons, one language |
| | **Checkpoint 8** | | Reviews 19–20 |
| 21 | [Collaborate](roadmap/21-collaborate.md) | planned | Sharing a song, freeze cache, change notes |
| — | [Parking lot](roadmap/parking-lot.md) | | Unscheduled until needed |

## Next, proposed by checkpoints 3 to 7 (2026-12-23, DRAFT: Stephen's to reorder)
**Changed the same day by Stephen:** items 2 to 7 go ahead before the playtest, one session each, except what needs him ([handoffs/push-2.md](handoffs/push-2.md)). M20 and M21 stay last: a way to write devices would fix the song's shape before anyone has used it.
1. Playtest, recording and saving first, on a copy of a song ([the list](handoffs/overnight-playtest.md)); fix what it finds; then the Mac.
2. A simplify session and docs check, then merge to `main` once recording, saving and the Mac hold up.
3. *(built 2026-12-23)* Settings as data: each setting declared once, with its group and where it's saved, so the page, its search and the defaults come from that; then triage the settings candidates (10-daily-driver.md).
4. 14.0, the talk about how devices look, then 14.1, with Wavetable's links dragged like any other source.
5. Properties for the Arrangement, Beat and Session panels (Notes and Audio have it).
6. Racks, modulation sources and takes that can be selected, so their commands become named actions; a jam that survives a crash.
7. The rest of pillar 2: sources on Main and across tracks, then note amounts and lanes; parallel chains in a rack.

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
