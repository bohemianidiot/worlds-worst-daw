# Roadmap archive: what's built

Finished milestones and steps, kept word for word as they were planned so old references (`roadmap 7.3`, `11.19`) still resolve. Nothing here is live: open work is in [the roadmap](../roadmap.md). Old numbers that moved are mapped in the roadmap's "Renumbering" table. Mentions of `ux-backlog.md` below point to the file that became [inbox.md](../inbox.md) and the milestone files' Backlog sections on 2026-12-14.

## Milestone 0 — It builds

- [x] 0.1 Toolchain: Visual Studio 2022 C++ workload, CMake, Ninja; JUCE + Tracktion Engine as pinned submodules.
- [x] 0.2 Empty JUCE window that opens and closes cleanly. One-command build script.
- [x] 0.3 Test target that runs from the command line.

## Milestone 1 — Make a sound

- [x] 1.1 Audio device setup ([spec](../systems/audio-engine.md)): pick ASIO/WASAPI device, sample rate, buffer size; latency readout. Settings persist.
- [x] 1.2 Transport + metronome ([spec](../systems/audio-engine.md)): play/stop, BPM, click you can hear through the Scarlett.
- [x] 1.3 Theme tokens v0 ([spec](../systems/theme.md)): token structure, shipped DRAFT Graphite theme and bundled fonts, applied to everything drawn so far. `[F]` for the token structure.
- [x] 1.4 User themes and Appearance ([spec](../systems/theme.md)): editable theme files with live reload, Settings window with theme, UI scale and font.
- [x] 1.5 Arrangement view v0 ([spec](../systems/arrangement.md)): track list, timeline ruler, playhead.

## Milestone 2 — Record a take

- [x] 2.1 Audio track ([spec](../systems/arrangement.md)): arm, input select, input monitoring, record a clip, play it back.
- [x] 2.2 Save / load a project folder ([spec](../systems/arrangement.md)): human-readable file, `assets/`. Round-trip test.
- [x] 2.3 Clip basics ([spec](../systems/arrangement.md)): move, trim, delete, zoom/scroll.
- [x] 2.4 MIDI input ([spec](../systems/arrangement.md)): pick a controller (KeyLab 61 MkII as the test device), MIDI track, record notes.

## Milestone 3 — Play a plugin

- [x] 3.1 Device framework ([spec](../systems/devices.md)): parameter API, device chain on a track, generic parameter panel. Designed for modulation and MIDI learn. `[F]`
- [x] 3.2 Plugin scanner: VST3 (CLAP moved to 14.5), runs out of process or survives crashing plugins, remembers bad ones.
- [x] 3.3 Host a plugin in the chain (Vital first). Its parameters appear in the same API. Open its editor; play it from the KeyLab.
- [x] 3.4 First stock device: Gain/Utility. It proves the framework end to end.
- [x] 3.5 MIDI learn: map a KeyLab knob to any parameter. The mapping is user-editable data.

## Milestone 4 — Mix it

- [x] 4.1 Mixer view ([spec](../systems/mixer.md)): faders, pan, mute/solo, peak meters.
- [x] 4.2 Plugin delay compensation. `[F]`
- [x] 4.3 Stock EQ, then compressor, then limiter.
- [x] 4.4 Buses and sends (pre/post), color-coded.
- [x] 4.5 Sidechain as routing; routing matrix view.
- [x] 4.6 RMS + LUFS metering on the main bus.

## Milestone 5 — Make a beat

- [x] 5.1 Stock sampler ([spec](../systems/beat.md)): one-shot + pitched playback, ADSR, velocity.
- [x] 5.2 Step sequencer v0 ([spec](../systems/beat.md)): rows = sampler instances, 16 steps, in time.
- [x] 5.3 Drag-and-drop samples with name + waveform; per-step velocity, pitch, probability; swing ([spec](../systems/beat.md)).
- [x] 5.4 Patterns as clips on the arrangement ([spec](../systems/beat.md)).

## Milestone 6 — Find sounds

- [x] 6.1 Browser panel ([spec](../systems/browser.md)): shows itself for sample work; your sample folders (panel and Settings), folder tree, preview through the main output.
- [x] 6.2 Search across every place ([spec](../systems/browser.md)).
- [x] 6.3 Drag sounds onto beat rows, Samplers and the arrangement ([spec](../systems/browser.md)).

Playtest of 6.1–6.3 still pending; its notes go in [`ux-backlog.md`](../inbox.md).

## Checkpoint 1 — Design review of Milestones 3–6 (done 2026-12-03)

The director found the features on course and the layers under them patched one case at a time, so Milestone 7 starts with two foundation steps (decisions.md). The device panel redesign gets a prototype to try (`prototypes/device-panel/`) before M10 specs it.

## Milestone 7 — Finish a song

- [x] 7.1 Track kinds: every track stores audio / MIDI / beat / bus. Empty MIDI tracks; pick or swap a track's instrument at any time ([spec](../systems/arrangement.md)).
- [x] 7.2 Session state: selection and view state owned by the open song's session, not the views; the Beat view's loop never written to the song ([spec](../systems/arrangement.md)).
- [x] 7.3 Clip editing II: multi-select, split, duplicate, copy/paste, clip gain ([spec](../systems/editing.md)).
- [x] 7.4 Fades and crossfades with handles on the clip ([spec](../systems/editing.md)).
- [x] 7.5 Grid and snap: snap value, triplets, off, follows zoom ([spec](../systems/editing.md)).
- [x] 7.6 Any view in its own window (the Beat view first; one mechanism for every view), and one refresh model for every view ([spec](../systems/windows.md)).
- [x] 7.7 Export the song or loop range to WAV, and stems per track or bus. Autosave and crash recovery ([spec](../systems/export.md)).

After M7: a simplify session (CLAUDE.md workflow 6) and the first `docs/line-count.md` entry since it started.

## Milestone 8 — Write notes

- [x] 8.0 Playtest polish (Stephen, 2026-12-09, [ux-backlog.md](../inbox.md)): **one armed track at a time**: clicking a track arms it and disarms the others, and a modifier-click (Ctrl, DRAFT) or right-click ▸ Arm adds to the set, so multitrack recording still works; **Home goes to 0** (a named action with a default shortcut, MIDI-mappable once 11.2 lands). Spec edits first: arrangement.md (arming), audio-engine.md (transport).
- [x] 8.1 Piano roll: draw, move, resize and delete notes; velocity lane.
- [x] 8.2 Quantize (notes and input), scale highlighting, ghost notes from other clips.
- [x] 8.3 Open beat rows and Samplers in the piano roll; MIDI file import and export.

## Checkpoint 2 — Design review of Milestones 7–8 (done 2026-12-10)

The director found beats kept as a second note model and clips with two length models, and no simplify session since the project began (decisions.md "Checkpoint 2"). Milestone 9 starts by simplifying, then settles the clip model and beats-as-MIDI before automation builds on them. Row order and direction are shown as a prototype to try (`prototypes/beats-as-midi/`).


## Milestone 9 — Automate (steps built so far; the rest is live in [09-automate.md](09-automate.md))

- [x] 9.S Simplify session (CLAUDE.md workflow 6; owed since M7, `src/` is 30.8k lines): deletions, merges and clarifications only, checked against the specs; the largest files first (Theme.cpp, AppearancePage.cpp, Workspace.cpp, Main.cpp). Leave the beat-pattern code (`Beat`, `PatternNotes`, pattern parts of `MidiFiles`) alone: 9.0b replaces it. Line count logged after.
- [x] 9.0 Polish before automation (built and playtested 2026-12-11 with 9.0a/9.0b; notes in ux-backlog "Stephen's playtest of 9.0, 9.0a and 9.0b") (Checkpoint 1): solo works out who's audible itself (so solo-safe can use isolate later); each plugin stores its role (your device / mixer / hidden) instead of the device list guessing; undo restores what a parameter plays at the parameter layer, not by re-reading afterwards; the window opens maximised as decided (it doesn't: a bug), then reopens at its last size and place, and the audit shoots at full-screen sizes (ux-backlog "The app opens in a small window"). Playtest bugs (Checkpoint 2, ux-backlog "Stephen's notes browsing the themes"): content inside rounded shapes clipped or inset by its corners (track colour bars, headers, tab strips); menus opaque on every look; Graphite's white glow on mixer strip controls; the grid menu on right-click in the ruler and lanes and in the Notes panel. Panel tabs read as tabs (a `tab` Style element: the selected tab joins its panel, the others sit back; the focus line stays, DRAFT). `[F]`
- [x] 9.0a The clip model (spec: `docs/systems/clips.md`, DRAFT 2026-12-11, built overnight with 9.0b; its Steps section; taste items at its end; ux-backlog "Making and shaping clips"): every clip has an extent, a content start and length, and a loop on or off, for audio, MIDI and beat clips alike; extending a clip either shows more of its content or loops it, and the Notes panel shows which; make an empty clip on any MIDI or beat lane (double-click empty lane space for a one-bar clip, drag to draw a longer one, right-click ▸ New clip). What the Notes panel edits becomes the session's own state (set by double-click or Edit), not read from the selection. Prior art: Live's clip start/end and loop brace, Cubase's parts and Key Editor, FL's patterns, Bitwig, Pro Tools' MIDI regions.
- [x] 9.0b Beats are MIDI (spec: `docs/systems/beat.md` "Beats as MIDI (9.0b)", DRAFT 2026-12-11, after 9.0a; decided, decisions.md 2026-12-10 "Beats are MIDI"; ux-backlog "Beat rows: order and notes"): a beat is a MIDI clip whose notes are its rows; rows run as in the piano roll, lowest (36, C2) at the bottom, + Row adds at the top with the next note up; a row's place is its note, so dragging a row renumbers the notes and its sample and steps go with it (decisions.md 2026-12-10 "Beat rows run like the piano roll"); a row's note shows from a right-click; per-step Pitch and Chance become per-note values; a MIDI file dropped on a beat track fills rows by note; pads and keys play rows by note; old songs migrate on open. The spec decides whether the beat track stays a kind or becomes a MIDI track with a sequencer device. A rebuild of the Beat system's storage. Study FL's channel rack, Live's Drum Rack, Cubase's drum maps, Logic's Step Sequencer, Bitwig.
- [x] 9.0d Workspace tabs in the `tab` style (docking.md "Workspace tabs"; ux-backlog "Stephen's notes on the 9.0 build"): the Arrange / Essentials / Mixing tabs read like panel tabs. Small; can ride along with 9.0a/9.0b's build.
- [x] 9.0c Named actions (moved from 11.1, decisions.md 2026-12-10 "Named actions before automation"): every command is a named action with a command palette to search and run it; commands go to the focused panel by focus-scoped handlers, not checks of its name. Includes Go to start (Home) and a right-click on Stop to choose where it leaves the playhead. `[F]` Spec: [actions.md](../systems/actions.md) (DRAFT, 4 taste items).
- [x] 9.1 Automation lanes ([spec](../systems/automation.md), DRAFT 2026-12-13, 6 taste items): volume, pan and any device or plugin parameter; draw and edit points. One lane design that MIDI controller lanes (pitch bend, mod wheel, CC) and note expressions also use, specced with it. `[F]`
- [x] 9.2 Record automation from knobs and the MIDI controller (write, touch, latch). Spec: [automation.md](../systems/automation.md).
- [x] 9.3 The timeline: markers and song sections; tempo and time-signature changes; the loop saved with the song (built and playtested 2026-12-15). Spec: [timeline.md](../systems/timeline.md).

## Old Milestone 11 — Make it yours (theme engine, theme adoption, the floor, docking; built 2026-12-03 to 2026-12-10)

Two systems, two build sessions: the theme engine (11.4–11.8; prototype in `prototypes/theme-engine/`) is **built now, right after Milestone 7** (Stephen's call, 2026-12-03), ahead of Milestones 8–10; actions, shortcuts and workspaces (11.1–11.3) stay here. 10.1 then builds its device panels on theme materials directly.

- 11.1 Moved to 9.0c (Checkpoint 2): named actions and the command palette come before automation.
- [x] 11.3 Dockable panels and saved workspaces (Beatmaking, Tracking, Mixing, Mastering). `[F]` Pulled forward: built right after 11.17 and the floor (11.18–11.20). Direction (Stephen, 2026-12-04): Adobe-level (After Effects, Illustrator): every panel collapsible, draggable, snappable, groupable as tabs or floating; Mixer and Beat become panels, not only tabs. Builds on 11.13's `Panel` and `Workspace` tree ([theme-adoption.md](../systems/theme-adoption.md)). The spec also covers (ux-backlog.md, 2026-12-09): view tabs as saved layouts switched with Ctrl+1–9 (DRAFT), and pop-ups (Settings first) as floating panels inside the app that pop out to an OS window only when asked. Spec: [docking.md](../systems/docking.md) (approved 2026-12-10), built as five commits on Opus (Stephen 2026-12-10), not Fable:
  - [x] 11.3a The editable layout tree and workspace files; dividers, collapse, Show / Close panel; Arrangement, Mixer and Beat as one tab group.
  - [x] 11.3b Drag and dock: drop zones, tab groups, refused drops, maximise.
  - [x] 11.3c Floating panels with snapping, and frameless pop-out windows (replaces windows.md's *Open in window*); off-screen recovery.
  - [x] 11.3d Workspace tabs and layout presets: the bar, Ctrl+1–9, changes kept automatically, presets opened as new tabs, the six shipped presets (DRAFT).
  - [x] 11.3e Settings and Routing as floating panels; glass on floats blurs the panels behind, within the frame budget.
- [x] 11.4 Theme engine core ([spec](../systems/theme-engine.md)): theme format 2 (materials, zones, adjust, stock looks as data), one material painter, a theme per zone; Graphite unchanged. `[F]`
- [x] 11.5 Backgrounds, depth and light ([spec](../systems/theme-engine.md)): gradient, light-field and moving backgrounds; drop, soft and bevel depth, glow, reflection, grain; render caches; frame-time readout.
- [x] 11.6 Glass and post effects ([spec](../systems/theme-engine.md)): frosted glass over the background; pixels, dither, scanlines, bloom and tint per zone.
- [x] 11.7 Appearance page and style editor ([spec](../systems/theme-engine.md)): presets gallery, meta-parameters, track colours, right-click styling by tier (everything, panel, kind), rendering cost, readability guard; edits are a draft until Save / Save as.
- [x] 11.8 DRAFT preset themes ([spec](../systems/theme-engine.md)): Graphite light, Orbit, Porcelain/Smoke, Lava, Signal, Console 70, Terminal; cable tokens.

Theme adoption ([spec](../systems/theme-adoption.md)), built now, before Milestone 8: Stephen's first look at 11.4–11.8 found every screen half on the engine ([diagnosis](../theme-diagnosis.md)).

- [x] 11.10 The audit: demo song, every preset × screen at the display's scaling, side by side with the prototype.
- [x] 11.11 Text through one helper (font slots, case, tracking everywhere).
- [x] 11.12 Surfaces through materials and parts (headers, ruler, selection, scrollbars, faders).
- [x] 11.13 Panels and layout: content insets from materials, FlexBox/Grid with measured sizes, the default workspace tree, Settings on the same rules. `[F]` Left for 11.16: the Settings rows' label column and hint spacing (the Audio section is JUCE's device selector); other views still lay out by rectangles, FlexBox only where widths are measured (transport).
- [x] 11.14 Painter parity with the prototype (edge light, pixel ring, thumbs, concentric content).
- [x] 11.15 Data and words: plain colour names, zone track colours on marks, one screen-space background, empty states.
- [x] 11.16 Presets retuned on the demo song at 150%. Every preset's track marks follow track colour (Graphite keeps its audio/MIDI colours); track-coloured clips are translucent over the lane (Orbit's were flattened onto white); Porcelain's selection is soft; mixer strips line up whatever their sends; Settings rows share one label column and one gap.
- [x] 11.17 Frame cost measured and fixed where over budget. Closed on the budget as the spec wrote it, a frame during playback (every preset but Lava meets it; Lava is 9–10.6 ms against 8, left for the Graphics revisit); a whole-window repaint only has to fit one frame at 60 Hz (decisions.md 2026-12-09). Deeper graphics work waits for the Graphics revisit.

The floor, before 11.3 (Stephen's audit decisions, 2026-12-08, decisions.md "The floor before docking"): the things that lose work come before any more structure. Numbered here so links hold; they aren't customisation.

- [x] 11.18 Mac foundation: the app builds and runs on macOS (guard the `dwmapi` link and `<windows.h>` include, a cross-platform build and launch path beside `build.ps1`/`Launch.cmd`); CI that builds and tests Windows and macOS on every push; decide AU hosting and record it in decisions.md (done: VST3 + AU). CI green on both OSes; the Mac playtest is Stephen's. `[F]`
- [x] 11.19 Crash-safe multitrack recorder ([spec](../systems/recovery.md); the kill is simulated on disk, the real kill is Stephen's playtest): takes are durable on disk while recording; autosave keeps running while recording; at launch, takes no clip refers to are found and offered back as clips; a test kills the app mid-take on several tracks and checks every take is recovered and plays. Audio-thread changes called out. `[F]`
- [x] 11.20 Portability proof ([spec](../systems/portability.md); the Mac playtest is Stephen's, deferred 2026-12-09 until he is ready): a test song (audio, samples, a plugin, automation) saved on one OS opens identically on the other, in CI, both directions; no machine-specific paths in the song file; plugins identified so the same plugin is found at its Mac or Windows location.

Then, still before Milestone 8 (Stephen, 2026-12-04, decisions.md "Docking panels and longer beats come next"): **11.3** (dockable panels and workspaces; needs its spec first, `[F]`), pulled forward from Milestone 11 because every panel built after it must fit it. 19.1 (beat patterns of any length and metre) stays in Beat II unless 16 steps start blocking real beats.
