# UX backlog

Product-design findings waiting for a decision or a roadmap slot. Design checkpoints (CLAUDE.md workflow) add to it and empty it: each accepted item becomes a spec edit plus a roadmap step, then leaves this list. Tags: **bug** (code doesn't match spec), **spec gap** (spec didn't cover it), **change of mind** (spec was wrong). Size: S (part of a polish step), M (a step), L (a milestone or its own spec).

## Waiting

- **Making and shaping clips** (Stephen, 2026-12-10, after the piano roll was built). There's no way to add an empty MIDI clip to a track: only recording makes one (beat tracks get an empty pattern clip of their own). He wants to add one to any MIDI or beat lane, whether or not it has an input: double-click empty lane space for a one-bar clip (Live, his own habit), or click-hold-drag, or right-click ▸ add a clip. Audio lanes don't get this. Bigger than that, and its own research point: a clip's **real length vs its clip length**, how they relate, **extending a clip to make a longer phrase vs extending it to loop** what's there, and how the Notes panel shows each (Live's clip start/end vs loop brace, FL's pattern length, Bitwig's and Cubase's parts and loops, Pro Tools' MIDI regions). *Spec gap, M (a spec of its own).* Roadmap 9.0a. Prior art to study: Live's clip view, **Cubase's Key Editor and parts** (Stephen: "a widely respected titan"), FL's patterns and channel rack, Bitwig, Pro Tools, plus what users of each praise and complain about.
- **The MIDI editor's tools, researched in depth** (Stephen, 8.x playtest, 2026-12-10): the piano roll is more than the grid and the notes: every DAW's MIDI editor has a set of note-editing functions (quantize with swing and groove templates, humanize, legato and length tools, transpose and scale tools, chance and velocity tools, loop settings), and they need a proper deep dive, leader by leader (Cubase's Key Editor and Logical Editor, Live's clip view and MIDI Transformations, FL's piano roll tools, Logic, Bitwig's operators, Pro Tools' Event Operations), not just the core this milestone built. *Spec gap, L.* Roadmap 9.0a.
- **Per-note settings** (same playtest): a selected note should carry more than pitch, length and velocity: its own envelope-like settings (attack, release, decay; what Bitwig and Cubase call note expressions, and MPE), release velocity, chance, plus rules you can save as presets and apply (Cubase's Logical Editor presets, FL's tools). Shown for the selected note(s) in the panel. *Spec gap, L.* Roadmap 9.0a; notes.md lists them under Not covered until then.
- **A tool bar in the Notes panel** (same playtest): like Premiere's timeline tools, a small bar in the panel to switch between select and draw modes and extra tools (trim ends, loop, fade, smart crop, split). Changes the "one smart tool" draft; the arrangement may want the same. *Change of mind, M.* Roadmap 9.0a.
- **Beat as a MIDI track with a sequencer device** (Stephen, same day, direction, not for now): "a beat is just a MIDI track": the beat track's step sequencer could become a device on a MIDI track, so beat and MIDI tracks are one kind with different devices. Keep beat tracks as they are for the time being; this is the hierarchy he expects eventually. Logged as a proposal in decisions.md. *Change of mind, L.* For a design checkpoint. Again after the second 8.3 playtest: a toggle on the clip or track that shows MIDI as steps; a drum file should import into a beat; rows should map to pads by note, with a MIDI-mapping step for keyboards and pads. Now roadmap 9.0b. Open there: the Notes panel shows the first row on top (as the Beat view), while pads and piano rolls put the lowest note (row 1, C2) at the bottom.
- **The browser opens other songs** (Stephen, same day, from Live): Live's browser isn't only samples; it browses your other projects' contents (tracks, clips, devices, the samples inside them) and drags them into this song. His Live projects are a folder holding the set file, `Samples/Recorded` and `Samples/Processed` (recordings and renders kept with the song), `Backup/` (timestamped older saves) and `Ableton Project Info/`. Our songs are already folders (song file plus its audio), so a "Songs" place in the browser that opens a song's tracks and clips for dragging fits. *Spec gap, L.* Specs: browser.md (later step).
- **Prior-art troves from users** (Stephen, same day): threads where users of a DAW list what they love (r/ableton "your favorite things about Live") are research input; he'll collect more, and each spec's Prior art should look for them too. Reddit can't be read by Claude's tools: paste the thread, or save it as a file in the repo.
- **The app opens in a small window** (Stephen, 2026-12-10, during Milestone 8). *Bug:* decisions.md (2026-12-10, docking's second playtest) says the app opens maximised, and `Main.cpp` calls `setFullScreen (true)` after making the window, yet it opens at the theme's `size.window` 1280×800, about a quarter of his screen. Cause not yet found (to check: the frameless `ThemedWindow`, or the call landing before the window is on screen; `fitToScreen` runs first). Also: the `--snapshot` audit shoots at that same small size, so screenshots don't show the layout most people will see; shoot at 1920×1080 at 150% and 2560×1440 too. Then: reopen at the last size, place and maximised state. *S.* Next cycle: roadmap 9.0.
- **Sample browser playtest (6.1–6.3)** still pending. Its notes go here first.
- **Stock devices feel bare** (mixer.md, 2026-12-02): EQ curve with draggable bands and analyser, compressor GR meter and transfer curve, limiter meters, plain names, compressor defaults that don't pump, named presets. *Spec gap, L.* Roadmap 10.1–10.3, shaped by the device-panel prototype.
- **Device panel redesign.** Direction in decisions.md (faces, tiles, signal flow); try `prototypes/device-panel/index.html` and react. *Change of mind, L.* Roadmap 10.1.
- **Theme engine presets and settings (DRAFT).** Built (11.4–11.8); first look on 2026-12-04 found every screen half on the engine. Being fixed by cause in 11.10–11.17 ([theme-adoption.md](systems/theme-adoption.md)); presets retuned on real content in 11.16. *Change of mind, L.*
- **Adobe-level workspaces** (Stephen, 2026-12-04): panels that collapse, drag, snap, group as tabs and float, saved as workspaces (After Effects, Illustrator); Mixer and Beat as panels, not only tabs. Roadmap 11.3, on 11.13's `Panel` and `Workspace` tree. *Spec gap, L.* Specced in [docking.md](systems/docking.md), approved 2026-12-10; leaves this list when 11.3 is built.
- **Glass on floats falls back on both glass looks** (11.3e Release audit, 2026-12-10): a view of the docked panels under a float costs 2.7 ms (Lava) and 3.2 ms (Porcelain dark), over the DRAFT 2 ms share of the 4 ms playing budget, so the float's glass shows the background, as before 11.3e. Options: allow 4 ms for it, refresh it only when the layout changes or the song stops, or cache panels' surfaces. *Stephen's call, M.*
- **More workspace tabs than fit the bar** (11.3d review): the bar just grows; tabs past its width are reachable only by Ctrl+N or the View menu. Overflow menu or scrolling, as browsers do. *Spec gap, S.*
- **A docked Mixer below the Arrangement starts short** (11.3b audit): dropped on the bottom half, the mixer's strips are cut off until the divider is dragged; its minimum is the DRAFT generic one (a field wide, two rows high). Each view should report a real minimum. *Spec gap, S.*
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

## Stephen's notes browsing the themes (2026-12-10)

- **Rounded corners still clash with content** on Lava, Signal and Porcelain. Track colour bars sit on the container's edge while its corners round off, and panel headers and tab strips don't move in for the corners (that was in once; it no longer applies). Content should be clipped to the shape or inset by its corner padding (CLAUDE.md UI rules). *Bug, M.*
- **Lava's arrangement gradient is too wild.** Keep gradient fills, but ship subtler ones in nearby hues (pink to orange, pink to deeper pink). *Change of mind, S.* Visual revisit.
- **Menus are still see-through on Orbit and Lava** (File, Edit, View and right-click), which hurts legibility. theme-engine.md says menus are opaque. *Bug, S.*
- **Graphite: a white glow on mixer strip controls.** Ctrl+3 to Mixing showed several strip controls with a strong white glow until he clicked elsewhere. *Bug, S.* Investigate.
- **Better fonts**, both the defaults and the custom choices. *Spec gap, M.* Visual revisit.

### Style drift (visuals not yet in the Style tab; CLAUDE.md "Every new visual is a style")
- **Floating panel:** outline colour, shadow size, offset and darkness are theme tokens (`parts.float`), but only in the Code tab, not the Style tab.
- **Docking overlay:** drop zones, landing preview and the label pill use the accent, card and edge roles, but their opacities (wash 0.25, faint 0.35, lit 0.5) and the pill's shape are constants in DockHost.cpp.
- **Notes panel lanes (8.3):** a beat pattern's lane names and dividers use the `text.muted` and `divider` roles directly, not a Style element of their own.
- **Notes panel keyboard (8.3):** the Sampler's root-key strip is the `notes.root` colour, `space.xs` wide, at the key's end: tokens, but not a Style element of its own (nor part of `arrangement/notes/keys`'s outputs).
- **Workspace tabs and panel tabs:** drawn from roles, not a Style element of their own (and they don't read as tabs, above).
- **Pop-out window border** (4 px): not a style.
- **Notes panel (8.1):** the black key's width (60% of the strip), when C labels show (rows of 8 px and up), the smallest row (4 px) and note (2 px), and the velocity stalk's width (two lines) are constants in NotesView.cpp; the stalk's dot is `space.xs` plus a line.

## Stephen's notes after the docking playtest (2026-12-10)

- **How tabs look** in a panel's header: they work, but want a design pass (shape, weight, the selected one). *Spec gap, S.* Next design checkpoint.
- **Devices and Mixer turned on their side** when their panel is tall and thin (a quarter of the screen): devices stacked top to bottom, mixer strips as rows. Devices first. Not the Arrangement or Beat. *Spec gap, M.*
- **A collapsed Devices panel as a strip of icons** for its chain (EQ, compressor, reverb, a plugin): a nice-to-have, not needed. *Spec gap, S.*
- **Should layout changes save themselves?** Rearranging a workspace changes it at once (Stephen's own choice, decisions.md 2026-12-10). He wondered whether it should; leave it for now.
- **The pop-out's 4 px border and the glass fallback** are still to be judged.

Second playtest, same day:
- **Tabs don't read as tabs.** Arrangement / Beat / Mixer look like buttons or toggles. Make them read as tabs, perhaps differently per theme. *Spec gap, S.* Design checkpoint, with the tab look above.
- **The focus line under a group's tabs.** Clicking a tab lights a full-width accent line between the tabs and the panel, which goes when another panel is clicked. Stephen likes that it shows which panel has focus; how it works and looks is to be discussed. *Spec gap, S.* Design checkpoint.
- **An empty Devices panel at the bottom can't be made taller** (it sizes to its content), and maximising it is odd. Maybe it should stay a normal resizable panel when empty. Thinking out loud, not a request yet. *Spec gap, S.*
- **Teaching Ctrl-to-dock.** A pill by the pointer now says "Hold Ctrl to dock". He'd like a better answer later, maybe a *Dock back* icon in a float's header next to ⋯. Ctrl (not Shift) is fine. *Spec gap, S.*
- **The float shadow as a setting.** It's a theme token (`parts.float`) and follows the Shadows slider; a slider of its own on the Appearance page may follow. *Spec gap, S.*
- **Shipped presets are a first draft.** Revisit which workspaces ship before they're final (some removed, some added). *Change of mind, S.* Design checkpoint.

## Stephen's notes after the 11.19 playtest (2026-12-09)

- **One armed track at a time.** Clicking another track should arm it and disarm the old one (Ableton); arming several is a deliberate act (modifier-click, right-click menu, maybe a customisable binding). Check how other DAWs manage active arming. *Spec gap, S.* **Built in 8.0** (arrangement.md).
- **Back to 0.** A Go to start action (Home), MIDI-mappable. *Spec gap, S.* **Built in 8.0** (audio-engine.md); MIDI mapping comes with 11.1/11.2.
- **Change where Stop leaves the playhead without going to Settings** (right-click the Stop button, or similar). *Spec gap, S.* Roadmap 11.1.

## Stephen's notes after 11.17 (2026-12-09)

Not priorities; filed so they aren't lost. Graphics items wait for the Graphics revisit (roadmap, after Checkpoint 4) unless noted. The two bugs below (see-through menus, selection contrast) wait too, at Stephen's request (2026-12-09), though each is a small patch whenever wanted.
- **View tabs become saved layouts.** Arrangement / Mixer / Beat tabs are a leftover of one-view-at-a-time. With docking (11.3), a tab is a saved workspace layout (the mixer as the focus with the arrangement or devices beside it, and so on), and Ctrl+1–9 (DRAFT) switch between up to nine of them, like RPG hotbars. *Spec gap, M.* In [docking.md](systems/docking.md) "Workspaces" (DRAFT).
- **Menus are see-through on glass themes** (File / Edit / View / Options and right-click menus, on Lava at least): white text over almost-transparent fill. theme-engine.md says menus are opaque, in the window theme's card colour, so this is a *bug, S*. When menus are revisited, they keep a guaranteed readable fill, optionally styled to fit the theme (merges with "Theme the menus later?" above).
- **Settings and pop-ups as panels inside the app, not OS windows.** Today Settings is an OS window: it has the OS title bar and frame, falls behind the main window when you click the DAW, and its glass can only imitate the background, because it can't see the app behind it. (The prototype's glass blurred the real tracks and clips behind it.) Wanted: pop-ups float inside the main window like docked panels, can be dragged, and pop out to an OS window only when asked (to another monitor, as in Premiere); glass then blurs the real content behind it. Settings stays a stronger, standalone pop-up than e.g. the browser panel. *Spec gap, L.* In [docking.md](systems/docking.md) ("Floating", "Popping out", step 11.3e; DRAFT).
- **Device visualizers and stock devices get their own design session** before 10.1–10.3: how each looks, which parameters it shows, how stock devices work and connect through macros, clean visuals without a flood of dials and labels. *Spec gap, L.* Roadmap Milestone 10 discussion point.
- **An icon system**, so not everything is spelled out in words. 10.1's device UI kit already lists icons; this widens it to the whole app. *Spec gap, M.*
- **From a friend's look:**
  - Clip gain: built (7.3).
  - Dropping audio files from outside the app: built (`SoundDrop`).
  - On drop or import, read the file's sample rate and offer to switch the song to it, with "Don't ask again". BPM and key detection maybe later (unreliable; goes with Milestone 18). *Spec gap, M.*
  - Fade slope: fades have handles (7.4) but a fixed equal-power curve; let a drag set the curve's shape. *Spec gap, S.* editing.md.
  - Track meters in the arrangement's track headers. *Spec gap, M.* arrangement.md.
- **Grid settings where the grid is.** The grid button (7.5) sits at the arrangement's top-left. Also offer the grid menu on right-click in the ruler and lanes, and the same in the piano roll (8.1). Clicking to set the playhead snaps to the grid; Alt still goes off-grid. *Spec gap, S.* editing.md.
- **Lava's frame cost** is over its 8 ms budget while playing (9–10.6 ms; theme-adoption.md section 7). A smaller background field fixes it but changes the look: *Stephen's call, S*, at the Graphics revisit.
- **Selection must stand out from the background.** Lava's medium purple selection can't be seen on its medium background. The selection colour needs strong contrast (often white or neutral) and the readability guard should check it. *Bug, S* (readability guard).

## From Checkpoint 1's director pass (2026-12-03)

Scheduled: track kinds (7.1), session state and the Beat loop (7.2), one refresh model (7.6), solo / plugin roles / undo (9.0), CLAP (14.5). Smaller ones for the next simplify session:
- Mixer strips and sidechain cards walk the routing graph 30 times a second each (`busesFor`, `sidechainSources`); cache them per song change. *Bug-ish, S.*
- Integrated loudness is advanced by the Mixer view's timer, so engine state depends on a view. *Spec gap, S.*
- The Sampler card's file filter is a hand-written list instead of the Sampler's own (`DevicePanel.cpp`). *Bug, S.*
- App preferences are 20 getters on `AppPropertyStorage` in `AudioEngine.h`, UI ones mixed in. *Clean-up, S.*
- Drops only know sounds; presets (10.3), MIDI files (8.3) and devices will need typed payloads. *Design note for those steps.*
- From 7.6: the transport bar's VBlank readout and the routing window's 10 Hz poll aren't on SongWatcher yet. *Clean-up, S.*
- Racks (10.5) should be designed to hold beat rows, so per-row effects (19.2) don't need a second design.
