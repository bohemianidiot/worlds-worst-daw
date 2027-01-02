# M14 — The look

**Status:** 14.1, 14.2 and 14.4 built 2026-12-29, to playtest; parts of 14.3 and 14.6 built 2026-12-23 · **Needs:** [M11](11-every-piece.md) (every device kind exists to design for), [M12](12-tracking.md) (headers carry groups, colours and meters), [M13](13-modulation.md) (knobs carry modulation) · **Feeds:** every device built after it uses the kit · **Checkpoint 5** after this milestone.

**Goal, in plain words:** one visual pass instead of four. Device panels, the device UI kit, an icon system, the track and lane headers and the Graphics revisit (the theme engine was built fast, ahead of most of the app) happen together, once the app has most of its parts, so they share one visual language and nothing gets redesigned twice. Was old Milestone 10 plus the Graphics revisit.

**Pillars:** 1, 3, 9.

## Steps
- [ ] 14.0 ★ **Design session before speccing** (Stephen, 2026-12-09): how each device's visualiser looks, which parameters it shows, how stock devices connect through macros, an icon system; panels shouldn't be a flood of dials and labels. Start from [prototypes/device-looks/](../../prototypes/device-looks/index.html) (2026-12-23, DRAFT; double-click it): the direction Stephen chose that day, drawn for the Synth, Saturator, EQ, Compressor, Delay and a rack. **Chosen:** one picture per device, with a few numbers under it; one main dial instead where a device has a single control you always reach for; which one follows what well-loved plugins do (table with the research on the page, DRAFT). The Synth shows its main settings beside the picture, which follows the part you touch, and **pops out into a window with every control**. No colour per kind of device. Dropped: a row of small pictures, and designing for a taller panel (it still resizes). The older `prototypes/device-panel/` has the folding tiles and the meters between devices.
- [ ] 14.1 *(built 2026-12-29 in the away week, to playtest: the kit and a look for every stock device, device-kit.md; left: the Synth's and the Wavetable's own windows, condensed cards)* **Device panel redesign and device UI kit** (was 10.1): curves, meters, waveforms, plain names, icons, modulation rings; cards and panels paint through one surface-painting call by role (card, raised, inset, knob, screen) on theme materials; the theme's cable tokens get drawn.
- [x] 14.2 *(built 2026-12-23, to playtest: faces for every effect but Pitch, and for the Synth and Wavetable; the EQ's analyser; dragging on faces)* **Faces for every stock device** (was 10.2): EQ analyser, compressor defaults that don't pump, and faces for M11's stand-ins. Already built early: the EQ curve with draggable bands, the compressor's transfer curve and gain-reduction bar, the limiter's gain-reduction history (devices.md "Faces").
- [ ] 14.3 *(built 2026-12-23, to playtest, but for icons beyond the track, mixer and beat buttons)* **Icons and headers:** an icon system for the whole app; track and lane headers redesigned (crowded R M S I A, the lane's parameter drop-down plus "+", Main's row).
- [x] 14.4 *(built 2026-12-29, to playtest: [graphics.md](../systems/graphics.md), steps 5.1 to 6.5)* **Graphics revisit** (★ Stephen, 2026-12-09): audit how the theme engine works, rethink its options, go through each preset's details; rounded corners as layout rather than clipping; tabs, menus, selection contrast, fonts; profile what feels slow in real use. Inputs: Backlog below, theme-adoption.md section 7 "What's left". Steps get split when it's planned.
- [ ] 14.5 *(parked 2026-12-26 until after version 1, but for picking a part by clicking, which is graphics.md's)* **Everything on screen is open:** hide or reduce any element, pick an element to style by clicking it, bind visual properties to live signals (level, MIDI, macro, beat), place visualisers as elements (theme-engine.md "Where this goes").
- [ ] 14.6 *(begun 2026-12-23: curves, drop places, floating panels and loop repeats are in the Style tab)* **Style drift cleared:** every visual listed under "Style drift" below becomes a named style in the Style tab.

## Backlog
- *Designed 2026-12-17 ([properties-portal.md](../systems/properties-portal.md)); built in M9 as 9.12–9.15; left for M14: panel scale, tab and row icons.* **The properties portal** (Stephen, 2026-12-17; extends the operations panel as a properties panel): every window gets one side panel: a top zone of that window's settings and toggles, a responsive zone for the tool in hand or the selection (pen shape, step width, split modes), then its fold-out sections. The tool row's right-hand buttons (Groove, Other clips, the clip's name) move into it, so the tool row, the portal and the lane stack are each draggable, dockable sub-panels with headers; the panel's ... menu keeps container things (pop out, collapse, maximise, scale). Design first. See [handoffs/m9-playtest-2-feedback.md](../handoffs/m9-playtest-2-feedback.md) item 15. *Change of mind, L.*
- **Style drift:** how faint the Session grid's record dot and stop and launch marks are at rest, and the source's dot on a driven Properties row, are constants in the code (SessionView, Portal). *S.*
- **Style drift:** the Notes ruler's playhead flag has no style of its own (colour from the playhead role, size from space tokens). *S.*
- *Fixed 2026-12-23: tabs are drawn in their own panel's colours.* **Console 70: the open panel tab's name is unreadable** (the *Notes* tab in a dark panel's header: dark text on dark; seen in 9.13's screenshots). Titles and tool icons had the same fault, fixed in 9.13 with `buttonInk`. *Bug, S.*
- **Style drift (the Properties panel, 9.12a, 9.16 and 9.17):** drawn from roles with no element of their own: a title's eye, reset and ••• marks, a dragged adjustment's landing line, the panel header's Properties button, the ring round the row that has the keys. Give them elements (and space/size tokens) in the visual pass. *S.*
- **Notes panel visual assets** (Stephen, 2026-12-17, playtest 3): *(built 2026-12-23, to playtest: a line where each note begins, Style tab, Note, Start line)* **note edges**: two pieces of a split note look like one note because the divider is too faint on the greyish note colour; notes need an edge stroke or a start marker (learn from other DAWs' graphics); the **muddy note colour** (see colour parenting); a better **blade icon** for Split (first one drawn in 9.11 f rework, DRAFT); the **fold chevron as a theme setting** (below). *Taste, M.*
- *(The bug is fixed 2026-12-23: a picked colour now wins in every theme, tracks.md "Colour"; the accent and "generate from range" questions remain.)* **Colour parenting is unclear and track colours do nothing** (Stephen, 2026-12-17): Graphite shows a muddy brown for tracks, clips and notes whatever he picks; the accent doesn't reach them; "generate from range" and the extra gradient picker aren't understood. Find what overwrites the track colour (a bug), then give one visible inheritance (where each colour comes from). *Bug + design, L.* Also: update all icons and make the icon set customisable.
Devices and panels:
- **Collapse a device, in three sizes** (Stephen, 2026-12-27, on the Mac): full; **condensed**, only the essential controls and much narrower; **minimized**, a small tab with its name (something like Live's folded device). Worst with the Sampler: a beat clip brings 4, each nearly the width of the Mac's window, so it's a lot of scrolling. Every device gets it, stock and plugin; racks already fold. Which controls count as essential is chosen per device (research first). *Spec gap, M.* → 14.1 (away week 8, then 9).
- **Two settings of one device to flip between** (A/B; Live 12.3 has it, on one key): a small A/B on a device's header, one undo step each, saved with the song. *Spec gap, S.* → 14.1 (away week 8). (2026-12-26)
- **Modulation cards draw over the first device's text** when the Devices panel is scrolled (seen in the audit's 2560×1440 Arrange shot, 2026-12-26). *Bug, S.* → away week 8.
- **More of a picture for every instrument and effect** (Stephen, 2026-12-23): he wants devices to be more visual than knobs and a small screen in the end; today's faces are fine for now. The device page he expects is Live's: a chain of cards in the Devices panel. *Spec gap, L.* → 14.1–14.2, with 14.0's design session.
- *(Built 2026-12-29, device-kit.md, to playtest.)* **Devices rearrange when their panel is tall** (Stephen, 2026-12-23, from screenshots): with the Devices panel at full height the picture stretches into a tall strip and the knobs run down one long column beside it, which looks ridiculous. When there's height to spare, the picture keeps sensible proportions and the knobs go under it. A rule for every device, not one. (Not a layout designed for tall panels first, which 14.0 dropped: the same card, laid out for the room it has.) *Spec gap, S–M.* → 14.1.
- **Stock devices feel bare** (mixer.md, 2026-12-02): EQ curve and analyser, GR meter and transfer curve, limiter meters, plain names, compressor defaults, named presets. *Spec gap, L.* → 14.1–14.2.
- **Device panel redesign**: direction in decisions.md (faces, tiles, signal flow); try `prototypes/device-panel/index.html`. *Change of mind, L.* → 14.1.
- **Devices and Mixer turned on their side** when their panel is tall and thin: devices stacked, strips as rows. Devices first. *Spec gap, M.*
- **A collapsed Devices panel as a strip of icons** for its chain. Nice-to-have. *Spec gap, S.*
- **A learn mode shows it's on and what it acts on** (2026-12-14): while a card's + or Automate a control waits, the device gets a 5–10% fill of the highlight colour and a brighter, saturated outline, both a named style. *Spec gap, S.* *(built 2026-12-23, to playtest, session H)*

- *Designed as the properties portal (9.12–9.15).* **The operations panel as a properties panel** (Stephen, 2026-12-17): its hierarchy is confusing today (section headers, the Groove picker and the sliders all look alike). He pictures Illustrator's Properties panel: open by default, each section with an icon, folding, showing what fits what you're looking at; and a right-hand panel like it that any view can open for its own tools and settings. Design it once as a shared side panel, here with the visual pass. *Change of mind, M–L.* → 14.3 or a step of its own.

- **Panel scale** (Stephen, 2026-12-17, playtest 2 item 15: "scale of the container" in the panel's ... menu): a per-panel zoom of its contents. *Spec gap, M.*
- *Built 2026-12-23, to playtest: Settings ▸ Appearance ▸ Icons.* **Chevron style as a graphic setting** (Stephen, 2026-12-17): the fold chevron reads too fat; he'd prefer a solid triangle. Make the fold mark (chevron or solid triangle, weight) a customisable graphic setting of the theme, not a constant of `paintChevron`. *Taste, S.*

Headers, lanes and colours:
- *Redesigned 2026-12-23, to look at: icons, recording controls apart from mute and solo, automation beside the name, a drop-down mark on a lane's parameter.* **Track and lane header design** (automation playtest #12): R M S I A crowded, A unclear; the lane's parameter button doesn't read as a drop-down; a drop-down plus "+" confuses (he likes both switching a lane and many open); letters as icons aren't acceptable. *Change of mind, M.* → 14.3.
- **Set a track's level from its arrangement header:** a volume control with the header's meter (on it or beside it), so balancing doesn't mean opening the Mixer; the same value as the mixer's fader, Main's row and group headers too, one undo step a drag or wheel turn (Stephen, 2027-01-02). *Spec gap, S.* → 14.3.
- *Built 2026-12-23, to playtest: pinned to the bottom, with a meter; View menu to let it scroll.* **Main's row in the arrangement** feels odd and short; maybe a colour, or pinned to the bottom as the Main strip sits at the mixer's edge (#5). *Spec gap, M.* → 14.3.
- *Built 2026-12-23, to playtest: Style tab, Track, *Automation lines*.* **Lanes take their track's colour** (2026-12-14; overrules the neutral lane tint as default, which he still likes): with a setting to use the highlight colour for monochrome looks. *Taste, S.*
- *Begun 2026-12-23 (theme-engine.md "Icons"): track, mixer and beat buttons; a theme can redraw them.* **An icon system**, so not everything is spelled out in words. *Spec gap, M.* → 14.3.
- *There already: Style tab, Section, *Corners* 0.* **Square section corners** as an option. *Taste, S.*
- *Built 2026-12-23, to look at: Style tab, Track, *Mark*: a bar, a dot or a wash.* **Something more intentional than the track colour side bar**, which clashes with rounded corners in Lava and Porcelain. *Taste, M.*
- *Fixed 2026-12-23: their names have a line under each and read in the muted text colour.* **The Sections, Markers and Tempo rows read as an empty box with stray lines** in most presets; Graphite's row lines are better. *Taste, S–M.*
- *Built: *Colour* in the right-click menu of clips, sections, markers, scenes and cells; tracks.md for tracks.* **Quick right-click recolour** for tracks, sections and anything else with a colour. *Spec gap, S.*
- **Tempo and metre icons.** *Taste, S.*

Theme engine and graphics:
- *Built 2026-12-26 (graphics.md 5.1), to look at.* **Rethink rounded corners, not patch them:** a rounded container lays its content out inside what its radius leaves free; clips still run past a panel's edge near corners, and the track list's cut doesn't follow the container's edge. On Lava, headers and tabs don't line up with corners and the main workspace shows a dark square at its corners. *Change of mind, M.*
- *Built 2026-12-26 (graphics.md 5.1): the selected tab is a box, the rest are words; to look at.* **Tabs:** the tab strip starts where the panel's corner curve ends; how tabs look (shape, weight, the selected one); Console 70 and Terminal show dark-on-dark selected tab text; a panel with one tab drops the tab look (keep it). *S each.*
- **Menus: contrast, not solid.** 9.0 made menus opaque on every look; a look should be able to have see-through menus where they stay readable (a Style setting, default solid). A `menu` material with a readability check if a theme ever needs its own menu look. *Spec gap, S.*
- *Fixed 2026-12-23: the outline moves towards white or black until it reads 3:1, tested on every preset.* **Selection must stand out** (Lava's purple selection vanishes on its background): strong contrast, checked by the readability guard. *Bug, S.*
- **Better fonts**, defaults and custom choices; **a pixel font for pixel looks** (Press Start 2P is available; does the Pixel look use it for headings? Stephen's call). *M, S.*
- *Toned down 2026-12-23, to look at.* **Lava's arrangement gradient is too wild**: subtler gradients in nearby hues. *S.* **Lava's frame cost** is over budget (9–10.6 ms against 8); a smaller background field fixes it but changes the look. *Stephen's call, S.*
- *Toned down 2026-12-23 in Lava, Orbit and Signal, to look at.* **The outer glow is too much** in Lava and Sunrise Glass (Stephen, 2026-12-17, "a little out of control"), and probably in other presets: tone the outer glow down across every preset that uses it, checked preset by preset on screen, not only the two named. *Taste, S.*
- **Glass on floats falls back on both glass looks** (2.7–3.2 ms against a 2 ms share): allow 4 ms, refresh only on layout change or stop, or cache panel surfaces. *Stephen's call, M.*
- **The toolbar's drag handle** looks off: too big, odd against rounded corners, crowded. *S.*
- **Repeat lines on looped clips** get cluttered; and is a right-click the best way to loop a clip (Live's Loop button, FL's always-looping patterns, Logic's loop handle)? *Spec gap, S.* clips.md.
- **The grid's Auto/grid button** isn't loved; a design pass per window decides its tools and buttons. (Which tools: 10-daily-driver.md, "Tools for every window that needs them".) *M.*
- **More decals**, edge marks, labels, a decal library. *Spec gap, M.*
- *Built 2026-12-23, DRAFT, to look at.* **A Calm preset**: Atkinson Hyperlegible, high contrast, Detail Bare, no motion. *Taste, S.*
- *Designed 2026-12-26: [workspaces.md](../systems/workspaces.md), roadmap 22.5.* **Shipped workspace presets are a first draft**; revisit which ship once real use shows which get used. *S.*
- **Teaching Ctrl-to-dock:** maybe a *Dock back* icon in a float's header. *S.* **The float shadow as a slider** on the Appearance page. *S.* **The pop-out's 4 px border** still to be judged.
- **Settings is slow to open on the Mac** (vault R-019): profile a real slow case rather than patching blind. *S.*
- **Pick an element to style by clicking it** (vault R-011): styling shouldn't depend on someone having built a slider for it. → 14.5.
- **Everything on screen is open** (fourth theme playtest): hide any element, bind any visual property to a live signal, place visualisers as elements. Hiding: M; signal bindings: L; visualisers: M. → 14.5.

### Health check, 26 December 2026 (away week, session 1) → away week session 5
Each preset as shipped, dark or light as it opens, in the optimised build on Stephen's PC (44.1 kHz, 480 samples; milliseconds to draw the whole window on average, and playing): the baseline for session 3.

| Preset | Arrangement | playing | Mixer | playing | Notes | playing | 1,000 notes | Idle, % of one core |
|---|---|---|---|---|---|---|---|---|
| Graphite | 7.8 | 3.3 | 8.2 | 2.0 | 8.0 | 1.9 | 9.6 | 8 (was 17) |
| Calm | 7.8 | 3.2 | 8.4 | 1.9 | 8.4 | 1.8 | 9.9 | 12 |
| Console 70 | 8.9 | 3.7 | 8.0 | 0.8 | 8.1 | 0.8 | 10.2 | 4 |
| Lava | 12.2 (was 12.6) | 7.6 (was 10.8) | 9.7 | 3.5 (was 5.3) | 9.8 | 3.4 (was 6.5) | 13.2 (was 13.9) | **109 (was 134)** |
| Orbit | 8.0 | 3.5 | 9.5 | 1.3 | 8.7 | 1.3 | 10.1 | 8 |
| Porcelain | 9.3 | 4.1 | 9.8 | 2.4 | 9.4 | 2.3 | 11.5 | 6 |
| Signal | 20.4 | 17.6 | 11.4 | 2.5 | 11.4 | 2.5 | **144.8** | 12 |
| Terminal | 23.2 | 14.7 | 18.9 | 5.2 | 19.0 | 5.2 | 25.1 | 33 |

*Was* is before this session (only Graphite and Lava were measured then). Playing costs the audio side 2.4 to 2.6 % whatever the theme, Terminal 5.6 % (not looked into). Memory settles at 220 to 370 MB.

**After graphics.md 5.1 to 5.3** (same day, same PC, song and 150 %). The whole-window columns now draw every panel's content again too, so they compare with the table above:

| Preset | Arrangement | playing | Mixer | playing | Notes | playing | 1,000 notes | Idle, % of one core |
|---|---|---|---|---|---|---|---|---|
| Graphite | 7.6 | 2.9 | 8.2 | 1.4 | 7.9 | 1.4 | 9.6 | 5.1 |
| Calm | 7.9 | 2.9 | 8.1 | 1.6 | 8.3 | 1.4 | 9.5 | 6 * |
| Console 70 | 7.5 | 3.0 | 6.9 | 0.6 | 6.7 | 0.6 | 9.4 | 6 * |
| Lava | 9.3 | **4.4** | 8.3 | 3.0 | 8.7 | 2.9 | 11.8 | **26** (was 109) |
| Orbit | 7.6 | 2.7 | 6.9 | 1.2 | 7.0 | 1.1 | 9.4 | 3.9 |
| Porcelain | 7.9 | 2.7 | 6.6 | 0.6 | 6.6 | 0.6 | 9.8 | 6 * |
| Signal | 7.6 | 2.7 (was 17.6) | 6.5 | 0.4 | 6.4 | 0.5 | 10.0 (was 144.8) | 4.3 |
| Terminal | 9.3 (was 23.2) | **4.2** (was 14.7) | 7.9 | 1.4 | 7.7 | 1.5 | 10.4 | 4.7 (was 33) |

\* 14 to 30 seconds after opening, with the plugin scan perhaps still going; the rest about a minute after, but for Terminal (14 seconds).

**After 5.5** (same day and the next): **Lava idles at 5 to 7 %** of a core with *Effects* on *Always full* (34 % just before, measured the same way, 20 s after opening; four runs, and one of 15 % straight after a build); Graphite 4.5, Terminal 5.1. A panel's surface over its glass is in its picture too, and the lights are drawn only when they've visibly moved. Frames, in the order above without 1,000 notes: Lava 10.8, 4.4, 9.4, 3.0, 9.9, 3.0; Terminal 9.5, 4.1, 7.6, 1.4, 7.7, 1.4; Graphite, Porcelain, Orbit and Signal within half a millisecond of the table. (As first pushed, 5.5 drew Lava at 7.2 playing: each changed piece painted the panel's grain again. It's cached now.) Calm, Console 70 and 1,000 notes weren't measured again.

**Limits missed before 5.5** (bold): Lava at idle, 26 % against 15 %; Lava and Terminal playing in the Arrangement, 4.4 and 4.2 ms against 4. Lava's background is already small and drawn 15 times a second; what's left is mostly the graphics driver's cost of putting up a whole window that often. *After 5.5: idle is met. **Playing is still missed by a hair,** Lava 4.4 and Terminal 4.1 against 4; not looked into further.*

**After 6.5** (2026-12-29, same PC, song and 150 %, the retuned themes):

| Preset | Arrangement | playing | Mixer | playing | Notes | playing | 1,000 notes | Idle, % of one core |
|---|---|---|---|---|---|---|---|---|
| Graphite | 7.9 | 4.0 | 8.2 | 1.9 | 7.9 | 2.0 | 9.5 | 2.7 |
| Calm | 8.1 | 3.9 | 8.3 | 2.4 | 8.4 | 2.3 | 9.4 | |
| Console 70 | 7.8 | 3.6 | 6.8 | 0.9 | 8.5 | 3.9 | 9.3 | |
| Lava | 10.8 | **5.4** | 9.6 | 4.0 | 11.7 | **6.0** | 12.3 | 8.7 |
| Orbit | 7.5 | 3.8 | 7.1 | 1.6 | 8.7 | **4.1** | 9.7 | 2.4 |
| Porcelain | 7.3 | 3.8 | 6.6 | 0.8 | 8.2 | 3.8 | 9.6 | |
| Porcelain, dark | 7.4 | 3.7 | 6.5 | 0.8 | 8.0 | 3.8 | 9.8 | |
| Signal | 7.4 | 3.7 | 6.7 | 0.7 | 8.1 | 3.9 | 10.6 | |
| Terminal | 9.2 | **5.5** | 7.7 | 2.0 | 7.6 | 2.1 | 10.2 | |

**Playing isn't slower than on the 26th** (looked into 2026-12-29: the old builds run again beside a build of that day, one app at a time on a quiet PC). Playing in the Arrangement, the build of 5.5 (7ffe3a4) against 6.5's: Lava 4.4 and 4.3 ms, Terminal 4.1 and 4.0; the build of 6.1 (eb201b2) against 6.5's: Graphite 3.0 and 3.0, Porcelain 2.7 and 2.6. So the millisecond in the table above came with the PC that day, not with a commit: only old and new *themes* had been compared, in one build. **The Notes columns aren't the same screen:** with the *mixer* group before it, the Notes panel had no room and stayed folded, so until 6.2 they timed the Mixer. Since then a panel you ask for floats when there's no room, and is drawn (Porcelain 0.6 and 2.7). Asked for with the Arrangement only, Notes costs the same before and after 6.1 (2.9 and 2.8). **To compare builds,** run both on the same day in turns, and look at the pictures too.

The limits each preset has to meet are in [graphics.md](../systems/graphics.md) "Cost".

What to do about it: the fault first, then the largest gain first.

1. *Fixed 2026-12-26 (5.3): it was each note's glow, set up as a mask of its own size; now all share one picture. 10 ms.* **Signal takes 145 ms to draw a clip of 1,000 notes** (seven frames a second), so its Notes panel all but stops on a busy clip. Probably each note's glow; not looked into. *Bug, S-M: the first thing to fix.*
2. *Built 2026-12-26 (5.2).* **Everything on glass is drawn again for each frame of a moving background:** text, waveforms and knobs included, though only what's behind them moved. Keep each panel's content as its own picture over the background. *L, the largest gain by far.*
3. *Fixed 2026-12-26 (5.2).* **`glassUnder` repaints docked panels at the background's rate,** and shadows note their light while drawing into a picture nobody sees. *S.*
4. *Fixed 2026-12-26 (5.2).* **The playhead repaints the whole view** in the Notes view (NotesView.cpp, `updatePlayhead`) and the Audio view (AudioView.cpp, near 215); the Arrangement repaints only the strip it crossed. *S.*
5. *Fixed 2026-12-26 (5.2) for shadows and glows; inner shading still makes one for each size.* **Each new size makes new shadow masks,** so dragging a panel's edge fills the cache. Stretch one mask in nine parts. *M.*
6. **On the Mac each glow sets up the system's effects afresh** (Material.cpp, `paintGlow`). Keep one. *S.*
7. **Large finished surfaces push each other out of the cache** (over about 4 MB each at 200 %). Leave them out, or let the cache grow with the screen. *S.*
8. *Built 2026-12-26 (5.5).* **Step down when a computer can't keep up:** lights at 15 frames a second, then still. *S; the rules are graphics.md "Keeping up".*
9. *Fixed 2026-12-26 (5.2).* **`colourAt` works out every light for each shadow**; a small table would do. *S.*

### Style drift (visuals not yet in the Style tab; CLAUDE.md "Every new visual is a style") → 14.6
- **The Look panel (graphics.md 6.1)** is plain on purpose, so its own parts (the theme pictures and their outline, the dot by a changed row, the swatches, the six offered accents) are roles of its plain theme and constants in LookPage.cpp, not styles.
- **The look's code (graphics.md 6.3)** is part of that plain panel: its word colours, the washes on a bad line and a line just written (20%), and the list of suggestions are roles of the plain theme and constants in LookCode.cpp.
- **Notes panel proportions (9.6, 9.5):** the selection box's stretch tabs are 3 × `edgeGrab` with a corner of one line width (NoteSelection.cpp); the pen readout is `rulerStep` × 3 wide where a point's readout is × 2.
- **Notes panel lanes (8.3):** a beat clip's lane names and dividers use `text.muted` and `divider` directly.
- **Notes panel keyboard (8.3):** the Sampler's root-key strip (`notes.root`, `space.xs` wide) isn't a Style element.
- **The EQ picture** (2026-12-23): the analyser's shade (30% of the ink), fall, 3 dB/octave tilt and −80 to 0 dB range, and the response's fill (18% of the ink), ±18 dB range, curve width (two thirds of a knob arc) and handle size (`space.m`) are constants in DeviceFace.cpp and Spectrum.h. A dot mark on a track is three times the mark's width.
- **A narrow floating panel's tabs run under its header buttons** (seen 2026-12-26 in the floating screenshots, there before graphics.md 5.1). *Bug, S.*
- **Pop-out window border** (4 px): not a style.
- *Fixed 2026-12-26 (graphics.md 5.1: the selection's glow filled the whole thing; now it runs round the line).* **Porcelain's selected things are dark on dark** (2026-12-24, session G's screenshots): a selected track header and a selected beat row go mid-grey under names that stay dark. *Bug, S.*
- *Fixed 2026-12-26 (graphics.md 5.1).* **Porcelain's soft shadows are cut off in straight lines** at the edges of what holds them (beside the window's panels, the device chain, buttons in the headers). *Bug, S.*
- **Track marks don't agree** in Graphite: a bar in the Arrangement is coloured by the track's type, in the Mixer and the Session grid by the track. *Taste, S.*
- **The Notes tool icons'** stroke (1.5 lines) in NotesView.
- **Beat view (9.0b):** a row's note name in `text.muted`, the drag line in `accent`: roles, not elements.
- **Automation mode dot (9.2):** `state.record` and `knobArc` directly.
- **Notes panel (8.1):** black-key width (60%), when C labels show (rows ≥ 8 px), smallest row (4 px) and note (2 px), velocity stalk width: constants in the NotesView files.
- *(Built 2026-12-29, to playtest: *Porcelain* gave selections a glow of 8, drawn over the stretch. Selections have no glow any more, in any theme. A theme whose *Bloom* covers whole panels still lights the space round everything bright, under the drawing.)* **Selections and zones stay crisp** (Stephen, 2026-12-27; seen in *Porcelain* dark): the graphics effects blur the selection highlight. Nothing that marks a selection or a zone should be blurred by any effect: selection boxes and ranges, the edit cursor, the loop range, drop targets, at every theme and effects level. *Bug, S–M.*
From the week's full review (29 December), found by reading, not built, most useful first:
- **An updated pack can cut your changes off its theme:** names are worked out again at each offer, so *Deep (2)* can become *Deep* once your own *Deep* is gone, and changes to *Deep (2)* no longer apply. Keep the name a pack's theme got when it was first installed. Replacing should also warn, as deleting does, when a theme of yours rests on one the new version drops.
- **A pack on offer registers its fonts before you try it,** and one that shares a family's name can fill in a weight of yours until you cancel.
- **A second copy of the app clears a pack the first is trying** (ThemeManager's constructor deletes `themes/trying/` without looking at `trialLock`).
- **Share says a font is "a kind a pack can't hold"** when it was loaded this session and the download has since been deleted; it should look at the copy in the fonts folder.
- **Workspace changes that can't be saved say nothing** (a full disk), nor does a preset that couldn't be deleted.
- **Handles on a device's picture** open the card's menu, not the control's, take no dropped source, and a double-click on one with no switch does nothing; device-kit.md says every form has them. Build it, or say the number beside it does.
- **A folded Pan in the mixer** shows no automation, MIDI or modulation mark (`PanLine`, MixerView.cpp; `Knob` draws all three).
- **Automate a control may not hear a plugin's switch** (`gesture.set` without `begin`/`end` in Knob's switch, choice and arrows). Check with a real plugin.
- **Theme files are read again from disk several times for each action** (`findUser`, `scanUserThemes`, `chainFor`): one list, refreshed by `rescan()`.

## Open questions
- *(The forms built for every device 2026-12-29, device-kit.md; rearranged so far: the EQ, Compressor, Filter, Delay, Saturator, Tremolo, Synth, Chord.)* **Each control's form fits its job** (Stephen, 2026-12-23, on `prototypes/device-looks/`: "sorta working", to be rearranged and honed): more cohesive and clear, like Vital, where settings aren't all the same bar, dial or drop-down but chosen for their specific use. The page's fault: nearly every setting is a number over a bar. *Spec gap, M.* → 14.1, whose spec starts with this. First list, DRAFT: a wave or filter type is picked from small pictures of it; on/off and two-way choices are switches; whole steps (octave, semitones, copies) are a number you step or drag; amounts you ride (cutoff, drive, a macro) are dials; levels are faders beside a meter; times and shapes are dragged on their picture, with the number beside it; either-side amounts (pan, fine, envelope) start from the middle; note lengths are a short list. Then rearrange: what belongs together sits together, the main control is largest, and the order follows the sound. Study Vital's own layout first (its manual couldn't be reached on 2026-12-23).
- **14.0, left to work out in the spec:** how Keys and the MIDI effects look; which devices besides the Synth and Wavetable pop out; whether every device uses the theme's one accent (drawn so in `prototypes/device-looks/`, DRAFT; Stephen, 2026-12-23: not sure yet).
- *(Built 2026-12-29, graphics.md 6.5, to look at.)* **Porcelain: text on what's selected is hard to read** (seen in push 2, session D's screenshots, 2026-12-23): a selected clip, track header, beat row or Session cell turns dark grey and its name stays dark. Check every selected thing in every light theme, not only these. *Bug, S.* → 14.4 "selection contrast".
- *(Built 2026-12-29, graphics.md 6.5, to look at: a blue accent, five coloured tracks.)* **Porcelain takes on colour** (decided by Stephen, 2026-12-23): modulation shows in colour there, and the theme needn't stay monochrome. Today its track colours are greys and sources take theirs from them, so they can't be told apart. *Bug + taste, S.* → 14.1, 14.4.
- **The Synth's and the Wavetable's own window**, with every control at once (device-kit.md's table; left out on 29 December, as 14.0 still asks which devices open one). *Not built yet, M.* → 14.1.
- **The mixer's faders are still short on a small window:** at 1,280 by 720 in *Arrange* they travel about 50 to 100 points (less in Porcelain and Lava) against the 120 wanted; the roomier layouts have it. *Seen 29 December, S.* → 14.2.
- **A device's fader shows nothing at 0 dB:** it fills from 0, so at 0 only the number says where it is, and there's nothing to take hold of (Sampler, Compressor). Give it a cap, as the mixer's has. *Seen 29 December, S.* → 14.2.
- **"+ Macro" and "+ Chain" lie over the knobs' values** on a rack when the Devices panel is low (seen in Terminal, 2026-12-29). *Bug, S.* → 14.1.
- **Signal turned to light keeps lime playheads, curves and meters** on near-white: parts that name `accent` for themselves aren't moved to a readable shade, only the accent itself is. Move it where the name is looked up, for each panel. *Bug, S.*
- **Orbit turned to light:** its first track is near-white and almost vanishes. Give Orbit a light mode of its own, as Lava has. *Taste, S.*
- Lava's frame cost, glass on floats and the pixel font are Stephen's calls (above).
