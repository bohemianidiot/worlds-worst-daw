# UX backlog

Product-design findings waiting for a decision or a roadmap slot. Design checkpoints (CLAUDE.md workflow) add to it and empty it: each accepted item becomes a spec edit plus a roadmap step, then leaves this list. Tags: **bug** (code doesn't match spec), **spec gap** (spec didn't cover it), **change of mind** (spec was wrong). Size: S (part of a polish step), M (a step), L (a milestone or its own spec).

## Waiting

- **Sample browser playtest (6.1–6.3)** still pending. Its notes go here first.
- **Stock devices feel bare** (mixer.md, 2026-12-02): EQ curve with draggable bands and analyser, compressor GR meter and transfer curve, limiter meters, plain names, compressor defaults that don't pump, named presets. *Spec gap, L.* Roadmap 10.1–10.3, shaped by the device-panel prototype.
- **Device panel redesign.** Direction in decisions.md (faces, tiles, signal flow); try `prototypes/device-panel/index.html` and react. *Change of mind, L.* Roadmap 10.1.
- **Theme engine presets and settings (DRAFT).** Built (11.4–11.8); first look on 2026-12-04 found every screen half on the engine. Being fixed by cause in 11.10–11.17 ([theme-adoption.md](systems/theme-adoption.md)); presets retuned on real content in 11.16. *Change of mind, L.*
- **Adobe-level workspaces** (Stephen, 2026-12-04): panels that collapse, drag, snap, group as tabs and float, saved as workspaces (After Effects, Illustrator); Mixer and Beat as panels, not only tabs. Roadmap 11.3, on 11.13's `Panel` and `Workspace` tree. *Spec gap, L.*
- **A clip's or a track's own colour** (theme-engine playtest 2026-12-03): right-click a clip → Colour…, using the theme engine's colour picker. It's song data (stored on the clip / track), so it belongs with clip editing, not the theme. *Spec gap, M.*
- **A pixel font for pixel looks** (same playtest): pixel effects no longer touch text, so a pixel look's type should be a pixel font. Press Start 2P is now one of the Google font chips (third playtest); whether the Pixel look picks it for headings is *Stephen's call, S.*
- **More decals, and decals beyond corners** (third playtest): eight corner kinds plus any SVG path in a theme file. Edge marks (ticks along a side), labels and a shipped decal library are later. *Spec gap, M.*
- **Everything on screen is open** (fourth playtest): Stephen wants styling not limited to the sliders anyone thought of: hide any element, bind any visual property to a live signal (level, MIDI, macro, beat), place visualizers as elements. Direction in theme-engine.md "Where this goes"; the element registry goes into 11.4, the rest wants roadmap steps after M10 (hiding and reducing: M; signal bindings: L; placeable visualizers: M, with 11.3). Also a proposed pitch edit for Stephen: pillar 1's "One dark theme and one light theme" is out of date, and pillar 9 could add "every element on screen can be restyled, hidden or bound to a signal, as data". *Stephen's call, L.*
- **A Calm preset** (same): readable, low-distraction, cheap to draw: Atkinson Hyperlegible, high contrast, Detail Bare, no motion or effects. DRAFT taste. *Spec gap, S.*
- **Theme the menus later?** (third playtest): menus are plain on purpose; if a theme ever needs its own menu look, it gets a `menu` material with a readability check, not the card's. *Stephen's call, S.*
- **Pillar 1 wording** says "flat" and "one dark theme and one light theme"; the theme engine goes further. Proposed edit: "Sleek, modern UI. Vector and crisp at any scale, with a theme engine from flat to glass to pixel art; Graphite (dark and light) is the default." *Stephen's call, S.*
- **Pillar 9 is still DRAFT** (pitch.md, since 2026-11-21). Confirm or edit it at a playtest. *Stephen's call, S.*
- **Stems with sends** (export.md, 7.7): what a send feeds a bus (a reverb return) isn't in any stem, because Tracktion renders a send only with its source track's own output. Needs the source's direct output silenced for that one render (a render-only route). *Spec gap, M.*
- **MIDI mappings are per song.** A global controller map (KeyLab knobs mean the same thing in every song) fits pillar 9 better. *Spec gap, M.* Decide with 11.2.

## From Checkpoint 1's director pass (2026-12-03)

Scheduled: track kinds (7.1), session state and the Beat loop (7.2), one refresh model (7.6), solo / plugin roles / undo (9.0), CLAP (14.5). Smaller ones for the next simplify session:
- Mixer strips and sidechain cards walk the routing graph 30 times a second each (`busesFor`, `sidechainSources`); cache them per song change. *Bug-ish, S.*
- Integrated loudness is advanced by the Mixer view's timer, so engine state depends on a view. *Spec gap, S.*
- The Sampler card's file filter is a hand-written list instead of the Sampler's own (`DevicePanel.cpp`). *Bug, S.*
- App preferences are 20 getters on `AppPropertyStorage` in `AudioEngine.h`, UI ones mixed in. *Clean-up, S.*
- Drops only know sounds; presets (10.3), MIDI files (8.3) and devices will need typed payloads. *Design note for those steps.*
- From 7.6: the transport bar's VBlank readout and the routing window's 10 Hz poll aren't on SongWatcher yet. *Clean-up, S.*
- Racks (10.5) should be designed to hold beat rows, so per-row effects (19.2) don't need a second design.
